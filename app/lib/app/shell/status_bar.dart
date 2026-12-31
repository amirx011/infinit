part of '../../main.dart';

/// One progress-and-cancel bar for every workbench.
///
/// The solves already run on background isolates; this only makes the wait
/// visible and stoppable in one place, so no page invents its own spinner.
class SolveStatusBar extends StatelessWidget {
  const SolveStatusBar({super.key, required this.l10n, this.running});

  final L10n l10n;

  /// Defaults to the engine's counter; a test can pass its own notifier.
  final ValueListenable<int>? running;

  @override
  Widget build(BuildContext context) {
    return ValueListenableBuilder<int>(
      valueListenable: running ?? NativeEngine.running,
      builder: (context, count, _) {
        if (count <= 0) return const SizedBox.shrink();
        final c = context.colors;
        return Center(
          child: Semantics(
            liveRegion: true,
            label: l10n.t(I18nKeys.ui_solving),
            child: Material(
              elevation: 6,
              borderRadius: BorderRadius.circular(OdeRadius.pill),
              color: c.card,
              child: Container(
                padding: const EdgeInsetsDirectional.only(
                  start: 16,
                  end: 4,
                  top: 4,
                  bottom: 4,
                ),
                decoration: BoxDecoration(
                  borderRadius: BorderRadius.circular(OdeRadius.pill),
                  border: Border.all(color: c.line),
                ),
                child: Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    SizedBox(
                      width: 17,
                      height: 17,
                      child: CircularProgressIndicator(
                        strokeWidth: 2,
                        color: c.accent,
                      ),
                    ),
                    const SizedBox(width: OdeSpace.md),
                    Flexible(
                      child: Text(
                        l10n.t(I18nKeys.ui_solving),
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.text,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                    ),
                    const SizedBox(width: OdeSpace.xs),
                    TextButton(
                      onPressed: NativeEngine.cancelAll,
                      child: Text(l10n.t(I18nKeys.ui_cancel)),
                    ),
                  ],
                ),
              ),
            ),
          ),
        );
      },
    );
  }
}
