import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../ui/design.dart';

/// The workbench body: the problem first, the answer below it.
///
/// Wide windows used to split this into two scrollable panes with a draggable
/// divider.  On a desktop that hid the plot under a narrow column and made the
/// reader scroll two places to follow one solution; stacking keeps the input,
/// the answer and the graph in one reading order at every width.  The name is
/// kept so the twenty workbench pages do not churn.
class TwoPaneWorkbench extends StatelessWidget {
  const TwoPaneWorkbench({
    super.key,
    required this.input,
    required this.result,
    this.onSolve,
    this.onFocusInput,
    this.onClear,
  });

  final Widget input;
  final Widget result;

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
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            input,
            const SizedBox(height: OdeSpace.xxl),
            result,
          ],
        ),
      ),
    );
  }
}
