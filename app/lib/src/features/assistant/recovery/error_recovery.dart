import '../contracts/assistant_error.dart';
import '../contracts/assistant_response.dart';
import '../core/core_exceptions.dart';
import '../model/model_provider.dart';
import '../security/secure_api_key_store.dart';
import '../storage/storage_exceptions.dart';

/// Deterministic error categories covered by [ErrorRecovery].
enum RecoveryCategory {
  modelUnavailable('MODEL_UNAVAILABLE'),
  contextFull('CONTEXT_FULL'),
  coreError('CORE_ERROR'),
  webUnavailable('WEB_UNAVAILABLE'),
  invalidInput('INVALID_INPUT'),
  timeout('TIMEOUT'),
  cancelled('CANCELLED'),
  storageError('STORAGE_ERROR'),
  unauthorizedCloud('CLOUD_UNAUTHORIZED'),
  unauthorizedWeb('WEB_UNAUTHORIZED'),
  internal('INTERNAL_ERROR');

  const RecoveryCategory(this.wireName);
  final String wireName;
}

enum RecoveryFallback {
  none,
  verifiedCore,
  localEvidence,
  clarification,
  ephemeralMemory,
}

class RecoveryPolicy {
  const RecoveryPolicy({
    required this.category,
    required this.errorCode,
    required this.status,
    required this.recoverable,
    required this.retryable,
    required this.maxRetries,
    required this.fallback,
    required this.warning,
    required this.message,
    this.blockRemoteCall = false,
  });

  final RecoveryCategory category;
  final String errorCode;
  final AssistantStatus status;
  final bool recoverable;
  final bool retryable;
  final int maxRetries;
  final RecoveryFallback fallback;
  final String warning;
  final String message;
  final bool blockRemoteCall;
}

class RecoveryDecision {
  const RecoveryDecision({
    required this.policy,
    required this.status,
    required this.useLocalEvidence,
    required this.shouldRetry,
    required this.warning,
    required this.error,
  });

  final RecoveryPolicy policy;
  final AssistantStatus status;
  final bool useLocalEvidence;
  final bool shouldRetry;
  final String warning;
  final AssistantError error;
}

/// Central, deterministic recovery matrix. No automatic model-driven retry or
/// network fallback is ever scheduled; callers either degrade to verified
/// local evidence, reject, or stop.
class ErrorRecovery {
  const ErrorRecovery();

  static const _modelUnavailable = RecoveryPolicy(
    category: RecoveryCategory.modelUnavailable,
    errorCode: AssistantErrorCode.modelUnavailable,
    status: AssistantStatus.partial,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.localEvidence,
    warning: AssistantErrorCode.modelUnavailable,
    message:
        'The model provider is unavailable; returning verified local sources only.',
  );

  static const _contextFull = RecoveryPolicy(
    category: RecoveryCategory.contextFull,
    errorCode: AssistantErrorCode.contextFull,
    status: AssistantStatus.error,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.localEvidence,
    warning: AssistantErrorCode.contextFull,
    message:
        'The model context window is full; increase n_ctx and return the '
        'verified local result.',
  );

  static const _coreError = RecoveryPolicy(
    category: RecoveryCategory.coreError,
    errorCode: AssistantErrorCode.coreError,
    status: AssistantStatus.partial,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.localEvidence,
    warning: AssistantErrorCode.coreError,
    message: 'The exact core failed; returning available local evidence only.',
  );

  static const _webUnavailable = RecoveryPolicy(
    category: RecoveryCategory.webUnavailable,
    errorCode: AssistantErrorCode.webUnavailable,
    status: AssistantStatus.partial,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.localEvidence,
    warning: AssistantErrorCode.webUnavailable,
    message: 'Web search is unavailable; continuing with local sources only.',
    blockRemoteCall: true,
  );

  static const _invalidInput = RecoveryPolicy(
    category: RecoveryCategory.invalidInput,
    errorCode: AssistantErrorCode.invalidInput,
    status: AssistantStatus.rejected,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.clarification,
    warning: AssistantErrorCode.invalidInput,
    message: 'The request is empty or invalid; clarify the input and retry.',
  );

  static const _timeout = RecoveryPolicy(
    category: RecoveryCategory.timeout,
    errorCode: AssistantErrorCode.timeout,
    status: AssistantStatus.error,
    recoverable: true,
    retryable: true,
    maxRetries: 1,
    fallback: RecoveryFallback.verifiedCore,
    warning: AssistantErrorCode.timeout,
    message: 'The request timed out before a complete answer was produced.',
  );

  static const _cancelled = RecoveryPolicy(
    category: RecoveryCategory.cancelled,
    errorCode: AssistantErrorCode.cancelled,
    status: AssistantStatus.error,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.none,
    warning: AssistantErrorCode.cancelled,
    message: 'The request was cancelled.',
  );

  static const _storageError = RecoveryPolicy(
    category: RecoveryCategory.storageError,
    errorCode: AssistantErrorCode.storageError,
    status: AssistantStatus.partial,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.ephemeralMemory,
    warning: AssistantErrorCode.storageError,
    message:
        'Local storage is unavailable; continuing without persisting this turn.',
  );

  static const _unauthorizedCloud = RecoveryPolicy(
    category: RecoveryCategory.unauthorizedCloud,
    errorCode: AssistantErrorCode.cloudUnauthorized,
    status: AssistantStatus.partial,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.localEvidence,
    warning: AssistantErrorCode.cloudUnauthorized,
    message:
        'Cloud providers are disabled in privacy settings; no remote request was sent.',
    blockRemoteCall: true,
  );

  static const _unauthorizedWeb = RecoveryPolicy(
    category: RecoveryCategory.unauthorizedWeb,
    errorCode: AssistantErrorCode.webUnauthorized,
    status: AssistantStatus.partial,
    recoverable: true,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.localEvidence,
    warning: AssistantErrorCode.webUnauthorized,
    message:
        'Web search is disabled in privacy settings; no remote request was sent.',
    blockRemoteCall: true,
  );

  static const _internal = RecoveryPolicy(
    category: RecoveryCategory.internal,
    errorCode: AssistantErrorCode.internal,
    status: AssistantStatus.error,
    recoverable: false,
    retryable: false,
    maxRetries: 0,
    fallback: RecoveryFallback.none,
    warning: AssistantErrorCode.internal,
    message: 'The request could not be completed.',
  );

  RecoveryPolicy policyFor(RecoveryCategory category) => switch (category) {
    RecoveryCategory.modelUnavailable => _modelUnavailable,
    RecoveryCategory.contextFull => _contextFull,
    RecoveryCategory.coreError => _coreError,
    RecoveryCategory.webUnavailable => _webUnavailable,
    RecoveryCategory.invalidInput => _invalidInput,
    RecoveryCategory.timeout => _timeout,
    RecoveryCategory.cancelled => _cancelled,
    RecoveryCategory.storageError => _storageError,
    RecoveryCategory.unauthorizedCloud => _unauthorizedCloud,
    RecoveryCategory.unauthorizedWeb => _unauthorizedWeb,
    RecoveryCategory.internal => _internal,
  };

  RecoveryPolicy policyForCode(String code) {
    final normalized = code.trim().toUpperCase();
    if (normalized == AssistantErrorCode.coreTimeout ||
        normalized == 'TIMED_OUT' ||
        normalized == 'CORE_TIMEOUT') {
      return _timeout;
    }
    if (normalized == 'CORE_UNAVAILABLE' || normalized == 'CORE_FAILED') {
      return _coreError;
    }
    if (normalized == 'MODEL_DISABLED' ||
        normalized == 'PROVIDER_UNAVAILABLE') {
      return _modelUnavailable;
    }
    if (normalized == 'CONTEXT_OVERFLOW' ||
        normalized == 'ASSISTANT.ERR.CONTEXT_FULL') {
      return _contextFull;
    }
    if (normalized == 'CLOUD_DISABLED' ||
        normalized == 'CLOUD_DISABLED_BY_SETTINGS') {
      return _unauthorizedCloud;
    }
    if (normalized == 'WEB_DISABLED' ||
        normalized == 'WEB_DISABLED_BY_SETTINGS') {
      return _unauthorizedWeb;
    }
    for (final category in RecoveryCategory.values) {
      if (category.wireName == normalized) return policyFor(category);
    }
    if (normalized == AssistantErrorCode.guardRejected ||
        normalized == AssistantErrorCode.rejected ||
        normalized == AssistantErrorCode.needsClarification) {
      return _invalidInput;
    }
    if (normalized == 'NETWORK_ERROR' || normalized == 'KEYRING_UNAVAILABLE') {
      return _storageError;
    }
    return _internal;
  }

  /// Maps typed exceptions to the same deterministic recovery matrix.
  RecoveryDecision decideForError(
    Object error, {
    bool hasVerifiedEvidence = false,
    bool hasLocalEvidence = false,
  }) {
    final String code;
    if (error is CoreTimeoutException) {
      code = AssistantErrorCode.timeout;
    } else if (error is CoreCancelledException) {
      code = AssistantErrorCode.cancelled;
    } else if (error is CoreBridgeException) {
      code = error.code;
    } else if (error is ModelProviderException) {
      code = error.code;
    } else if (error is AssistantStorageException ||
        error is SecureKeyStoreException) {
      code = AssistantErrorCode.storageError;
    } else {
      code = AssistantErrorCode.internal;
    }
    return decide(
      code,
      hasVerifiedEvidence: hasVerifiedEvidence,
      hasLocalEvidence: hasLocalEvidence,
    );
  }

  RecoveryDecision decide(
    String code, {
    bool hasVerifiedEvidence = false,
    bool hasLocalEvidence = false,
  }) {
    final policy = policyForCode(code);
    final hasEvidence = hasVerifiedEvidence || hasLocalEvidence;
    final usesLocal = policy.fallback != RecoveryFallback.none &&
        policy.fallback != RecoveryFallback.clarification;
    final status = switch (policy.category) {
      RecoveryCategory.invalidInput => policy.status,
      RecoveryCategory.cancelled => AssistantStatus.error,
      RecoveryCategory.webUnavailable ||
      RecoveryCategory.unauthorizedWeb => hasEvidence
          ? AssistantStatus.partial
          : policy.status,
      RecoveryCategory.timeout ||
      RecoveryCategory.modelUnavailable ||
      RecoveryCategory.contextFull ||
      RecoveryCategory.coreError ||
      RecoveryCategory.unauthorizedCloud =>
        hasEvidence ? AssistantStatus.partial : AssistantStatus.error,
      RecoveryCategory.storageError =>
        hasEvidence ? AssistantStatus.partial : policy.status,
      RecoveryCategory.internal => AssistantStatus.error,
    };
    return RecoveryDecision(
      policy: policy,
      status: status,
      useLocalEvidence: hasEvidence && usesLocal,
      shouldRetry: policy.retryable && policy.maxRetries > 0,
      warning: policy.warning,
      error: AssistantError(
        code: policy.errorCode,
        message: policy.message,
        recoverable: policy.recoverable,
      ),
    );
  }
}
