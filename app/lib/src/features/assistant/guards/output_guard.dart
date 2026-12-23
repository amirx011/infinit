import '../contracts/assistant_error.dart';
import '../contracts/assistant_response.dart';
import '../contracts/contract_version.dart';
import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../security/sensitive_data_redactor.dart';

class OutputGuardInput {
  const OutputGuardInput({
    required this.response,
    this.verifyCitation,
    this.protectedPrompt,
  });

  final AssistantResponse response;
  final bool Function(SourceCitation citation)? verifyCitation;

  /// System prompt text that must never appear in the user-facing answer.
  final String? protectedPrompt;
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

/// Injectable final output guard. It enforces schema validity, citation
/// integrity against the retrieved sources, system-prompt leak prevention,
/// explicit uncertainty disclosure for UNVERIFIED/MISMATCH, and redaction of
/// errors, warnings, metadata and verification diagnostics.
abstract interface class OutputGuard {
  Future<OutputGuardResult> evaluate(OutputGuardInput input);
}

class BasicOutputGuard implements OutputGuard {
  const BasicOutputGuard();

  static const List<String> _defaultProtectedFragments = [
    'You are the Infinit math reasoning assistant.',
    'You only explain the compact exact-core summary and documentation '
        'excerpts supplied below.',
    'Never invent, approximate or recompute a mathematical result.',
    'If an exact result is provided, rely on it verbatim.',
    'Never request tools, files or internal code.',
    'Do not present a different mathematical result than the exact_core '
        'result',
  ];

  static final RegExp _uncertaintyMarkers = RegExp(
    r'(?:\b(?:unverified|not\s+verified|unconfirmed|not\s+confirmed|'
    r'uncertain(?:ty)?|mismatch(?:ed)?|does\s+not\s+match|did\s+not\s+match|'
    r'conflict(?:s|ed)?|discrepan(?:cy|t))\b|'
    '(?:\u062a\u0623\u06cc\u06cc\u062f\\s+\u0646\u0634\u062f\u0647|\u062a\u0627\u06cc\u06cc\u062f\\s+\u0646\u0634\u062f\u0647|\u062a\u0623\u06cc\u06cc\u062f\\s+\u0646\u0645\u06cc\\s*\u0634\u0648\u062f|\u0639\u062f\u0645\\s+\u0642\u0637\u0639\u06cc\u062a|'
    '\u0645\u0637\u0627\u0628\u0642\u062a\\s+\u0646\u062f\u0627\u0631\u062f|\u0646\u0627\u0633\u0627\u0632\u06af\u0627\u0631|\u0627\u062e\u062a\u0644\u0627\u0641|\u0645\u0637\u0627\u0628\u0642\\s+\u0646\u06cc\u0633\u062a|\u0646\u0627\u0645\u0637\u0645\u0626\u0646))',
    caseSensitive: false,
    unicode: true,
  );

  @override
  Future<OutputGuardResult> evaluate(OutputGuardInput input) async {
    final response = input.response;
    final warnings = <String>[];

    final schemaError = _validateSchema(response);
    if (schemaError != null) {
      return OutputGuardResult(
        allowed: false,
        response: response.copyWith(
          status: AssistantStatus.error,
          text: '',
          error: schemaError,
        ),
        error: schemaError,
        warnings: const ['OUTPUT_SCHEMA_INVALID'],
      );
    }

    final verifier = input.verifyCitation;
    var citations = response.citations;
    if (citations.isNotEmpty) {
      final kept = <SourceCitation>[];
      var invalid = 0;
      var removed = 0;
      for (final citation in citations) {
        if (!_validCitationFields(citation)) {
          invalid++;
          continue;
        }
        if (verifier == null) {
          removed++;
          continue;
        }
        var verified = false;
        try {
          verified = verifier(citation);
        } catch (_) {
          verified = false;
        }
        if (verified) {
          kept.add(citation);
        } else {
          removed++;
        }
      }
      if (invalid > 0) {
        citations = kept;
        warnings.add('CITATION_INVALID');
        warnings.add('CITATION_REMOVED');
      }
      if (removed > 0) {
        citations = kept;
        warnings.add('CITATION_REMOVED');
      }
      if (invalid == 0 && removed == 0) {
        citations = kept;
      }
    }

    if (_containsProtectedPrompt(response.text, input.protectedPrompt)) {
      const error = AssistantError(
        code: AssistantErrorCode.guardRejected,
        message: 'The response contained protected system instructions.',
      );
      return OutputGuardResult(
        allowed: false,
        response: response.copyWith(
          status: AssistantStatus.error,
          text: '',
          citations: citations,
          error: error,
          warnings: [...response.warnings, ...warnings, 'SYSTEM_PROMPT_LEAK'],
        ),
        error: error,
        warnings: [...warnings, 'SYSTEM_PROMPT_LEAK'],
      );
    }

    var text = response.text;
    final verificationStatus = response.verification?.status;
    final needsDisclosure =
        verificationStatus == VerificationStatus.unverified ||
        verificationStatus == VerificationStatus.mismatch ||
        response.status == AssistantStatus.unverified ||
        response.status == AssistantStatus.partial &&
            verificationStatus == null;
    if (needsDisclosure && !_uncertaintyMarkers.hasMatch(text)) {
      final kind = verificationStatus == VerificationStatus.mismatch
          ? 'MISMATCH'
          : 'UNVERIFIED';
      text = text.trim().isEmpty
          ? 'Uncertainty: verification status is $kind; this answer is not '
                'guaranteed to be exact.'
          : '${text.trimRight()}\n\nUncertainty: verification status is '
                '$kind; this answer is not guaranteed to be exact.';
      warnings.add('UNCERTAINTY_DISCLOSURE_ADDED');
    }

    final redactedWarnings = <String>[
      for (final warning in [...response.warnings, ...warnings])
        SensitiveDataRedactor.redact(warning),
    ];
    final redactedError = response.error == null
        ? null
        : SensitiveDataRedactor.redactError(response.error!);
    final redactedVerification = response.verification == null
        ? null
        : SensitiveDataRedactor.redactVerification(response.verification!);
    final updated = response.copyWith(
      text: text,
      citations: citations,
      error: redactedError,
      verification: redactedVerification,
      warnings: redactedWarnings,
      metadata: SensitiveDataRedactor.redactMap(response.metadata),
    );
    return OutputGuardResult(
      allowed: true,
      response: updated,
      warnings: warnings,
    );
  }

  AssistantError? _validateSchema(AssistantResponse response) {
    if (response.version < 1 || response.version > kAssistantContractVersion) {
      return AssistantError(
        code: AssistantErrorCode.internal,
        message:
            'unsupported assistant response version: ${response.version}',
      );
    }
    final error = response.error;
    if (error != null &&
        (error.code.trim().isEmpty || error.message.trim().isEmpty)) {
      return const AssistantError(
        code: AssistantErrorCode.internal,
        message: 'error record is missing a code or message',
      );
    }
    final requiresError =
        response.status == AssistantStatus.error ||
        response.status == AssistantStatus.rejected ||
        response.status == AssistantStatus.needsClarification;
    if (requiresError && error == null) {
      return AssistantError(
        code: AssistantErrorCode.internal,
        message:
            '${response.status.wireName.toLowerCase()} response was composed '
            'without an error record',
      );
    }
    if (response.status == AssistantStatus.error &&
        response.text.trim().isEmpty &&
        response.error == null) {
      return const AssistantError(
        code: AssistantErrorCode.internal,
        message: 'empty error response',
      );
    }
    return null;
  }

  bool _validCitationFields(SourceCitation citation) {
    if (citation.version < 1 ||
        citation.version > kAssistantContractVersion) {
      return false;
    }
    return citation.documentId.trim().isNotEmpty &&
        citation.title.trim().isNotEmpty &&
        citation.sourceUri.trim().isNotEmpty &&
        citation.chunkId.trim().isNotEmpty;
  }

  bool _containsProtectedPrompt(String text, String? protectedPrompt) {
    if (text.trim().isEmpty) return false;
    final lower = text.toLowerCase();
    for (final fragment in _defaultProtectedFragments) {
      if (lower.contains(fragment.toLowerCase())) return true;
    }
    if (protectedPrompt == null) return false;
    for (final line in protectedPrompt.split('\n')) {
      final fragment = line.trim();
      if (fragment.length >= 24 && lower.contains(fragment.toLowerCase())) {
        return true;
      }
    }
    return false;
  }
}
