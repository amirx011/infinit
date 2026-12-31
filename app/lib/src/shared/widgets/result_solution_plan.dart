part of 'widgets.dart';

extension _ResultSolutionPlan on ResultView {
  /// The last node of the solution path: the engine's substitution checks.
  Widget _verificationNode(BuildContext context) {
    final c = context.colors;
    return StepCard(
      index: result.steps.length + 1,
      title: Text(
        l10n.t(I18nKeys.ui_check_by_substitution),
        style: Theme.of(context).textTheme.titleMedium
            ?.copyWith(fontSize: OdeType.body, fontWeight: FontWeight.w700),
      ),
      expanded: true,
      onToggle: null,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          for (final check in result.checks)
            Padding(
              padding: const EdgeInsets.only(bottom: 8),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Icon(
                    check.ok
                        ? Icons.verified_rounded
                        : Icons.error_outline_rounded,
                    size: 19,
                    color: check.ok ? c.success : c.warning,
                  ),
                  const SizedBox(width: 9),
                  Expanded(child: _checkBody(context, check)),
                ],
              ),
            ),
        ],
      ),
    );
  }

  Widget _interpretationCard(BuildContext context) {
    final theme = Theme.of(context);
    final c = context.colors;
    return SoftCard(
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
      elevated: false,
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.info_outline_rounded, size: 18, color: c.accent),
          const SizedBox(width: 10),
          Expanded(
            child: LocalizedSentence(
              l10n: l10n,
              messageKey: I18nKeys.note_interpreted_as,
              math: [
                MathInline(
                  math: ExView(
                    plain: result.interpretedAs,
                    pretty: result.interpretedAs,
                    latex: result.interpretedAsLatex.isEmpty
                        ? result.interpretedAs
                        : result.interpretedAsLatex,
                  ),
                ),
              ],
              style: theme.textTheme.bodySmall?.copyWith(height: 1.6),
            ),
          ),
        ],
      ),
    );
  }

  Widget _stepsCard(BuildContext context) {
    return _StepsCard(
      result: result,
      l10n: l10n,
      typeName: _typeName(),
      onCopy: (m) => _copyMath(context, m),
    );
  }

  Widget _checkBody(BuildContext context, CheckView check) {
    final style = Theme.of(context).textTheme.bodyMedium;
    final legacy =
        check.nameKey.isEmpty &&
        check.detailKey.isEmpty &&
        check.detailMath == null;
    if (legacy) {
      return MathText('${check.name}: ${check.detail}', style: style);
    }
    final children = <Widget>[];
    if (check.nameKey.isNotEmpty) {
      children.add(
        LocalizedSentence(
          l10n: l10n,
          messageKey: check.nameKey,
          params: check.params,
          style: style,
        ),
      );
    } else if (check.name.isNotEmpty) {
      children.add(MathText(check.name, style: style));
    }
    if (check.detailMath != null) {
      children.add(const SizedBox(height: 4));
      children.add(
        Directionality(
          textDirection: TextDirection.ltr,
          child: MathInline(math: check.detailMath!),
        ),
      );
    }
    if (check.detailKey.isNotEmpty) {
      children.add(const SizedBox(height: 2));
      children.add(
        LocalizedSentence(
          l10n: l10n,
          messageKey: check.detailKey,
          params: check.params,
          style: Theme.of(context).textTheme.bodySmall
              ?.copyWith(color: Theme.of(context).colorScheme.onSurfaceVariant),
        ),
      );
    } else if (check.detail.isNotEmpty && check.detailMath == null) {
      children.add(MathText(check.detail, style: style));
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: children,
    );
  }

  /// Warnings and assumptions. The substitution checks themselves are the
  /// last node of the solution path, so this card only carries the notes.
  Widget _checksCard(BuildContext context, {bool includeChecks = true}) {
    final c = context.colors;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(l10n.t(I18nKeys.ui_validation), icon: Icons.verified_outlined),
          if (includeChecks && result.checks.isNotEmpty)
            const SizedBox(height: 12),
          if (includeChecks)
            for (final check in result.checks)
              Padding(
                padding: const EdgeInsets.only(bottom: 8),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Icon(
                      check.ok
                          ? Icons.verified_rounded
                          : Icons.error_outline_rounded,
                      size: 19,
                      color: check.ok ? c.success : c.warning,
                    ),
                    const SizedBox(width: 9),
                    Expanded(child: _checkBody(context, check)),
                  ],
                ),
              ),
          if (result.warnings.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final w in result.warnings)
              _NoteRow(
                icon: Icons.info_outline_rounded,
                text: l10n.t(w),
                color: c.warning,
              ),
          ],
          if (result.assumptions.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final a in result.assumptions)
              _NoteRow(
                icon: Icons.rule_rounded,
                text: l10n.t(a),
                color: c.muted,
              ),
          ],
        ],
      ),
    );
  }
}

String _methodName(String id, L10n l10n) {
  final key = 'ui.method.$id';
  if (l10n.has(key)) return l10n.t(key);
  final typeKey = 'ui.type.$id';
  if (l10n.has(typeKey)) return l10n.t(typeKey);
  return id;
}

/// Why the engine picked this method, in one sentence. Empty when the method
/// has no catalogue entry, so the badge simply omits the line instead of
/// showing a raw key.
String _methodReason(String id, L10n l10n) {
  final key = 'ui.why.$id';
  return l10n.has(key) ? l10n.t(key) : '';
}

/// The "how this is solved" summary that opens the solution path: the method,
/// the standard shape of the problem, the substitution it relies on and the key
/// formulas.  The formulas are language-free mathematics, so the same plan is
/// accurate in every locale; only the four labels are translated.
class _SolutionPlanBlock extends StatelessWidget {
  const _SolutionPlanBlock({
    required this.result,
    required this.l10n,
    required this.typeName,
  });

  final SolveResult result;
  final L10n l10n;
  final String typeName;

  @override
  Widget build(BuildContext context) {
    final plan = solutionPlanFor(result);
    final methodKey = result.method.isEmpty ? '' : 'ui.method.${result.method}';
    final methodName = methodKey.isNotEmpty && l10n.has(methodKey)
        ? l10n.t(methodKey)
        : result.method;
    if (plan == null && methodName.isEmpty) return const SizedBox.shrink();
    final c = context.colors;
    final theme = Theme.of(context).textTheme;

    Widget math(String latex) => Padding(
      padding: const EdgeInsets.only(top: 6, bottom: 2),
      child: Directionality(
        textDirection: TextDirection.ltr,
        child: SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Math.tex(
            safeMath(latex),
            textStyle: TextStyle(fontSize: OdeType.title, color: c.text),
            onErrorFallback: (error) => Text(
              latex,
              style: TextStyle(
                fontFamily: 'DejaVu Sans Mono',
                fontSize: OdeType.caption,
                color: c.text.withValues(alpha: 0.8),
              ),
            ),
          ),
        ),
      ),
    );

    Widget label(String text) => Text(
      text,
      style: theme.bodySmall?.copyWith(
        fontSize: OdeType.caption,
        fontWeight: FontWeight.w700,
        letterSpacing: 0.2,
        color: c.text.withValues(alpha: 0.72),
      ),
    );

    return Container(
      margin: const EdgeInsets.only(top: 16),
      padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
      decoration: BoxDecoration(
        color: c.accentSoft.withValues(alpha: 0.55),
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: c.accent.withValues(alpha: 0.22)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Icon(Icons.route_rounded, size: 16, color: c.accent),
              const SizedBox(width: 8),
              Expanded(
                child: Text(
                  l10n.t(I18nKeys.ui_how_this_was_solved),
                  style: theme.titleSmall?.copyWith(
                    fontSize: OdeType.label,
                    fontWeight: FontWeight.w700,
                  ),
                ),
              ),
              Flexible(
                child: Text(
                  methodName.isEmpty ? typeName : '$typeName · $methodName',
                  textAlign: TextAlign.end,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: theme.bodySmall?.copyWith(
                    fontSize: OdeType.caption,
                    fontWeight: FontWeight.w600,
                    color: c.accent,
                  ),
                ),
              ),
            ],
          ),
          if (plan != null && plan.form != null) ...[
            const SizedBox(height: 10),
            label(l10n.t(I18nKeys.ui_standard_form)),
            math(plan.form!),
          ],
          if (plan != null && plan.substitution != null) ...[
            const SizedBox(height: 6),
            label(l10n.t(I18nKeys.ui_substitution)),
            math(plan.substitution!),
          ],
          if (plan != null && plan.steps.isNotEmpty) ...[
            const SizedBox(height: 6),
            label(l10n.t(I18nKeys.ui_key_formulas)),
            for (final line in plan.steps) math(line),
          ],
        ],
      ),
    );
  }
}
