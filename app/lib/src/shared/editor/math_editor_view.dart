import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../ui/design.dart';
import '../ui/theme.dart';
import 'edit_tree.dart';
import 'math_editor_controller.dart';

/// The native two-dimensional math editor.
///
/// It is a small, self-contained widget instead of a WebView: a bordered pad
/// that renders fractions, roots, powers and big operators with real Flutter
/// layout, keeps a caret inside the tree, and exposes a compact key palette so
/// it also works on a phone without a hardware keyboard.
class MathEditorView extends StatefulWidget {
  const MathEditorView({
    super.key,
    required this.controller,
    this.onSubmitted,
    this.fontSize = OdeType.titleLarge,
    this.focusNode,
    this.showPalette = true,
    this.onFocusChanged,
    this.semanticsLabel,
  });

  final MathEditorController controller;
  final VoidCallback? onSubmitted;
  final double fontSize;

  /// Optional external focus, used by a page's "edit input" action.
  final FocusNode? focusNode;

  /// Whether to render the built-in wrap palette under the editor.  The Quick
  /// Solve hero hides it on phones because the docked math keyboard replaces
  /// it there.
  final bool showPalette;

  /// Reports focus changes so a host page can dock the mobile math keyboard
  /// only while the 2D editor is active.
  final ValueChanged<bool>? onFocusChanged;

  /// Spoken label for the editor surface; localized by the host page.
  final String? semanticsLabel;

  @override
  State<MathEditorView> createState() => _MathEditorViewState();
}

class _MathEditorViewState extends State<MathEditorView> {
  final _internalFocus = FocusNode();
  FocusNode get _focus => widget.focusNode ?? _internalFocus;

  @override
  void initState() {
    super.initState();
    _focus.addListener(_onFocusChanged);
  }

  @override
  void didUpdateWidget(covariant MathEditorView oldWidget) {
    super.didUpdateWidget(oldWidget);
    final oldFocus = oldWidget.focusNode ?? _internalFocus;
    final newFocus = widget.focusNode ?? _internalFocus;
    if (!identical(oldFocus, newFocus)) {
      oldFocus.removeListener(_onFocusChanged);
      newFocus.addListener(_onFocusChanged);
    }
  }

  void _onFocusChanged() {
    if (mounted) setState(() {});
    widget.onFocusChanged?.call(_focus.hasFocus);
  }

  @override
  void dispose() {
    _focus.removeListener(_onFocusChanged);
    _internalFocus.dispose();
    super.dispose();
  }

  KeyEventResult _handleKey(FocusNode node, KeyEvent event) {
    if (event is! KeyDownEvent && event is! KeyRepeatEvent) {
      return KeyEventResult.ignored;
    }
    final keyboard = HardwareKeyboard.instance;
    if (keyboard.isControlPressed ||
        keyboard.isMetaPressed ||
        keyboard.isAltPressed) {
      return KeyEventResult.ignored;
    }
    final key = event.logicalKey;
    if (key == LogicalKeyboardKey.backspace) {
      widget.controller.backspace();
      return KeyEventResult.handled;
    }
    if (key == LogicalKeyboardKey.arrowRight) {
      widget.controller.moveRight();
      return KeyEventResult.handled;
    }
    if (key == LogicalKeyboardKey.arrowLeft) {
      widget.controller.moveLeft();
      return KeyEventResult.handled;
    }
    if (key == LogicalKeyboardKey.delete) {
      widget.controller.deleteForward();
      return KeyEventResult.handled;
    }
    if (key == LogicalKeyboardKey.arrowUp) {
      widget.controller.moveUp();
      return KeyEventResult.handled;
    }
    if (key == LogicalKeyboardKey.arrowDown) {
      widget.controller.moveDown();
      return KeyEventResult.handled;
    }
    if (key == LogicalKeyboardKey.enter ||
        key == LogicalKeyboardKey.numpadEnter) {
      widget.onSubmitted?.call();
      return KeyEventResult.handled;
    }
    final ch = event.character;
    if (ch != null && ch.isNotEmpty && ch.codeUnitAt(0) >= 32) {
      widget.controller.insertText(ch);
      return KeyEventResult.handled;
    }
    return KeyEventResult.ignored;
  }

  void _tap(void Function() action) {
    action();
    _focus.requestFocus();
  }

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final accent = theme.colorScheme.primary;
    final onFocus = _focus.requestFocus;
    return Directionality(
      textDirection: TextDirection.ltr,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Semantics(
            label: widget.semanticsLabel,
            button: true,
            onTap: _focus.requestFocus,
            child: Focus(
              focusNode: _focus,
              onKeyEvent: _handleKey,
              child: GestureDetector(
                excludeFromSemantics: true,
                onTap: () => _focus.requestFocus(),
                child: ListenableBuilder(
                  listenable: widget.controller,
                  builder: (context, _) {
                    return Container(
                      width: double.infinity,
                      constraints: BoxConstraints(
                        minHeight: widget.fontSize * 2.4,
                      ),
                      padding: const EdgeInsets.symmetric(
                        horizontal: 14,
                        vertical: 14,
                      ),
                      decoration: BoxDecoration(
                        borderRadius: BorderRadius.circular(14),
                        border: Border.all(
                          color: _focus.hasFocus ? accent : theme.dividerColor,
                          width: _focus.hasFocus ? 1.6 : 1.0,
                        ),
                      ),
                      child: SingleChildScrollView(
                        scrollDirection: Axis.horizontal,
                        child: _SlotWidget(
                          slot: widget.controller.root,
                          controller: widget.controller,
                          fontSize: widget.fontSize,
                          focused: _focus.hasFocus,
                          onFocus: onFocus,
                        ),
                      ),
                    );
                  },
                ),
              ),
            ),
          ),
          if (widget.showPalette) ...[
            const SizedBox(height: 8),
            _EditorPalette(
              fontSize: widget.fontSize,
              onAction: _tap,
              controller: widget.controller,
            ),
          ],
        ],
      ),
    );
  }
}

/// A compact symbol palette: enough to author an expression on a phone.
class _EditorPalette extends StatelessWidget {
  const _EditorPalette({
    required this.fontSize,
    required this.onAction,
    required this.controller,
  });

  final double fontSize;
  final void Function(void Function()) onAction;
  final MathEditorController controller;

  static const _keys = <({String label, String insert})>[
    (label: '7', insert: '7'),
    (label: '8', insert: '8'),
    (label: '9', insert: '9'),
    (label: '÷', insert: '/'),
    (label: '4', insert: '4'),
    (label: '5', insert: '5'),
    (label: '6', insert: '6'),
    (label: '×', insert: '*'),
    (label: '1', insert: '1'),
    (label: '2', insert: '2'),
    (label: '3', insert: '3'),
    (label: '−', insert: '-'),
    (label: '0', insert: '0'),
    (label: '.', insert: '.'),
    (label: 'x', insert: 'x'),
    (label: 'y', insert: 'y'),
    (label: 't', insert: 't'),
    (label: 'n', insert: 'n'),
    (label: '+', insert: '+'),
    (label: ',', insert: ','),
    (label: '→', insert: '→'),
    (label: '∞', insert: '∞'),
    (label: 'π', insert: 'π'),
    (label: '√', insert: '√'),
    (label: '^', insert: '^'),
    (label: '(', insert: '('),
    (label: ')', insert: ')'),
    (label: '=', insert: '='),
  ];

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final style = TextStyle(
      fontSize: fontSize * 0.82,
      fontWeight: FontWeight.w500,
      color: theme.textTheme.bodyLarge?.color,
    );
    return Wrap(
      spacing: 4,
      runSpacing: 4,
      children: [
        for (final key in _keys)
          _PaletteKey(
            label: key.label,
            style: style,
            onTap: () => onAction(() => controller.insertText(key.insert)),
          ),
        _PaletteKey(
          label: '∫',
          style: style,
          onTap: () => onAction(() => controller.insertBigOp('integral')),
        ),
        _PaletteKey(
          label: 'Σ',
          style: style,
          onTap: () => onAction(() => controller.insertBigOp('sum')),
        ),
        _PaletteKey(
          label: 'lim',
          style: style,
          onTap: () => onAction(() => controller.insertBigOp('limit')),
        ),
        _PaletteKey(
          label: '←',
          style: style,
          onTap: () => onAction(controller.moveLeft),
        ),
        _PaletteKey(
          label: '→',
          style: style,
          onTap: () => onAction(controller.moveRight),
        ),
        _PaletteKey(
          label: '⌫',
          style: style,
          onTap: () => onAction(controller.backspace),
        ),
      ],
    );
  }
}

class _PaletteKey extends StatelessWidget {
  const _PaletteKey({
    required this.label,
    required this.style,
    required this.onTap,
  });

  final String label;
  final TextStyle style;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    return InkWell(
      onTap: onTap,
      borderRadius: BorderRadius.circular(8),
      child: Container(
        constraints: const BoxConstraints(minWidth: 48, minHeight: 48),
        padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
        decoration: BoxDecoration(
          borderRadius: BorderRadius.circular(8),
          border: Border.all(color: Theme.of(context).dividerColor),
        ),
        child: Center(
          widthFactor: 1,
          heightFactor: 1,
          child: Text(label, style: style),
        ),
      ),
    );
  }
}

class _SlotWidget extends StatelessWidget {
  const _SlotWidget({
    required this.slot,
    required this.controller,
    required this.fontSize,
    required this.focused,
    required this.onFocus,
  });

  final MathSlot slot;
  final MathEditorController controller;
  final double fontSize;

  /// Whether the editor owns focus; the blinking caret is only painted then.
  final bool focused;

  /// Called after a tap moves the caret so the keyboard keeps its focus.
  final VoidCallback onFocus;

  @override
  Widget build(BuildContext context) {
    final isFocusedSlot = identical(controller.cursor.slot, slot);
    final accent = Theme.of(context).colorScheme.primary;

    if (slot.isEmpty) {
      return GestureDetector(
        excludeFromSemantics: true,
        onTap: () {
          controller.setCursor(slot, 0);
          onFocus();
        },
        child: Container(
          width: fontSize * 0.75,
          height: fontSize * 1.1,
          alignment: Alignment.center,
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(4),
            border: Border.all(
              color: isFocusedSlot ? accent : Theme.of(context).dividerColor,
            ),
          ),
          child: isFocusedSlot && focused
              ? _Caret(height: fontSize * 0.9, color: accent)
              : null,
        ),
      );
    }

    final items = <Widget>[];
    for (var i = 0; i <= slot.children.length; i++) {
      if (focused && isFocusedSlot && controller.cursor.index == i) {
        items.add(
          _Caret(
            key: ValueKey(
              'math-editor-caret-${identityHashCode(controller.cursor.slot)}-${controller.cursor.index}',
            ),
            height: fontSize * 1.1,
            color: accent,
          ),
        );
      }
      if (i < slot.children.length) {
        final node = slot.children[i];
        items.add(
          GestureDetector(
            excludeFromSemantics: true,
            onTap: () {
              controller.setCursor(slot, i + 1);
              onFocus();
            },
            child: _buildNode(context, node),
          ),
        );
      }
    }

    return Row(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.center,
      children: items,
    );
  }

  Widget _buildNode(BuildContext context, EditNode node) {
    final textColor = Theme.of(context).textTheme.bodyLarge?.color;
    return switch (node) {
      GlyphNode(:final text) => Text(
        text,
        style: TextStyle(
          fontSize: fontSize,
          fontStyle: RegExp(r'^[a-zA-Z]$').hasMatch(text)
              ? FontStyle.italic
              : FontStyle.normal,
          color: textColor,
        ),
      ),
      OperatorNode(:final name) => Padding(
        padding: const EdgeInsets.symmetric(horizontal: 2),
        child: Text(
          name,
          style: TextStyle(
            fontSize: fontSize,
            fontWeight: FontWeight.w500,
            color: textColor,
          ),
        ),
      ),
      FracNode(:final numerator, :final denominator) => Padding(
        padding: const EdgeInsets.symmetric(horizontal: 4),
        child: IntrinsicWidth(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              _SlotWidget(
                slot: numerator,
                controller: controller,
                focused: focused,
                onFocus: onFocus,
                fontSize: fontSize * 0.82,
              ),
              Container(
                height: 1.4,
                margin: const EdgeInsets.symmetric(vertical: 2),
                color: textColor,
              ),
              _SlotWidget(
                slot: denominator,
                controller: controller,
                focused: focused,
                onFocus: onFocus,
                fontSize: fontSize * 0.82,
              ),
            ],
          ),
        ),
      ),
      PowerNode(:final exponent) => Transform.translate(
        offset: Offset(0, -fontSize * 0.35),
        child: _SlotWidget(
          slot: exponent,
          controller: controller,
          focused: focused,
          onFocus: onFocus,
          fontSize: fontSize * 0.7,
        ),
      ),
      RootNode(:final radicand, :final index) => Row(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.center,
        children: [
          if (index != null)
            Transform.translate(
              offset: Offset(0, -fontSize * 0.4),
              child: _SlotWidget(
                slot: index,
                controller: controller,
                focused: focused,
                onFocus: onFocus,
                fontSize: fontSize * 0.55,
              ),
            ),
          Text(
            '√',
            style: TextStyle(fontSize: fontSize * 1.15, color: textColor),
          ),
          Container(
            padding: const EdgeInsets.only(top: 2, left: 2, right: 2),
            decoration: BoxDecoration(
              border: Border(
                top: BorderSide(
                  color: textColor ?? OdeColors.light.text,
                  width: 1.3,
                ),
              ),
            ),
            child: _SlotWidget(
              slot: radicand,
              controller: controller,
              focused: focused,
              onFocus: onFocus,
              fontSize: fontSize * 0.92,
            ),
          ),
        ],
      ),
      BigOpNode(
        :final op,
        :final lower,
        :final upper,
        :final body,
        :final diffVar,
      ) =>
        Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            Column(
              mainAxisSize: MainAxisSize.min,
              children: [
                if (upper != null)
                  _SlotWidget(
                    slot: upper,
                    controller: controller,
                    focused: focused,
                    onFocus: onFocus,
                    fontSize: fontSize * 0.6,
                  ),
                Text(
                  op == 'integral' ? '∫' : (op == 'sum' ? '∑' : 'lim'),
                  style: TextStyle(fontSize: fontSize * 1.3, color: textColor),
                ),
                if (lower != null)
                  _SlotWidget(
                    slot: lower,
                    controller: controller,
                    focused: focused,
                    onFocus: onFocus,
                    fontSize: fontSize * 0.6,
                  ),
              ],
            ),
            const SizedBox(width: 4),
            _SlotWidget(
              slot: body,
              controller: controller,
              focused: focused,
              onFocus: onFocus,
              fontSize: fontSize,
            ),
            if (op == 'integral' && diffVar != null) ...[
              const SizedBox(width: 4),
              Text(
                'd',
                style: TextStyle(
                  fontSize: fontSize,
                  fontStyle: FontStyle.italic,
                  color: textColor,
                ),
              ),
              _SlotWidget(
                slot: diffVar,
                controller: controller,
                focused: focused,
                onFocus: onFocus,
                fontSize: fontSize,
              ),
            ],
          ],
        ),
    };
  }
}

class _Caret extends StatefulWidget {
  const _Caret({super.key, required this.height, required this.color});

  final double height;
  final Color color;

  @override
  State<_Caret> createState() => _CaretState();
}

class _CaretState extends State<_Caret> {
  static const _period = Duration(milliseconds: 530);

  Timer? _timer;
  bool _visible = true;

  @override
  void initState() {
    super.initState();
    _timer = Timer.periodic(_period, (_) {
      if (mounted) setState(() => _visible = !_visible);
    });
  }

  @override
  void dispose() {
    _timer?.cancel();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Opacity(
      key: const ValueKey('math-editor-caret'),
      opacity: _visible ? 1 : 0,
      child: Container(
        width: 2,
        height: widget.height,
        margin: const EdgeInsets.symmetric(horizontal: 1),
        color: widget.color,
      ),
    );
  }
}
