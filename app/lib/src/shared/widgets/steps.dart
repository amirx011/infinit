part of 'widgets.dart';

class _StepsCard extends StatefulWidget {
  const _StepsCard({
    required this.result,
    required this.l10n,
    required this.typeName,
    this.onCopy,
  });

  final SolveResult result;
  final L10n l10n;
  final String typeName;
  final ValueChanged<ExView?>? onCopy;

  @override
  State<_StepsCard> createState() => _StepsCardState();
}

class _StepsCardState extends State<_StepsCard> {
  /// The step the reader is most likely to want first. Everything else opens
  /// on demand, so a fifteen-step proof does not bury the answer.
  final Set<int> _open = {0};

  @override
  void didUpdateWidget(covariant _StepsCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!identical(oldWidget.result, widget.result)) {
      _open
        ..clear()
        ..add(0);
    }
  }

  bool get _allOpen => _open.length >= widget.result.steps.length;

  void _toggleAll() {
    setState(() {
      if (_allOpen) {
        _open.clear();
      } else {
        _open.addAll(List<int>.generate(widget.result.steps.length, (i) => i));
      }
    });
  }

  void _toggle(int index) {
    setState(() {
      if (!_open.remove(index)) _open.add(index);
    });
  }

  Widget _title(BuildContext context, StepView step) {
    final style = Theme.of(context).textTheme.titleMedium
        ?.copyWith(fontSize: OdeType.body, fontWeight: FontWeight.w700);
    if (step.titleKey.isNotEmpty) {
      return LocalizedSentence(
        l10n: widget.l10n,
        messageKey: step.titleKey,
        params: step.params,
        style: style,
      );
    }
    return MathText(step.title, style: style);
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final steps = widget.result.steps;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(
            widget.l10n.t(I18nKeys.ui_solution_path),
            icon: Icons.route_outlined,
            trailing: steps.length < 2
                ? null
                : TextButton(
                    onPressed: _toggleAll,
                    style: TextButton.styleFrom(
                      visualDensity: VisualDensity.compact,
                      padding: const EdgeInsets.symmetric(
                        horizontal: OdeSpace.sm,
                      ),
                    ),
                    child: Text(
                      widget.l10n.t(
                        _allOpen ? I18nKeys.ui_collapse_all : I18nKeys.ui_expand_all,
                      ),
                    ),
                  ),
          ),
          _SolutionPlanBlock(
            result: widget.result,
            l10n: widget.l10n,
            typeName: widget.typeName,
          ),
          const SizedBox(height: 18),
          Stack(
            clipBehavior: Clip.none,
            children: [
              PositionedDirectional(
                start: 28,
                top: 10,
                bottom: 8,
                child: Container(
                  width: 1,
                  color: c.line.withValues(alpha: 0.55),
                ),
              ),
              Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  for (var i = 0; i < steps.length; i++)
                    StepCard(
                      key: ValueKey('step-$i'),
                      index: i + 1,
                      title: _title(context, steps[i]),
                      expanded: _open.contains(i),
                      onToggle: () => _toggle(i),
                      child: _StepBody(
                        step: steps[i],
                        l10n: widget.l10n,
                        onCopy: widget.onCopy,
                      ),
                    ),
                ],
              ),
            ],
          ),
        ],
      ),
    );
  }
}

/// The formula and the teaching note of one step. The number and the title
/// belong to [StepCard]'s header, so they stay visible while it is closed.
class _StepBody extends StatelessWidget {
  const _StepBody({required this.step, required this.l10n, this.onCopy});

  final StepView step;
  final L10n l10n;
  final ValueChanged<ExView?>? onCopy;

  /// The teaching note under a step.  Notes carry the "why", so they get a
  /// tinted block and near-body contrast instead of the dim caption colour.
  List<Widget> _note(BuildContext context) {
    final c = context.colors;
    final style = Theme.of(context).textTheme.bodySmall?.copyWith(
      fontSize: OdeType.body,
      height: 1.7,
      color: c.text.withValues(alpha: 0.88),
    );
    final content = <Widget>[];
    if (step.noteKey.isNotEmpty) {
      content.add(
        LocalizedSentence(
          l10n: l10n,
          messageKey: step.noteKey,
          params: step.params,
          style: style,
        ),
      );
    } else if (step.noteLines.isNotEmpty) {
      for (final line in step.noteLines) {
        if (line.text.trim().isEmpty) continue;
        if (content.isNotEmpty) content.add(const SizedBox(height: 4));
        content.add(
          line.math == null
              ? MathText(line.text, style: style)
              : Directionality(
                  textDirection: TextDirection.ltr,
                  child: MathInline(math: line.math!),
                ),
        );
      }
    } else if (step.note.isNotEmpty && step.noteMath == null) {
      content.add(MathText(step.note, style: style));
    }
    if (step.noteMath != null) {
      if (content.isNotEmpty) content.add(const SizedBox(height: 6));
      content.add(
        Directionality(
          textDirection: TextDirection.ltr,
          child: MathInline(math: step.noteMath!),
        ),
      );
    }
    if (content.isEmpty) return const [];
    return [
      const SizedBox(height: 9),
      _NoteBlock(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: content,
        ),
      ),
    ];
  }

  @override
  Widget build(BuildContext context) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        if (step.math != null)
          MathBlock(
            math: step.math!,
            size: OdeType.title,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: onCopy == null ? null : () => onCopy!(step.math),
          ),
        ..._note(context),
      ],
    );
  }
}

class _NoteBlock extends StatelessWidget {
  const _NoteBlock({required this.child});

  final Widget child;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      width: double.infinity,
      padding: const EdgeInsetsDirectional.fromSTEB(12, 10, 12, 11),
      decoration: BoxDecoration(
        color: c.accentSoft.withValues(alpha: 0.45),
        borderRadius: BorderRadius.circular(11),
        border: Border.all(color: c.accent.withValues(alpha: 0.16)),
      ),
      child: child,
    );
  }
}

class _NoteRow extends StatelessWidget {
  const _NoteRow({required this.icon, required this.text, required this.color});

  final IconData icon;
  final String text;
  final Color color;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.only(bottom: 7),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(icon, size: 17, color: color),
          const SizedBox(width: 8),
          Expanded(
            child: MathText(
              text,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                fontSize: OdeType.body,
                height: 1.6,
                color: c.text.withValues(alpha: 0.86),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// One numbered step that opens and closes.
///
/// The whole header is the hit target, not only the chevron, because the title
/// is what a reader aims at. The header is at least [OdeTarget.min] tall.
class StepCard extends StatelessWidget {
  const StepCard({
    super.key,
    required this.index,
    required this.title,
    required this.child,
    required this.expanded,
    required this.onToggle,
    this.subtitle,
  });

  final int index;

  /// Localized step title; may contain math delimiters.
  final Widget title;

  final Widget child;
  final bool expanded;

  /// Null when the card is a fixed report rather than an expandable step.
  final VoidCallback? onToggle;

  /// Optional one-line hint, shown in the header when the step is closed.
  final Widget? subtitle;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.md);
    final duration = OdeMotion.of(context, OdeMotion.base);
    return Container(
      margin: const EdgeInsets.only(bottom: OdeSpace.md),
      decoration: BoxDecoration(
        color: expanded ? c.cardAlt : Colors.transparent,
        borderRadius: radius,
        border: Border.all(
          color: expanded ? c.accent.withValues(alpha: 0.28) : c.line,
        ),
      ),
      child: Material(
        type: MaterialType.transparency,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Semantics(
              button: onToggle != null,
              expanded: expanded,
              child: InkWell(
                borderRadius: radius,
                onTap: onToggle,
                child: ConstrainedBox(
                  constraints: const BoxConstraints(minHeight: OdeTarget.min),
                  child: Padding(
                    padding: const EdgeInsets.symmetric(
                      horizontal: OdeSpace.md,
                      vertical: OdeSpace.sm,
                    ),
                    child: Row(
                      children: [
                        AnimatedContainer(
                          duration: duration,
                          curve: Curves.easeOutCubic,
                          width: 30,
                          height: 30,
                          alignment: Alignment.center,
                          decoration: BoxDecoration(
                            color: expanded ? c.accent : c.accentSoft,
                            shape: BoxShape.circle,
                            border: Border.all(
                              color: expanded
                                  ? c.accent
                                  : c.accent.withValues(alpha: 0.35),
                            ),
                          ),
                          child: Text(
                            '$index',
                            style: TextStyle(
                              fontFamily: 'Vazirmatn',
                              fontSize: OdeType.caption,
                              fontWeight: FontWeight.w700,
                              color: expanded
                                  ? Theme.of(context).colorScheme.onPrimary
                                  : c.accent,
                              fontFeatures: const [
                                FontFeature.tabularFigures(),
                              ],
                            ),
                          ),
                        ),
                        const SizedBox(width: OdeSpace.md),
                        Expanded(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              title,
                              if (!expanded && subtitle != null) ...[
                                const SizedBox(height: 2),
                                subtitle!,
                              ],
                            ],
                          ),
                        ),
                        const SizedBox(width: OdeSpace.sm),
                        if (onToggle != null)
                          AnimatedRotation(
                            turns: expanded ? 0.5 : 0,
                            duration: OdeMotion.of(context, OdeMotion.fast),
                            child: Icon(
                              Icons.expand_more_rounded,
                              size: 20,
                              color: expanded ? c.accent : c.muted,
                            ),
                          ),
                      ],
                    ),
                  ),
                ),
              ),
            ),
            ClipRect(
              child: AnimatedSize(
                duration: duration,
                curve: Curves.easeOutCubic,
                alignment: AlignmentDirectional.topStart,
                child: expanded
                    ? Stack(
                        children: [
                          PositionedDirectional(
                            start: OdeSpace.md + 14.5,
                            top: 0,
                            bottom: OdeSpace.md,
                            child: Container(
                              width: 1,
                              color: c.accent.withValues(alpha: 0.18),
                            ),
                          ),
                          Padding(
                            padding: const EdgeInsetsDirectional.fromSTEB(
                              OdeSpace.md,
                              0,
                              OdeSpace.md,
                              OdeSpace.md,
                            ),
                            child: child,
                          ),
                        ],
                      )
                    : const SizedBox(width: double.infinity),
              ),
            ),
          ],
        ),
      ),
    );
  }
}
