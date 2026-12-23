import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../guards/confidence_policy.dart';

enum AssistantRole { user, assistant }

/// One rendered conversation turn.  Mutable fields receive deterministic
/// orchestrator events; the widget layer only reads them.
class AssistantChatMessage {
  AssistantChatMessage({
    required this.role,
    required this.text,
    this.thought = '',
    this.status,
    this.verification,
    this.verificationMismatch = false,
    this.correctionText,
    this.confidence,
    this.citations = const [],
    this.coreCard,
    this.coreResult,
    this.warnings = const [],
    this.errorCode,
    this.requestId,
    this.sessionId,
    DateTime? createdAt,
    this.streaming = false,
  }) : createdAt = createdAt ?? DateTime.now().toUtc();

  final AssistantRole role;
  String text;
  String thought;
  AssistantStatus? status;
  VerificationResult? verification;
  bool verificationMismatch;
  String? correctionText;
  ConfidenceLabel? confidence;
  List<SourceCitation> citations;
  Map<String, dynamic>? coreCard;
  Map<String, dynamic>? coreResult;
  List<String> warnings;
  String? errorCode;
  String? requestId;
  String? sessionId;
  final DateTime createdAt;
  bool streaming;

  bool get isUser => role == AssistantRole.user;

  Map<String, dynamic> toMetadata() => {
    if (status != null) 'status': status!.wireName,
    if (verification != null) 'verification': verification!.toJson(),
    if (verificationMismatch) 'verification_mismatch': true,
    if (correctionText != null) 'correction_text': correctionText,
    if (confidence != null) 'confidence': confidence!.wireName,
    if (citations.isNotEmpty)
      'citations': [for (final citation in citations) citation.toJson()],
    if (coreCard != null) 'core_card': coreCard,
    if (coreResult != null) 'core_result': coreResult,
    if (warnings.isNotEmpty) 'warnings': warnings,
    if (errorCode != null) 'error_code': errorCode,
    if (requestId != null) 'request_id': requestId,
    if (sessionId != null) 'session_id': sessionId,
  };

  factory AssistantChatMessage.fromStored({
    required String? id,
    required String role,
    required String content,
    required Map<String, dynamic> metadata,
    required DateTime createdAt,
  }) {
    AssistantStatus? status;
    final rawStatus = metadata['status'];
    if (rawStatus is String && rawStatus.isNotEmpty) {
      try {
        status = AssistantStatus.parse(rawStatus);
      } catch (_) {}
    }
    VerificationResult? verification;
    final rawVerification = metadata['verification'];
    if (rawVerification is Map) {
      try {
        verification = VerificationResult.fromJson(
          Map<String, dynamic>.from(rawVerification),
        );
      } catch (_) {}
    }
    ConfidenceLabel? confidence;
    final rawConfidence = metadata['confidence'];
    if (rawConfidence is String) {
      for (final label in ConfidenceLabel.values) {
        if (label.wireName == rawConfidence.toUpperCase()) {
          confidence = label;
          break;
        }
      }
    }
    final citations = <SourceCitation>[];
    final rawCitations = metadata['citations'];
    if (rawCitations is List) {
      for (final item in rawCitations) {
        if (item is Map) {
          try {
            citations.add(
              SourceCitation.fromJson(Map<String, dynamic>.from(item)),
            );
          } catch (_) {}
        }
      }
    }
    return AssistantChatMessage(
      role: role == 'user' ? AssistantRole.user : AssistantRole.assistant,
      text: content,
      status: status,
      verification: verification,
      verificationMismatch: metadata['verification_mismatch'] == true,
      correctionText: metadata['correction_text'] as String?,
      confidence: confidence,
      citations: citations,
      coreCard: metadata['core_card'] is Map
          ? Map<String, dynamic>.from(metadata['core_card'] as Map)
          : null,
      coreResult: metadata['core_result'] is Map
          ? Map<String, dynamic>.from(metadata['core_result'] as Map)
          : null,
      warnings: [
        if (metadata['warnings'] is List)
          for (final item in metadata['warnings'] as List) '$item',
      ],
      errorCode: metadata['error_code'] as String?,
      requestId: metadata['request_id'] as String?,
      sessionId: metadata['session_id'] as String?,
      createdAt: createdAt,
      streaming: false,
    );
  }
}
