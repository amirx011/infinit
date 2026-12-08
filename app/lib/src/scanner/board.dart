// In-app handwriting board. Strokes stay on the device and go straight to the
// classical scanner, which returns the reading plus whole-expression
// alternatives. Recognition runs on a short debounce for a live preview; the
// user confirms before anything is solved.
import 'dart:async';
import 'dart:math' as math;
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/gestures.dart';
import 'package:flutter/material.dart';
import 'package:flutter/semantics.dart';
import 'package:flutter_math_fork/flutter_math.dart';

import '../l10n.dart';
import '../widgets.dart';
import '../recognition/scan_router.dart';
import '../scanner_engine.dart';
import '../theme.dart';
import 'board_store.dart';
import 'calibration_page.dart';

/// The board's result: the ink as pixels plus the reading that belongs to
/// those pixels. Passing the reading along lets the review screen keep the
/// per-symbol fixes instead of recognising the same strokes a second time.
class BoardCapture {
  const BoardCapture({required this.bytes, this.reading});

  final Uint8List bytes;
  final ScanResult? reading;
}

class HandwritingBoardPage extends StatefulWidget {
  const HandwritingBoardPage({
    super.key,
    required this.l10n,
    this.debugInk,
    this.store,
  });

  final L10n l10n;

  /// Strokes in board coordinates, for screenshot capture and tests. When set,
  /// the saved board is not restored.
  final List<List<Offset>>? debugInk;

  /// Storage override for tests; production uses the platform store.
  final BoardStore? store;

  @override
  State<HandwritingBoardPage> createState() => _HandwritingBoardPageState();
}

class _HandwritingBoardPageState extends State<HandwritingBoardPage> {
  /// The ink coordinate space. It starts at the old fixed canvas so an existing
  /// saved board and the demo ink still map correctly, then adopts the visible
  /// board area on the first layout. A fixed 16:9 canvas letterboxed itself into
  /// a thin strip on a portrait phone, leaving most of the screen unwritable.
  double _boardWidth = 1600.0;
  double _boardHeight = 900.0;

  final _strokes = <List<Offset>>[];
  final _undo = <List<Offset>>[];
  final _redo = <List<Offset>>[];
  final _typed = <({String text, Offset at})>[];
  final _typedUndo = <({String text, Offset at})>[];
  final _typedRedo = <({String text, Offset at})>[];
  final _paintKey = GlobalKey();
  late final BoardStore _store = widget.store ?? BoardStore();
  Timer? _debounce;
  Timer? _saveTimer;
  ScannerEngine? _scanner;
  String? _scannerError;
  String? _recognizeError;
  String? _previewLatex;

  /// The last reading, kept so the alternatives sheet does not re-run the
  /// scanner.
  ScanResult? _result;
  bool _recognizing = false;
  bool _eraser = false;

  /// Stylus-only mode: a finger pans instead of drawing, which is how the plan
  /// asks for palm rejection without a settings dance.
  bool _stylusOnly = false;
  bool _guideLines = true;
  final _transform = TransformationController();
  int _pointers = 0;
  bool _fitted = false;
  Size _viewport = Size.zero;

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
    final data = await _store.load();
    if (!mounted || data == null) return;
    final strokes = data['strokes'];
    final typed = data['typed'];
    // Old saves predate the size fields and used the 1600×900 canvas, which is
    // the default the state already holds.
    final savedWidth = (data['width'] as num?)?.toDouble();
    final savedHeight = (data['height'] as num?)?.toDouble();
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
              points.add(
                Offset(
                  (point[0] as num).toDouble(),
                  (point[1] as num).toDouble(),
                ),
              );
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
                (entry['x'] as num?)?.toDouble() ?? 0,
                (entry['y'] as num?)?.toDouble() ?? 0,
              ),
            ));
          }
        }
      }
      ++_revision;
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
    _store.save(_snapshot());
  }

  Map<String, dynamic> _snapshot() => {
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

  Future<void> _recognize() async {
    if (_strokes.isEmpty && _typed.isEmpty) {
      setState(() {
        _previewLatex = null;
        _recognizeError = null;
      });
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
      if (!mounted || request != _request) return;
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
          l.t('scan.semantics.recognized', {'expression': spoken}),
          Directionality.of(context),
        );
      }
    } catch (_) {
      if (!mounted || request != _request) return;
      setState(() {
        _recognizing = false;
        _recognizeError = l.t('scan.board_unreadable');
      });
    }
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
    for (final stroke in _strokes) {
      for (var i = 0; i < stroke.length; i++) {
        stroke[i] = stroke[i] * scale + Offset(dx, dy);
      }
    }
    for (var i = 0; i < _typed.length; i++) {
      final item = _typed[i];
      _typed[i] = (text: item.text, at: item.at * scale + Offset(dx, dy));
    }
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
        if (covered != null) _eraseInside(covered.inflate(12));
      });
      return;
    }
    if (_isLasso(last)) {
      final loop = _strokes.removeLast();
      final area = _pathBounds(loop);
      setState(() => _eraseInside(area));
    }
  }

  bool _isScratchOut(List<Offset> stroke) {
    final bounds = _pathBounds(stroke);
    if (bounds.width < 40) return false;
    // A zigzag reverses horizontal direction several times inside a short
    // vertical band; a normal glyph does not.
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
    // A loop covers its own bounding box far more than a glyph does.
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
    });
    _scheduleSave();
    _scheduleRecognition();
  }

  void _insertSymbol(String text) {
    setState(() {
      final x = 40.0 + _typed.length * 58.0;
      _typed.add((text: text, at: Offset(x, _boardHeight * 0.55)));
      _typedRedo.clear();
      _redo.clear();
      _scheduleSave();
      ++_revision;
    });
    _scheduleRecognition();
  }

  void _redoStroke() {
    if (_redo.isEmpty && _typedRedo.isEmpty) return;
    setState(() {
      if (_typedRedo.isNotEmpty) {
        _typed.add(_typedRedo.removeLast());
      } else {
        _strokes.add(_redo.removeLast());
      }
      ++_revision;
    });
    _scheduleSave();
    _scheduleRecognition();
  }

  void _undoStroke() {
    if (_strokes.isEmpty && _typed.isEmpty) return;
    setState(() {
      if (_typed.isNotEmpty && _undo.isEmpty) {
        final item = _typed.removeLast();
        _typedUndo.add(item);
        _typedRedo.add(item);
      } else if (_strokes.isNotEmpty) {
        final stroke = _strokes.removeLast();
        _undo.add(stroke);
        _redo.add(stroke);
      }
      ++_revision;
    });
    _scheduleSave();
    _scheduleRecognition();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Scaffold(
      appBar: AppBar(
        title: Text(l.t('scan.handwrite')),
        actions: [
          IconButton(
            tooltip: l.t('scan.board_undo'),
            icon: const Icon(Icons.undo_rounded),
            onPressed: _undoStroke,
          ),
          IconButton(
            tooltip: l.t('scan.board_redo'),
            icon: const Icon(Icons.redo_rounded),
            onPressed: _redoStroke,
          ),
          IconButton(
            tooltip: l.t('scan.action.fix_symbols'),
            icon: const Icon(Icons.touch_app_rounded),
            onPressed: (_result?.glyphs.isEmpty ?? true)
                ? null
                : _openGlyphSheet,
          ),
          IconButton(
            tooltip: l.t('scan.result.other_readings'),
            icon: const Icon(Icons.spellcheck_rounded),
            onPressed: (_result?.alternatives.isEmpty ?? true)
                ? null
                : _openAlternativesSheet,
          ),
          IconButton(
            tooltip: l.t('scan.board_clear'),
            icon: const Icon(Icons.delete_outline_rounded),
            onPressed: () {
              _saveTimer?.cancel();
              setState(() {
                _strokes.clear();
                _typed.clear();
                _undo.clear();
                _redo.clear();
                _typedUndo.clear();
                _typedRedo.clear();
                _previewLatex = null;
                _result = null;
                ++_revision;
              });
              _store.clear();
            },
          ),
          IconButton(
            tooltip: l.t('scan.board.fit'),
            icon: const Icon(Icons.fit_screen_rounded),
            onPressed: () => _fitTo(_viewport),
          ),
          PopupMenuButton<String>(
            tooltip: l.t('scan.board.settings'),
            icon: const Icon(Icons.tune_rounded),
            onSelected: (value) {
              if (value == 'calibrate') {
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) => CalibrationPage(l10n: l),
                  ),
                );
                return;
              }
              setState(() {
                if (value == 'stylus') _stylusOnly = !_stylusOnly;
                if (value == 'guides') _guideLines = !_guideLines;
              });
            },
            itemBuilder: (context) => [
              CheckedPopupMenuItem<String>(
                value: 'stylus',
                checked: _stylusOnly,
                child: Text(l.t('scan.board.stylus_only')),
              ),
              CheckedPopupMenuItem<String>(
                value: 'guides',
                checked: _guideLines,
                child: Text(l.t('scan.board.guides')),
              ),
              PopupMenuItem<String>(
                value: 'calibrate',
                child: Text(l.t('scan.calib.title')),
              ),
            ],
          ),
          IconButton(
            tooltip: _eraser ? l.t('scan.board_pen') : l.t('scan.board_eraser'),
            isSelected: _eraser,
            icon: Icon(_eraser ? Icons.auto_fix_normal : Icons.edit_rounded),
            onPressed: () => setState(() => _eraser = !_eraser),
          ),
        ],
      ),
      body: SafeArea(
        child: Column(
          children: [
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 4, 16, 8),
              child: Text(
                l.t('scan.board_hint'),
                style: Theme.of(context).textTheme.bodySmall,
              ),
            ),
            if (_scannerError != null)
              Padding(
                padding: const EdgeInsets.fromLTRB(16, 0, 16, 8),
                child: Text(
                  l.t('ui.scanner_unavailable', {'error': _scannerError!}),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.warning),
                ),
              ),
            Expanded(
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 12),
                child: Container(
                  decoration: BoxDecoration(
                    color: Colors.white,
                    borderRadius: BorderRadius.circular(18),
                    border: Border.all(color: c.line),
                  ),
                  clipBehavior: Clip.antiAlias,
                  child: LayoutBuilder(
                    builder: (context, constraints) {
                      _viewport = constraints.biggest;
                      _fitBoardTo(constraints.biggest);
                      _fitIfNeeded(constraints.biggest);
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
                                // A finger is a pan gesture in stylus-only mode,
                                // and a second pointer always pans.
                                final finger =
                                    details.kind != null &&
                                    details.kind != PointerDeviceKind.stylus;
                                if (_pointers >= 2 || (_stylusOnly && finger)) {
                                  _drawing = false;
                                  return;
                                }
                                _drawing = true;
                                if (_eraser) {
                                  _eraseAt(details.localPosition);
                                } else {
                                  setState(() {
                                    _strokes.add([details.localPosition]);
                                    _undo.clear();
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
            if (_recognizing ||
                _previewLatex != null ||
                _recognizeError != null)
              Container(
                width: double.infinity,
                margin: const EdgeInsets.fromLTRB(16, 10, 16, 0),
                padding: const EdgeInsets.symmetric(
                  horizontal: 14,
                  vertical: 10,
                ),
                decoration: BoxDecoration(
                  color: c.cardAlt,
                  borderRadius: BorderRadius.circular(14),
                  border: Border.all(color: c.line),
                ),
                child: Directionality(
                  textDirection: TextDirection.ltr,
                  child: _recognizing
                      ? Row(
                          children: [
                            const SizedBox(
                              width: 14,
                              height: 14,
                              child: CircularProgressIndicator(strokeWidth: 2),
                            ),
                            const SizedBox(width: 10),
                            Text(
                              l.t('scan.processing'),
                              style: Theme.of(context).textTheme.bodySmall,
                            ),
                          ],
                        )
                      : _recognizeError != null
                      ? Row(
                          children: [
                            Icon(
                              Icons.error_outline_rounded,
                              size: 16,
                              color: c.warning,
                            ),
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
                              child: Text(l.t('scan.action.recognize')),
                            ),
                          ],
                        )
                      : Math.tex(
                          _previewLatex!,
                          textStyle: TextStyle(
                            fontFamily: 'Vazirmatn',
                            fontSize: 20,
                            color: c.text,
                          ),
                          onErrorFallback: (_) => Text(
                            _previewLatex!,
                            style: TextStyle(fontSize: 16, color: c.text),
                          ),
                        ),
                ),
              ),
            SingleChildScrollView(
              scrollDirection: Axis.horizontal,
              padding: const EdgeInsets.fromLTRB(16, 10, 16, 6),
              child: Row(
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
                    Padding(
                      padding: const EdgeInsets.only(right: 6),
                      child: OutlinedButton(
                        style: OutlinedButton.styleFrom(
                          minimumSize: const Size(44, 40),
                          padding: const EdgeInsets.symmetric(horizontal: 10),
                        ),
                        onPressed: () => _insertSymbol(symbol.ink),
                        child: Math.tex(
                          symbol.latex,
                          onErrorFallback: (_) => Text(symbol.ink),
                        ),
                      ),
                    ),
                ],
              ),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 4, 16, 12),
              child: Row(
                children: [
                  Expanded(
                    child: OutlinedButton(
                      onPressed: () => Navigator.of(context).pop(),
                      child: Text(l.t('ui.cancel')),
                    ),
                  ),
                  const SizedBox(width: 10),
                  Expanded(
                    flex: 2,
                    child: FilledButton.icon(
                      onPressed: _strokes.isEmpty && _typed.isEmpty
                          ? null
                          : () async {
                              final png = await _rasterize(pixelRatio: 1.0);
                              if (!context.mounted) return;
                              // Only carry the reading when it belongs to the
                              // same strokes; a stale reading would put the
                              // boxes over the wrong pixels.
                              final reading =
                                  _result != null &&
                                      _recognizedRevision == _revision
                                  ? _result
                                  : null;
                              Navigator.of(
                                context,
                              ).pop(BoardCapture(bytes: png, reading: reading));
                            },
                      icon: const MirrorIcon(
                        Icons.arrow_forward_rounded,
                        size: 18,
                      ),
                      label: Text(l.t('scan.board_use')),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }

  /// Symbols the user can fix, one row each.
  Future<void> _openGlyphSheet() async {
    final result = _result;
    if (result == null || result.glyphs.isEmpty) return;
    final picked = await showModalBottomSheet<ScanGlyph>(
      context: context,
      showDragHandle: true,
      isScrollControlled: true,
      builder: (sheetContext) => SafeArea(
        child: ListView(
          shrinkWrap: true,
          children: [
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 4, 16, 4),
              child: Text(
                l.t('scan.fix.title'),
                style: Theme.of(sheetContext).textTheme.titleSmall,
              ),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 0, 16, 8),
              child: Text(
                l.t('scan.fix.hint'),
                style: Theme.of(sheetContext).textTheme.bodySmall,
              ),
            ),
            for (final glyph in result.glyphs)
              ListTile(
                dense: true,
                title: Text(
                  glyph.label,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: 20,
                  ),
                ),
                subtitle: glyph.alternatives.isEmpty
                    ? null
                    : Text(
                        glyph.alternatives
                            .map((alternative) => alternative.glyph)
                            .join(' · '),
                        style: const TextStyle(
                          fontFamily: 'DejaVu Sans Mono',
                          fontFamilyFallback: ['monospace', 'Vazirmatn'],
                        ),
                      ),
                trailing: const Icon(Icons.chevron_right_rounded, size: 20),
                onTap: () => Navigator.of(sheetContext).pop(glyph),
              ),
          ],
        ),
      ),
    );
    if (picked == null || !mounted) return;
    await _pickReplacement(picked);
  }

  Future<void> _pickReplacement(ScanGlyph glyph) async {
    final controller = TextEditingController();
    controller.text = glyph.label;
    final replacement = await showDialog<String>(
      context: context,
      builder: (dialogContext) => AlertDialog(
        title: Text(l.t('scan.fix.title')),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            if (glyph.alternatives.isNotEmpty)
              Wrap(
                spacing: 8,
                runSpacing: 8,
                children: [
                  for (final alternative in glyph.alternatives)
                    ActionChip(
                      label: Math.tex(
                        alternative.glyph,
                        onErrorFallback: (_) => Text(alternative.glyph),
                      ),
                      onPressed: () =>
                          Navigator.of(dialogContext).pop(alternative.glyph),
                    ),
                ],
              ),
            const SizedBox(height: 10),
            TextField(
              controller: controller,
              autofocus: true,
              textDirection: TextDirection.ltr,
              decoration: InputDecoration(
                labelText: l.t('scan.fix.type_symbol'),
                hintText: l.t('scan.fix.type_hint'),
              ),
              onSubmitted: (value) =>
                  Navigator.of(dialogContext).pop(value.trim()),
            ),
          ],
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(dialogContext).pop(),
            child: Text(l.t('ui.cancel')),
          ),
          FilledButton(
            onPressed: () =>
                Navigator.of(dialogContext).pop(controller.text.trim()),
            child: Text(l.t('scan.action.use')),
          ),
        ],
      ),
    );
    controller.dispose();
    if (replacement == null || replacement.isEmpty || !mounted) return;
    await _correctGlyph(glyph, replacement);
  }

  /// Rebuilds the reading from the cached session with one label changed, so a
  /// fix keeps the boxes, the confidence and the rest of the expression.
  Future<void> _correctGlyph(ScanGlyph glyph, String label) async {
    final scanner = _scanner;
    final current = _result;
    if (scanner == null || current == null || current.session == 0) return;
    final fixes = Map<int, String>.of(current.overrides)..[glyph.id] = label;
    setState(() {
      _recognizing = true;
      _recognizeError = null;
    });
    try {
      final next = await scanner.relabel(current.session, fixes);
      if (!mounted) return;
      setState(() {
        _result = next;
        _previewLatex = next.latex.isEmpty ? next.expression : next.latex;
        _recognizedRevision = _revision;
        _recognizing = false;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _recognizing = false;
        _recognizeError = l.t('scan.board_unreadable');
      });
    }
  }

  /// Whole-expression alternatives from the scanner. Picking one only changes
  /// the preview: the confirmed board is rasterised and read again by the scan
  /// flow, so the choice never silently replaces the final result.
  Future<void> _openAlternativesSheet() async {
    final result = _result;
    if (result == null || result.alternatives.isEmpty) return;
    final picked = await showModalBottomSheet<ScanReading>(
      context: context,
      showDragHandle: true,
      builder: (sheetContext) => SafeArea(
        child: ListView(
          shrinkWrap: true,
          children: [
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 4, 16, 8),
              child: Text(
                l.t('scan.result.other_readings'),
                style: Theme.of(sheetContext).textTheme.titleSmall,
              ),
            ),
            for (final alternative in result.alternatives)
              ListTile(
                dense: true,
                title: Directionality(
                  textDirection: TextDirection.ltr,
                  child: Text(alternative.expression),
                ),
                subtitle: Directionality(
                  textDirection: TextDirection.ltr,
                  child: Text(
                    alternative.latex,
                    maxLines: 2,
                    overflow: TextOverflow.ellipsis,
                    style: const TextStyle(
                      fontFamily: 'DejaVu Sans Mono',
                      fontFamilyFallback: ['monospace'],
                    ),
                  ),
                ),
                trailing: Text((1.0 - alternative.cost).toStringAsFixed(2)),
                onTap: () => Navigator.of(sheetContext).pop(alternative),
              ),
          ],
        ),
      ),
    );
    if (picked == null || !mounted) return;
    setState(() {
      _previewLatex = picked.latex.isEmpty ? picked.expression : picked.latex;
    });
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
      ++_revision;
    });
    _scheduleSave();
    _scheduleRecognition();
  }
}

class _InkPainter extends CustomPainter {
  _InkPainter({
    required this.strokes,
    required this.typed,
    required this.preview,
    this.guides = false,
  });

  final List<List<Offset>> strokes;
  final List<({String text, Offset at})> typed;
  final bool preview;

  /// Faint baselines, the plan's optional ruled guide. They are drawn on the
  /// canvas only and never rasterised into the image the recognizer sees.
  final bool guides;

  @override
  void paint(Canvas canvas, Size size) {
    if (guides) {
      final line = Paint()
        ..color = const Color(0x223C6EDB)
        ..strokeWidth = 1.5;
      for (var y = 120.0; y < size.height; y += 170) {
        canvas.drawLine(Offset(0, y), Offset(size.width, y), line);
      }
    }
    final paint = Paint()
      ..color = Colors.black
      ..strokeWidth = 7
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..style = PaintingStyle.stroke;
    for (final stroke in strokes) {
      if (stroke.length == 1) {
        canvas.drawCircle(stroke.first, 3.5, Paint()..color = Colors.black);
        continue;
      }
      final path = Path()..moveTo(stroke.first.dx, stroke.first.dy);
      for (var i = 1; i < stroke.length; i++) {
        path.lineTo(stroke[i].dx, stroke[i].dy);
      }
      canvas.drawPath(path, paint);
    }
    for (final item in typed) {
      final text = TextPainter(
        text: TextSpan(
          text: item.text,
          style: const TextStyle(
            fontFamily: 'Vazirmatn',
            fontFamilyFallback: [
              'DejaVu Sans',
              'Noto Sans Math',
              'STIX Two Math',
            ],
            fontSize: 44,
            color: Colors.black,
          ),
        ),
        textDirection: TextDirection.ltr,
      )..layout();
      text.paint(canvas, item.at);
    }
  }

  @override
  bool shouldRepaint(covariant _InkPainter oldDelegate) => true;
}
