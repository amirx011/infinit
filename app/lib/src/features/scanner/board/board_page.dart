part of 'board.dart';

class _BoardAction {
  const _BoardAction.stroke(this.stroke) : typed = null;
  const _BoardAction.typed(this.typed) : stroke = null;

  final List<Offset>? stroke;
  final ({String text, Offset at})? typed;
}

class _HandwritingBoardPageState extends State<HandwritingBoardPage> {
  /// The ink coordinate space. It starts at the old fixed canvas so an existing
  /// saved board and the demo ink still map correctly, then adopts the visible
  /// board area on the first layout. A fixed 16:9 canvas letterboxed itself into
  /// a thin strip on a portrait phone, leaving most of the screen unwritable.
  double _boardWidth = 1600.0;
  double _boardHeight = 900.0;

  final _strokes = <List<Offset>>[];
  // One chronological history covers ink and typed symbols, so undo walks the
  // board in the order the reader built it instead of draining one stack.
  final _undo = <_BoardAction>[];
  final _redo = <_BoardAction>[];
  final _typed = <({String text, Offset at})>[];
  final _paintKey = GlobalKey();
  late final BoardStore _store = widget.store ?? BoardStore();
  Timer? _debounce;
  Timer? _saveTimer;
  ScannerEngine? _scanner;
  String? _scannerError;
  String? _recognizeError;
  String? _previewLatex;

  /// The last reading, kept so the confirmation can carry it without a second
  /// recognition.
  ScanResult? _result;
  bool _recognizing = false;
  bool _eraser = false;
  bool _exporting = false;

  /// True when the restored ink was saved in an earlier app session, so the
  /// board explains why it is not empty and offers to start over.
  bool _resumeBanner = false;

  bool _guideLines = true;
  final _transform = TransformationController();
  Size _viewport = Size.zero;
  int _pointers = 0;
  bool _fitted = false;

  /// True while the current drag belongs to the pen, not to a pan.
  bool _drawing = false;
  int _revision = 0;
  int? _recognizedRevision;
  int _request = 0;

  L10n get l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _loadScanner();
    final ink = widget.debugInk;
    if (ink != null) {
      _strokes.addAll([
        for (final stroke in ink) List<Offset>.of(stroke, growable: true),
      ]);
      ++_revision;
    } else {
      _restore();
    }
  }

  /// Restores the last board. Drawing is local only, so this is a plain file
  /// read; a corrupt or missing file just means a blank board.
  Future<void> _restore() async {
    final restoreRevision = _revision;
    Map<String, dynamic>? data;
    try {
      data = await _store.load();
    } catch (_) {
      return;
    }
    if (!mounted ||
        data == null ||
        _revision != restoreRevision ||
        _strokes.isNotEmpty ||
        _typed.isNotEmpty ||
        _undo.isNotEmpty) {
      // Local ink drawn while the file was loading is newer than the draft.
      return;
    }
    final strokes = data['strokes'];
    final typed = data['typed'];
    double? number(Object? value) => value is num ? value.toDouble() : null;
    // Old saves predate the size fields and used the 1600×900 canvas, which is
    // the default the state already holds.
    final savedWidth = number(data['width']);
    final savedHeight = number(data['height']);
    final savedAt = number(data['savedAt'])?.toInt();
    setState(() {
      if (savedWidth != null &&
          savedHeight != null &&
          savedWidth > 0 &&
          savedHeight > 0) {
        _boardWidth = savedWidth;
        _boardHeight = savedHeight;
      }
      _strokes.clear();
      if (strokes is List) {
        for (final stroke in strokes) {
          if (stroke is! List) continue;
          final points = <Offset>[];
          for (final point in stroke) {
            if (point is List && point.length >= 2) {
              final x = number(point[0]);
              final y = number(point[1]);
              if (x != null && y != null) points.add(Offset(x, y));
            }
          }
          if (points.isNotEmpty) _strokes.add(points);
        }
      }
      _typed.clear();
      if (typed is List) {
        for (final entry in typed) {
          if (entry is Map && entry['text'] is String) {
            _typed.add((
              text: entry['text'] as String,
              at: Offset(
                number(entry['x']) ?? 0,
                number(entry['y']) ?? 0,
              ),
            ));
          }
        }
      }
      ++_revision;
      _resumeBanner =
          (_strokes.isNotEmpty || _typed.isNotEmpty) &&
          (savedAt == null || savedAt < BoardStore.sessionStart);
    });
    if (_strokes.isNotEmpty || _typed.isNotEmpty) _scheduleRecognition();
  }

  /// Writes the board a moment after the last edit. Rounding the coordinates
  /// keeps the file small without a visible difference when it comes back.
  void _scheduleSave() {
    _saveTimer?.cancel();
    _saveTimer = Timer(const Duration(milliseconds: 700), _saveNow);
  }

  void _saveNow() {
    _saveTimer?.cancel();
    _saveTimer = null;
    unawaited(
      _store.save(_snapshot()).catchError((Object _) {
        // A failed draft write must never interrupt drawing.
      }),
    );
  }

  Map<String, dynamic> _snapshot() => {
    'width': _boardWidth,
    'height': _boardHeight,
    'savedAt': DateTime.now().millisecondsSinceEpoch,
    'strokes': [
      for (final stroke in _strokes)
        [
          for (final point in stroke) [point.dx.round(), point.dy.round()],
        ],
    ],
    'typed': [
      for (final entry in _typed)
        {'text': entry.text, 'x': entry.at.dx, 'y': entry.at.dy},
    ],
  };

  Future<void> _loadScanner() async {
    try {
      final engine = await ScannerEngine.load();
      if (!mounted) return;
      setState(() => _scanner = engine);
      // Strokes drawn while the library was loading have not been read yet.
      if (_strokes.isNotEmpty || _typed.isNotEmpty) _scheduleRecognition();
    } catch (error) {
      if (!mounted) return;
      setState(() => _scannerError = '$error');
    }
  }

  @override
  void dispose() {
    _debounce?.cancel();
    _transform.dispose();
    // The autosave timer is a 700 ms debounce; leaving the board before it
    // fires used to drop the last edits. Flush them once, synchronously.
    if (_saveTimer?.isActive ?? false) {
      _saveNow();
    } else {
      _saveTimer?.cancel();
    }
    super.dispose();
  }

  void _scheduleRecognition() {
    _debounce?.cancel();
    _debounce = Timer(const Duration(milliseconds: 700), _recognize);
  }

  Future<Uint8List> _rasterize({double pixelRatio = 1.0}) async {
    final recorder = ui.PictureRecorder();
    final canvas = Canvas(recorder);
    canvas.scale(pixelRatio);
    canvas.drawRect(
      Rect.fromLTWH(0, 0, _boardWidth, _boardHeight),
      Paint()..color = Colors.white,
    );
    final painter = _InkPainter(
      strokes: _strokes,
      typed: _typed,
      preview: false,
      guides: false,
    );
    painter.paint(canvas, Size(_boardWidth, _boardHeight));
    final picture = recorder.endRecording();
    final image = await picture.toImage(
      (_boardWidth * pixelRatio).round(),
      (_boardHeight * pixelRatio).round(),
    );
    final data = await image.toByteData(format: ui.ImageByteFormat.png);
    image.dispose();
    picture.dispose();
    return data!.buffer.asUint8List();
  }

  /// The geometry behind the returned image, for the local training corpus.
  /// It mirrors the autosave snapshot the board already writes, so the same
  /// rasteriser can rebuild the image on another machine. Null when the board
  /// holds no ink: a typed-only board has no handwriting to learn from.
  Map<String, dynamic>? _inkGeometry() {
    if (_strokes.isEmpty) return null;
    return {
      'width': _boardWidth,
      'height': _boardHeight,
      'strokes': [
        for (final stroke in _strokes)
          [
            for (final point in stroke) [point.dx.round(), point.dy.round()],
          ],
      ],
      'typed': [
        for (final entry in _typed)
          {'text': entry.text, 'x': entry.at.dx, 'y': entry.at.dy},
      ],
    };
  }

  Future<void> _recognize() async {
    if (_strokes.isEmpty && _typed.isEmpty) {
      setState(() => _invalidateEmptyRecognition());
      return;
    }
    if (_recognizedRevision == _revision && _previewLatex != null) return;
    final scanner = _scanner;
    if (scanner == null) return;
    final revision = _revision;
    final request = ++_request;
    setState(() {
      _recognizing = true;
      _recognizeError = null;
    });
    try {
      // Typed quick-keys are text, not strokes, so a board with typed symbols
      // goes through the raster path. Pure ink uses the stroke entry point.
      final int width = _boardWidth.round();
      final int height = _boardHeight.round();
      final ScanResult result;
      if (_typed.isEmpty) {
        result = await ScanRouter.readStrokes(
          _strokes,
          width: width,
          height: height,
          scanner: scanner,
        );
      } else {
        final png = await _rasterize(pixelRatio: 1.0);
        result = await ScanRouter.readImage(
          png,
          width: width,
          height: height,
          scanner: scanner,
        );
      }
      if (!mounted || request != _request || revision != _revision) return;
      setState(() {
        _previewLatex = result.latex.isEmpty ? result.expression : result.latex;
        _result = result;
        if (revision == _revision) _recognizedRevision = revision;
        _recognizing = false;
        _recognizeError = null;
      });
      final spoken = result.expression.isEmpty
          ? result.latex
          : result.expression;
      if (spoken.isNotEmpty) {
        SemanticsService.sendAnnouncement(
          View.of(context),
          l.t(I18nKeys.scan_semantics_recognized, {'expression': spoken}),
          Directionality.of(context),
        );
      }
    } catch (_) {
      if (!mounted || request != _request || revision != _revision) return;
      setState(() {
        _recognizing = false;
        _recognizeError = l.t(I18nKeys.scan_board_unreadable);
      });
    }
  }

  /// Drops any in-flight reading as soon as the last stroke or symbol is
  /// removed, so a late result cannot paint a preview for a blank board.
  void _invalidateEmptyRecognition() {
    if (_strokes.isNotEmpty || _typed.isNotEmpty) return;
    _debounce?.cancel();
    ++_request;
    _previewLatex = null;
    _result = null;
    _recognizedRevision = null;
    _recognizing = false;
    _recognizeError = null;
  }

  /// The board is the canvas: it takes the size of the visible area so the whole
  /// screen is writable. When that area changes (rotation, window resize) the
  /// ink follows at a uniform scale and stays centred; squashing it would
  /// distort the handwriting the classifier has to read.
  void _fitBoardTo(Size viewport) {
    if (viewport.width < 1 || viewport.height < 1) return;
    if ((_boardWidth - viewport.width).abs() < 0.5 &&
        (_boardHeight - viewport.height).abs() < 0.5) {
      return;
    }
    final scale = math.min(
      viewport.width / _boardWidth,
      viewport.height / _boardHeight,
    );
    final dx = (viewport.width - _boardWidth * scale) / 2;
    final dy = (viewport.height - _boardHeight * scale) / 2;
    Offset rescalePoint(Offset point) => point * scale + Offset(dx, dy);
    for (final stroke in _strokes) {
      for (var i = 0; i < stroke.length; i++) {
        stroke[i] = rescalePoint(stroke[i]);
      }
    }
    // Undone strokes live only in [_redo], so they are not covered by the
    // live-list pass above. Scale them too; otherwise redoing a stroke after
    // rotating or resizing drops it back at its pre-fit coordinates.
    for (final action in _redo) {
      final stroke = action.stroke;
      if (stroke == null) continue;
      for (var i = 0; i < stroke.length; i++) {
        stroke[i] = rescalePoint(stroke[i]);
      }
    }
    for (var i = 0; i < _typed.length; i++) {
      final item = _typed[i];
      _typed[i] = (text: item.text, at: rescalePoint(item.at));
    }
    // Undo/redo entries hold the same typed records as [_typed]; scale them
    // with the same expression so the value-equality lookup in [_undoStroke]
    // keeps matching after a rotation or window resize.
    void rescaleTyped(List<_BoardAction> actions) {
      for (var i = 0; i < actions.length; i++) {
        final item = actions[i].typed;
        if (item == null) continue;
        actions[i] = _BoardAction.typed((
          text: item.text,
          at: rescalePoint(item.at),
        ));
      }
    }

    rescaleTyped(_undo);
    rescaleTyped(_redo);
    _boardWidth = viewport.width;
    _boardHeight = viewport.height;
    _fitted = false;
  }

  /// Initial fit and the Fit button both land here: board pixels to the middle
  /// of the viewport at the largest scale that still shows everything.
  void _fitIfNeeded(Size viewport) {
    if (_fitted || viewport.width <= 0 || viewport.height <= 0) return;
    _fitted = true;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted) return;
      _fitTo(viewport);
    });
  }

  void _fitTo(Size viewport) {
    if (viewport.width <= 0 || viewport.height <= 0) return;
    final scale = math.min(
      viewport.width / _boardWidth,
      viewport.height / _boardHeight,
    );
    final dx = (viewport.width - _boardWidth * scale) / 2;
    final dy = (viewport.height - _boardHeight * scale) / 2;
    _transform.value = Matrix4.identity()
      ..translateByDouble(dx, dy, 0, 1)
      ..scaleByDouble(scale, scale, 1, 1);
    setState(() {});
  }

  /// Scratch-out and lasso, the two gestures the plan names for erasing
  /// without switching tools. Both are recognized from the finished stroke:
  /// a tight zigzag erases what it covers, a closed loop deletes what it
  /// encloses.
  void _finishGesture() {
    if (_strokes.isEmpty) return;
    final last = _strokes.last;
    if (last.length < 6) return;
    if (_isScratchOut(last)) {
      final covered = last.fold<Rect?>(
        null,
        (rect, point) => rect == null
            ? Rect.fromLTWH(point.dx, point.dy, 0, 0)
            : rect.expandToInclude(Rect.fromLTWH(point.dx, point.dy, 0, 0)),
      );
      setState(() {
        _strokes.removeLast();
        _undo.clear();
        _redo.clear();
        if (covered != null) {
          _eraseInside(covered.inflate(12));
        }
        _invalidateEmptyRecognition();
      });
      return;
    }
    if (_isLasso(last)) {
      final loop = _strokes.removeLast();
      final area = _pathBounds(loop);
      setState(() {
        _undo.clear();
        _redo.clear();
        _eraseInside(area);
        _invalidateEmptyRecognition();
      });
    }
  }

  bool _isScratchOut(List<Offset> stroke) {
    final bounds = _pathBounds(stroke);
    if (bounds.width < 40) return false;
    // A zigzag reverses horizontal direction several times inside a short
    // vertical band; a normal character does not.
    var reversals = 0;
    var direction = 0.0;
    for (var i = 1; i < stroke.length; i++) {
      final dx = stroke[i].dx - stroke[i - 1].dx;
      if (dx.abs() < 0.5) continue;
      final sign = dx.sign;
      if (direction != 0 && sign != direction) reversals++;
      direction = sign;
    }
    return reversals >= 4 && bounds.height < bounds.width * 0.8;
  }

  bool _isLasso(List<Offset> stroke) {
    final first = stroke.first;
    final last = stroke.last;
    if ((first - last).distance > 90) return false;
    final bounds = _pathBounds(stroke);
    if (bounds.width < 60 || bounds.height < 40) return false;
    // A loop covers its own bounding box far more than a character does.
    final path = Path()..moveTo(first.dx, first.dy);
    for (final point in stroke.skip(1)) {
      path.lineTo(point.dx, point.dy);
    }
    final perimeter = _pathLength(stroke);
    return perimeter > 2.2 * (bounds.width + bounds.height);
  }

  Rect _pathBounds(List<Offset> stroke) {
    var minX = stroke.first.dx, maxX = stroke.first.dx;
    var minY = stroke.first.dy, maxY = stroke.first.dy;
    for (final point in stroke) {
      minX = math.min(minX, point.dx);
      maxX = math.max(maxX, point.dx);
      minY = math.min(minY, point.dy);
      maxY = math.max(maxY, point.dy);
    }
    return Rect.fromLTRB(minX, minY, maxX, maxY);
  }

  double _pathLength(List<Offset> stroke) {
    var total = 0.0;
    for (var i = 1; i < stroke.length; i++) {
      total += (stroke[i] - stroke[i - 1]).distance;
    }
    return total;
  }

  void _eraseInside(Rect area) {
    final kept = <List<Offset>>[];
    for (final stroke in _strokes) {
      final inside = stroke.where(area.contains).length;
      if (inside * 2 < stroke.length) kept.add(stroke);
    }
    if (kept.length == _strokes.length) return;
    setState(() {
      _strokes
        ..clear()
        ..addAll(kept);
      ++_revision;
      _invalidateEmptyRecognition();
    });
    _scheduleSave();
    _scheduleRecognition();
  }

  /// Where a tapped symbol should appear. Typed symbols join the expression
  /// instead of landing in a fixed corner: after the last ink (or symbol) when
  /// the board has content, and at the centre of the visible board when it is
  /// empty, so the token is where the user is looking.
  Offset _typedAnchor(String text) {
    final extent = _typedExtent(text);
    double x;
    double y;
    if (_typed.isEmpty) {
      final bounds = _contentBounds();
      if (bounds == null) {
        final centre = _visibleCentreInBoard();
        x = centre.dx - extent.width / 2;
        y = centre.dy - extent.height / 2;
      } else {
        final nextX = bounds.right + 16;
        if (nextX + extent.width <= _boardWidth - 12) {
          x = nextX;
          y = _pathBounds(_strokes.last).center.dy - extent.height / 2;
        } else {
          // The writing reaches the right edge: start a second line under it
          // instead of stacking the symbol on top of the ink.
          x = bounds.left;
          y = bounds.bottom + 12;
        }
      }
    } else {
      // Follow the symbol that was just placed, so a wrapped row grows
      // sideways instead of dropping every further symbol onto a new line.
      final last = _typed.last;
      final lastExtent = _typedExtent(last.text);
      final nextX = last.at.dx + lastExtent.width + 16;
      if (nextX + extent.width <= _boardWidth - 12) {
        x = nextX;
        y = last.at.dy;
      } else {
        x = _contentBounds()?.left ?? 12;
        y = last.at.dy + lastExtent.height + 12;
      }
    }
    final maxX = math.max(12.0, _boardWidth - extent.width - 12);
    final maxY = math.max(12.0, _boardHeight - extent.height - 12);
    return Offset(x.clamp(12.0, maxX), y.clamp(12.0, maxY));
  }

  Rect? _contentBounds() {
    Rect? bounds;
    void include(Rect rect) {
      bounds = bounds == null ? rect : bounds!.expandToInclude(rect);
    }

    for (final stroke in _strokes) {
      for (final point in stroke) {
        include(Rect.fromLTWH(point.dx, point.dy, 0, 0));
      }
    }
    for (final item in _typed) {
      final extent = _typedExtent(item.text);
      include(
        Rect.fromLTWH(item.at.dx, item.at.dy, extent.width, extent.height),
      );
    }
    return bounds;
  }

  Size _typedExtent(String text) {
    final painter = TextPainter(
      text: TextSpan(text: text, style: _typedStyle),
      textDirection: TextDirection.ltr,
    )..layout();
    final size = Size(painter.width, painter.height);
    painter.dispose();
    return size;
  }

  /// The centre of the currently visible part of the board, in board units.
  Offset _visibleCentreInBoard() {
    if (_viewport == Size.zero) {
      return Offset(_boardWidth / 2, _boardHeight / 2);
    }
    final point = MatrixUtils.transformPoint(
      Matrix4.tryInvert(_transform.value) ?? Matrix4.identity(),
      Offset(_viewport.width / 2, _viewport.height / 2),
    );
    return point;
  }

  void _insertSymbol(String text) {
    final item = (text: text, at: _typedAnchor(text));
    setState(() {
      _resumeBanner = false;
      _typed.add(item);
      _undo.add(_BoardAction.typed(item));
      _redo.clear();
      _scheduleSave();
      ++_revision;
    });
    _scheduleRecognition();
  }

  void _redoStroke() {
    if (_redo.isEmpty) return;
    setState(() {
      final action = _redo.removeLast();
      final typed = action.typed;
      if (typed != null) {
        _typed.add(typed);
      } else if (action.stroke != null) {
        _strokes.add(action.stroke!);
      }
      _undo.add(action);
      ++_revision;
      _invalidateEmptyRecognition();
    });
    _scheduleSave();
    _scheduleRecognition();
  }

  void _undoStroke() {
    if (_undo.isEmpty) return;
    setState(() {
      final action = _undo.removeLast();
      final typed = action.typed;
      if (typed != null) {
        final at = _typed.lastIndexOf(typed);
        if (at >= 0) _typed.removeAt(at);
      } else if (_strokes.isNotEmpty) {
        _strokes.removeLast();
      }
      _redo.add(action);
      ++_revision;
      _invalidateEmptyRecognition();
    });
    _scheduleSave();
    _scheduleRecognition();
  }

  Future<void> _confirmClear() async {
    final clear = await showDialog<bool>(
      context: context,
      builder: (dialogContext) => AlertDialog(
        title: Text(l.t(I18nKeys.scan_board_clear)),
        content: Text(l.t(I18nKeys.scan_board_clear_confirm)),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(dialogContext).pop(false),
            child: Text(l.t(I18nKeys.ui_cancel)),
          ),
          FilledButton(
            onPressed: () => Navigator.of(dialogContext).pop(true),
            child: Text(l.t(I18nKeys.ui_clear)),
          ),
        ],
      ),
    );
    if (clear != true || !mounted) return;
    _clearBoard();
  }

  void _clearBoard() {
    _saveTimer?.cancel();
    _debounce?.cancel();
    ++_request;
    setState(() {
      _resumeBanner = false;
      _strokes.clear();
      _typed.clear();
      _undo.clear();
      _redo.clear();
      _previewLatex = null;
      _result = null;
      _recognizing = false;
      _recognizeError = null;
      _recognizedRevision = null;
      ++_revision;
    });
    unawaited(
      _store.clear().catchError((Object _) {
        // Clearing a stale draft is best-effort.
      }),
    );
  }

  /// The restored-draft notice. At large text the action and the close button
  /// move under the sentence so it gets the full width instead of wrapping
  /// into a tall column beside them and filling the whole control panel.
  Widget _resumeNotice(BuildContext context) {
    final icon = Icon(
      Icons.history_rounded,
      size: 18,
      color: context.colors.muted,
    );
    final label = Text(
      l.t(I18nKeys.scan_board_resumed),
      style: Theme.of(context).textTheme.bodySmall,
    );
    final clear = TextButton(
      onPressed: _confirmClear,
      child: Text(l.t(I18nKeys.scan_board_clear)),
    );
    final close = IconButton(
      tooltip: l.t(I18nKeys.ui_close),
      visualDensity: VisualDensity.compact,
      onPressed: () => setState(() => _resumeBanner = false),
      icon: const Icon(Icons.close_rounded, size: 18),
    );
    if (MediaQuery.textScalerOf(context).scale(1) < 1.3) {
      return Row(
        children: [
          icon,
          const SizedBox(width: 8),
          Expanded(child: label),
          clear,
          close,
        ],
      );
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            icon,
            const SizedBox(width: 8),
            Expanded(child: label),
            close,
          ],
        ),
        Align(alignment: AlignmentDirectional.centerEnd, child: clear),
      ],
    );
  }

  /// The reading strip's four states share one box: empty, busy, error and the
  /// typeset reading. The reading scrolls sideways instead of overflowing a
  /// long expression, and starts at the left because the math is LTR even in an
  /// RTL interface.
  Widget _readingContent(BuildContext context) {
    final c = context.colors;
    if (_recognizing) {
      return Row(
        children: [
          const SizedBox(
            width: 14,
            height: 14,
            child: CircularProgressIndicator(strokeWidth: 2),
          ),
          const SizedBox(width: 10),
          Text(
            l.t(I18nKeys.scan_processing),
            style: Theme.of(context).textTheme.bodySmall,
          ),
        ],
      );
    }
    if (_recognizeError != null) {
      return Row(
        children: [
          Icon(Icons.error_outline_rounded, size: 16, color: c.warning),
          const SizedBox(width: 8),
          Expanded(
            child: Text(
              _recognizeError!,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.warning),
            ),
          ),
          TextButton(
            onPressed: _recognize,
            child: Text(l.t(I18nKeys.scan_action_recognize)),
          ),
        ],
      );
    }
    final latex = _previewLatex;
    if (latex == null) {
      return Align(
        alignment: AlignmentDirectional.centerStart,
        child: Text(
          l.t(I18nKeys.scan_board_empty_reading),
          style: Theme.of(context).textTheme.bodySmall
              ?.copyWith(color: c.muted),
        ),
      );
    }
    return Directionality(
      textDirection: TextDirection.ltr,
      child: Align(
        alignment: Alignment.centerLeft,
        child: SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Math.tex(
            safeMath(latex),
            textStyle: TextStyle(
              fontFamily: 'Vazirmatn',
              fontSize: OdeType.titleLarge,
              color: c.text,
            ),
            onErrorFallback: (_) => Text(
              (_result?.expression.isNotEmpty ?? false)
                  ? _result!.expression
                  : l.t(I18nKeys.scan_board_unreadable),
              textDirection: TextDirection.ltr,
              style: TextStyle(fontSize: OdeType.title, color: c.text),
            ),
          ),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Scaffold(
      appBar: AppBar(
        // At 200% text on a 320 dp phone four actions leave too little room
        // for the title; clamp it so it stays readable instead of collapsing
        // to a bare ellipsis. The semantic label is unchanged.
        title: MediaQuery.withClampedTextScaling(
          maxScaleFactor: 1.3,
          child: Text(l.t(I18nKeys.scan_handwrite)),
        ),
        actions: [
          IconButton(
            tooltip: l.t(I18nKeys.scan_board_undo),
            icon: const Icon(Icons.undo_rounded),
            onPressed: _undoStroke,
          ),
          IconButton(
            tooltip: l.t(I18nKeys.scan_board_redo),
            icon: const Icon(Icons.redo_rounded),
            onPressed: _redoStroke,
          ),
          IconButton(
            tooltip: _eraser ? l.t(I18nKeys.scan_board_pen) : l.t(I18nKeys.scan_board_eraser),
            isSelected: _eraser,
            icon: Icon(
              _eraser ? Icons.cleaning_services_rounded : Icons.edit_rounded,
            ),
            onPressed: () => setState(() => _eraser = !_eraser),
          ),
          PopupMenuButton<String>(
            tooltip: l.t(I18nKeys.scan_board_more),
            icon: const Icon(Icons.more_vert_rounded),
            onSelected: (value) {
              if (value == 'guides') {
                setState(() => _guideLines = !_guideLines);
              } else if (value == 'clear') {
                _confirmClear();
              }
            },
            itemBuilder: (context) => [
              CheckedPopupMenuItem<String>(
                value: 'guides',
                checked: _guideLines,
                child: Text(l.t(I18nKeys.scan_board_guides)),
              ),
              PopupMenuItem<String>(
                value: 'clear',
                child: Text(l.t(I18nKeys.scan_board_clear)),
              ),
            ],
          ),
        ],
      ),
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, constraints) {
            // The canvas owns the top of the page and the controls form a
            // panel under it. The panel never takes more than 45% of the
            // height and scrolls inside that cap, so a 320 dp phone at 200%
            // text keeps a usable board instead of overflowing the page.
            return Column(
              children: [
                Expanded(
                  child: Padding(
                    padding: const EdgeInsets.fromLTRB(12, 8, 12, 0),
                    child: Container(
                      decoration: BoxDecoration(
                        color: Colors.white,
                        borderRadius: BorderRadius.circular(18),
                        border: Border.all(color: c.line),
                      ),
                      clipBehavior: Clip.antiAlias,
                      child: LayoutBuilder(
                        builder: (context, constraints) {
                          final nextSize = constraints.biggest;
                          _viewport = nextSize;
                          if ((_boardWidth - nextSize.width).abs() >= 0.5 ||
                              (_boardHeight - nextSize.height).abs() >= 0.5) {
                            WidgetsBinding.instance.addPostFrameCallback((_) {
                              if (!mounted) return;
                              setState(() => _fitBoardTo(nextSize));
                              _fitTo(nextSize);
                            });
                          } else {
                            _fitIfNeeded(nextSize);
                          }
                          return Listener(
                            onPointerDown: (_) => _pointers++,
                            onPointerUp: (_) {
                              if (_pointers > 0) _pointers--;
                            },
                            onPointerCancel: (_) {
                              if (_pointers > 0) _pointers--;
                            },
                            child: InteractiveViewer(
                              transformationController: _transform,
                              constrained: false,
                              minScale: 0.2,
                              maxScale: 4.0,
                              // One finger draws; two fingers move the board. That
                              // is the plan's rule, and it needs no mode switch.
                              panEnabled: _pointers >= 2,
                              scaleEnabled: _pointers >= 2,
                              boundaryMargin: const EdgeInsets.all(400),
                              child: SizedBox(
                                width: _boardWidth,
                                height: _boardHeight,
                                child: GestureDetector(
                                  key: _paintKey,
                                  behavior: HitTestBehavior.opaque,
                                  onPanStart: (details) {
                                    // One pointer draws; a second pointer always
                                    // pans.
                                    if (_pointers >= 2) {
                                      _drawing = false;
                                      return;
                                    }
                                    _drawing = true;
                                    if (_eraser) {
                                      _eraseAt(details.localPosition);
                                    } else {
                                      setState(() {
                                        _resumeBanner = false;
                                        final stroke = <Offset>[
                                          details.localPosition,
                                        ];
                                        _strokes.add(stroke);
                                        _undo.add(_BoardAction.stroke(stroke));
                                        _redo.clear();
                                        ++_revision;
                                      });
                                      _scheduleSave();
                                    }
                                  },
                                  onPanUpdate: (details) {
                                    if (!_drawing) return;
                                    if (_eraser) {
                                      _eraseAt(details.localPosition);
                                    } else if (_strokes.isNotEmpty) {
                                      setState(
                                        () => _strokes.last.add(
                                          details.localPosition,
                                        ),
                                      );
                                    }
                                  },
                                  onPanEnd: (_) {
                                    if (!_drawing) return;
                                    _drawing = false;
                                    _finishGesture();
                                    _scheduleSave();
                                    _scheduleRecognition();
                                  },
                                  child: CustomPaint(
                                    size: Size(_boardWidth, _boardHeight),
                                    painter: _InkPainter(
                                      strokes: _strokes,
                                      typed: _typed,
                                      preview: false,
                                      guides: _guideLines,
                                    ),
                                  ),
                                ),
                              ),
                            ),
                          );
                        },
                      ),
                    ),
                  ),
                ),
                ConstrainedBox(
                  constraints: BoxConstraints(
                    maxHeight: constraints.maxHeight * 0.45,
                  ),
                  child: SingleChildScrollView(
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        if (_resumeBanner)
                          Padding(
                            padding: const EdgeInsets.fromLTRB(16, 6, 16, 0),
                            child: Material(
                              color: c.cardAlt,
                              shape: RoundedRectangleBorder(
                                borderRadius: BorderRadius.circular(12),
                                side: BorderSide(color: c.line),
                              ),
                              child: Padding(
                                padding: const EdgeInsetsDirectional.fromSTEB(
                                  12,
                                  2,
                                  2,
                                  2,
                                ),
                                child: _resumeNotice(context),
                              ),
                            ),
                          ),
                        Padding(
                          padding: const EdgeInsets.fromLTRB(16, 10, 16, 0),
                          child: Text(
                            l.t(I18nKeys.scan_board_hint),
                            style: Theme.of(context).textTheme.bodySmall,
                          ),
                        ),
                        if (_scannerError != null)
                          Padding(
                            padding: const EdgeInsets.fromLTRB(16, 0, 16, 8),
                            child: Text(
                              l.t(I18nKeys.ui_scanner_unavailable, {
                                'error': _scannerError!,
                              }),
                              style: Theme.of(context).textTheme.bodySmall
                                  ?.copyWith(color: c.warning),
                            ),
                          ),
                        Container(
                          width: double.infinity,
                          margin: const EdgeInsets.fromLTRB(16, 10, 16, 0),
                          padding: const EdgeInsets.symmetric(
                            horizontal: 14,
                            vertical: 8,
                          ),
                          decoration: BoxDecoration(
                            color: c.cardAlt,
                            borderRadius: BorderRadius.circular(14),
                            border: Border.all(color: c.line),
                          ),
                          child: ConstrainedBox(
                            constraints: const BoxConstraints(minHeight: 36),
                            child: _readingContent(context),
                          ),
                        ),
                        Padding(
                          padding: const EdgeInsets.fromLTRB(16, 8, 16, 4),
                          child: Wrap(
                            spacing: 6,
                            runSpacing: 6,
                            children: [
                              for (final symbol in const [
                                (latex: '\\int', ink: '∫'),
                                (latex: '\\sum', ink: '∑'),
                                (latex: '\\sqrt{\\ }', ink: '√'),
                                (latex: '\\pi', ink: 'π'),
                                (latex: '\\theta', ink: 'θ'),
                                (latex: '\\le', ink: '≤'),
                                (latex: '\\ge', ink: '≥'),
                                (latex: '\\ne', ink: '≠'),
                                (latex: '\\pm', ink: '±'),
                                (latex: '(', ink: '('),
                                (latex: ')', ink: ')'),
                                (latex: '[', ink: '['),
                                (latex: ']', ink: ']'),
                                (latex: '|', ink: '|'),
                              ])
                                OutlinedButton(
                                  style: OutlinedButton.styleFrom(
                                    minimumSize: const Size(44, 40),
                                    padding: const EdgeInsets.symmetric(
                                      horizontal: 10,
                                    ),
                                  ),
                                  onPressed: () => _insertSymbol(symbol.ink),
                                  child: Semantics(
                                    label: symbol.ink,
                                    excludeSemantics: true,
                                    child: Math.tex(
                                      safeMath(symbol.latex),
                                      onErrorFallback: (_) => Text(symbol.ink),
                                    ),
                                  ),
                                ),
                            ],
                          ),
                        ),
                        Padding(
                          padding: const EdgeInsets.fromLTRB(16, 2, 16, 10),
                          child: Row(
                            children: [
                              Expanded(
                                child: OutlinedButton(
                                  onPressed: () => Navigator.of(context).pop(),
                                  child: Text(l.t(I18nKeys.ui_cancel)),
                                ),
                              ),
                              const SizedBox(width: 10),
                              Expanded(
                                flex: 2,
                                child: FilledButton.icon(
                                  onPressed:
                                      _exporting ||
                                          (_strokes.isEmpty &&
                                              _typed.isEmpty)
                                      ? null
                                      : () async {
                                          if (_exporting) return;
                                          // Snapshot everything that belongs to
                                          // this revision before the first
                                          // await so editing during rasterisation
                                          // cannot pair mismatched data.
                                          final reading =
                                              _result != null &&
                                                  _recognizedRevision ==
                                                      _revision
                                              ? _result
                                              : null;
                                          final ink = _inkGeometry();
                                          setState(() => _exporting = true);
                                          final Uint8List png;
                                          try {
                                            png = await _rasterize(
                                              pixelRatio: 1.0,
                                            );
                                          } catch (_) {
                                            if (mounted) {
                                              setState(
                                                () => _exporting = false,
                                              );
                                            }
                                            return;
                                          }
                                          if (!context.mounted) return;
                                          Navigator.of(context).pop(
                                            BoardCapture(
                                              bytes: png,
                                              reading: reading,
                                              ink: ink,
                                            ),
                                          );
                                        },
                                  icon: const MirrorIcon(
                                    Icons.arrow_forward_rounded,
                                    size: 18,
                                  ),
                                  label: Text(l.t(I18nKeys.scan_board_use)),
                                ),
                              ),
                            ],
                          ),
                        ),
                      ],
                    ),
                  ),
                ),
              ],
            );
          },
        ),
      ),
    );
  }

  void _eraseAt(Offset at) {
    final hit = <int>[];
    for (var i = 0; i < _strokes.length; i++) {
      for (final point in _strokes[i]) {
        if ((point - at).distance < 26) {
          hit.add(i);
          break;
        }
      }
    }
    if (hit.isEmpty) return;
    setState(() {
      for (final index in hit.reversed) {
        _strokes.removeAt(index);
      }
      // Erasing removes ink that history still references.
      _undo.clear();
      _redo.clear();
      ++_revision;
      _invalidateEmptyRecognition();
    });
    _scheduleSave();
    _scheduleRecognition();
  }
}
