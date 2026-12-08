import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../design.dart';
import '../theme.dart';

/// Input on one side, answer on the other, on a wide window.
///
/// Narrow windows keep the single column this app has always shown; the split
/// only appears where both panes can stay readable (>= [breakpoint]). The
/// shell caps its content at 1120 dp with 24 dp of padding, so 940 is the
/// first width at which a real desktop window shows both panes. The
/// divider is a real control: drag it, or focus it and use the arrow keys.
class TwoPaneWorkbench extends StatefulWidget {
  const TwoPaneWorkbench({
    super.key,
    required this.input,
    required this.result,
    this.breakpoint = 940,
    this.storageKey = 'workbench',
    required this.dividerLabel,
    this.onSolve,
    this.onFocusInput,
    this.onClear,
  });

  final Widget input;
  final Widget result;
  final double breakpoint;

  /// Keeps each workbench's divider position to itself for this session.
  final String storageKey;

  /// The divider's screen-reader name, supplied in the reader's language.
  final String dividerLabel;

  /// Ctrl/Cmd+Enter.
  final VoidCallback? onSolve;

  /// Ctrl/Cmd+E.
  final VoidCallback? onFocusInput;

  /// Ctrl/Cmd+Shift+Backspace. The page decides what clearing means.
  final VoidCallback? onClear;

  @override
  State<TwoPaneWorkbench> createState() => _TwoPaneWorkbenchState();
}

class _TwoPaneWorkbenchState extends State<TwoPaneWorkbench> {
  /// One position per workbench, kept for the session so switching modules and
  /// coming back feels like the same desk.
  static final Map<String, double> _splits = {};

  late double _split = _splits[widget.storageKey] ?? 0.44;

  @override
  void didUpdateWidget(covariant TwoPaneWorkbench oldWidget) {
    super.didUpdateWidget(oldWidget);
    // Switching modules reuses the shell widget; the divider must follow the
    // new workbench's stored position rather than keeping the old one.
    if (oldWidget.storageKey != widget.storageKey) {
      setState(() => _split = _splits[widget.storageKey] ?? 0.44);
    }
  }

  void _setSplit(double value) {
    final next = value.clamp(0.26, 0.64);
    if (next == _split) return;
    setState(() => _split = next);
    _splits[widget.storageKey] = next;
  }

  @override
  Widget build(BuildContext context) {
    final content = LayoutBuilder(
      builder: (context, constraints) {
        // Very short windows keep one column: two panes would each get less
        // than a card of height, and scrolling two narrow strips is worse than
        // scrolling one page.
        final short = MediaQuery.sizeOf(context).height < 640;
        if (constraints.maxWidth < widget.breakpoint || short) {
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              widget.input,
              const SizedBox(height: OdeSpace.lg),
              widget.result,
            ],
          );
        }
        // The page sits inside the shell's scroll view, so a split pane needs
        // its own bounded height; otherwise both columns would be unbounded.
        final height = math.max(420.0, MediaQuery.sizeOf(context).height - 190);
        final left = (constraints.maxWidth * _split)
            .clamp(320.0, math.max(320.0, constraints.maxWidth - 360))
            .toDouble();
        // Row lays its children out from the start edge, so in RTL the first
        // pane sits on the right and a rightward drag must shrink it.
        final direction = Directionality.of(context) == TextDirection.rtl
            ? -1.0
            : 1.0;
        return SizedBox(
          height: height,
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              SizedBox(
                width: left,
                child: _Pane(child: widget.input),
              ),
              _Divider(
                label: widget.dividerLabel,
                onDrag: (dx) =>
                    _setSplit(_split + direction * dx / constraints.maxWidth),
                onStep: (delta) => _setSplit(
                  _split + direction * delta / constraints.maxWidth,
                ),
              ),
              Expanded(child: _Pane(child: widget.result)),
            ],
          ),
        );
      },
    );

    final shortcuts = <ShortcutActivator, VoidCallback>{
      const SingleActivator(LogicalKeyboardKey.enter, control: true):
          widget.onSolve ?? () {},
      const SingleActivator(LogicalKeyboardKey.enter, meta: true):
          widget.onSolve ?? () {},
      const SingleActivator(LogicalKeyboardKey.keyE, control: true):
          widget.onFocusInput ?? () {},
      const SingleActivator(LogicalKeyboardKey.keyE, meta: true):
          widget.onFocusInput ?? () {},
      // Ctrl/Cmd+L is the conventional "focus the address/input" key; Ctrl+E
      // stays as the alias this app has always documented.
      const SingleActivator(LogicalKeyboardKey.keyL, control: true):
          widget.onFocusInput ?? () {},
      const SingleActivator(LogicalKeyboardKey.keyL, meta: true):
          widget.onFocusInput ?? () {},
      // Binding a no-op would swallow the conventional clear shortcut even on
      // pages that have nothing to clear.
      if (widget.onClear != null) ...{
        const SingleActivator(
          LogicalKeyboardKey.backspace,
          control: true,
          shift: true,
        ): widget.onClear!,
        const SingleActivator(
          LogicalKeyboardKey.backspace,
          meta: true,
          shift: true,
        ): widget.onClear!,
      },
    };
    return CallbackShortcuts(
      bindings: shortcuts,
      child: Focus(autofocus: false, child: content),
    );
  }
}

class _Pane extends StatefulWidget {
  const _Pane({required this.child});

  final Widget child;

  @override
  State<_Pane> createState() => _PaneState();
}

class _PaneState extends State<_Pane> {
  /// Each pane owns its controller.  Leaving primary: null made both panes
  /// attach to the shell's PrimaryScrollController and assert on mobile.
  final ScrollController _controller = ScrollController();

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scrollbar(
      controller: _controller,
      child: SingleChildScrollView(
        controller: _controller,
        padding: const EdgeInsets.only(bottom: OdeSpace.xxl),
        child: widget.child,
      ),
    );
  }
}

/// The draggable splitter. A 12 dp hit area, a 1 dp visible line, and arrow
/// keys for readers who do not use a mouse.
class _Divider extends StatefulWidget {
  const _Divider({
    required this.label,
    required this.onDrag,
    required this.onStep,
  });

  final String label;
  final ValueChanged<double> onDrag;
  final ValueChanged<double> onStep;

  @override
  State<_Divider> createState() => _DividerState();
}

class _DividerState extends State<_Divider> {
  bool _focused = false;
  final FocusNode _node = FocusNode(debugLabel: 'two-pane-divider');

  @override
  void dispose() {
    _node.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      key: const ValueKey('two-pane-divider'),
      label: widget.label,
      onIncrease: () => widget.onStep(24),
      onDecrease: () => widget.onStep(-24),
      child: Focus(
        focusNode: _node,
        onFocusChange: (value) => setState(() => _focused = value),
        onKeyEvent: (node, event) {
          if (event is! KeyDownEvent) return KeyEventResult.ignored;
          if (event.logicalKey == LogicalKeyboardKey.arrowLeft) {
            widget.onStep(-24);
            return KeyEventResult.handled;
          }
          if (event.logicalKey == LogicalKeyboardKey.arrowRight) {
            widget.onStep(24);
            return KeyEventResult.handled;
          }
          return KeyEventResult.ignored;
        },
        child: MouseRegion(
          cursor: SystemMouseCursors.resizeColumn,
          child: GestureDetector(
            behavior: HitTestBehavior.opaque,
            onTapDown: (_) => _node.requestFocus(),
            onHorizontalDragStart: (_) => _node.requestFocus(),
            onHorizontalDragUpdate: (details) =>
                widget.onDrag(details.delta.dx),
            child: SizedBox(
              width: 12,
              child: Center(
                child: Container(
                  width: _focused ? 3 : 1,
                  decoration: BoxDecoration(
                    color: _focused ? c.accent : c.line,
                    borderRadius: BorderRadius.circular(2),
                  ),
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }
}
