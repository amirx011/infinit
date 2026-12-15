// Shared numeric coercion for list-shaped engine fields.

List<double> doubleList(dynamic value) {
  if (value is! List) return const [];
  return value
      .map((e) => e is num ? e.toDouble() : double.nan)
      .toList(growable: false);
}
