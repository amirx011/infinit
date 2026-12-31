part of 'scan_flow.dart';

/// Rotates the encoded image a quarter turn on a background isolate. Keeping
/// this outside the state class is required: an inline closure inside an async
/// State method captures the State (and its unsendable `ui.Image` preview),
/// which `Isolate.run` rejects at runtime.
Future<Uint8List?> _rotateImageQuarterTurn(Uint8List source) {
  return Isolate.run(() {
    final image = img.decodeImage(source);
    if (image == null) return null;
    final rotated = img.copyRotate(image, angle: 90);
    return Uint8List.fromList(img.encodeJpg(rotated, quality: 92));
  });
}

enum _Stage { loading, crop, processing, result, failed, manual }

class ScanFlowPage extends StatefulWidget {
  const ScanFlowPage({
    super.key,
    required this.l10n,
    required this.bytes,
    this.allowCrop = true,
    this.debugResult,
    this.initialReading,
    this.ink,
    this.captureStore,
  });

  final L10n l10n;
  final Uint8List bytes;

  /// A reading that already belongs to [bytes], as the handwriting board
  /// produces. It skips recognition so the board's per-symbol fixes survive.
  final ScanResult? initialReading;

  /// The strokes behind [bytes] when the board produced them. The review screen
  /// records a training sample from them, but only after the user confirms the
  /// expression, so the stored label is what they accepted rather than what the
  /// model guessed.
  final Map<String, dynamic>? ink;

  /// Test-only override for the opt-in corpus store.
  final CaptureStore? captureStore;

  /// Test-only: open straight on the review screen with this reading, so the
  /// widget tests can cover every result state (valid, needs review, failed,
  /// multi-line with a bad line) without a native scan.
  final ScanResult? debugResult;
  final bool allowCrop;

  @override
  State<ScanFlowPage> createState() => _ScanFlowPageState();
}

class _ScanFlowPageState extends State<ScanFlowPage> {
  final _editor = TextEditingController();
  ScannerEngine? _scanner;
  ui.Image? _preview;
  final _previews = <ui.Image>{};
  bool _disposed = false;
  int _sourceWidth = 0;
  int _sourceHeight = 0;
  ImageQuality? _quality;

  /// Optional brightness/contrast (section 12B.5). Always applied to the upright
  /// original so repeated taps never compound.
  double _brightness = 0;
  double _contrast = 1;
  _Stage _stage = _Stage.loading;
  ScanResult? _result;

  Uint8List? _cropped;

  /// The image the recognizer sees: EXIF-rotated upright by Flutter's decoder
  /// and capped at 1600 px, so the preview and the boxes share one space.
  Uint8List? _upright;

  /// The upright image before any brightness/contrast adjustment. Every
  /// adjustment starts here, so applying it twice does not compound.
  Uint8List? _originalUpright;
  String? _error;
  bool _busy = false;
  bool _edited = false;

  /// LaTeX of the alternative the user picked, if any. The native reading is
  /// still the source of truth; this only changes the preview.
  String? _pickedLatex;

  /// Per-line card state. The native output is immutable; these lists only
  /// decide what the editor receives, so deleting or moving a line never
  /// re-runs recognition.
  List<int> _lineOrder = const [];
  Set<int> _selectedLines = {};

  Timer? _validateTimer;
  String? _parseError;
  bool _validating = false;
  int _validateRequest = 0;
  String? _validatedText;
  int _recognizeRequest = 0;

  /// Crop rotation in quarter turns. The bytes are re-encoded, so recognition
  /// and the overlay see the same upright image the user is looking at.
  int _cropTurns = 0;

  /// Where the manual editor goes back to when the user cancels it.
  _Stage _manualReturn = _Stage.processing;

  L10n get l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _prepare();
  }

  @override
  void dispose() {
    _disposed = true;
    _validateTimer?.cancel();
    _editor.dispose();
    for (final image in _previews) {
      image.dispose();
    }
    _previews.clear();
    super.dispose();
  }

  /// Makes [image] the preview and releases the previous bitmap after the
  /// frame. Only one preview is ever painted, so keeping every rotated or
  /// brightness-adjusted copy alive until the page closes would grow memory on
  /// each tap. The post-frame delay keeps a widget that was built earlier in
  /// this frame from referencing a freed image.
  void _publishPreview(ui.Image image) {
    final stale = [
      for (final old in _previews)
        if (!identical(old, image)) old,
    ];
    _previews.add(image);
    _preview = image;
    if (stale.isEmpty) return;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (_disposed) return; // dispose() already released every preview
      for (final old in stale) {
        // remove() is false when an earlier callback already released it.
        if (_previews.remove(old)) old.dispose();
      }
    });
  }

  /// Decodes the reading image for the overlay at display resolution. The
  /// preview is never the full sensor image: the phone does not need it and
  /// the memory stays bounded.
  Future<ui.Image> _decodePreview(Uint8List bytes) async {
    final buffer = await ui.ImmutableBuffer.fromUint8List(bytes);
    ui.ImageDescriptor? descriptor;
    ui.Codec? codec;
    try {
      descriptor = await ui.ImageDescriptor.encoded(buffer);
      final longest = math.max(descriptor.width, descriptor.height);
      final scale = longest > 1400 ? 1400 / longest : 1.0;
      codec = await descriptor.instantiateCodec(
        targetWidth: math.max(1, (descriptor.width * scale).round()),
        targetHeight: math.max(1, (descriptor.height * scale).round()),
      );
      final frame = await codec.getNextFrame();
      return frame.image;
    } finally {
      // The returned ui.Image owns its pixels; the codec, descriptor and
      // buffer are only a decoding path and must not leak on every preview.
      codec?.dispose();
      descriptor?.dispose();
      buffer.dispose();
    }
  }

  Future<void> _prepare() async {
    try {
      final buffer = await ui.ImmutableBuffer.fromUint8List(widget.bytes);
      ui.ImageDescriptor? descriptor;
      ui.Codec? codec;
      try {
        descriptor = await ui.ImageDescriptor.encoded(buffer);
        if (!mounted) return;
        _sourceWidth = descriptor.width;
        _sourceHeight = descriptor.height;
        if (_sourceWidth < 80 || _sourceHeight < 80) {
          setState(() {
            _error = l.t(I18nKeys.scan_error_tiny);
            _stage = _Stage.failed;
          });
          return;
        }
        // The preview never needs the full sensor resolution; 1600 px is the
        // same cap the recognizer uses.
        final longest = math.max(_sourceWidth, _sourceHeight);
        final scale = longest > 1600 ? 1600 / longest : 1.0;
        codec = await descriptor.instantiateCodec(
          targetWidth: math.max(1, (_sourceWidth * scale).round()),
          targetHeight: math.max(1, (_sourceHeight * scale).round()),
        );
        final frame = await codec.getNextFrame();
        if (!mounted) {
          frame.image.dispose();
          return;
        }
        // stb_image on the native side ignores EXIF, while Flutter's decoder
        // applies it. Re-encoding the upright frame keeps the preview, the
        // corner handles and the recognizer on the same pixels.
        final png = await frame.image.toByteData(
          format: ui.ImageByteFormat.png,
        );
        final upright = png?.buffer.asUint8List();
        final bytes = upright != null && upright.isNotEmpty
            ? upright
            : widget.bytes;
        _upright = bytes;
        _originalUpright = bytes;
        _quality = await measureImage(bytes);
        if (!mounted) {
          frame.image.dispose();
          return;
        }
        _publishPreview(frame.image);
        final seed = widget.debugResult ?? widget.initialReading;
        setState(() {
          _stage = widget.allowCrop ? _Stage.crop : _Stage.processing;
          if (seed != null) {
            // The review screen shows a reading that was handed in instead of
            // one produced by the native scanner. The board uses this to keep
            // its per-symbol fixes; the widget tests use it to pin every state.
            _result = seed;
            _cropped = bytes;
            _editor.text = seed.expression;
            _resetLines(seed);
            _stage = _Stage.result;
          }
        });
        if (!widget.allowCrop && seed == null) {
          await _recognize(bytes);
        }
      } finally {
        codec?.dispose();
        descriptor?.dispose();
        buffer.dispose();
      }
    } catch (error) {
      if (!mounted) return;
      // A file the platform codec cannot decode is the user's most likely
      // mistake here, so it gets its own message and a retry path instead of a
      // raw exception string.
      setState(() {
        _error = error is FormatException
            ? l.t(I18nKeys.scan_error_image)
            : l.t(I18nKeys.ui_scanner_failed, {'error': '$error'});
        _stage = _Stage.failed;
      });
    }
  }

  Future<void> _recognize(Uint8List bytes) async {
    if (!mounted) return;
    final request = ++_recognizeRequest;
    setState(() {
      _stage = _Stage.processing;
      _error = null;
    });
    ui.Image? preview;
    try {
      preview = await _decodePreview(bytes);
      final scanner = _scanner ??= await ScannerEngine.load();
      final result = await ScanRouter.readImage(
        bytes,
        width: preview.width,
        height: preview.height,
        scanner: scanner,
      );
      if (!mounted || request != _recognizeRequest) {
        preview.dispose();
        return;
      }
      _publishPreview(preview);
      preview = null;
      _editor.text = result.kind == 'matrix' && result.matrix.isNotEmpty
          ? result.matrix
          : result.expression;
      _resetLines(result);
      _parseError = null;
      _validating = false;
      _validatedText = null;
      _validateRequest++;
      _validateTimer?.cancel();
      setState(() {
        _cropped = bytes;
        _result = result;
        _edited = false;
        _pickedLatex = null;
        _stage = _Stage.result;
      });
      _announce(result);
      if (ScannerEngine.neuralReview && result.engine == 'onnx') {
        unawaited(_loadAlternatives(bytes, scanner, result));
      }
    } catch (error) {
      preview?.dispose();
      if (!mounted || request != _recognizeRequest) return;
      setState(() {
        _error = error is ScannerUnavailable
            ? l.t(I18nKeys.scan_result_not_found)
            : l.t(I18nKeys.ui_scanner_failed, {'error': '$error'});
        _stage = _Stage.failed;
      });
    }
  }

  /// Runs the beam after the greedy reading is already visible, so the review
  /// screen never waits 3.8x longer just to fill "other readings".  It only
  /// touches the exact result it was started for: a retake, an edit or a pick
  /// has replaced [_result] by then and must not lose its own state.
  Future<void> _loadAlternatives(
    Uint8List bytes,
    ScannerEngine scanner,
    ScanResult shown,
  ) async {
    try {
      final alternatives = await ScanRouter.readAlternatives(
        bytes,
        scanner: scanner,
      );
      if (!mounted || !identical(_result, shown) || alternatives.isEmpty) {
        return;
      }
      setState(() {
        _result = shown.copyWith(alternatives: alternatives);
      });
    } catch (_) {
      // The reading is already on screen; alternatives are a convenience.
    }
  }

  /// Screen readers get the plain Infinit expression, not LaTeX source.
  void _announce(ScanResult result) {
    if (!mounted) return;
    SemanticsService.sendAnnouncement(
      View.of(context),
      scanAnnouncement(l, result),
      Directionality.of(context),
    );
  }

  /// Turns the crop image a quarter clockwise. Rotation is applied to the
  /// encoded bytes, not to a transform, so the four corner handles always map
  /// onto the pixels the recognizer will receive.
  /// Brightness/contrast dialog. Applied on confirm; the crop screen then shows
  /// the adjusted image and the recognizer sees the same pixels.
  Future<void> _adjustCrop() async {
    if (_busy) return;
    final result = await showDialog<(double, double)>(
      context: context,
      builder: (dialogContext) {
        var brightness = _brightness;
        var contrast = _contrast;
        return StatefulBuilder(
          builder: (dialogContext, setDialogState) => AlertDialog(
            title: Text(l.t(I18nKeys.scan_adjust_title)),
            content: Column(
              mainAxisSize: MainAxisSize.min,
              children: [
                Text(l.t(I18nKeys.scan_adjust_brightness)),
                Slider(
                  value: brightness,
                  min: -60,
                  max: 60,
                  divisions: 24,
                  onChanged: (value) =>
                      setDialogState(() => brightness = value),
                ),
                Text(l.t(I18nKeys.scan_adjust_contrast)),
                Slider(
                  value: contrast,
                  min: 0.6,
                  max: 1.8,
                  divisions: 12,
                  onChanged: (value) => setDialogState(() => contrast = value),
                ),
              ],
            ),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(dialogContext).pop(),
                child: Text(l.t(I18nKeys.ui_cancel)),
              ),
              FilledButton(
                onPressed: () =>
                    Navigator.of(dialogContext).pop((brightness, contrast)),
                child: Text(l.t(I18nKeys.scan_action_apply)),
              ),
            ],
          ),
        );
      },
    );
    if (result == null || !mounted || _busy) return;
    _brightness = result.$1;
    _contrast = result.$2;
    final source = _originalUpright ?? widget.bytes;
    setState(() => _busy = true);
    try {
      final adjusted = _brightness == 0 && _contrast == 1
          ? source
          : await adjustImage(
              source,
              brightness: _brightness,
              contrast: _contrast,
            );
      _upright = adjusted;
      _quality = await measureImage(adjusted);
      final preview = await _decodePreview(adjusted);
      if (!mounted) {
        preview.dispose();
        return;
      }
      _publishPreview(preview);
      setState(() {
        _busy = false;
      });
    } catch (_) {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _rotateCrop() async {
    final source = _upright;
    if (source == null || _busy) return;
    setState(() => _busy = true);
    try {
      final decoded = await _rotateImageQuarterTurn(source);
      if (decoded == null) throw const FormatException('image decode failed');
      final preview = await _decodePreview(decoded);
      if (!mounted) {
        preview.dispose();
        return;
      }
      final quality = await measureImage(decoded);
      if (!mounted) {
        preview.dispose();
        return;
      }
      _publishPreview(preview);
      setState(() {
        _upright = decoded;
        _originalUpright = decoded;
        // A turn rebuilds the source pixels, so the old adjustments no longer
        // describe this image. Resetting them also keeps the crop stage's
        // quality read-out honest.
        _brightness = 0;
        _contrast = 1;
        _quality = quality;
        _cropTurns = (_cropTurns + 1) % 4;
        _busy = false;
      });
    } catch (error) {
      if (!mounted) return;
      setState(() {
        _busy = false;
        _error = l.t(I18nKeys.ui_scanner_failed, {'error': '$error'});
      });
    }
  }

  Future<void> _cropAgain() async {
    if (!widget.allowCrop) return;
    final upright = _upright;
    if (upright == null) return;
    // The crop stage edits corners in the full upright image. Returning to it
    // with the previous crop preview made every drag land on the wrong pixel.
    final preview = await _decodePreview(upright);
    if (!mounted) {
      preview.dispose();
      return;
    }
    _publishPreview(preview);
    _lineOrder = const [];
    _selectedLines = {};
    setState(() {
      _result = null;
      _cropped = null;
      _stage = _Stage.crop;
    });
  }

  /// The editor validates against the same Core parser the repair stage uses.
  /// A short debounce keeps typing responsive and avoids one isolate per key.
  void _onEdited() {
    final isExpression = _result?.kind == 'expression';
    _validateTimer?.cancel();
    _validateRequest++;
    setState(() {
      _edited = true;
      _parseError = null;
      _validatedText = null;
      _validating = isExpression;
    });
    if (!isExpression) return;
    _validateTimer = Timer(const Duration(milliseconds: 400), _validate);
  }

  Future<void> _validate() async {
    if (!mounted) return;
    final text = _editor.text.trim();
    final request = _validateRequest;
    if (text.isEmpty) {
      setState(() {
        _parseError = null;
        _validating = false;
        _validatedText = null;
      });
      return;
    }
    setState(() => _validating = true);
    try {
      final result = await NativeEngine.instance.solveAsync({
        'mode': 'parse',
        'input': text,
        'x': 'x',
        'lang': 'en',
      });
      if (!mounted || request != _validateRequest) return;
      if (_editor.text.trim() != text) return;
      setState(() {
        _parseError = result.ok ? null : result.error;
        _validating = false;
        _validatedText = result.ok ? text : null;
      });
    } catch (_) {
      if (!mounted || request != _validateRequest) return;
      if (_editor.text.trim() != text) return;
      // Validation is a hint; a failed engine must not block use of the text.
      setState(() {
        _parseError = null;
        _validating = false;
        _validatedText = text;
      });
    }
  }

  /// Plan section 12B.7: Solve stays disabled until every selected line is valid and
  /// the editor has had nothing to complain about. A wrong-but-parseable line
  /// is the dangerous case, so the gate is the parser verdict, not the
  /// confidence.
  bool get _canUse {
    if (_busy || _validating) return false;
    final text = _editor.text.trim();
    if (text.isEmpty) return false;
    if (_parseError != null) return false;
    final result = _result;
    if (result == null) return true;
    // Once the editor text changed, the per-line parse verdicts describe the
    // old reading. `_parseError` is the fresh verdict for the current text, so
    // do not let a stale `parseValid == false` keep Solve disabled.
    if (_edited) {
      if (result.kind == 'expression') return _validatedText == text;
      return true;
    }
    for (final index in _selectedLines) {
      if (index < 0 || index >= result.lineDetails.length) continue;
      if (result.lineDetails[index].parseValid == false) return false;
    }
    return true;
  }

  void _resetLines(ScanResult result) {
    _lineOrder = [for (var i = 0; i < result.lineDetails.length; i++) i];
    _selectedLines = {for (var i = 0; i < result.lineDetails.length; i++) i};
  }

  /// Rebuilds the editor from the selected cards, in card order. Joining with a
  /// newline keeps the workbenches' multi-line parser happy; a single line
  /// still produces exactly the old text.
  void _syncLines() {
    final details = _result?.lineDetails;
    if (details == null || details.isEmpty) return;
    final text = [
      for (final index in _lineOrder)
        if (_selectedLines.contains(index)) details[index].expression,
    ].where((line) => line.isNotEmpty).join('\n');
    _editor.text = text;
    setState(() => _parseError = null);
    _onEdited();
  }

  void _lineToggle(int index, bool selected) {
    setState(() {
      if (selected) {
        _selectedLines.add(index);
      } else {
        _selectedLines.remove(index);
      }
    });
    _syncLines();
  }

  void _lineMove(int index, int delta) {
    final at = _lineOrder.indexOf(index);
    final target = at + delta;
    if (at < 0 || target < 0 || target >= _lineOrder.length) return;
    setState(() {
      final moved = _lineOrder.removeAt(at);
      _lineOrder.insert(target, moved);
    });
    _syncLines();
  }

  void _lineUse(int index) {
    final details = _result?.lineDetails;
    if (details == null || index < 0 || index >= details.length) return;
    _editor.text = details[index].expression;
    _onEdited();
  }

  void _retake() {
    final result = _result;
    final image = _cropped ?? widget.bytes;
    if (result == null) return;
    Navigator.of(context).pop(
      ScanOutcome(
        result: result,
        image: image,
        text: _editor.text.trim(),
        retake: true,
      ),
    );
  }

  void _use() {
    final result = _result;
    final image = _cropped ?? widget.bytes;
    if (result == null) return;
    final text = _editor.text.trim();
    unawaited(_rememberSample(result, text));
    Navigator.of(context)
        .pop(ScanOutcome(result: result, image: image, text: text));
  }

  /// Records one opt-in corpus sample when the scan started on the board. The
  /// label is the accepted text, so an edit in the review editor is what gets
  /// stored; the model's own reading is kept beside it for comparison.
  ///
  /// Capture is a background convenience: a parse, write or format failure must
  /// never leak into the scan flow, so every error is swallowed here.
  Future<void> _rememberSample(ScanResult result, String text) async {
    try {
      await _recordSample(result, text);
    } catch (_) {
      // The user already has their result; a lost sample is not their problem.
    }
  }

  Future<void> _recordSample(ScanResult result, String text) async {
    final ink = widget.ink;
    if (ink == null || text.isEmpty) return;
    final store = widget.captureStore ?? CaptureStore();
    if (!await store.isEnabled()) return;
    // The label is what the model should emit for this ink. An unedited
    // confirmation has that string already: the model's own LaTeX. An edit has
    // no LaTeX yet, so ask the formatter for the display form of the text the
    // user confirmed. `parse` cannot be used here: it canonicalises, so "2+3"
    // comes back as "5", which would teach the model to read the ink as a
    // different expression.
    var latex = text == result.expression ? result.latex : '';
    if (latex.isEmpty) {
      try {
        final formatted = await NativeEngine.instance.solveAsync({
          'mode': 'format',
          'input': text,
          'lang': 'en',
        });
        latex = formatted.latex;
      } catch (_) {
        // A failed format only costs the sample, never the scan.
      }
    }
    if (latex.isEmpty) return;
    final width = (ink['width'] as num?)?.toDouble() ?? 0;
    final height = (ink['height'] as num?)?.toDouble() ?? 0;
    await store.append(
      CaptureStore.boardSample(
        latex: latex,
        expression: text,
        strokes: (ink['strokes'] as List?) ?? const [],
        typed: (ink['typed'] as List?) ?? const [],
        canvas: Size(width, height),
        edited: _edited,
        originalLatex: result.latex,
      ),
    );
  }

  /// Desktop shortcuts from the plan: Esc leaves the flow, Ctrl+Enter confirms
  /// the reviewed reading. Text fields keep Flutter's own Ctrl+Z/Ctrl+Y undo, so
  /// no binding here shadows them.
  Map<ShortcutActivator, VoidCallback> get _shortcuts => {
    const SingleActivator(LogicalKeyboardKey.escape): () {
      if (_stage == _Stage.manual) {
        setState(
          () => _stage = _result != null ? _Stage.result : _manualReturn,
        );
        return;
      }
      Navigator.of(context).maybePop();
    },
    const SingleActivator(LogicalKeyboardKey.enter, control: true): () {
      if (_stage == _Stage.result && _canUse) {
        _use();
      }
    },
  };

  @override
  Widget build(BuildContext context) {
    return CallbackShortcuts(
      bindings: _shortcuts,
      child: Focus(autofocus: true, child: _scaffold(context)),
    );
  }

  Widget _scaffold(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(l.t(I18nKeys.scan_title)),
        actions: [
          if (_result != null && widget.allowCrop)
            TextButton(
              onPressed: _cropAgain,
              child: Text(l.t(I18nKeys.scan_action_crop_again)),
            ),
          if (_result != null)
            TextButton(
              onPressed: _retake,
              child: Text(l.t(I18nKeys.scan_action_retake)),
            ),
        ],
      ),
      body: SafeArea(
        child: Column(
          children: [
            if (_error != null && _stage != _Stage.failed)
              _ErrorStrip(message: _error!),
            Expanded(child: _body()),
            if (_stage == _Stage.result)
              Padding(
                padding: const EdgeInsets.fromLTRB(16, 4, 16, 12),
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
                        onPressed: _canUse ? _use : null,
                        icon: const Icon(Icons.check_rounded, size: 18),
                        label: Text(l.t(I18nKeys.scan_action_use)),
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

  Widget _body() {
    final preview = _preview;
    switch (_stage) {
      case _Stage.loading:
        return const Center(child: CircularProgressIndicator());
      case _Stage.crop:
        if (preview == null) return const SizedBox.shrink();
        return CropStage(
          key: ValueKey('crop-$_cropTurns'),
          l10n: l,
          image: preview,
          quality: _quality,
          busy: _busy,
          onRotate: _rotateCrop,
          onAdjust: _adjustCrop,
          onRetake: () => Navigator.of(context).pop(),
          onCancel: () => Navigator.of(context).pop(),
          onConfirm: (corners) async {
            setState(() {
              _stage = _Stage.processing;
              _error = null;
            });
            try {
              final cropped = await perspectiveCrop(
                _upright ?? widget.bytes,
                [
                  for (final corner in corners)
                    math.Point<double>(corner.dx, corner.dy),
                ],
              );
              if (!mounted) return;
              await _recognize(cropped.bytes);
            } catch (error) {
              if (!mounted) return;
              setState(() {
                _stage = _Stage.crop;
                _error = l.t(I18nKeys.ui_scanner_failed, {
                  'error': '$error',
                });
              });
            }
          },
        );
      case _Stage.processing:
        return _ProcessingView(
          l10n: l,
          stage: ScannerEngine.currentStage,
          onCancel: () {
            // Stop the native worker between stages; the isolate result is
            // ignored because the page is gone.
            _scanner?.cancel();
            ++_recognizeRequest;
            Navigator.of(context).pop();
          },
          onManual: () {
            _scanner?.cancel();
            ++_recognizeRequest;
            setState(() {
              _manualReturn = _Stage.failed;
              _stage = _Stage.manual;
            });
          },
        );
      case _Stage.failed:
        return _FailedView(
          l10n: l,
          title: l.t(I18nKeys.scan_result_failed),
          message: _error ?? l.t(I18nKeys.scan_result_not_found),
          onRetry: () => Navigator.of(context).pop(),
          onCropAgain: _cropAgain,
          showCropAgain: widget.allowCrop,
          onManual: () => setState(() {
            _manualReturn = _Stage.failed;
            _stage = _Stage.manual;
          }),
        );
      case _Stage.manual:
        return _ManualEntry(
          l10n: l,
          initial: _editor.text,
          onCancel: () => setState(() {
            _stage = _result != null ? _Stage.result : _manualReturn;
          }),
          onUse: (text) {
            if (text.isEmpty) return;
            Navigator.of(
              context,
            ).pop(ScanOutcome(image: widget.bytes, text: text, manual: true));
          },
        );
      case _Stage.result:
        final image = _preview;
        if (image == null) return const SizedBox.shrink();
        return _ResultImageScope(
          image: image,
          child: _ResultView(
            l10n: l,
            result: _result!,
            editor: _editor,
            busy: _busy,
            edited: _edited,
            onEdited: _onEdited,
            previewLatex: _pickedLatex ?? _result!.latex,
            onPickAlternative: (alternative) {
              if (alternative.expression.isEmpty) return;
              final current = _result;
              final kind = alternative.kind.isNotEmpty
                  ? alternative.kind
                  : current?.kind;
              final parts = alternative.parts.isNotEmpty
                  ? alternative.parts
                  : current?.parts;
              final matrix = parts?['matrix'] ?? '';
              final text = kind == 'matrix' && matrix.isNotEmpty
                  ? matrix
                  : alternative.expression;
              _validateTimer?.cancel();
              _validateRequest++;
              setState(() {
                if (current != null) {
                  _result = current.copyWith(
                    expression: alternative.expression,
                    latex: alternative.latex,
                    kind: kind,
                    parts: parts,
                  );
                }
                _editor.text = text;
                _pickedLatex = alternative.latex;
                _edited = true;
                _validating = false;
                // The old verdict described the old reading. The native
                // candidate already carries its own validity, so the fresh
                // verdict needs no isolate round-trip.
                _parseError = alternative.valid
                    ? null
                    : l.t(I18nKeys.scan_line_invalid);
                _validatedText = alternative.valid ? text.trim() : null;
              });
            },
            lineOrder: _lineOrder,
            selectedLines: _selectedLines,
            onLineToggle: _lineToggle,
            onLineMove: _lineMove,
            onLineUse: _lineUse,
            parseError: _parseError,
            validating: _validating,
          ),
        );
    }
  }
}
