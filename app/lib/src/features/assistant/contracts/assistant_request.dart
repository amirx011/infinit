import 'contract_version.dart';

/// Versioned input contract for one assistant turn.
class AssistantRequest {
  const AssistantRequest({
    this.version = kAssistantContractVersion,
    required this.text,
    this.requestId = '',
    this.sessionId,
    this.locale = 'en',
    this.context = const {},
    this.options = const {},
    this.createdAt,
  });

  final int version;
  final String text;
  final String requestId;
  final String? sessionId;
  final String locale;
  final Map<String, dynamic> context;
  final Map<String, dynamic> options;
  final DateTime? createdAt;

  factory AssistantRequest.fromJson(Map<String, dynamic> json) {
    final version = readAssistantContractVersion(json);
    checkAssistantContractVersion(version);
    final sessionRaw = json['session_id'];
    final createdRaw = json['created_at'];
    return AssistantRequest(
      version: version,
      text: requireJsonString(json['text'], 'text', allowEmpty: true),
      requestId: readJsonString(json['request_id']),
      sessionId: sessionRaw is String && sessionRaw.isNotEmpty
          ? sessionRaw
          : null,
      locale: readJsonString(json['locale'], fallback: 'en'),
      context: copyJsonMap(json['context']),
      options: copyJsonMap(json['options']),
      createdAt: createdRaw is String ? DateTime.tryParse(createdRaw) : null,
    );
  }

  Map<String, dynamic> toJson() => {
    'version': version,
    'request_id': requestId,
    'session_id': sessionId,
    'text': text,
    'locale': locale,
    'context': context,
    'options': options,
    if (createdAt != null) 'created_at': createdAt!.toUtc().toIso8601String(),
  };

  AssistantRequest copyWith({
    String? text,
    String? requestId,
    String? sessionId,
    String? locale,
    Map<String, dynamic>? context,
    Map<String, dynamic>? options,
    DateTime? createdAt,
  }) => AssistantRequest(
    version: version,
    text: text ?? this.text,
    requestId: requestId ?? this.requestId,
    sessionId: sessionId ?? this.sessionId,
    locale: locale ?? this.locale,
    context: context ?? this.context,
    options: options ?? this.options,
    createdAt: createdAt ?? this.createdAt,
  );

  @override
  String toString() => 'AssistantRequest($requestId, ${text.length} chars)';
}
