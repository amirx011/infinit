import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../i18n/l10n.dart';
import '../ui/breakpoints.dart';
import '../ui/design.dart';
import '../ui/theme.dart';
import '../widgets/widgets.dart';

/// The workbench body: the problem first, the answer below it.
///
/// Below 1360 dp the input and the answer stack in one reading order. At
/// 1360 dp and above they split 58/42 with a hairline divider so a wide
/// monitor shows the problem and the worked answer beside a pinned plot slot.
/// When the parent gives bounded height (the shell does on wide desktops) each
/// pane owns its vertical scroll, so scrolling a long derivation keeps the
/// graph in view. The name is kept so the twenty workbench pages do not churn.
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
            final split = constraints.maxWidth >= OdeBreakpoints.expanded;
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
                    flex: 58,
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
                    flex: 42,
                    child: Padding(
                      padding: const EdgeInsetsDirectional.only(start: 20),
                      child: rightPane,
                    ),
                  ),
                ],
              );
            }
            return Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Expanded(
                  flex: 58,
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
                  flex: 42,
                  child: Scrollbar(
                    controller: _rightScroll,
                    child: SingleChildScrollView(
                      key: const ValueKey('two-pane-right-scroll'),
                      controller: _rightScroll,
                      padding: const EdgeInsetsDirectional.fromSTEB(
                        20,
                        0,
                        0,
                        OdeSpace.giant,
                      ),
                      child: rightPane,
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
class _PlotPlaceholder extends StatelessWidget {
  const _PlotPlaceholder();

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l10n = L10n.of(context);
    final text = Theme.of(context).textTheme;
    return Container(
      key: const ValueKey('two-pane-plot-placeholder'),
      constraints: const BoxConstraints(minHeight: 320),
      alignment: Alignment.center,
      padding: const EdgeInsets.all(OdeSpace.xxl),
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line),
      ),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          Container(
            width: 56,
            height: 56,
            decoration: BoxDecoration(
              color: c.accentSoft,
              borderRadius: BorderRadius.circular(OdeRadius.md),
              border: Border.all(color: c.accent.withValues(alpha: 0.24)),
            ),
            child: Icon(Icons.show_chart_rounded, color: c.accent, size: 28),
          ),
          const SizedBox(height: OdeSpace.lg),
          Text(
            l10n.t('ui.plot_preview_title'),
            textAlign: TextAlign.center,
            style: text.titleSmall?.copyWith(fontWeight: FontWeight.w700),
          ),
          const SizedBox(height: OdeSpace.sm),
          Text(
            l10n.t('ui.plot_preview_body'),
            textAlign: TextAlign.center,
            style: text.bodySmall?.copyWith(color: c.muted, height: 1.45),
          ),
        ],
      ),
    );
  }
}
