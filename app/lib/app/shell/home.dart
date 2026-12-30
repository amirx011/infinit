part of '../../main.dart';

// ------------------------------------------------------------ shared cards

/// A wide tool row used by the Tools hub link grid.
class _WideCard extends StatelessWidget {
  const _WideCard({
    required this.page,
    required this.l10n,
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.onTap,
  });

  final int page;
  final L10n l10n;
  final IconData icon;
  final String title;
  final String subtitle;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    final saved = settings.isModuleFavorite(page);
    return _HoverSurface(
      onTap: onTap,
      radius: 16,
      childBuilder: (context, hovered) => Padding(
        padding: const EdgeInsetsDirectional.fromSTEB(16, 16, 10, 16),
        child: Row(
          children: [
            Container(
              width: 38,
              height: 38,
              decoration: BoxDecoration(
                color: hovered ? c.accentSoft : c.cardAlt,
                borderRadius: BorderRadius.circular(12),
                border: Border.all(
                  color: hovered
                      ? c.accent.withValues(alpha: 0.4)
                      : c.accent.withValues(alpha: 0.18),
                ),
              ),
              child: Icon(icon, color: c.accent, size: 20),
            ),
            const SizedBox(width: 12),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                mainAxisSize: MainAxisSize.min,
                children: [
                  Text(
                    title,
                    style: Theme.of(context).textTheme.titleMedium?.copyWith(
                      fontSize: OdeType.title,
                      fontWeight: FontWeight.w700,
                      color: hovered ? c.accent : c.text,
                    ),
                  ),
                  const SizedBox(height: 4),
                  MathText(
                    subtitle,
                    maxLines: 2,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(fontSize: OdeType.caption),
                  ),
                ],
              ),
            ),
            IconButton(
              tooltip: saved
                  ? l10n.t('ui.remove_from_favorites')
                  : l10n.t('ui.add_to_favorites'),
              onPressed: () => settings.toggleModuleFavorite(page),
              icon: Icon(
                saved ? Icons.bookmark_rounded : Icons.bookmark_border_rounded,
                size: 18,
                color: saved ? c.accent : c.muted,
              ),
              padding: EdgeInsets.zero,
              constraints: const BoxConstraints.tightFor(
                width: OdeTarget.min,
                height: OdeTarget.min,
              ),
            ),
            Icon(
              Icons.arrow_forward_rounded,
              size: 16,
              color: hovered ? c.accent : c.muted,
            ),
          ],
        ),
      ),
    );
  }
}

/// A card that lifts and glows slightly on pointer hover, and shows the same
/// accent treatment plus a focus ring for keyboard users.
class _HoverSurface extends StatefulWidget {
  const _HoverSurface({
    required this.onTap,
    required this.radius,
    required this.childBuilder,
  });

  final VoidCallback onTap;
  final double radius;
  final Widget Function(BuildContext context, bool hovered) childBuilder;

  @override
  State<_HoverSurface> createState() => _HoverSurfaceState();
}

class _HoverSurfaceState extends State<_HoverSurface> {
  bool _hovered = false;
  bool _focused = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final reduceMotion = OdeMotion.of(context, OdeMotion.fast) == Duration.zero;
    final active = _hovered || _focused;
    final radius = BorderRadius.circular(widget.radius);
    return MouseRegion(
      cursor: SystemMouseCursors.click,
      onEnter: (_) => setState(() => _hovered = true),
      onExit: (_) => setState(() => _hovered = false),
      child: AnimatedContainer(
        duration: OdeMotion.of(context, OdeMotion.fast),
        curve: Curves.easeOutCubic,
        transform: Matrix4.translationValues(
          0,
          _hovered && !reduceMotion ? -1 : 0,
          0,
        ),
        decoration: BoxDecoration(
          color: active ? c.cardAlt : c.card,
          borderRadius: radius,
          border: Border.all(
            color: active ? c.accent.withValues(alpha: 0.42) : c.line,
            width: OdeBorder.hairline,
          ),
        ),
        child: Stack(
          fit: StackFit.passthrough,
          children: [
            Material(
              color: Colors.transparent,
              child: InkWell(
                onTap: widget.onTap,
                borderRadius: radius,
                mouseCursor: SystemMouseCursors.click,
                hoverColor: c.accent.withValues(alpha: 0.04),
                focusColor: c.accent.withValues(alpha: 0.10),
                splashColor: c.accent.withValues(alpha: 0.10),
                onFocusChange: (value) {
                  if (mounted && value != _focused) {
                    setState(() => _focused = value);
                  }
                },
                child: widget.childBuilder(context, active),
              ),
            ),
            if (_focused)
              Positioned.fill(
                child: IgnorePointer(
                  child: DecoratedBox(
                    key: const ValueKey('ode-focus-ring'),
                    decoration: BoxDecoration(
                      borderRadius: radius,
                      border: Border.all(
                        color: c.accent,
                        width: OdeBorder.focusRing,
                      ),
                    ),
                  ),
                ),
              ),
          ],
        ),
      ),
    );
  }
}
