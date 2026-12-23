/// Current wire-contract version shared by the assistant Dart contracts, the
/// C ABI bridge and the SQLite stores added in later phases.
const int kAssistantContractVersion = 1;

/// Reads an optional `version` field.  Missing versions default to the current
/// contract; future versions are rejected instead of silently misread.
int readAssistantContractVersion(Map<String, dynamic> json) {
  final raw = json['version'] ?? json['contract_version'];
  if (raw == null) return kAssistantContractVersion;
  final version = raw is int ? raw : int.tryParse('$raw');
  if (version == null || version < 1) {
    throw FormatException('invalid assistant contract version: $raw');
  }
  if (version > kAssistantContractVersion) {
    throw FormatException('unsupported assistant contract version: $version');
  }
  return version;
}

void checkAssistantContractVersion(int version) {
  if (version < 1 || version > kAssistantContractVersion) {
    throw FormatException('unsupported assistant contract version: $version');
  }
}

Map<String, dynamic> requireJsonMap(Object? value, String label) {
  if (value is Map<String, dynamic>) return Map<String, dynamic>.from(value);
  if (value is Map) return Map<String, dynamic>.from(value);
  throw FormatException('$label must be a JSON object');
}

String requireJsonString(
  Object? value,
  String label, {
  bool allowEmpty = false,
}) {
  if (value is! String) throw FormatException('$label must be a string');
  if (!allowEmpty && value.trim().isEmpty) {
    throw FormatException('$label must not be empty');
  }
  return value;
}

String readJsonString(Object? value, {String fallback = ''}) {
  return value is String ? value : fallback;
}

List<String> readJsonStringList(Object? value) {
  if (value is! List) return const [];
  return [
    for (final item in value)
      if (item is String) item,
  ];
}

Map<String, dynamic> copyJsonMap(Object? value) {
  if (value is Map<String, dynamic>) return Map<String, dynamic>.from(value);
  if (value is Map) return Map<String, dynamic>.from(value);
  return <String, dynamic>{};
}

List<Map<String, dynamic>> readJsonMapList(Object? value) {
  if (value is! List) return const [];
  return [
    for (final item in value)
      if (item is Map) Map<String, dynamic>.from(item),
  ];
}
