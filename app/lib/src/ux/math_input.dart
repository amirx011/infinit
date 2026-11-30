import 'dart:async';

import 'package:flutter/material.dart';

import '../l10n.dart';
import '../models.dart';
import '../native_engine.dart';
import '../theme.dart';
import '../widgets.dart';

/// A plain-language problem found while typing, before the engine is asked.
///
/// It is deliberately structural: the goal is "you forgot a bracket", not a
/// reproduction of the parser's diagnostics.
String? mathInputProblem(String text, L10n l10n) {
  final value = text.trim();
  if (value.isEmpty) return null;
  var depth = 0;
  for (final rune in value.runes) {
    final ch = String.fromCharCode(rune);
    if (ch == '(') depth++;
    if (ch == ')') {
      depth--;
      if (depth < 0) return l10n.t('ui.input_problem_extra');
    }
  }
  if (depth > 0) return l10n.t('ui.input_problem_unclosed');
  if (RegExp(r'[+\-*/^=,(]$').hasMatch(value)) {
    return l10n.t('ui.input_problem_trailing');
  }
  if (RegExp(r'(?<!\d)\.(?!\d)').hasMatch(value)) {
    return l10n.t('ui.input_problem_decimal');
  }
  return null;
}

class _Symbol {
  const _Symbol(this.label, this.insert, {this.back = 0});
  final String label;
  final String insert;

  /// How many characters to step back from the end of the insertion, so a
  /// template leaves the cursor inside its brackets.
  final int back;
}

const List<_Symbol> _symbols = <_Symbol>[
  _Symbol('x', 'x'),
  _Symbol('y', 'y'),
  _Symbol('e', 'e'),
  _Symbol('π', 'pi'),
  _Symbol('+', ' + '),
  _Symbol('−', ' - '),
  _Symbol('×', ' * '),
  _Symbol('÷', ' / '),
  _Symbol('^', '^'),
  _Symbol('√', 'sqrt()', back: 1),
  _Symbol('( )', '()', back: 1),
  _Symbol('sin', 'sin()', back: 1),
  _Symbol('cos', 'cos()', back: 1),
  _Symbol('tan', 'tan()', back: 1),
  _Symbol('ln', 'ln()', back: 1),
  _Symbol('exp', 'exp()', back: 1),
  _Symbol("y′", "'"),
  _Symbol("y″", "''"),
];

/// The shared expression input: monospace text, a math palette, a live
/// preview of what the engine understood, and a friendly structural warning.
///
/// Keeping this in one widget means every workbench looks and behaves the same
/// way; a page only supplies its controller and hint.
class MathInputField extends StatefulWidget {
  const MathInputField({
    super.key,
    required this.controller,
    required this.l10n,
    this.engine,
    this.hint,
    this.onSubmitted,
    this.variable = 'x',
    this.trailing,
    this.autofocus = false,
    this.compact = false,
    this.focusNode,
  });

  final TextEditingController controller;
  final L10n l10n;
  final NativeEngine? engine;
  final String? hint;
  final ValueChanged<String>? onSubmitted;
  final String variable;

  /// A widget placed at the end of the field, usually the scan button.
  final Widget? trailing;
  final bool autofocus;

  /// Compact fields sit in a grid of topic parameters; they keep the palette
  /// and the warning but skip the large preview card.
  final bool compact;

  /// Optional external focus, used by the result's "Edit input" action.
  final FocusNode? focusNode;

  @override
  State<MathInputField> createState() => _MathInputFieldState();
}

class _MathInputFieldState extends State<MathInputField> {
  Timer? _debounce;
  ExView? _preview;
  String? _previewText;
  bool _showPalette = false;
  String? _problem;

  @override
  void initState() {
    super.initState();
    widget.controller.addListener(_changed);
    if (widget.controller.text.isNotEmpty) _schedule();
  }

  @override
  void didUpdateWidget(covariant MathInputField oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller) {
      oldWidget.controller.removeListener(_changed);
      widget.controller.addListener(_changed);
      _schedule();
    }
  }

  @override
  void dispose() {
    _debounce?.cancel();
    widget.controller.removeListener(_changed);
    super.dispose();
  }

  void _changed() {
    setState(() => _problem = mathInputProblem(widget.controller.text, widget.l10n));
    _schedule();
  }

  void _schedule() {
    _debounce?.cancel();
    final text = widget.controller.text.trim();
    if (text.isEmpty || widget.engine == null) {
      setState(() {
        _preview = null;
        _previewText = null;
      });
      return;
    }
    // One short pause after the last keystroke: parsing every character would
    // call the engine on the intermediate, invalid states.
    _debounce = Timer(const Duration(milliseconds: 320), _refresh);
  }

  void _refresh() {
    final engine = widget.engine;
    final text = widget.controller.text.trim();
    if (!mounted || engine == null || text.isEmpty) return;
    if (mathInputProblem(text, widget.l10n) != null) return;
    ExView? preview;
    try {
      // Parsing a single expression is a few microseconds: run it on the UI
      // thread.  An isolate round-trip per keystroke would cost more than the
      // parse itself and would leave a timeout timer behind on every call.
      final result = engine.solve({
        'mode': 'parse',
        'input': text,
        'x': widget.variable,
        'lang': widget.l10n.isFa ? 'fa' : 'en',
      });
      preview = result.ok ? result.solution : null;
    } catch (_) {
      // A preview is an aid, never a blocker: a failed parse simply leaves the
      // typed text visible.
      preview = null;
    }
    if (!mounted || widget.controller.text.trim() != text) return;
    setState(() {
      _preview = preview;
      _previewText = text;
    });
  }

  void _insert(_Symbol symbol) {
    final value = widget.controller.value;
    final selection = value.selection;
    final start = selection.isValid ? selection.start : value.text.length;
    final end = selection.isValid ? selection.end : value.text.length;
    final text = value.text.replaceRange(start, end, symbol.insert);
    final cursor = start + symbol.insert.length - symbol.back;
    widget.controller.value = TextEditingValue(
      text: text,
      selection: TextSelection.collapsed(offset: cursor),
    );
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final text = widget.controller.text.trim();
    final hasPreview = _preview != null && _previewText == text;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        TextField(
          controller: widget.controller,
          focusNode: widget.focusNode,
          autofocus: widget.autofocus,
          textDirection: TextDirection.ltr,
          textAlign: TextAlign.left,
          style: const TextStyle(
            fontFamily: 'DejaVu Sans Mono',
            fontFamilyFallback: ['monospace', 'Vazirmatn'],
            fontSize: 16,
            height: 1.5,
          ),
          decoration: InputDecoration(
            hintText: widget.hint,
            prefixIcon: Icon(Icons.edit_outlined, size: 20, color: c.muted),
            suffixIcon: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                if (widget.trailing != null) widget.trailing!,
                IconButton(
                  tooltip: _showPalette
                      ? l.t('ui.hide_keypad')
                      : l.t('ui.show_keypad'),
                  visualDensity: VisualDensity.compact,
                  icon: Icon(
                    Icons.functions_rounded,
                    size: 20,
                    color: _showPalette ? c.accent : c.muted,
                  ),
                  onPressed: () =>
                      setState(() => _showPalette = !_showPalette),
                ),
              ],
            ),
          ),
          onSubmitted: (value) => widget.onSubmitted?.call(value),
        ),
        if (_showPalette) ...[
          const SizedBox(height: 8),
          _Palette(onPick: _insert),
        ],
        if (_problem != null) ...[
          const SizedBox(height: 8),
          Row(
            children: [
              Icon(Icons.info_outline_rounded, size: 16, color: c.warning),
              const SizedBox(width: 7),
              Expanded(
                child: Text(
                  _problem!,
                  style: Theme.of(context).textTheme.bodySmall?.copyWith(
                    color: c.warning,
                    height: 1.4,
                  ),
                ),
              ),
            ],
          ),
        ],
        if (!widget.compact && text.isNotEmpty) ...[
          const SizedBox(height: 8),
          Row(
            children: [
              Text(
                l.t('ui.preview'),
                style: Theme.of(context).textTheme.bodySmall?.copyWith(
                  fontSize: 11,
                  letterSpacing: 0.2,
                  color: c.muted,
                ),
              ),
              const Spacer(),
              if (!hasPreview && _previewText == text)
                Text(
                  l.t('ui.preview_unavailable'),
                  style: Theme.of(context).textTheme.bodySmall?.copyWith(
                    fontSize: 11,
                    color: c.muted,
                  ),
                ),
            ],
          ),
          const SizedBox(height: 5),
          if (hasPreview)
            MathBlock(math: _preview!, size: 17)
          else
            Container(
              width: double.infinity,
              padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
              decoration: BoxDecoration(
                color: c.cardAlt,
                borderRadius: BorderRadius.circular(12),
                border: Border.all(color: c.line),
              ),
              child: Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  text,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: 14,
                  ),
                ),
              ),
            ),
        ],
      ],
    );
  }
}

class _Palette extends StatelessWidget {
  const _Palette({required this.onPick});

  final ValueChanged<_Symbol> onPick;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(8),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: c.line),
      ),
      child: Wrap(
        spacing: 5,
        runSpacing: 5,
        children: [
          for (final symbol in _symbols)
            SizedBox(
              height: 34,
              child: OutlinedButton(
                style: OutlinedButton.styleFrom(
                  padding: const EdgeInsets.symmetric(horizontal: 11),
                  minimumSize: const Size(38, 34),
                  tapTargetSize: MaterialTapTargetSize.shrinkWrap,
                  textStyle: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: 14,
                  ),
                ),
                onPressed: () => onPick(symbol),
                child: Text(symbol.label),
              ),
            ),
        ],
      ),
    );
  }
}
