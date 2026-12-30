import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../ui/breakpoints.dart';
import '../ui/design.dart';
import '../ui/theme.dart';
import '../widgets/widgets.dart';

/// The workbench body: the problem first, the answer below it.
///
/// Below 1360 dp the input and the answer stack in one reading order. At
/// 1360 dp and above they split 58/42 with a hairline divider so a wide
/// monitor shows the problem and the worked answer side by side. The name is
/// kept so the twenty workbench pages do not churn.
class TwoPaneWorkbench extends StatelessWidget {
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
  /// input and answer instead of being hidden behind a tab.
  final Widget? plot;

  /// Ctrl/Cmd+Enter.
  final VoidCallback? onSolve;

  /// Ctrl/Cmd+E and Ctrl/Cmd+L.
  final VoidCallback? onFocusInput;

  /// Ctrl/Cmd+Shift+Backspace. The page decides what clearing means.
  final VoidCallback? onClear;

  @override
  Widget build(BuildContext context) {
    final shortcuts = <ShortcutActivator, VoidCallback>{
      const SingleActivator(LogicalKeyboardKey.enter, control: true):
          onSolve ?? () {},
      const SingleActivator(LogicalKeyboardKey.enter, meta: true):
          onSolve ?? () {},
      const SingleActivator(LogicalKeyboardKey.keyE, control: true):
          onFocusInput ?? () {},
      const SingleActivator(LogicalKeyboardKey.keyE, meta: true):
          onFocusInput ?? () {},
      // Ctrl/Cmd+L is the conventional "focus the address/input" key; Ctrl+E
      // stays as the alias this app has always documented.
      const SingleActivator(LogicalKeyboardKey.keyL, control: true):
          onFocusInput ?? () {},
      const SingleActivator(LogicalKeyboardKey.keyL, meta: true):
          onFocusInput ?? () {},
      // Binding a no-op would swallow the conventional clear shortcut even on
      // pages that have nothing to clear.
      if (onClear != null) ...{
        const SingleActivator(
          LogicalKeyboardKey.backspace,
          control: true,
          shift: true,
        ): onClear!,
        const SingleActivator(
          LogicalKeyboardKey.backspace,
          meta: true,
          shift: true,
        ): onClear!,
      },
    };
    return CallbackShortcuts(
      bindings: shortcuts,
      child: Focus(
        autofocus: false,
        child: LayoutBuilder(
          builder: (context, constraints) {
            final split = constraints.maxWidth >= OdeBreakpoints.expanded;
            final dockedPlot = split ? plot : null;
            if (!split) {
              return ResultPlotPaneScope(
                docked: false,
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    input,
                    const SizedBox(height: OdeSpace.xxl),
                    result,
                  ],
                ),
              );
            }
            final c = context.colors;
            final pane = ResultPlotPaneScope(docked: dockedPlot != null, child: result);
            if (dockedPlot != null) {
              return Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Expanded(
                    flex: 58,
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        input,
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
                      child: dockedPlot,
                    ),
                  ),
                ],
              );
            }
            return Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Expanded(flex: 58, child: input),
                Container(
                  key: const ValueKey('two-pane-divider'),
                  width: 1,
                  color: c.line,
                ),
                Expanded(
                  flex: 42,
                  child: Padding(
                    padding: const EdgeInsetsDirectional.only(start: 20),
                    child: pane,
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
