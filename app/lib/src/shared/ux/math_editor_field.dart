import 'package:flutter/material.dart';

import '../editor/math_editor_controller.dart';
import '../editor/math_editor_view.dart';
import '../i18n/l10n.dart';
import '../../engine/native_engine.dart';
import '../../features/scanner/flow/scan_button.dart';
import '../../features/scanner/flow/scan_flow.dart';
import 'math_input.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// The shared expression field with a two-dimensional and a linear mode.
///
/// The 2D mode is the structured editor (fractions, roots, powers, integrals);
/// the text mode is the familiar monospace field with its palette, live
/// preview and structural warning.  Both write the same canonical text into
/// [plainController], so a page never has to know which mode is active.
class MathEditorField extends StatefulWidget {
  const MathEditorField({
    super.key,
    required this.plainController,
    required this.l10n,
    this.onSubmitted,
    this.trailing,
    this.focusNode,
    this.engine,
    this.hint,
    this.compact = false,
    this.showScanner = true,
    this.initialMode2D = true,
  });

  final TextEditingController plainController;
  final L10n l10n;
  final VoidCallback? onSubmitted;

  /// Suffix widget for the linear field (usually the scan button).
  final Widget? trailing;
  final FocusNode? focusNode;

  /// Optional engine for the linear field's live preview.
  final NativeEngine? engine;
  final String? hint;
  final bool compact;
  final bool showScanner;
  final bool initialMode2D;

  @override
  State<MathEditorField> createState() => _MathEditorFieldState();
}

class _MathEditorFieldState extends State<MathEditorField> {
  final _editorController = MathEditorController();
  late bool _is2DMode;
  bool _syncing = false;

  @override
  void initState() {
    super.initState();
    _is2DMode = widget.initialMode2D;
    final initial = widget.plainController.text.trim();
    if (initial.isNotEmpty) {
      _editorController.loadFromCanonical(initial);
    }
    _editorController.addListener(_syncToPlain);
    widget.plainController.addListener(_syncFromPlain);
  }

  @override
  void didUpdateWidget(covariant MathEditorField oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.plainController != widget.plainController) {
      oldWidget.plainController.removeListener(_syncFromPlain);
      widget.plainController.addListener(_syncFromPlain);
    }
  }

  @override
  void dispose() {
    _editorController.removeListener(_syncToPlain);
    widget.plainController.removeListener(_syncFromPlain);
    _editorController.dispose();
    super.dispose();
  }

  void _syncToPlain() {
    if (!_is2DMode) return;
    final canonical = _editorController.canonicalText;
    if (widget.plainController.text == canonical) return;
    _syncing = true;
    widget.plainController.text = canonical;
    _syncing = false;
  }

  /// Keeps the tree in step with text the page writes (chips, templates,
  /// examples, the scanner) while ignoring the echo of our own sync.
  void _syncFromPlain() {
    if (_syncing || !_is2DMode) return;
    final text = widget.plainController.text;
    if (text.trim().isEmpty) {
      if (!_editorController.root.isEmpty) _editorController.clear();
      return;
    }
    if (text == _editorController.canonicalText) return;
    _editorController.loadFromCanonical(text);
  }

  void _setMode(bool twoDimensional) {
    if (_is2DMode == twoDimensional) return;
    setState(() => _is2DMode = twoDimensional);
    if (twoDimensional) {
      final text = widget.plainController.text.trim();
      if (text.isNotEmpty && text != _editorController.canonicalText) {
        _editorController.loadFromCanonical(text);
      }
    }
  }

  Widget _scanButton() {
    return ScanFieldButton(
      controller: widget.plainController,
      onFilled: _onScanned,
    );
  }

  void _onScanned(ScanOutcome outcome) {
    final latex = outcome.result?.latex;
    final source = (latex != null && latex.isNotEmpty) ? latex : outcome.text;
    _editorController.loadFromLatex(source);
    _syncToPlain();
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            SegmentedButton<bool>(
              showSelectedIcon: false,
              style: const ButtonStyle(
                visualDensity: VisualDensity.compact,
                tapTargetSize: MaterialTapTargetSize.shrinkWrap,
              ),
              // Icon segments keep the toggle from overflowing on a narrow
              // phone or under a long translation; the tooltips carry the
              // localized names.
              segments: [
                ButtonSegment(
                  value: true,
                  label: Tooltip(
                    message: l.t(I18nKeys.ui_editor_2d),
                    child: const Icon(Icons.functions_rounded, size: 18),
                  ),
                ),
                ButtonSegment(
                  value: false,
                  label: Tooltip(
                    message: l.t(I18nKeys.ui_editor_text),
                    child: const Icon(Icons.keyboard_alt_outlined, size: 18),
                  ),
                ),
              ],
              selected: {_is2DMode},
              onSelectionChanged: (value) => _setMode(value.first),
            ),
            const Spacer(),
            if (_is2DMode && widget.showScanner) _scanButton(),
          ],
        ),
        const SizedBox(height: 10),
        if (_is2DMode)
          MathEditorView(
            controller: _editorController,
            focusNode: widget.focusNode,
            onSubmitted: widget.onSubmitted,
            semanticsLabel: l.t(I18nKeys.ui_editor_2d),
          )
        else
          MathInputField(
            controller: widget.plainController,
            l10n: l,
            engine: widget.engine,
            hint: widget.hint,
            focusNode: widget.focusNode,
            compact: widget.compact,
            trailing:
                widget.trailing ?? (widget.showScanner ? _scanButton() : null),
            onSubmitted: (_) => widget.onSubmitted?.call(),
          ),
      ],
    );
  }
}
