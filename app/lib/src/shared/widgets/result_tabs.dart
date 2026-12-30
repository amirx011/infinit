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
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: SegmentedButton<int>(
            showSelectedIcon: false,
            segments: [
              for (var i = 0; i < widget.tabs.length; i++)
                ButtonSegment<int>(
                  value: i,
                  icon: Icon(widget.tabs[i].icon, size: 17),
                  label: Text(widget.tabs[i].label),
                ),
            ],
            selected: {selected},
            onSelectionChanged: (values) =>
                setState(() => _index = values.first),
            style: ButtonStyle(
              visualDensity: VisualDensity.compact,
              textStyle: WidgetStatePropertyAll(
                const TextStyle(
                  fontFamily: 'Vazirmatn',
                  fontSize: OdeType.caption,
                  fontWeight: FontWeight.w600,
                ),
              ),
              foregroundColor: WidgetStateProperty.resolveWith(
                (states) =>
                    states.contains(WidgetState.selected) ? c.accent : c.muted,
              ),
              side: WidgetStatePropertyAll(BorderSide(color: c.line)),
            ),
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        widget.tabs[selected].child,
      ],
    );
  }
}
