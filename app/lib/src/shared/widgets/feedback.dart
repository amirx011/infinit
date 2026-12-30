part of 'widgets.dart';

/// The method that produced the answer, as a pill, with an optional second
/// pill naming the problem type and a one-line reason underneath.
///
/// This is deliberately not a [Chip]: a chip is an action, and the method is a
/// label. Using the pill shape keeps the answer card free of controls that do
/// nothing when tapped.
class MethodBadge extends StatelessWidget {
  const MethodBadge({
    super.key,
    required this.label,
    this.typeLabel,
    this.detail,
    this.icon = Icons.route_rounded,
  });

  /// Localized method name, for example "Undetermined coefficients".
  final String label;

  /// Localized problem family, for example "Constant coefficients".
  final String? typeLabel;

  /// One sentence explaining why this method fits. May contain `$...$` math.
  final String? detail;

  final IconData icon;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    Widget pill(String text, {required Color color, IconData? leading}) {
      return Container(
        padding: OdeSpace.pill,
        decoration: BoxDecoration(
          color: color.withValues(alpha: 0.07),
          borderRadius: BorderRadius.circular(OdeRadius.pill),
          border: Border.all(color: color.withValues(alpha: 0.26)),
        ),
        child: Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            if (leading != null) ...[
              Icon(leading, size: 14, color: color),
              const SizedBox(width: OdeSpace.xs + 1),
            ],
            Flexible(
              child: MathText(
                text,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: TextStyle(
                  fontFamily: 'Vazirmatn',
                  fontSize: OdeType.caption,
                  fontWeight: FontWeight.w600,
                  color: color,
                ),
              ),
            ),
          ],
        ),
      );
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Wrap(
          spacing: OdeSpace.sm,
          runSpacing: OdeSpace.sm,
          crossAxisAlignment: WrapCrossAlignment.center,
          children: [
            pill(label, color: c.accent, leading: icon),
            if (typeLabel != null && typeLabel!.isNotEmpty)
              pill(typeLabel!, color: c.muted),
          ],
        ),
        if (detail != null && detail!.trim().isNotEmpty) ...[
          const SizedBox(height: OdeSpace.sm),
          MathText(detail!, style: theme.bodySmall?.copyWith(height: 1.6)),
        ],
      ],
    );
  }
}

/// A success pill shown only when the engine really checked the answer.
///
/// Pass it behind the caller's `result.verified`; it must never be rendered
/// because a solution "looks right".
class VerifiedBadge extends StatelessWidget {
  const VerifiedBadge({super.key, required this.label});

  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      padding: OdeSpace.pill,
      decoration: BoxDecoration(
        color: c.success.withValues(alpha: 0.08),
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(color: c.success.withValues(alpha: 0.3)),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(Icons.verified_rounded, size: 14, color: c.success),
          const SizedBox(width: OdeSpace.xs + 1),
          Flexible(
            child: Text(
              label,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                fontSize: OdeType.caption,
                fontWeight: FontWeight.w600,
                color: c.success,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// A neutral placeholder for a panel that has nothing to show yet.
class EmptyState extends StatelessWidget {
  const EmptyState({
    super.key,
    required this.icon,
    required this.title,
    this.message,
    this.action,
  });

  final IconData icon;
  final String title;
  final String? message;
  final Widget? action;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(OdeSpace.xxl),
      decoration: BoxDecoration(
        color: c.cardAlt.withValues(alpha: 0.6),
        borderRadius: BorderRadius.circular(OdeRadius.xl),
        border: Border.all(color: c.line),
      ),
      child: Column(
        children: [
          Container(
            width: 44,
            height: 44,
            decoration: BoxDecoration(
              color: c.accentSoft.withValues(alpha: 0.7),
              borderRadius: BorderRadius.circular(OdeRadius.md),
            ),
            child: Icon(icon, size: 22, color: c.accent),
          ),
          const SizedBox(height: OdeSpace.md),
          Text(
            title,
            textAlign: TextAlign.center,
            style: theme.titleMedium?.copyWith(
              fontSize: OdeType.title,
              fontWeight: FontWeight.w700,
            ),
          ),
          if (message != null) ...[
            const SizedBox(height: OdeSpace.xs + 2),
            Text(message!, textAlign: TextAlign.center, style: theme.bodySmall),
          ],
          if (action != null) ...[const SizedBox(height: OdeSpace.md), action!],
        ],
      ),
    );
  }
}

/// Bars in the shape of the content that is loading.
///
/// It is deliberately static: a shimmering skeleton is motion without
/// information, and an infinite animation would keep widget tests from
/// settling.
class LoadingSkeleton extends StatelessWidget {
  const LoadingSkeleton({super.key, this.lines = 3, this.label});

  final int lines;

  /// Localized announcement for screen readers, for example "Solving".
  final String? label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final widths = <double>[0.62, 0.9, 0.78, 0.86, 0.55];
    final body = Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        for (var i = 0; i < lines; i++) ...[
          if (i > 0) const SizedBox(height: OdeSpace.sm),
          FractionallySizedBox(
            widthFactor: widths[i % widths.length],
            child: Container(
              height: 12,
              decoration: BoxDecoration(
                color: c.line.withValues(alpha: 0.55),
                borderRadius: BorderRadius.circular(OdeRadius.xs),
              ),
            ),
          ),
        ],
      ],
    );
    if (label == null) return body;
    return Semantics(label: label, liveRegion: true, child: body);
  }
}

/// A failed operation with a plain explanation and, when it can work, a retry.
class ErrorBanner extends StatelessWidget {
  const ErrorBanner({
    super.key,
    required this.title,
    required this.message,
    this.hint,
    this.onRetry,
    this.retryLabel,
  });

  final String title;
  final String message;

  /// What the reader can do next, in their own words.
  final String? hint;

  final VoidCallback? onRetry;
  final String? retryLabel;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    final theme = Theme.of(context).textTheme;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(OdeSpace.lg),
      decoration: BoxDecoration(
        color: scheme.errorContainer,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: scheme.error.withValues(alpha: 0.4)),
      ),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.error_outline_rounded, color: scheme.error),
          const SizedBox(width: OdeSpace.md),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  title,
                  style: theme.titleMedium?.copyWith(
                    fontSize: OdeType.body,
                    fontWeight: FontWeight.w700,
                    color: scheme.error,
                  ),
                ),
                const SizedBox(height: OdeSpace.xs + 2),
                MathText(
                  message,
                  style: theme.bodyMedium?.copyWith(fontSize: OdeType.label),
                ),
                if (hint != null) ...[
                  const SizedBox(height: OdeSpace.sm),
                  Text(hint!, style: theme.bodySmall),
                ],
                if (onRetry != null) ...[
                  const SizedBox(height: OdeSpace.xs),
                  TextButton.icon(
                    onPressed: onRetry,
                    icon: const Icon(Icons.refresh_rounded, size: 17),
                    label: Text(retryLabel ?? ''),
                  ),
                ],
              ],
            ),
          ),
        ],
      ),
    );
  }
}
