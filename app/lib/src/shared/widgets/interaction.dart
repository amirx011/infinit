part of 'widgets.dart';

/// A consistent desktop-and-touch tap surface.
///
/// The shell used to build every row from a bare `InkWell`: hover highlights
/// varied, the pointer cursor depended on the active platform, and keyboard
/// focus was only a faint overlay. This primitive adds the missing contract in
/// one place while keeping each caller's own decoration:
///
/// - a click pointer cursor on every enabled target;
/// - a subtle hover highlight;
/// - keyboard focus and activation through the inner [InkWell];
/// - a crisp accent focus ring, painted above the content so it never shifts
///   layout.
class OdeTapSurface extends StatefulWidget {
  const OdeTapSurface({
    super.key,
    this.tapKey,
    required this.onTap,
    required this.borderRadius,
    required this.childBuilder,
    this.color = Colors.transparent,
    this.hoverColor,
    this.focusColor,
    this.splashColor,
  });

  /// Key placed on the inner [InkWell], so existing keys continue to identify
  /// the actual tap target.
  final Key? tapKey;

  final VoidCallback? onTap;
  final BorderRadius borderRadius;
  final Widget Function(BuildContext context, bool hovered, bool focused)
  childBuilder;
  final Color color;
  final Color? hoverColor;
  final Color? focusColor;
  final Color? splashColor;

  @override
  State<OdeTapSurface> createState() => _OdeTapSurfaceState();
}

class _OdeTapSurfaceState extends State<OdeTapSurface> {
  bool _hovered = false;
  bool _focused = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final enabled = widget.onTap != null;
    final surface = Material(
      color: widget.color,
      borderRadius: widget.borderRadius,
      child: InkWell(
        key: widget.tapKey,
        onTap: widget.onTap,
        borderRadius: widget.borderRadius,
        mouseCursor: enabled
            ? SystemMouseCursors.click
            : SystemMouseCursors.basic,
        hoverColor: widget.hoverColor ?? c.accent.withValues(alpha: 0.06),
        focusColor: widget.focusColor ?? c.accent.withValues(alpha: 0.12),
        splashColor: widget.splashColor ?? c.accent.withValues(alpha: 0.10),
        onFocusChange: enabled
            ? (value) {
                if (mounted && value != _focused) {
                  setState(() => _focused = value);
                }
              }
            : null,
        child: widget.childBuilder(
          context,
          enabled && _hovered,
          enabled && _focused,
        ),
      ),
    );
    return MouseRegion(
      cursor: enabled ? SystemMouseCursors.click : SystemMouseCursors.basic,
      onEnter: enabled ? (_) => setState(() => _hovered = true) : null,
      onExit: enabled ? (_) => setState(() => _hovered = false) : null,
      child: Stack(
        fit: StackFit.passthrough,
        children: [
          surface,
          if (enabled && _focused)
            Positioned.fill(
              child: IgnorePointer(
                child: DecoratedBox(
                  key: const ValueKey('ode-focus-ring'),
                  decoration: BoxDecoration(
                    borderRadius: widget.borderRadius,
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
    );
  }
}
