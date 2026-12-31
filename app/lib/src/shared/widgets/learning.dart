part of 'widgets.dart';

class ExampleChip extends StatelessWidget {
  const ExampleChip({super.key, required this.label, required this.onTap});

  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return ActionChip(
      label: Text(label),
      onPressed: onTap,
      side: BorderSide(color: c.line),
      backgroundColor: c.cardAlt,
      padding: const EdgeInsets.symmetric(horizontal: 4),
    );
  }
}

/// One row in [ExampleList].
class ExampleEntry {
  const ExampleEntry(this.label, this.onPick);

  final String label;
  final VoidCallback onPick;
}

/// The examples of a module behind one collapsed header.
///
/// A module can carry six examples; as chips they wrap into three lines and
/// push the primary button down. Closed, this is one row. The example rows are
/// removed from the tree while closed, so nothing inside them can be tapped or
/// focused until the header is opened. Picking a row fills the form and runs
/// it, which is the contract the chip wrap had.
class ExampleList extends StatefulWidget {
  const ExampleList({super.key, required this.label, required this.entries});

  final String label;
  final List<ExampleEntry> entries;

  @override
  State<ExampleList> createState() => _ExampleListState();
}

class _ExampleListState extends State<ExampleList> {
  bool _open = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final motion = OdeMotion.of(context, const Duration(milliseconds: 200));
    final entries = widget.entries;
    if (entries.isEmpty) return const SizedBox.shrink();
    return Container(
      clipBehavior: Clip.antiAlias,
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line),
      ),
      child: Column(
        children: [
          Material(
            color: Colors.transparent,
            child: InkWell(
              key: const ValueKey('examples-toggle'),
              onTap: () => setState(() => _open = !_open),
              child: Semantics(
                button: true,
                expanded: _open,
                child: Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(
                    OdeSpace.lg,
                    12,
                    OdeSpace.md,
                    12,
                  ),
                  child: Row(
                    children: [
                      Icon(
                        Icons.lightbulb_outline_rounded,
                        size: 16,
                        color: c.accent,
                      ),
                      const SizedBox(width: 8),
                      Expanded(
                        child: Text(
                          widget.label,
                          style: Theme.of(context).textTheme.titleMedium
                              ?.copyWith(fontSize: OdeType.title),
                        ),
                      ),
                      Text(
                        '${entries.length}',
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.muted,
                          fontSize: OdeType.caption,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      const SizedBox(width: 6),
                      AnimatedRotation(
                        turns: _open ? 0.5 : 0,
                        duration: motion,
                        curve: Curves.easeOutCubic,
                        child: Icon(
                          Icons.expand_more_rounded,
                          size: 20,
                          color: c.muted,
                        ),
                      ),
                    ],
                  ),
                ),
              ),
            ),
          ),
          AnimatedSize(
            duration: motion,
            curve: Curves.easeOutCubic,
            alignment: Alignment.topCenter,
            child: _open
                ? Column(
                    children: [
                      for (var i = 0; i < entries.length; i++) ...[
                        Divider(
                          color: c.line,
                          height: 1,
                          indent: 16,
                          endIndent: 16,
                        ),
                        Material(
                          color: Colors.transparent,
                          child: InkWell(
                            onTap: entries[i].onPick,
                            child: Padding(
                              padding: const EdgeInsetsDirectional.fromSTEB(
                                OdeSpace.lg,
                                11,
                                OdeSpace.md,
                                11,
                              ),
                              child: Row(
                                children: [
                                  Expanded(
                                    child: FittedBox(
                                      fit: BoxFit.scaleDown,
                                      alignment:
                                          AlignmentDirectional.centerStart,
                                      child: Text(
                                        entries[i].label,
                                        textDirection: TextDirection.ltr,
                                        style: Theme.of(context)
                                            .textTheme
                                            .bodyMedium
                                            ?.copyWith(
                                              fontFamily: 'monospace',
                                              fontSize: OdeType.body,
                                            ),
                                      ),
                                    ),
                                  ),
                                  const SizedBox(width: 10),
                                  Icon(
                                    Icons.arrow_forward_rounded,
                                    size: 17,
                                    color: c.muted,
                                  ),
                                ],
                              ),
                            ),
                          ),
                        ),
                      ],
                    ],
                  )
                : const SizedBox(width: double.infinity),
          ),
        ],
      ),
    );
  }
}

/// Scrolls the nearest scrollable so the widget identified by [key] starts at
/// the top of the viewport. Unlike [Scrollable.ensureVisible], this works even
/// when the target is taller than the viewport (the result column usually is).
void revealWidget(GlobalKey key) {
  WidgetsBinding.instance.addPostFrameCallback((_) {
    WidgetsBinding.instance.addPostFrameCallback((_) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        final ctx = key.currentContext;
        if (ctx == null) return;
        final box = ctx.findRenderObject();
        if (box is! RenderBox) return;
        final viewport = RenderAbstractViewport.of(box);
        final offset = viewport.getOffsetToReveal(box, 0.0).offset;
        final scrollable = Scrollable.maybeOf(ctx);
        if (scrollable == null || !scrollable.mounted) return;
        final position = scrollable.position;
        position.animateTo(
          offset.clamp(position.minScrollExtent, position.maxScrollExtent),
          duration: OdeMotion.of(ctx, const Duration(milliseconds: 220)),
          curve: Curves.easeOutCubic,
        );
      });
    });
  });
}
