import 'package:flutter/material.dart';

import '../i18n/l10n.dart';
import '../ui/design.dart';
import '../ui/theme.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// The three tabs of the mobile math keyboard from the redesign plan:
/// numbers/operators, functions/calculus and letters/matrices.
enum MathKeyboardTab { ops, calc, abc }

/// A docked three-tab math keyboard for 2D natural math input on compact
/// viewports.  It writes through callbacks so the same keyboard serves the
/// Quick Solve home and the notebook's 2D cells.
///
/// The OS soft keyboard is suppressed by the 2D editor itself (it is a custom
/// focus tree, not a text field); the dedicated keyboard button hands control
/// back to a plain text field when the reader needs the system keyboard.
class MathKeyboard extends StatefulWidget {
  const MathKeyboard({
    super.key,
    required this.l10n,
    required this.onInsert,
    required this.onFraction,
    required this.onPower,
    required this.onRoot,
    required this.onBigOp,
    required this.onBackspace,
    required this.onMoveLeft,
    required this.onMoveRight,
    this.onToggleSystemKeyboard,
    this.onDismiss,
  });

  final L10n l10n;
  final ValueChanged<String> onInsert;
  final VoidCallback onFraction;
  final VoidCallback onPower;
  final VoidCallback onRoot;
  final ValueChanged<String> onBigOp;
  final VoidCallback onBackspace;
  final VoidCallback onMoveLeft;
  final VoidCallback onMoveRight;
  final VoidCallback? onToggleSystemKeyboard;

  /// Collapses the docked keyboard while leaving the current expression in
  /// place. The header shows a hide key when this callback is supplied.
  final VoidCallback? onDismiss;

  @override
  State<MathKeyboard> createState() => _MathKeyboardState();
}

enum _KeyAction { fraction, power, root, integral, sum, limit, matrix }

class _MathKey {
  const _MathKey.text(this.label, this.text, {this.back = 0}) : action = null;

  const _MathKey.action(this.label, this.action) : text = null, back = 0;

  final String label;
  final String? text;
  final _KeyAction? action;

  /// How many steps to move the caret left after inserting the template, so a
  /// function leaves the caret inside its parentheses (`sin(|)`).
  final int back;
}

const Map<MathKeyboardTab, List<_MathKey>> _keyboardKeys =
    <MathKeyboardTab, List<_MathKey>>{
      MathKeyboardTab.ops: <_MathKey>[
        _MathKey.text('7', '7'),
        _MathKey.text('8', '8'),
        _MathKey.text('9', '9'),
        _MathKey.text('÷', '/'),
        _MathKey.action('a/b', _KeyAction.fraction),
        _MathKey.text('(', '('),
        _MathKey.text('4', '4'),
        _MathKey.text('5', '5'),
        _MathKey.text('6', '6'),
        _MathKey.text('×', '*'),
        _MathKey.action('x^y', _KeyAction.power),
        _MathKey.text(')', ')'),
        _MathKey.text('1', '1'),
        _MathKey.text('2', '2'),
        _MathKey.text('3', '3'),
        _MathKey.text('−', '-'),
        _MathKey.action('√', _KeyAction.root),
        _MathKey.text('>', '>'),
        _MathKey.text('0', '0'),
        _MathKey.text('.', '.'),
        _MathKey.text('=', '='),
        _MathKey.text('+', '+'),
        _MathKey.text(',', ','),
        _MathKey.text('<', '<'),
      ],
      MathKeyboardTab.calc: <_MathKey>[
        _MathKey.text('sin', 'sin()', back: 1),
        _MathKey.text('cos', 'cos()', back: 1),
        _MathKey.text('tan', 'tan()', back: 1),
        _MathKey.text('ln', 'ln()', back: 1),
        _MathKey.text('log', 'log()', back: 1),
        _MathKey.text('exp', 'exp()', back: 1),
        _MathKey.action('∫', _KeyAction.integral),
        _MathKey.action('Σ', _KeyAction.sum),
        _MathKey.action('lim', _KeyAction.limit),
        // `diff(|, x)` leaves the caret in the expression slot before the
        // comma instead of after the closing parenthesis.
        _MathKey.text('d/dx', 'diff(, x)', back: 4),
        _MathKey.text("y′", "'"),
        _MathKey.text('f(x)', 'f(x)', back: 1),
        _MathKey.text('π', 'π'),
        _MathKey.text('e', 'e'),
        _MathKey.text('∞', '∞'),
        _MathKey.text('→', '→'),
        _MathKey.text('≤', '≤'),
        _MathKey.text('≥', '≥'),
      ],
      MathKeyboardTab.abc: <_MathKey>[
        _MathKey.text('x', 'x'),
        _MathKey.text('y', 'y'),
        _MathKey.text('z', 'z'),
        _MathKey.text('t', 't'),
        _MathKey.text('a', 'a'),
        _MathKey.text('b', 'b'),
        _MathKey.text('c', 'c'),
        _MathKey.text('k', 'k'),
        _MathKey.text('m', 'm'),
        _MathKey.text('n', 'n'),
        _MathKey.text('r', 'r'),
        _MathKey.text('s', 's'),
        _MathKey.text('u', 'u'),
        _MathKey.text('v', 'v'),
        _MathKey.text('w', 'w'),
        _MathKey.text('α', 'α'),
        _MathKey.text('β', 'β'),
        _MathKey.text('γ', 'γ'),
        _MathKey.text('θ', 'θ'),
        _MathKey.text('λ', 'λ'),
        _MathKey.text('μ', 'μ'),
        _MathKey.text('σ', 'σ'),
        _MathKey.text('φ', 'φ'),
        _MathKey.text('ω', 'ω'),
        _MathKey.action('[[1,2],[3,4]]', _KeyAction.matrix),
      ],
    };

String _tabLabel(MathKeyboardTab tab, L10n l10n) => switch (tab) {
  MathKeyboardTab.ops => l10n.t(I18nKeys.ui_keyboard_ops),
  MathKeyboardTab.calc => l10n.t(I18nKeys.ui_keyboard_calc),
  MathKeyboardTab.abc => l10n.t(I18nKeys.ui_keyboard_abc),
};

class _MathKeyboardState extends State<MathKeyboard> {
  MathKeyboardTab _tab = MathKeyboardTab.ops;

  void _pick(_MathKey key) {
    final action = key.action;
    if (action != null) {
      switch (action) {
        case _KeyAction.fraction:
          widget.onFraction();
        case _KeyAction.power:
          widget.onPower();
        case _KeyAction.root:
          widget.onRoot();
        case _KeyAction.integral:
          widget.onBigOp('integral');
        case _KeyAction.sum:
          widget.onBigOp('sum');
        case _KeyAction.limit:
          widget.onBigOp('limit');
        case _KeyAction.matrix:
          for (final char in '[[1,2],[3,4]]'.split('')) {
            widget.onInsert(char);
          }
      }
      return;
    }
    final text = key.text;
    if (text == null) return;
    if (text.length > 1) {
      for (final char in text.split('')) {
        widget.onInsert(char);
      }
    } else {
      widget.onInsert(text);
    }
    for (var i = 0; i < key.back; i++) {
      widget.onMoveLeft();
    }
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final keys = _keyboardKeys[_tab]!;
    return Container(
      key: const ValueKey('math-keyboard'),
      width: double.infinity,
      decoration: BoxDecoration(
        color: c.backgroundAlt,
        border: BorderDirectional(top: BorderSide(color: c.line)),
      ),
      child: SafeArea(
        top: false,
        child: Padding(
          padding: const EdgeInsets.fromLTRB(8, 6, 8, 8),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                children: [
                  Expanded(
                    child: SingleChildScrollView(
                      scrollDirection: Axis.horizontal,
                      child: Row(
                        children: [
                          for (final tab in MathKeyboardTab.values) ...[
                            if (tab != MathKeyboardTab.values.first)
                              const SizedBox(width: 4),
                            _KeyboardTabButton(
                              key: ValueKey('math-keyboard-tab-${tab.name}'),
                              label: _tabLabel(tab, widget.l10n),
                              selected: tab == _tab,
                              onTap: () => setState(() => _tab = tab),
                            ),
                          ],
                        ],
                      ),
                    ),
                  ),
                  if (widget.onDismiss != null) ...[
                    const SizedBox(width: 6),
                    _IconKeyboardKey(
                      key: const ValueKey('math-keyboard-dismiss'),
                      icon: Icons.keyboard_hide_rounded,
                      tooltip: widget.l10n.t(I18nKeys.ui_keyboard_dismiss),
                      onTap: widget.onDismiss,
                    ),
                  ],
                ],
              ),
              Row(
                children: [
                  _IconKeyboardKey(
                    icon: Icons.keyboard_alt_outlined,
                    tooltip: widget.l10n.t(I18nKeys.ui_keyboard_switch_system),
                    onTap: widget.onToggleSystemKeyboard,
                    key: const ValueKey('math-keyboard-system'),
                  ),
                  const Spacer(),
                  _IconKeyboardKey(
                    icon: Icons.backspace_outlined,
                    tooltip: widget.l10n.t(I18nKeys.ui_keyboard_backspace),
                    onTap: widget.onBackspace,
                  ),
                  _IconKeyboardKey(
                    icon: Icons.keyboard_arrow_left_rounded,
                    tooltip: widget.l10n.t(I18nKeys.ui_keyboard_left),
                    onTap: widget.onMoveLeft,
                  ),
                  _IconKeyboardKey(
                    icon: Icons.keyboard_arrow_right_rounded,
                    tooltip: widget.l10n.t(I18nKeys.ui_keyboard_right),
                    onTap: widget.onMoveRight,
                  ),
                ],
              ),
              const SizedBox(height: 4),
              LayoutBuilder(
                builder: (context, constraints) {
                  final width = constraints.maxWidth;
                  const gap = 4.0;
                  final columns = width < 340 ? 5 : 6;
                  final keyWidth = (width - gap * (columns - 1)) / columns;
                  return Wrap(
                    spacing: gap,
                    runSpacing: gap,
                    children: [
                      for (final key in keys)
                        SizedBox(
                          width: keyWidth,
                          child: _MathKeyboardKey(
                            key: ValueKey('math-key-${key.label}'),
                            label: key.label,
                            onTap: () => _pick(key),
                          ),
                        ),
                    ],
                  );
                },
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _KeyboardTabButton extends StatelessWidget {
  const _KeyboardTabButton({
    super.key,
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
      borderRadius: BorderRadius.circular(OdeRadius.xs),
      child: Container(
        constraints: const BoxConstraints(minHeight: 48, minWidth: 48),
        alignment: Alignment.center,
        padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
        decoration: BoxDecoration(
          color: selected ? c.accentSoft : c.card,
          borderRadius: BorderRadius.circular(OdeRadius.xs),
          border: Border.all(
            color: selected ? c.accent.withValues(alpha: 0.4) : c.line,
          ),
        ),
        child: Text(
          label,
          maxLines: 1,
          overflow: TextOverflow.ellipsis,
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

class _IconKeyboardKey extends StatelessWidget {
  const _IconKeyboardKey({
    super.key,
    required this.icon,
    required this.tooltip,
    required this.onTap,
  });

  final IconData icon;
  final String tooltip;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return IconButton(
      tooltip: tooltip,
      onPressed: onTap,
      icon: Icon(icon, size: 19, color: onTap == null ? c.muted : c.text),
      constraints: const BoxConstraints.tightFor(width: 48, height: 48),
      padding: EdgeInsets.zero,
      style: IconButton.styleFrom(
        minimumSize: const Size(48, 48),
        tapTargetSize: MaterialTapTargetSize.padded,
      ),
    );
  }
}

class _MathKeyboardKey extends StatelessWidget {
  const _MathKeyboardKey({super.key, required this.label, required this.onTap});

  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      button: true,
      label: label,
      excludeSemantics: true,
      child: InkWell(
        onTap: onTap,
        borderRadius: BorderRadius.circular(OdeRadius.xs),
        child: Container(
          constraints: const BoxConstraints(minHeight: 48),
          alignment: Alignment.center,
          padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 6),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(OdeRadius.xs),
            border: Border.all(color: c.line),
          ),
          child: FittedBox(
            fit: BoxFit.scaleDown,
            child: Text(
              label,
              maxLines: 1,
              style: const TextStyle(
                fontFamily: 'DejaVu Sans Mono',
                fontFamilyFallback: ['monospace', 'Vazirmatn'],
                fontSize: OdeType.body,
                fontWeight: FontWeight.w500,
              ),
            ),
          ),
        ),
      ),
    );
  }
}
