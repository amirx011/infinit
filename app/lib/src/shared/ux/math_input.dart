import 'dart:async';

import 'package:flutter/material.dart';

import '../i18n/l10n.dart';
import '../models/models.dart';
import '../../engine/native_engine.dart';
import '../ui/theme.dart';
import '../widgets/widgets.dart';
import '../ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Rewrites Persian and Arabic-Indic digits (and the Arabic decimal
/// separator) to the ASCII forms the kernel parser reads.
String normalizeMathInput(String input) {
  final out = StringBuffer();
  var changed = false;
  for (final rune in input.runes) {
    var mapped = rune;
    if (rune >= 0x06F0 && rune <= 0x06F9) {
      mapped = 0x30 + rune - 0x06F0;
    } else if (rune >= 0x0660 && rune <= 0x0669) {
      mapped = 0x30 + rune - 0x0660;
    } else if (rune == 0x066B) {
      mapped = 0x2E;
    }
    if (mapped != rune) changed = true;
    out.writeCharCode(mapped);
  }
  return changed ? out.toString() : input;
}

/// A plain-language problem found while typing, before the engine is asked.
///
/// It is deliberately structural: the goal is "you forgot a bracket", not a
/// reproduction of the parser's diagnostics.
String? mathInputProblem(String text, L10n l10n) {
  final value = normalizeMathInput(text.trim());
  if (value.isEmpty) return null;
  // Parentheses, square brackets and braces all nest.  Checking only `(`
  // let `[x+1` and `{x` reach the engine without a warning.
  final open = <String>[];
  for (final rune in value.runes) {
    final ch = String.fromCharCode(rune);
    if (ch == '(' || ch == '[' || ch == '{') {
      open.add(ch);
    } else if (ch == ')' || ch == ']' || ch == '}') {
      final expected = ch == ')'
          ? '('
          : ch == ']'
          ? '['
          : '{';
      if (open.isEmpty || open.removeLast() != expected) {
        return l10n.t(I18nKeys.ui_input_problem_extra);
      }
    }
  }
  if (open.isNotEmpty) return l10n.t(I18nKeys.ui_input_problem_unclosed);
  if (RegExp(r'[+\-*/^=,(]$').hasMatch(value)) {
    return l10n.t(I18nKeys.ui_input_problem_trailing);
  }
  if (RegExp(r'(?<!\d)\.(?!\d)').hasMatch(value)) {
    return l10n.t(I18nKeys.ui_input_problem_decimal);
  }
  return null;
}

class _Symbol {
  const _Symbol(
    this.label,
    this.insert, {
    this.back = 0,
    this.altLabel,
    this.altInsert,
    this.altBack = 0,
  });

  final String label;
  final String insert;

  /// How many characters to step back from the end of the insertion, so a
  /// template leaves the cursor inside its brackets.
  final int back;

  /// The variant a long press inserts, for the keys that have one.
  final String? altLabel;
  final String? altInsert;
  final int altBack;

  _Symbol get alternate =>
      _Symbol(altLabel ?? label, altInsert ?? insert, back: altBack);

  bool get hasAlternate => altInsert != null;
}

/// The keypad's five tabs. Numbers and letters stay apart from functions so a
/// phone reader does not scroll a wall of forty keys to reach `sin`.
enum _KeyTab { numbers, functions, calculus, symbols, letters }

const Map<_KeyTab, List<_Symbol>> _keys = <_KeyTab, List<_Symbol>>{
  _KeyTab.numbers: <_Symbol>[
    _Symbol('7', '7'),
    _Symbol('8', '8'),
    _Symbol('9', '9'),
    _Symbol('4', '4'),
    _Symbol('5', '5'),
    _Symbol('6', '6'),
    _Symbol('1', '1'),
    _Symbol('2', '2'),
    _Symbol('3', '3'),
    _Symbol('0', '0'),
    _Symbol('.', '.'),
    _Symbol('=', ' = '),
  ],
  _KeyTab.functions: <_Symbol>[
    _Symbol(
      'sin',
      'sin()',
      back: 1,
      altLabel: 'asin',
      altInsert: 'asin()',
      altBack: 1,
    ),
    _Symbol('cos', 'cos()', back: 1),
    _Symbol(
      'tan',
      'tan()',
      back: 1,
      altLabel: 'atan',
      altInsert: 'atan()',
      altBack: 1,
    ),
    _Symbol(
      'ln',
      'ln()',
      back: 1,
      altLabel: 'log',
      altInsert: 'log()',
      altBack: 1,
    ),
    _Symbol('exp', 'exp()', back: 1),
    _Symbol(
      '√',
      'sqrt()',
      back: 1,
      altLabel: '|x|',
      altInsert: 'abs()',
      altBack: 1,
    ),
    _Symbol('e', 'e'),
    _Symbol('π', 'pi', altLabel: '∞', altInsert: 'inf'),
  ],
  _KeyTab.calculus: <_Symbol>[
    _Symbol("y′", "'", altLabel: 'y″', altInsert: "''"),
    _Symbol("y″", "''", altLabel: 'y‴', altInsert: "'''"),
    _Symbol('dx', 'dx'),
    _Symbol('dy', 'dy'),
    _Symbol('dt', 'dt'),
    _Symbol('d', 'd'),
    _Symbol('f(x)', 'f(x)'),
  ],
  _KeyTab.symbols: <_Symbol>[
    _Symbol('+', ' + ', altLabel: '−', altInsert: ' - '),
    _Symbol('−', ' - '),
    _Symbol('×', ' * '),
    _Symbol('÷', ' / '),
    _Symbol('^', '^', altLabel: '^()', altInsert: '^()', altBack: 1),
    _Symbol('( )', '()', back: 1),
    _Symbol('[ ]', '[]', back: 1),
    _Symbol('=', ' = '),
    _Symbol('<', ' < '),
    _Symbol('>', ' > '),
    _Symbol('|', '|'),
  ],
  _KeyTab.letters: <_Symbol>[
    _Symbol('x', 'x', altLabel: 't', altInsert: 't'),
    _Symbol('y', 'y', altLabel: 'z', altInsert: 'z'),
    _Symbol('z', 'z'),
    _Symbol('t', 't'),
    _Symbol('n', 'n'),
    _Symbol('r', 'r'),
    _Symbol('a', 'a'),
    _Symbol('b', 'b'),
    _Symbol('c', 'c'),
    _Symbol('k', 'k'),
    _Symbol('m', 'm'),
    _Symbol('s', 's'),
    _Symbol('u', 'u'),
    _Symbol('v', 'v'),
    _Symbol('w', 'w'),
  ],
};

String _tabLabel(_KeyTab tab, L10n l10n) => switch (tab) {
  _KeyTab.numbers => l10n.t(I18nKeys.ui_keypad_numbers),
  _KeyTab.functions => l10n.t(I18nKeys.ui_keypad_functions),
  _KeyTab.calculus => l10n.t(I18nKeys.ui_keypad_calculus),
  _KeyTab.symbols => l10n.t(I18nKeys.ui_keypad_symbols),
  _KeyTab.letters => l10n.t(I18nKeys.ui_keypad_letters),
};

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
    this.fontSize = OdeType.title,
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

  /// Typing size; the Quick Solve hero enlarges it on wide desktops.
  final double fontSize;

  @override
  State<MathInputField> createState() => _MathInputFieldState();
}

class _MathInputFieldState extends State<MathInputField> {
  Timer? _debounce;
  ExView? _preview;
  String? _previewText;
  bool _showPalette = false;
  String? _problem;

  /// Incremented for every preview request so a slow parse cannot overwrite a
  /// newer keystroke's result.
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _normalizeController();
    widget.controller.addListener(_changed);
    if (widget.controller.text.isNotEmpty) _schedule();
  }

  @override
  void didUpdateWidget(covariant MathInputField oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller) {
      oldWidget.controller.removeListener(_changed);
      _normalizeController();
      widget.controller.addListener(_changed);
      _schedule();
    }
    if (oldWidget.l10n.code != widget.l10n.code) {
      setState(
        () => _problem = mathInputProblem(widget.controller.text, widget.l10n),
      );
      // The preview carries a localized rendering as well; refresh it in the
      // new language instead of leaving the old one on screen.
      _schedule();
    }
  }

  @override
  void dispose() {
    _debounce?.cancel();
    widget.controller.removeListener(_changed);
    super.dispose();
  }

  /// Rewrites the field in place so Persian/Arabic digits never reach the
  /// parser. Returns true when the value changed (and the listener re-entered).
  bool _normalizeController() {
    final controller = widget.controller;
    final value = controller.value;
    final normalized = normalizeMathInput(value.text);
    if (normalized == value.text) return false;
    final length = normalized.length;
    final selection = value.selection;
    int clampOffset(int offset) =>
        offset < 0 ? length : offset.clamp(0, length).toInt();
    controller.value = TextEditingValue(
      text: normalized,
      selection: selection.isValid
          ? TextSelection(
              baseOffset: clampOffset(selection.baseOffset),
              extentOffset: clampOffset(selection.extentOffset),
              affinity: selection.affinity,
            )
          : TextSelection.collapsed(offset: length),
      composing: TextRange.empty,
    );
    return true;
  }

  void _changed() {
    if (_normalizeController()) return;
    setState(
      () => _problem = mathInputProblem(widget.controller.text, widget.l10n),
    );
    _schedule();
  }

  void _schedule() {
    _debounce?.cancel();
    final text = widget.controller.text.trim();
    // A compact field is embedded in a page that renders its own live preview
    // (the universal solver); parsing here too would run the engine twice for
    // every keystroke.
    if (widget.compact || text.isEmpty || widget.engine == null) {
      // Drop any parse still in flight so its result cannot reappear.
      ++_generation;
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

  Future<void> _refresh() async {
    final engine = widget.engine;
    final text = normalizeMathInput(widget.controller.text.trim());
    if (!mounted || engine == null || text.isEmpty) return;
    if (mathInputProblem(text, widget.l10n) != null) return;
    final generation = ++_generation;
    final request = {
      'mode': 'parse',
      'input': text,
      'x': widget.variable,
      'lang': widget.l10n.isFa ? 'fa' : 'en',
    };
    ExView? preview;
    try {
      if (text.length <= _inlineParseLimit) {
        // A short expression parses in microseconds; keeping it inline avoids
        // an isolate round-trip and a spinner on every keystroke.
        preview = _previewOf(engine.solve(request));
      } else {
        // Long inputs are the ones that can stall the UI thread, so only they
        // take the isolate path.
        final result = await engine.solveAsync(request);
        if (generation != _generation) return;
        preview = _previewOf(result);
      }
    } catch (_) {
      // A preview is an aid, never a blocker: a failed parse simply leaves the
      // typed text visible.
      if (generation != _generation) return;
      preview = null;
    }
    if (!mounted || generation != _generation) return;
    if (normalizeMathInput(widget.controller.text.trim()) != text) return;
    setState(() {
      _preview = preview;
      _previewText = text;
    });
  }

  static const int _inlineParseLimit = 100;

  static ExView? _previewOf(SolveResult result) =>
      result.ok ? result.solution : null;

  void _insert(_Symbol symbol) {
    final value = widget.controller.value;
    final selection = value.selection;
    final length = value.text.length;
    final insert = normalizeMathInput(symbol.insert);
    final start = selection.isValid
        ? selection.start.clamp(0, length).toInt()
        : length;
    final end = selection.isValid
        ? selection.end.clamp(start, length).toInt()
        : length;
    final text = value.text.replaceRange(start, end, insert);
    final cursor = start + insert.length - symbol.back;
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
        Directionality(
          key: const ValueKey('math-input-ltr'),
          // A math field is left-to-right in every locale; only the labels
          // around it follow the interface direction.  Without this wrapper
          // Persian mirrors the icon and hint inside the field.
          textDirection: TextDirection.ltr,
          child: TextField(
            controller: widget.controller,
            focusNode: widget.focusNode,
            autofocus: widget.autofocus,
            textDirection: TextDirection.ltr,
            textAlign: TextAlign.left,
            style: TextStyle(
              fontFamily: 'DejaVu Sans Mono',
              fontFamilyFallback: const ['monospace', 'Vazirmatn'],
              fontSize: widget.fontSize,
              height: 1.5,
            ),
            decoration: InputDecoration(
              // The expression is written straight on the page surface.  A
              // filled outline made it look like a second card inside the
              // workbench card; the underline still marks the field and tells
              // the reader where focus is.
              filled: false,
              isDense: true,
              contentPadding: const EdgeInsetsDirectional.fromSTEB(
                8,
                12,
                4,
                12,
              ),
              hintText: widget.hint,
              prefixIcon: Icon(Icons.edit_outlined, size: 20, color: c.muted),
              suffixIcon: Row(
                mainAxisSize: MainAxisSize.min,
                children: [
                  // The suffix row shares the field with the keypad button.
                  // A flexible slot gives the trailing control a bounded width,
                  // so a labelled scan button can drop its word instead of
                  // extending the row past the field.
                  if (widget.trailing != null)
                    Flexible(child: widget.trailing!),
                  IconButton(
                    tooltip: _showPalette
                        ? l.t(I18nKeys.ui_hide_keypad)
                        : l.t(I18nKeys.ui_show_keypad),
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
              border: UnderlineInputBorder(
                borderSide: BorderSide(color: c.line),
              ),
              enabledBorder: UnderlineInputBorder(
                borderSide: BorderSide(color: c.line),
              ),
              focusedBorder: UnderlineInputBorder(
                borderSide: BorderSide(color: c.accent, width: 1.6),
              ),
              errorBorder: UnderlineInputBorder(
                borderSide: BorderSide(
                  color: Theme.of(context).colorScheme.error
                      .withValues(alpha: 0.7),
                ),
              ),
            ),
            onSubmitted: (value) => widget.onSubmitted?.call(value),
          ),
        ),
        if (_showPalette) ...[
          const SizedBox(height: 8),
          _Palette(onPick: _insert, l10n: l),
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
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.warning, height: 1.4),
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
                l.t(I18nKeys.ui_preview),
                style: Theme.of(context).textTheme.bodySmall?.copyWith(
                  fontSize: OdeType.micro,
                  letterSpacing: 0.2,
                  color: c.muted,
                ),
              ),
              const Spacer(),
              if (!hasPreview && _previewText == text)
                Text(
                  l.t(I18nKeys.ui_preview_unavailable),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(fontSize: OdeType.micro, color: c.muted),
                ),
            ],
          ),
          const SizedBox(height: 5),
          if (hasPreview)
            MathBlock(math: _preview!, size: OdeType.titleLarge)
          else
            Padding(
              padding: const EdgeInsets.symmetric(horizontal: 2, vertical: 7),
              child: Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  text,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: OdeType.body,
                  ),
                ),
              ),
            ),
        ],
      ],
    );
  }
}

/// The math keypad: five tabs of keys, and a long press on a key inserts its
/// alternate (`^` becomes `^()`, a prime becomes a double prime).
class _Palette extends StatefulWidget {
  const _Palette({required this.onPick, required this.l10n});

  final ValueChanged<_Symbol> onPick;
  final L10n l10n;

  @override
  State<_Palette> createState() => _PaletteState();
}

class _PaletteState extends State<_Palette> {
  _KeyTab _tab = _KeyTab.numbers;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final keys = _keys[_tab]!;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.fromLTRB(8, 8, 8, 10),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: c.line),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          SingleChildScrollView(
            scrollDirection: Axis.horizontal,
            child: Row(
              children: [
                for (final tab in _KeyTab.values) ...[
                  if (tab != _KeyTab.values.first) const SizedBox(width: 4),
                  _TabButton(
                    label: _tabLabel(tab, widget.l10n),
                    selected: tab == _tab,
                    onTap: () => setState(() => _tab = tab),
                  ),
                ],
              ],
            ),
          ),
          const SizedBox(height: 8),
          Wrap(
            spacing: 5,
            runSpacing: 5,
            children: [
              for (final symbol in keys)
                _Key(
                  symbol: symbol,
                  l10n: widget.l10n,
                  onTap: () => widget.onPick(symbol),
                  onLongPress: symbol.hasAlternate
                      ? () => widget.onPick(symbol.alternate)
                      : null,
                ),
            ],
          ),
        ],
      ),
    );
  }
}

class _TabButton extends StatelessWidget {
  const _TabButton({
    required this.label,
    required this.selected,
    required this.onTap,
  });

  final String label;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return InkWell(
      onTap: onTap,
      borderRadius: BorderRadius.circular(9),
      child: Container(
        constraints: const BoxConstraints(minHeight: 32),
        padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
        decoration: BoxDecoration(
          color: selected ? c.accentSoft : Colors.transparent,
          borderRadius: BorderRadius.circular(9),
          border: Border.all(
            color: selected ? c.accent.withValues(alpha: 0.35) : c.line,
          ),
        ),
        child: Text(
          label,
          style: TextStyle(
            fontFamily: 'Vazirmatn',
            fontSize: OdeType.caption,
            fontWeight: selected ? FontWeight.w700 : FontWeight.w500,
            color: selected ? c.accent : c.muted,
          ),
        ),
      ),
    );
  }
}

class _Key extends StatelessWidget {
  const _Key({
    required this.symbol,
    required this.l10n,
    required this.onTap,
    this.onLongPress,
  });

  final _Symbol symbol;
  final L10n l10n;
  final VoidCallback onTap;
  final VoidCallback? onLongPress;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      button: true,
      label: symbol.label,
      hint: symbol.hasAlternate ? symbol.altLabel : null,
      child: InkWell(
        onTap: onTap,
        onLongPress: onLongPress,
        borderRadius: BorderRadius.circular(9),
        child: Container(
          constraints: const BoxConstraints(minWidth: 42, minHeight: 36),
          alignment: Alignment.center,
          padding: const EdgeInsets.symmetric(horizontal: 9, vertical: 6),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(9),
            border: Border.all(color: c.line),
          ),
          child: Text(
            symbol.label,
            style: const TextStyle(
              fontFamily: 'DejaVu Sans Mono',
              fontFamilyFallback: ['monospace', 'Vazirmatn'],
              fontSize: OdeType.body,
            ),
          ),
        ),
      ),
    );
  }
}
