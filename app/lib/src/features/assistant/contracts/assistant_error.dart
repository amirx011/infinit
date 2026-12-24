import 'contract_version.dart';

/// Wire error categories shared with the orchestrator and UI.
abstract final class AssistantErrorCode {
  static const String modelUnavailable = 'MODEL_UNAVAILABLE';
  static const String contextFull = 'CONTEXT_FULL';
  static const String coreError = 'CORE_ERROR';
  static const String coreTimeout = 'CORE_TIMEOUT';
  static const String timeout = 'TIMEOUT';
  static const String webUnavailable = 'WEB_UNAVAILABLE';
  static const String webUnauthorized = 'WEB_UNAUTHORIZED';
  static const String cloudUnauthorized = 'CLOUD_UNAUTHORIZED';
  static const String storageError = 'STORAGE_ERROR';
  static const String invalidInput = 'INVALID_INPUT';
  static const String cancelled = 'CANCELLED';
  static const String rejected = 'REJECTED';
  static const String needsClarification = 'NEEDS_CLARIFICATION';
  static const String guardRejected = 'GUARD_REJECTED';
  static const String internal = 'INTERNAL_ERROR';
}

class AssistantError {
  const AssistantError({
    this.version = kAssistantContractVersion,
    required this.code,
    required this.message,
    this.details = const {},
    this.recoverable = false,
  });

  final int version;
  final String code;
  final String message;
  final Map<String, dynamic> details;
  final bool recoverable;

  factory AssistantError.fromJson(Map<String, dynamic> json) {
    final version = readAssistantContractVersion(json);
    return AssistantError(
      version: version,
      code: requireJsonString(json['code'], 'code'),
      message: requireJsonString(json['message'], 'message'),
      details: copyJsonMap(json['details']),
      recoverable: json['recoverable'] == true,
    );
  }

  Map<String, dynamic> toJson() => {
    'version': version,
    'code': code,
    'message': message,
    'details': details,
    'recoverable': recoverable,
  };

  @override
  String toString() => 'AssistantError($code: $message)';
}
