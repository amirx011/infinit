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
    this.evidenceComplete,
    this.coreRead,
    this.citations = const [],
    this.modelUsed = false,
    this.modelUnavailable = false,
    this.modelMismatch = false,
    this.webUnavailable = false,
    this.cancelled = false,
  });

  final VerificationResult? verification;

  /// Explicit evidence-completeness flag. When omitted it is derived only
  /// from the verification result (all applicable levels must pass).
  final bool? evidenceComplete;
  final CoreReadResult? coreRead;
  final List<SourceCitation> citations;

  /// Model flags below affect only the final response status/warnings; they
  /// never influence the discrete confidence label.
  final bool modelUsed;
  final bool modelUnavailable;
  final bool modelMismatch;
  final bool webUnavailable;
  final bool cancelled;

  bool get isEvidenceComplete {
    final explicit = evidenceComplete;
    if (explicit != null) return explicit;
    final result = verification;
    if (result == null || result.status != VerificationStatus.verified) {
      return false;
    }
    final applicable = result.levels.values.where((level) => level.applicable);
    if (applicable.isEmpty) return true;
    return applicable.every((level) => level.ok);
  }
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

  /// Always null until calibration; the discrete [label] is the only
  /// confidence signal exposed by the assistant.
  final double? score;
  final List<String> reasons;
  final List<String> warnings;
}

/// Injectable confidence policy. It can never promote UNVERIFIED to VERIFIED
/// and never derives confidence from a model claim.
abstract interface class ConfidencePolicy {
  ConfidenceDecision decide(ConfidenceEvidence evidence);
}

class BasicConfidencePolicy implements ConfidencePolicy {
  const BasicConfidencePolicy();

  /// The confidence level depends exclusively on `verification_status` and
  /// `evidence_complete`. UNVERIFIED, MISMATCH, INVALID_INPUT and CORE_ERROR
  /// can never produce HIGH; a missing verification can never produce HIGH.
  ConfidenceLabel labelFor({
    required VerificationStatus? verificationStatus,
    required bool evidenceComplete,
  }) {
    switch (verificationStatus) {
      case VerificationStatus.verified:
        return evidenceComplete
            ? ConfidenceLabel.high
            : ConfidenceLabel.medium;
      case VerificationStatus.unverified:
        return evidenceComplete ? ConfidenceLabel.medium : ConfidenceLabel.low;
      case VerificationStatus.mismatch:
      case VerificationStatus.invalidInput:
      case VerificationStatus.coreError:
      case null:
        return ConfidenceLabel.low;
    }
  }

  @override
  ConfidenceDecision decide(ConfidenceEvidence evidence) {
    final verification = evidence.verification;
    final verificationStatus = verification?.status;
    final evidenceComplete = evidence.isEvidenceComplete;
    final label = labelFor(
      verificationStatus: verificationStatus,
      evidenceComplete: evidenceComplete,
    );

    if (evidence.cancelled) {
      return const ConfidenceDecision(
        status: AssistantStatus.error,
        label: ConfidenceLabel.low,
        score: null,
        reasons: ['cancelled'],
      );
    }

    final core = evidence.coreRead;
    final hasCitations = evidence.citations.isNotEmpty;
    final coreOk = core?.ok == true;
    final verified = verification?.isVerified == true;
    final mismatch =
        verificationStatus == VerificationStatus.mismatch ||
        evidence.modelMismatch;
    final warnings = <String>[];
    if (evidence.modelUnavailable) warnings.add('MODEL_UNAVAILABLE');
    if (evidence.webUnavailable) warnings.add('WEB_UNAVAILABLE');
    if (!evidenceComplete &&
        verificationStatus != null &&
        !mismatch) {
      warnings.add('EVIDENCE_INCOMPLETE');
    }

    if (verificationStatus == VerificationStatus.invalidInput) {
      return ConfidenceDecision(
        status: AssistantStatus.needsClarification,
        label: label,
        score: null,
        warnings: warnings,
        reasons: ['verification_status=INVALID_INPUT'],
      );
    }

    if (verificationStatus == VerificationStatus.coreError) {
      return ConfidenceDecision(
        status: AssistantStatus.error,
        label: label,
        score: null,
        warnings: [...warnings, 'CORE_ERROR'],
        reasons: ['verification_status=CORE_ERROR'],
      );
    }

    if (mismatch) {
      if (verified) {
        return ConfidenceDecision(
          status: AssistantStatus.partial,
          label: label,
          score: null,
          warnings: [...warnings, 'VERIFICATION_MISMATCH'],
          reasons: [
            'verification_status=MISMATCH',
            'model claim rejected by exact verification',
          ],
        );
      }
      return ConfidenceDecision(
        status: hasCitations || coreOk
            ? AssistantStatus.partial
            : AssistantStatus.unverified,
        label: label,
        score: null,
        warnings: [...warnings, 'VERIFICATION_MISMATCH'],
        reasons: ['verification_status=MISMATCH'],
      );
    }

    if (verified) {
      if (evidence.modelUnavailable) {
        return ConfidenceDecision(
          status: AssistantStatus.partial,
          label: label,
          score: null,
          warnings: warnings,
          reasons: [
            'verification_status=VERIFIED',
            'evidence_complete=$evidenceComplete',
            'verified core result without model explanation',
          ],
        );
      }
      return ConfidenceDecision(
        status: AssistantStatus.success,
        label: label,
        score: null,
        warnings: warnings,
        reasons: [
          'verification_status=VERIFIED',
          'evidence_complete=$evidenceComplete',
          if (coreOk) 'exact core result verified',
        ],
      );
    }

    if (verificationStatus == VerificationStatus.unverified &&
        !evidence.modelUnavailable) {
      return ConfidenceDecision(
        status: AssistantStatus.unverified,
        label: label,
        score: null,
        warnings: warnings,
        reasons: [
          'verification_status=UNVERIFIED',
          'evidence_complete=$evidenceComplete',
          hasCitations
              ? 'documentation evidence without exact verification'
              : 'model knowledge without exact verification',
        ],
      );
    }

    if (evidence.modelUnavailable) {
      if (coreOk || hasCitations) {
        return ConfidenceDecision(
          status: AssistantStatus.partial,
          label: label,
          score: null,
          warnings: warnings,
          reasons: [
            'model unavailable; returning deterministic source fallback',
          ],
        );
      }
      return ConfidenceDecision(
        status: AssistantStatus.error,
        label: label,
        score: null,
        warnings: warnings,
        reasons: ['no source or model produced an answer'],
      );
    }

    if (coreOk) {
      return ConfidenceDecision(
        status: AssistantStatus.partial,
        label: label,
        score: null,
        warnings: [...warnings, 'UNVERIFIED_EXPLANATION'],
        reasons: [
          'verification_status=${verificationStatus?.wireName ?? 'NONE'}',
          'evidence_complete=$evidenceComplete',
          'core result present but explanation was not verified',
        ],
      );
    }

    return ConfidenceDecision(
      status: AssistantStatus.unverified,
      label: label,
      score: null,
      warnings: warnings,
      reasons: [
        'verification_status=${verificationStatus?.wireName ?? 'UNVERIFIED'}',
        'evidence_complete=$evidenceComplete',
      ],
    );
  }
}
