import '../contracts/assistant_request.dart';
import '../contracts/assistant_response.dart';

/// Decision returned by an [InputGuard] before any source or model runs.
class InputGuardDecision {
  const InputGuardDecision._({
    required this.allowed,
    required this.text,
    this.status,
    this.code = '',
    this.message = '',
  });

  const InputGuardDecision.allow(String text) : this._(allowed: true, text: text);

  const InputGuardDecision.reject({
    required String code,
    required String message,
    AssistantStatus status = AssistantStatus.rejected,
  }) : this._(
         allowed: false,
         text: '',
         status: status,
         code: code,
         message: message,
       );

  final bool allowed;
  final String text;
  final AssistantStatus? status;
  final String code;
  final String message;
}

/// Injectable first-stage guard. Phase 4 provides an honest basic
/// implementation; Phase 5 can replace it without touching the orchestrator.
abstract interface class InputGuard {
  Future<InputGuardDecision> evaluate(AssistantRequest request);
}

/// Rejects empty/oversized input and normalises line endings. It never
/// forwards raw control characters and performs no model calls.
class BasicInputGuard implements InputGuard {
  const BasicInputGuard({this.maxChars = 16000});

  final int maxChars;

  @override
  Future<InputGuardDecision> evaluate(AssistantRequest request) async {
    final normalized = request.text
        .replaceAll('\r\n', '\n')
        .replaceAll('\r', '\n')
        .split('\n')
        .map((line) => line.trim())
        .join('\n')
        .trim();
    if (normalized.isEmpty) {
      return const InputGuardDecision.reject(
        code: 'INVALID_INPUT',
        message: 'The request is empty.',
        status: AssistantStatus.needsClarification,
      );
    }
    if (normalized.length > maxChars) {
      return const InputGuardDecision.reject(
        code: 'GUARD_REJECTED',
        message: 'The request is too long.',
      );
    }
    final cleaned = normalized
        .replaceAll(RegExp(r'[\u0000-\u0008\u000B\u000C\u000E-\u001F]'), '')
        .trim();
    if (cleaned.isEmpty) {
      return const InputGuardDecision.reject(
        code: 'INVALID_INPUT',
        message: 'The request has no readable content.',
        status: AssistantStatus.needsClarification,
      );
    }
    return InputGuardDecision.allow(cleaned);
  }
}
