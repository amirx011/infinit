import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../i18n/l10n.dart';
import '../ui/breakpoints.dart';
import '../ui/design.dart';
import '../ui/theme.dart';
import '../widgets/widgets.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// The workbench body: the problem first, the answer below it.
///
/// Below [OdeBreakpoints.workbenchSplit] the input and answer stack in one
/// reading order. At that width and above they split 52/48 with a hairline
/// divider so the problem and worked answer sit beside a pinned, full-height
/// graph pane. When the parent gives bounded height (the shell does on wide
/// desktops) each pane owns its vertical scroll and the chart stretches to the
/// pane like a graphing canvas, so scrolling a long derivation keeps the graph
/// in view. The name is kept so the twenty workbench pages do not churn.
class TwoPaneWorkbench extends StatefulWidget {
  const TwoPaneWorkbench({
    super.key,
    required this.input,
    required this.result,
    this.plot,
    this.onSolve,
    this.onFocusInput,
    this.onClear,
  });

  final Widget input;
  final Widget result;

  /// The graph of the solved problem. On a wide monitor it docks beside the
  /// input and answer instead of being hidden behind a tab. Before a graph
  /// exists the same right slot holds a stable placeholder, so the result
  /// never jumps from one pane to the other when the plot arrives.
  final Widget? plot;

  /// Ctrl/Cmd+Enter.
  final VoidCallback? onSolve;

  /// Ctrl/Cmd+E and Ctrl/Cmd+L.
  final VoidCallback? onFocusInput;

  /// Ctrl/Cmd+Shift+Backspace. The page decides what clearing means.
  final VoidCallback? onClear;

  @override
  State<TwoPaneWorkbench> createState() => _TwoPaneWorkbenchState();
}

class _TwoPaneWorkbenchState extends State<TwoPaneWorkbench> {
  static const int _inputFlex = 52;
  static const int _plotFlex = 48;

  final _leftScroll = ScrollController();
  final _rightScroll = ScrollController();

  @override
  void dispose() {
    _leftScroll.dispose();
    _rightScroll.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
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
      child: Focus(
        autofocus: false,
        child: LayoutBuilder(
          builder: (context, constraints) {
            final split = OdeBreakpoints.workbenchSplits(
              constraints.maxWidth,
            );
            if (!split) {
              return ResultPlotPaneScope(
                docked: false,
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    widget.input,
                    const SizedBox(height: OdeSpace.xxl),
                    widget.result,
                  ],
                ),
              );
            }
            final c = context.colors;
            // The result is always docked in the left pane on wide layouts;
            // the right pane is always the plot slot (real plot or placeholder).
            final pane = ResultPlotPaneScope(
              docked: true,
              child: widget.result,
            );
            final rightPane = widget.plot ?? const _PlotPlaceholder();
            if (!constraints.hasBoundedHeight) {
              // Embedded inside an outer scroll view (standalone tests, etc.):
              // keep the split geometry without owning the scroll controllers.
              return Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Expanded(
                    flex: _inputFlex,
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        widget.input,
                        const SizedBox(height: OdeSpace.xxl),
                        pane,
                      ],
                    ),
                  ),
                  Container(
                    key: const ValueKey('two-pane-divider'),
                    width: 1,
                    color: c.line,
                  ),
                  Expanded(
                    flex: _plotFlex,
                    child: Padding(
                      padding: const EdgeInsetsDirectional.only(start: 20),
                      child: PlotPaneScope(child: rightPane),
                    ),
                  ),
                ],
              );
            }
            // Give the plot a tall fixed slot inside its own scroll view. The
            // same box wraps the placeholder, so solving swaps content without
            // moving the divider or resizing the graph pane.
            final slotHeight = math.max(
              320.0,
              constraints.maxHeight - OdeSpace.xxl,
            );
            return Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Expanded(
                  flex: _inputFlex,
                  child: Scrollbar(
                    controller: _leftScroll,
                    child: SingleChildScrollView(
                      key: const ValueKey('two-pane-left-scroll'),
                      controller: _leftScroll,
                      padding: const EdgeInsetsDirectional.only(
                        bottom: OdeSpace.giant,
                      ),
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.stretch,
                        children: [
                          widget.input,
                          const SizedBox(height: OdeSpace.xxl),
                          pane,
                        ],
                      ),
                    ),
                  ),
                ),
                Container(
                  key: const ValueKey('two-pane-divider'),
                  width: 1,
                  color: c.line,
                ),
                Expanded(
                  flex: _plotFlex,
                  child: Padding(
                    padding: const EdgeInsetsDirectional.only(start: 20),
                    child: Scrollbar(
                      controller: _rightScroll,
                      child: SingleChildScrollView(
                        key: const ValueKey('two-pane-right-scroll'),
                        controller: _rightScroll,
                        padding: EdgeInsets.zero,
                        child: SizedBox(
                          width: double.infinity,
                          height: slotHeight,
                          child: PlotPaneScope(child: rightPane),
                        ),
                      ),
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
}

/// Stable pre-solve placeholder for the right-hand plot slot.
///
/// It mirrors the solved chart card (header bar, tall canvas, caption) so the
/// pane already looks like the graph workspace before the first solve and the
/// swap to a real plot keeps the same geometry.
class _PlotPlaceholder extends StatelessWidget {
  const _PlotPlaceholder();

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l10n = L10n.of(context);
    final text = Theme.of(context).textTheme;
    final grid = Container(
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: c.line),
      ),
      clipBehavior: Clip.antiAlias,
      child: CustomPaint(
        key: const ValueKey('two-pane-plot-placeholder-grid'),
        painter: _PlotPlaceholderPainter(colors: c),
        child: Center(
          child: Container(
            width: 48,
            height: 48,
            decoration: BoxDecoration(
              color: c.accentSoft,
              borderRadius: BorderRadius.circular(OdeRadius.md),
              border: Border.all(color: c.accent.withValues(alpha: 0.24)),
            ),
            child: Icon(
              Icons.show_chart_rounded,
              color: c.accent,
              size: 26,
            ),
          ),
        ),
      ),
    );
    return LayoutBuilder(
      builder: (context, constraints) {
        final fills = constraints.hasBoundedHeight;
        return Container(
          key: const ValueKey('two-pane-plot-placeholder'),
          padding: const EdgeInsets.all(18),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(22),
            border: Border.all(color: c.line),
          ),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                children: [
                  Container(
                    width: 3,
                    height: 17,
                    decoration: BoxDecoration(
                      color: c.accent,
                      borderRadius: BorderRadius.circular(4),
                    ),
                  ),
                  const SizedBox(width: 9),
                  Expanded(
                    child: Text(
                      l10n.t(I18nKeys.ui_plot_preview_title),
                      style: text.titleMedium?.copyWith(
                        fontSize: OdeType.body,
                      ),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              if (fills) Expanded(child: grid) else SizedBox(height: 260, child: grid),
              const SizedBox(height: 12),
              Text(
                l10n.t(I18nKeys.ui_plot_preview_body),
                textAlign: TextAlign.center,
                style: text.bodySmall?.copyWith(color: c.muted, height: 1.45),
              ),
            ],
          ),
        );
      },
    );
  }
}

class _PlotPlaceholderPainter extends CustomPainter {
  const _PlotPlaceholderPainter({required this.colors});

  final OdeColors colors;

  @override
  void paint(Canvas canvas, Size size) {
    if (size.isEmpty) return;
    final rect = Offset.zero & size;
    final grid = Paint()
      ..color = colors.line.withValues(alpha: 0.38)
      ..strokeWidth = 1;
    final major = Paint()
      ..color = colors.line.withValues(alpha: 0.75)
      ..strokeWidth = 1;
    for (var i = 1; i < 8; i++) {
      final x = rect.width * i / 8;
      canvas.drawLine(Offset(x, 0), Offset(x, rect.height), i % 4 == 0 ? major : grid);
    }
    for (var i = 1; i < 5; i++) {
      final y = rect.height * i / 5;
      canvas.drawLine(Offset(0, y), Offset(rect.width, y), i == 2 || i == 4 ? major : grid);
    }
    // A pair of gentle sample curves, clipped inside the grid panel.
    canvas.save();
    canvas.clipRect(rect);
    final accent = Paint()
      ..color = colors.accent.withValues(alpha: 0.50)
      ..style = PaintingStyle.stroke
      ..strokeWidth = 2
      ..strokeCap = StrokeCap.round
      ..isAntiAlias = true;
    final curve = Path()
      ..moveTo(-8, rect.height * 0.72)
      ..cubicTo(
        rect.width * 0.24,
        rect.height * 0.18,
        rect.width * 0.42,
        rect.height * 0.86,
        rect.width * 0.64,
        rect.height * 0.46,
      )
      ..cubicTo(
        rect.width * 0.80,
        rect.height * 0.22,
        rect.width * 0.92,
        rect.height * 0.38,
        rect.width + 8,
        rect.height * 0.28,
      );
    canvas.drawPath(curve, accent);
    final alt = Paint()
      ..color = colors.accentAlt.withValues(alpha: 0.42)
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1.6
      ..strokeCap = StrokeCap.round;
    final second = Path()
      ..moveTo(-8, rect.height * 0.38)
      ..cubicTo(
        rect.width * 0.3,
        rect.height * 0.62,
        rect.width * 0.56,
        rect.height * 0.30,
        rect.width + 8,
        rect.height * 0.66,
      );
    canvas.drawPath(second, alt);
    canvas.restore();
  }

  @override
  bool shouldRepaint(covariant _PlotPlaceholderPainter oldDelegate) =>
      oldDelegate.colors != colors;
}
