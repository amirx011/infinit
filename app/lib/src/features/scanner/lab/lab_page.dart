// Scanner Lab (plan 13.4). A debug surface for the formula recognizer: it
// shows the chosen page next to the LaTeX the model produced, the converted
// expression and the stage timings. Nothing here solves anything.
import 'dart:typed_data';

import 'package:file_selector/file_selector.dart';
import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../engine/scanner_engine.dart';
import '../../../shared/ui/theme.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class ScannerLabPage extends StatefulWidget {
  const ScannerLabPage({super.key, required this.l10n, this.initialImage});

  final L10n l10n;

  /// An image the caller already has (the scanner page hands its picture over
  /// so the Lab opens on something instead of an empty screen).
  final Uint8List? initialImage;

  @override
  State<ScannerLabPage> createState() => _ScannerLabPageState();
}

class _ScannerLabPageState extends State<ScannerLabPage> {
  static const _imageTypes = XTypeGroup(
    label: 'images',
    extensions: ['png', 'jpg', 'jpeg', 'webp', 'bmp', 'gif', 'tif', 'tiff'],
  );

  Uint8List? _image;
  String? _name;
  ScanResult? _result;
  String? _error;
  bool _busy = false;

  /// Bumped whenever the source image changes, so a late read answer from the
  /// previous image is dropped instead of overwriting the new one.
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    final initial = widget.initialImage;
    if (initial != null && initial.isNotEmpty) {
      _image = initial;
      _name = widget.l10n.t(I18nKeys.scan_lab_initial);
      _read();
    }
  }

  Future<void> _pick() async {
    final file = await openFile(acceptedTypeGroups: const [_imageTypes]);
    if (file == null) return;
    final bytes = await file.readAsBytes();
    if (!mounted) return;
    setState(() {
      _image = bytes;
      _name = file.name;
      _result = null;
      _error = null;
      _generation++;
    });
    await _read();
  }

  Future<void> _read() async {
    final image = _image;
    if (image == null) return;
    final generation = _generation;
    setState(() => _busy = true);
    try {
      final engine = await ScannerEngine.load();
      final result = await engine.read(image);
      if (!mounted || generation != _generation) return;
      setState(() {
        _result = result;
        _busy = false;
        _error = null;
      });
    } catch (error) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _error = '$error';
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    return Scaffold(
      appBar: AppBar(
        title: Text(l.t(I18nKeys.scan_lab_title)),
        actions: [
          TextButton(
            onPressed: _busy ? null : _pick,
            child: Text(l.t(I18nKeys.ui_choose_image)),
          ),
          const SizedBox(width: 8),
        ],
      ),
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, constraints) {
            final wide = constraints.maxWidth >= 900;
            final preview = _previewPane(context, expand: wide);
            final details = _detailsPane(context);
            if (!wide) {
              return SingleChildScrollView(
                padding: const EdgeInsets.all(16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [preview, const SizedBox(height: 16), details],
                ),
              );
            }
            return Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Expanded(
                  flex: 3,
                  child: Padding(
                    padding: const EdgeInsets.all(16),
                    child: preview,
                  ),
                ),
                VerticalDivider(width: 1, color: c.line),
                Expanded(
                  flex: 2,
                  child: SingleChildScrollView(
                    padding: const EdgeInsets.all(16),
                    child: details,
                  ),
                ),
              ],
            );
          },
        ),
      ),
    );
  }

  /// One timing entry, printed as milliseconds with one decimal.
  String _ms(ScanResult result, String stage) {
    final value = result.timing[stage];
    return value == null ? '-' : '${value.toStringAsFixed(1)} ms';
  }

  Widget _previewPane(BuildContext context, {required bool expand}) {
    final l = widget.l10n;
    final c = context.colors;
    final bytes = _image;
    final viewer = Container(
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: c.line),
      ),
      clipBehavior: Clip.antiAlias,
      child: bytes == null
          ? Center(
              child: Padding(
                padding: const EdgeInsets.all(24),
                child: Text(
                  l.t(I18nKeys.scan_lab_pick),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.muted),
                  textAlign: TextAlign.center,
                ),
              ),
            )
          : InteractiveViewer(
              maxScale: 6,
              child: Image.memory(
                bytes,
                fit: BoxFit.contain,
                gaplessPlayback: true,
              ),
            ),
    );
    return Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (expand)
          Expanded(child: viewer)
        else
          SizedBox(height: 420, child: viewer),
      ],
    );
  }

  Widget _detailsPane(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final result = _result;
    final style = Theme.of(context).textTheme.bodySmall;
    Widget row(String label, String value) => Padding(
      padding: const EdgeInsets.only(bottom: 4),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SizedBox(
            width: 116,
            child: Text(label, style: style?.copyWith(color: c.muted)),
          ),
          Expanded(child: SelectableText(value, style: style)),
        ],
      ),
    );
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Text(
          l.t(I18nKeys.scan_lab_reading),
          style: Theme.of(context).textTheme.titleSmall,
        ),
        const SizedBox(height: 8),
        if (_name != null) row(l.t(I18nKeys.scan_lab_file), _name!),
        if (_busy)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 8),
            child: LinearProgressIndicator(color: c.accent),
          ),
        if (_error != null)
          Text(_error!, style: style?.copyWith(color: c.warning)),
        if (result != null) ...[
          row(l.t(I18nKeys.scan_lab_status), result.status),
          row(l.t(I18nKeys.scan_lab_kind), result.kind),
          row(l.t(I18nKeys.scan_lab_confidence), result.confidence.toStringAsFixed(3)),
          if (result.warnings.isNotEmpty)
            row(l.t(I18nKeys.scan_lab_diagnostic), result.warnings.join(', ')),
          row(
            l.t(I18nKeys.scan_lab_timing),
            'pre ${_ms(result, 'preprocess')} · '
            'enc ${_ms(result, 'encode')} · dec ${_ms(result, 'decode')}',
          ),
          const SizedBox(height: 8),
          row(l.t(I18nKeys.scan_lab_expression), result.expression),
          if (result.latex.isNotEmpty) row(l.t(I18nKeys.scan_lab_latex), result.latex),
        ],
      ],
    );
  }
}
