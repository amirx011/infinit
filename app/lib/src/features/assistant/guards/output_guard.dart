import '../contracts/assistant_error.dart';
import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';

class OutputGuardInput {
  const OutputGuardInput({required this.response, this.verifyCitation});

  final AssistantResponse response;
  final bool Function(SourceCitation citation)? verifyCitation;
}

class OutputGuardResult {
  const OutputGuardResult({
    required this.allowed,
    required this.response,
    this.error,
    this.warnings = const [],
  });

  final bool allowed;
  final AssistantResponse response;
  final AssistantError? error;
  final List<String> warnings;
}

/// Injectable final output guard. Phase 4 enforces schema basics and exact
/// citation identity; Phase 5 can add uncertainty/ethics enforcement.
abstract interface class OutputGuard {
  Future<OutputGuardResult> evaluate(OutputGuardInput input);
}

class BasicOutputGuard implements OutputGuard {
  const BasicOutputGuard();

  @override
  Future<OutputGuardResult> evaluate(OutputGuardInput input) async {
    final response = input.response;
    final warnings = <String>[];
    final verifier = input.verifyCitation;
    var citations = response.citations;
    if (verifier != null) {
      final kept = <SourceCitation>[];
      var removed = 0;
      for (final citation in citations) {
        if (verifier(citation)) {
          kept.add(citation);
        } else {
          removed++;
        }
      }
      if (removed > 0) {
        citations = kept;
        warnings.add('CITATION_REMOVED');
      }
    }
    if (response.status == AssistantStatus.error && response.error == null) {
      return OutputGuardResult(
        allowed: false,
        response: response,
        error: const AssistantError(
          code: AssistantErrorCode.internal,
          message: 'error response was composed without an error record',
        ),
        warnings: warnings,
      );
    }
    final updated = response.copyWith(
      citations: citations,
      warnings: [...response.warnings, ...warnings],
    );
    return OutputGuardResult(
      allowed: true,
      response: updated,
      warnings: warnings,
    );
  }
}
