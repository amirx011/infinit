part of '../widgets.dart';

class LearningCard extends StatefulWidget {
  const LearningCard({
    super.key,
    required this.l10n,
    required this.title,
    required this.idea,
    this.points = const [],
    this.example,
    this.exampleCaption,
    this.pitfall,
    this.expandLabel,
    this.initiallyExpanded = false,
  });

  final L10n l10n;
  final String title;
  final String idea;
  final List<String> points;
  final ExView? example;
  final String? exampleCaption;
  final String? pitfall;
  final String? expandLabel;
  final bool initiallyExpanded;

  @override
  State<LearningCard> createState() => _LearningCardState();
}

class _LearningCardState extends State<LearningCard> {
  late bool _expanded = widget.initiallyExpanded;

  bool get _hasMore =>
      widget.points.isNotEmpty ||
      widget.example != null ||
      widget.pitfall != null;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final theme = Theme.of(context);
    // A quiet aside: the teaching note earns its colour from the icon and the
    // label, not from a tinted surface that competes with the workbench.
    return Container(
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.fromLTRB(16, 16, 16, 8),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 34,
                height: 34,
                decoration: BoxDecoration(
                  color: c.accentAlt.withValues(alpha: 0.14),
                  borderRadius: BorderRadius.circular(10),
                ),
                child: Icon(
                  Icons.school_outlined,
                  size: 19,
                  color: c.accentAlt,
                ),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      l.t('ui.study_note'),
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: 12,
                        fontWeight: FontWeight.w600,
                        color: c.accentAlt,
                      ),
                    ),
                    const SizedBox(height: 1),
                    MathText(
                      widget.title,
                      style: theme.textTheme.titleMedium?.copyWith(
                        fontSize: 14.5,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
          const SizedBox(height: 10),
          MathText(
            widget.idea,
            style: theme.textTheme.bodyMedium?.copyWith(height: 1.7),
          ),
          if (_hasMore) ...[
            AnimatedCrossFade(
              duration: OdeMotion.of(
                context,
                const Duration(milliseconds: 200),
              ),
              sizeCurve: Curves.easeOutCubic,
              crossFadeState: _expanded
                  ? CrossFadeState.showSecond
                  : CrossFadeState.showFirst,
              firstChild: const SizedBox(width: double.infinity, height: 0),
              secondChild: _detail(context),
            ),
            Align(
              alignment: AlignmentDirectional.centerStart,
              child: TextButton.icon(
                onPressed: () => setState(() => _expanded = !_expanded),
                style: TextButton.styleFrom(
                  foregroundColor: c.accentAlt,
                  padding: const EdgeInsets.symmetric(horizontal: 8),
                  minimumSize: const Size(0, 36),
                  textStyle: const TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: 12,
                    fontWeight: FontWeight.w600,
                  ),
                ),
                icon: Icon(
                  _expanded
                      ? Icons.expand_less_rounded
                      : Icons.expand_more_rounded,
                  size: 18,
                ),
                label: Text(
                  _expanded
                      ? l.t('ui.hide_the_detail')
                      : widget.expandLabel ?? l.t('ui.worked_example_pitfalls'),
                ),
              ),
            ),
          ] else
            const SizedBox(height: 8),
        ],
      ),
    );
  }

  Widget _detail(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final theme = Theme.of(context);
    return Padding(
      padding: const EdgeInsets.only(top: 4),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          if (widget.points.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final point in widget.points)
              Padding(
                padding: const EdgeInsets.only(bottom: 7),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Padding(
                      padding: const EdgeInsets.only(top: 8),
                      child: Container(
                        width: 5,
                        height: 5,
                        decoration: BoxDecoration(
                          color: c.accentAlt,
                          shape: BoxShape.circle,
                        ),
                      ),
                    ),
                    const SizedBox(width: 9),
                    Expanded(
                      child: MathText(
                        point,
                        style: theme.textTheme.bodySmall?.copyWith(
                          height: 1.65,
                          color: c.text.withValues(alpha: 0.86),
                        ),
                      ),
                    ),
                  ],
                ),
              ),
          ],
          if (widget.example != null) ...[
            const SizedBox(height: 8),
            MathText(
              widget.exampleCaption ?? l.t('ui.a_worked_example'),
              style: theme.textTheme.bodySmall?.copyWith(
                fontWeight: FontWeight.w600,
                color: c.muted,
              ),
            ),
            const SizedBox(height: 7),
            MathBlock(math: widget.example!, size: 17),
          ],
          if (widget.pitfall != null) ...[
            const SizedBox(height: 10),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(
                  Icons.report_gmailerrorred_rounded,
                  size: 17,
                  color: c.warning,
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: MathText(
                    '${l.t('ui.common_pitfall')}: ${widget.pitfall}',
                    style: theme.textTheme.bodySmall?.copyWith(
                      height: 1.65,
                      color: c.muted,
                    ),
                  ),
                ),
              ],
            ),
          ],
          const SizedBox(height: 2),
        ],
      ),
    );
  }
}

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
                              ?.copyWith(fontSize: 14.5),
                        ),
                      ),
                      Text(
                        '${entries.length}',
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.muted,
                          fontSize: 12,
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
                                              fontSize: 13.5,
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
