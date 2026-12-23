import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../reader/core_reader.dart';

enum ConfidenceLabel {
  high('HIGH'),
  medium('MEDIUM'),
  low('LOW');

  const ConfidenceLabel(this.wireName);
  final String wireName;
}

/// Evidence passed to the confidence policy after verification and before the
/// response is composed. No model-supplied score is accepted here.
class ConfidenceEvidence {
  const ConfidenceEvidence({
    required this.verification,
    this.coreRead,
    this.citations = const [],
    this.modelUsed = false,
    this.modelUnavailable = false,
    this.modelMismatch = false,
    this.webUnavailable = false,
    this.cancelled = false,
  });

  final VerificationResult? verification;
  final CoreReadResult? coreRead;
  final List<SourceCitation> citations;
  final bool modelUsed;
  final bool modelUnavailable;
  final bool modelMismatch;
  final bool webUnavailable;
  final bool cancelled;
}

class ConfidenceDecision {
  const ConfidenceDecision({
    required this.status,
    required this.label,
    this.score,
    this.reasons = const [],
    this.warnings = const [],
  });

  final AssistantStatus status;
  final ConfidenceLabel label;

  /// Kept null until calibrated; discrete [label] is phase 4's only signal.
  final double? score;
  final List<String> reasons;
  final List<String> warnings;
}

/// Injectable confidence policy. It can never promote UNVERIFIED to VERIFIED.
abstract interface class ConfidencePolicy {
  ConfidenceDecision decide(ConfidenceEvidence evidence);
}

class BasicConfidencePolicy implements ConfidencePolicy {
  const BasicConfidencePolicy();

  @override
  ConfidenceDecision decide(ConfidenceEvidence evidence) {
    if (evidence.cancelled) {
      return const ConfidenceDecision(
        status: AssistantStatus.error,
        label: ConfidenceLabel.low,
        reasons: ['cancelled'],
      );
    }
    final verification = evidence.verification;
    final core = evidence.coreRead;
    final hasCitations = evidence.citations.isNotEmpty;
    final coreOk = core?.ok == true;
    final verified = verification?.isVerified == true;
    final mismatch = evidence.modelMismatch ||
        verification?.status == VerificationStatus.mismatch;
    final warnings = <String>[];
    if (evidence.modelUnavailable) warnings.add('MODEL_UNAVAILABLE');
    if (evidence.webUnavailable) warnings.add('WEB_UNAVAILABLE');

    if (mismatch) {
      if (verified) {
        return ConfidenceDecision(
          status: AssistantStatus.partial,
          label: ConfidenceLabel.medium,
          warnings: [...warnings, 'VERIFICATION_MISMATCH'],
          reasons: ['model claim rejected by exact verification'],
        );
      }
      return ConfidenceDecision(
        status: hasCitations || coreOk
            ? AssistantStatus.partial
            : AssistantStatus.unverified,
        label: ConfidenceLabel.low,
        warnings: [...warnings, 'VERIFICATION_MISMATCH'],
        reasons: ['model claim mismatched the verified result'],
      );
    }

    if (verified) {
      if (evidence.modelUnavailable) {
        return ConfidenceDecision(
          status: AssistantStatus.partial,
          label: ConfidenceLabel.medium,
          warnings: warnings,
          reasons: ['verified core result without model explanation'],
        );
      }
      return ConfidenceDecision(
        status: AssistantStatus.success,
        label: ConfidenceLabel.high,
        warnings: warnings,
        reasons: [if (coreOk) 'exact core result verified'],
      );
    }

    if (evidence.modelUnavailable) {
      if (coreOk || hasCitations) {
        return ConfidenceDecision(
          status: AssistantStatus.partial,
          label: coreOk ? ConfidenceLabel.medium : ConfidenceLabel.low,
          warnings: warnings,
          reasons: [
            'model unavailable; returning deterministic source fallback',
          ],
        );
      }
      return ConfidenceDecision(
        status: AssistantStatus.error,
        label: ConfidenceLabel.low,
        warnings: warnings,
        reasons: ['no source or model produced an answer'],
      );
    }

    if (coreOk) {
      return ConfidenceDecision(
        status: AssistantStatus.partial,
        label: ConfidenceLabel.low,
        warnings: [...warnings, 'UNVERIFIED_EXPLANATION'],
        reasons: ['core result present but explanation was not verified'],
      );
    }

    return ConfidenceDecision(
      status: AssistantStatus.unverified,
      label: hasCitations ? ConfidenceLabel.medium : ConfidenceLabel.low,
      warnings: warnings,
      reasons: [
        hasCitations
            ? 'documentation evidence without exact verification'
            : 'model knowledge without exact verification',
      ],
    );
  }
}
