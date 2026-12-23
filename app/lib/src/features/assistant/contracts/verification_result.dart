import 'contract_version.dart';

/// Strict verification states.  An unknown state is rejected on decode;
/// model confidence can never upgrade [unverified] to [verified].
enum VerificationStatus {
  verified('VERIFIED'),
  mismatch('MISMATCH'),
  unverified('UNVERIFIED'),
  invalidInput('INVALID_INPUT'),
  coreError('CORE_ERROR');

  const VerificationStatus(this.wireName);

  final String wireName;

  static VerificationStatus parse(Object? value) {
    if (value is String) {
      final upper = value.trim().toUpperCase();
      for (final status in values) {
        if (status.wireName == upper) return status;
      }
    }
    throw FormatException('unknown verification status: $value');
  }
}

class VerificationLevel {
  const VerificationLevel({
    required this.ok,
    this.detail = '',
    this.applicable = true,
    this.samples,
  });

  final bool ok;
  final String detail;
  final bool applicable;
  final int? samples;

  factory VerificationLevel.fromJson(Map<String, dynamic> json) {
    final samplesRaw = json['samples'];
    return VerificationLevel(
      ok: json['ok'] == true,
      detail: readJsonString(json['detail']),
      applicable: json['applicable'] != false,
      samples: samplesRaw is num ? samplesRaw.toInt() : null,
    );
  }

  Map<String, dynamic> toJson() => {
    'ok': ok,
    'detail': detail,
    'applicable': applicable,
    if (samples != null) 'samples': samples,
  };

  @override
  bool operator ==(Object other) =>
      other is VerificationLevel &&
      other.ok == ok &&
      other.detail == detail &&
      other.applicable == applicable &&
      other.samples == samples;

  @override
  int get hashCode => Object.hash(ok, detail, applicable, samples);
}

/// Deterministic verification record coming from the C++ core bridge or the
/// Dart verification layer.  Levels are named (`structural`, `symbolic`,
/// `numerical`, `ode`) and keep their own pass/fail evidence.
class VerificationResult {
  const VerificationResult({
    this.version = kAssistantContractVersion,
    required this.status,
    this.levels = const {},
    this.diagnostics = const [],
    this.errorCode = '',
    this.error = '',
  });

  final int version;
  final VerificationStatus status;
  final Map<String, VerificationLevel> levels;
  final List<String> diagnostics;
  final String errorCode;
  final String error;

  bool get isVerified => status == VerificationStatus.verified;
  bool get verified => isVerified;

  VerificationLevel? level(String name) => levels[name];
  bool get structuralOk => levels['structural']?.ok ?? false;
  bool get symbolicOk => levels['symbolic']?.ok ?? false;
  bool get numericalOk => levels['numerical']?.ok ?? false;

  factory VerificationResult.fromJson(Map<String, dynamic> json) {
    final version = readAssistantContractVersion(json);
    final levelsRaw = json['levels'];
    final levels = <String, VerificationLevel>{};
    if (levelsRaw is Map) {
      for (final entry in levelsRaw.entries) {
        if (entry.value is Map) {
          levels['${entry.key}'] = VerificationLevel.fromJson(
            Map<String, dynamic>.from(entry.value as Map),
          );
        }
      }
    }
    final diagnostics = <String>[];
    final diagnosticsRaw = json['diagnostics'];
    if (diagnosticsRaw is List) {
      for (final item in diagnosticsRaw) {
        if (item is String) {
          diagnostics.add(item);
        } else if (item is Map) {
          final code = readJsonString(item['code']);
          final message = readJsonString(item['message']);
          diagnostics.add(
            [
              if (code.isNotEmpty) code,
              if (message.isNotEmpty) message,
            ].join(': '),
          );
        }
      }
    }
    return VerificationResult(
      version: version,
      status: VerificationStatus.parse(json['status']),
      levels: levels,
      diagnostics: diagnostics,
      errorCode: readJsonString(json['error_code']),
      error: readJsonString(json['error']),
    );
  }

  Map<String, dynamic> toJson() => {
    'version': version,
    'status': status.wireName,
    'ok': isVerified,
    'levels': {
      for (final entry in levels.entries) entry.key: entry.value.toJson(),
    },
    'diagnostics': diagnostics,
    'error_code': errorCode,
    'error': error,
  };

  @override
  String toString() => 'VerificationResult(${status.wireName})';
}
