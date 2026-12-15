part of '../widgets.dart';

/// A one-of-N control whose labels never break, whatever the width.
///
/// [SegmentedButton] splits its width between the segments, so six or eight
/// localized labels in a narrow card leave each segment thinner than a word;
/// the text then wraps letter by letter and a label such as "Spanning trees"
/// becomes a vertical stack. This picker lays the same choices out as a
/// [Wrap] of [ChoiceChip]s instead: every chip keeps its intrinsic width, so a
/// label stays on one line, and the row continues underneath when the width
/// runs out.
class ChoicePicker<T> extends StatelessWidget {
  const ChoicePicker({
    super.key,
    required this.options,
    required this.selected,
    required this.onSelected,
    this.spacing = OdeSpace.sm,
    this.runSpacing = OdeSpace.sm,
  });

  /// Value/label pairs in display order. The label is already localized.
  final List<(T, String)> options;

  /// The value whose chip is selected.
  final T selected;

  final ValueChanged<T> onSelected;
  final double spacing;
  final double runSpacing;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Wrap(
      spacing: spacing,
      runSpacing: runSpacing,
      children: [
        for (final (value, label) in options)
          _chip(value: value, label: label, colors: c),
      ],
    );
  }

  Widget _chip({
    required T value,
    required String label,
    required OdeColors colors,
  }) {
    final isSelected = value == selected;
    // Weight and border repeat the selection, so it does not depend on the
    // accent colour alone.
    final style = TextStyle(
      fontFamily: 'Vazirmatn',
      fontSize: 13,
      fontWeight: isSelected ? FontWeight.w700 : FontWeight.w500,
      color: isSelected ? colors.accent : colors.muted,
    );
    return ChoiceChip(
      // MathText keeps inline symbols such as "$K$" typeset instead of
      // printing the dollar signs; plain labels pass through unchanged. The
      // explicit style is the chip label style, so the selected weight and
      // colour reach the typeset text too. No maxLines cap: a chip keeps its
      // intrinsic width, and only a label wider than the whole row is allowed
      // to wrap, at word boundaries, never one letter per line.
      label: MathText(
        label,
        interactive: false,
        style: style,
      ),
      selected: isSelected,
      showCheckmark: false,
      selectedColor: colors.accentSoft,
      backgroundColor: Colors.transparent,
      side: BorderSide(
        color: isSelected ? colors.accent.withValues(alpha: 0.55) : colors.line,
        width: isSelected ? 1.3 : 1,
      ),
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(11)),
      padding: OdeSpace.chip,
      onSelected: (_) => onSelected(value),
    );
  }
}
