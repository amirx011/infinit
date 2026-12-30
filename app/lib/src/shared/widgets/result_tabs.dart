part of 'widgets.dart';

/// One tab of the result panel: a name, an icon and the body to show.
class _ResultTab {
  const _ResultTab({
    required this.icon,
    required this.label,
    required this.child,
  });

  final IconData icon;
  final String label;
  final Widget child;
}

/// Steps, Graph and Families behind one segmented control.
///
/// Only the selected body is built: a graph is the most expensive widget on
/// the page, and it has no business being laid out while the reader is
/// reading the steps. The control scrolls horizontally so a long Persian
/// label never squeezes the three segments into unreadable widths.
class _ResultTabs extends StatefulWidget {
  const _ResultTabs({required this.tabs});

  final List<_ResultTab> tabs;

  @override
  State<_ResultTabs> createState() => _ResultTabsState();
}

class _ResultTabsState extends State<_ResultTabs> {
  int _index = 0;

  @override
  void didUpdateWidget(covariant _ResultTabs oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (_index >= widget.tabs.length) _index = 0;
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final selected = _index < widget.tabs.length ? _index : 0;
    final duration = OdeMotion.of(context, OdeMotion.fast);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Container(
            padding: const EdgeInsets.all(4),
            decoration: BoxDecoration(
              color: c.surfaceLow,
              borderRadius: BorderRadius.circular(OdeRadius.pill),
              border: Border.all(color: c.line),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                for (var i = 0; i < widget.tabs.length; i++)
                  _ResultTabSegment(
                    icon: widget.tabs[i].icon,
                    label: widget.tabs[i].label,
                    selected: i == selected,
                    duration: duration,
                    onTap: () => setState(() => _index = i),
                  ),
              ],
            ),
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        widget.tabs[selected].child,
      ],
    );
  }
}

class _ResultTabSegment extends StatelessWidget {
  const _ResultTabSegment({
    required this.icon,
    required this.label,
    required this.selected,
    required this.duration,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final bool selected;
  final Duration duration;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.pill);
    return Semantics(
      button: true,
      selected: selected,
      child: Material(
        type: MaterialType.transparency,
        child: InkWell(
          borderRadius: radius,
          onTap: onTap,
          child: AnimatedContainer(
            duration: duration,
            curve: Curves.easeOutCubic,
            constraints: const BoxConstraints(minHeight: 36),
            padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 7),
            decoration: BoxDecoration(
              color: selected ? c.accentSoft : Colors.transparent,
              borderRadius: radius,
              border: Border.all(
                color: selected
                    ? c.accent.withValues(alpha: 0.30)
                    : Colors.transparent,
              ),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                Icon(icon, size: 17, color: selected ? c.accent : c.muted),
                const SizedBox(width: 7),
                Text(
                  label,
                  style: TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: OdeType.caption,
                    fontWeight: selected ? FontWeight.w700 : FontWeight.w500,
                    color: selected ? c.accent : c.muted,
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}
