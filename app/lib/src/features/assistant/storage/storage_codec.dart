import 'dart:convert';

String encodeMetadata(Map<String, dynamic> metadata) =>
    jsonEncode(Map<String, dynamic>.from(metadata));

Map<String, dynamic> decodeMetadata(Object? raw) {
  if (raw is! String || raw.trim().isEmpty) return const {};
  try {
    final decoded = jsonDecode(raw);
    if (decoded is Map) return Map<String, dynamic>.from(decoded);
  } catch (_) {}
  return const {};
}

String formatUtc(DateTime value) => value.toUtc().toIso8601String();

DateTime parseUtc(String value, {DateTime? fallback}) =>
    DateTime.tryParse(value)?.toUtc() ??
    (fallback ?? DateTime.fromMillisecondsSinceEpoch(0, isUtc: true));
