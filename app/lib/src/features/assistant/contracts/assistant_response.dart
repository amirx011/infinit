import 'assistant_error.dart';
import 'contract_version.dart';
import 'source_citation.dart';
import 'verification_result.dart';

enum AssistantStatus {
  success('SUCCESS'),
  partial('PARTIAL'),
  unverified('UNVERIFIED'),
  rejected('REJECTED'),
  needsClarification('NEEDS_CLARIFICATION'),
  error('ERROR');

  const AssistantStatus(this.wireName);

  final String wireName;

  static AssistantStatus parse(Object? value) {
    if (value is String) {
      final upper = value.trim().toUpperCase();
      for (final status in values) {
        if (status.wireName == upper) return status;
      }
    }
    throw FormatException('unknown assistant response status: $value');
  }
}

/// Versioned output contract for one assistant turn.
class AssistantResponse {
  const AssistantResponse({
    this.version = kAssistantContractVersion,
    this.requestId = '',
    this.sessionId,
    required this.status,
    this.text = '',
    this.verification,
    this.citations = const [],
    this.error,
    this.warnings = const [],
    this.core,
    this.metadata = const {},
    this.createdAt,
  });

  final int version;
  final String requestId;
  final String? sessionId;
  final AssistantStatus status;
  final String text;
  final VerificationResult? verification;
  final List<SourceCitation> citations;
  final AssistantError? error;
  final List<String> warnings;
  final Map<String, dynamic>? core;
  final Map<String, dynamic> metadata;
  final DateTime? createdAt;

  bool get isVerified => verification?.isVerified ?? false;

  factory AssistantResponse.fromJson(Map<String, dynamic> json) {
    final version = readAssistantContractVersion(json);
    checkAssistantContractVersion(version);
    final sessionRaw = json['session_id'];
    final verificationRaw = json['verification'];
    final errorRaw = json['error'];
    final coreRaw = json['core'];
    final createdRaw = json['created_at'];
    final citations = <SourceCitation>[];
    final citationsRaw = json['citations'];
    if (citationsRaw is List) {
      for (final item in citationsRaw) {
        if (item is Map) {
          citations.add(
            SourceCitation.fromJson(Map<String, dynamic>.from(item)),
          );
        }
      }
    }
    return AssistantResponse(
      version: version,
      requestId: readJsonString(json['request_id']),
      sessionId: sessionRaw is String && sessionRaw.isNotEmpty
          ? sessionRaw
          : null,
      status: AssistantStatus.parse(json['status']),
      text: readJsonString(json['text']),
      verification: verificationRaw is Map
          ? VerificationResult.fromJson(
              Map<String, dynamic>.from(verificationRaw),
            )
          : null,
      citations: citations,
      error: errorRaw is Map
          ? AssistantError.fromJson(Map<String, dynamic>.from(errorRaw))
          : null,
      warnings: readJsonStringList(json['warnings']),
      core: coreRaw is Map ? Map<String, dynamic>.from(coreRaw) : null,
      metadata: copyJsonMap(json['metadata']),
      createdAt: createdRaw is String ? DateTime.tryParse(createdRaw) : null,
    );
  }

  Map<String, dynamic> toJson() => {
    'version': version,
    'request_id': requestId,
    'session_id': sessionId,
    'status': status.wireName,
    'text': text,
    'verification': verification?.toJson(),
    'citations': [for (final citation in citations) citation.toJson()],
    'error': error?.toJson(),
    'warnings': warnings,
    'core': core,
    'metadata': metadata,
    if (createdAt != null) 'created_at': createdAt!.toUtc().toIso8601String(),
  };

  AssistantResponse copyWith({
    String? text,
    AssistantStatus? status,
    VerificationResult? verification,
    List<SourceCitation>? citations,
    AssistantError? error,
    List<String>? warnings,
    Map<String, dynamic>? core,
    Map<String, dynamic>? metadata,
  }) => AssistantResponse(
    version: version,
    requestId: requestId,
    sessionId: sessionId,
    status: status ?? this.status,
    text: text ?? this.text,
    verification: verification ?? this.verification,
    citations: citations ?? this.citations,
    error: error ?? this.error,
    warnings: warnings ?? this.warnings,
    core: core ?? this.core,
    metadata: metadata ?? this.metadata,
    createdAt: createdAt,
  );

  @override
  String toString() =>
      'AssistantResponse(${status.wireName}, ${citations.length} citations)';
}
