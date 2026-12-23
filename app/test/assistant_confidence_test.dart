import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_request.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_response.dart';
import 'package:infinit/src/features/assistant/contracts/source_citation.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';
import 'package:infinit/src/features/assistant/guards/confidence_policy.dart';
import 'package:infinit/src/features/assistant/model/mock_model_provider.dart';
import 'package:infinit/src/features/assistant/orchestrator/orchestrator_events.dart';
import 'package:infinit/src/features/assistant/orchestrator/request_orchestrator.dart';
import 'package:infinit/src/features/assistant/reader/core_reader.dart';
import 'package:infinit/src/features/assistant/verification/verification_engine.dart';

VerificationResult _verification(VerificationStatus status) => VerificationResult(
  status: status,
  levels: {
    'core': VerificationLevel(
      ok: status == VerificationStatus.verified,
      applicable: true,
      detail: status.wireName,
    ),
  },
);

const _citation = SourceCitation(
  documentId: 'doc:1',
  title: 'Derivative rules',
  sourceUri: 'asset://doc/1',
  chunkId: 'doc:1#1',
  excerpt: 'Power rule',
);

ConfidenceEvidence _evidence(
  VerificationStatus? status, {
  required bool complete,
  bool modelUsed = false,
  bool modelMismatch = false,
  bool modelUnavailable = false,
  bool withCitation = false,
  bool cancelled = false,
}) => ConfidenceEvidence(
  verification: status == null ? null : _verification(status),
  evidenceComplete: complete,
  citations: withCitation ? const [_citation] : const [],
  modelUsed: modelUsed,
  modelMismatch: modelMismatch,
  modelUnavailable: modelUnavailable,
  cancelled: cancelled,
);

void main() {
  group('BasicConfidencePolicy discrete label matrix', () {
    const policy = BasicConfidencePolicy();

    test('depends only on verification status and evidence completeness', () {
      expect(
        policy.labelFor(
          verificationStatus: VerificationStatus.verified,
          evidenceComplete: true,
        ),
        ConfidenceLabel.high,
      );
      expect(
        policy.labelFor(
          verificationStatus: VerificationStatus.verified,
          evidenceComplete: false,
        ),
        ConfidenceLabel.medium,
      );
      expect(
        policy.labelFor(
          verificationStatus: VerificationStatus.unverified,
          evidenceComplete: true,
        ),
        ConfidenceLabel.medium,
      );
      expect(
        policy.labelFor(
          verificationStatus: VerificationStatus.unverified,
          evidenceComplete: false,
        ),
        ConfidenceLabel.low,
      );
      for (final status in [
        VerificationStatus.mismatch,
        VerificationStatus.invalidInput,
        VerificationStatus.coreError,
        null,
      ]) {
        for (final complete in [true, false]) {
          expect(
            policy.labelFor(
              verificationStatus: status,
              evidenceComplete: complete,
            ),
            ConfidenceLabel.low,
            reason: '$status complete=$complete must be LOW',
          );
        }
      }
    });

    test('never emits HIGH for UNVERIFIED, MISMATCH, INVALID_INPUT or '
        'CORE_ERROR and always keeps score null', () {
      final forbidden = [
        VerificationStatus.unverified,
        VerificationStatus.mismatch,
        VerificationStatus.invalidInput,
        VerificationStatus.coreError,
        null,
      ];
      for (final status in forbidden) {
        for (final complete in [true, false]) {
          final decision = policy.decide(
            _evidence(
              status,
              complete: complete,
              modelUsed: true,
              withCitation: true,
            ),
          );
          expect(decision.label, isNot(ConfidenceLabel.high));
          expect(decision.score, isNull);
        }
      }
      for (final status in VerificationStatus.values) {
        for (final complete in [true, false]) {
          final decision = policy.decide(
            _evidence(status, complete: complete),
          );
          expect(decision.score, isNull);
        }
      }
    });

    test('model claim flags never change the confidence level', () {
      final baselineVerified = policy.decide(
        _evidence(VerificationStatus.verified, complete: true),
      );
      final changedVerified = policy.decide(
        _evidence(
          VerificationStatus.verified,
          complete: true,
          modelUsed: true,
          modelMismatch: true,
        ),
      );
      expect(baselineVerified.label, ConfidenceLabel.high);
      expect(changedVerified.label, baselineVerified.label);

      final baselineUnverified = policy.decide(
        _evidence(VerificationStatus.unverified, complete: true),
      );
      final changedUnverified = policy.decide(
        _evidence(
          VerificationStatus.unverified,
          complete: true,
          modelUsed: true,
          modelMismatch: true,
          withCitation: true,
        ),
      );
      expect(changedUnverified.label, baselineUnverified.label);
      expect(changedUnverified.label, isNot(ConfidenceLabel.high));
    });

    test('keeps deterministic status and warning behavior', () {
      final verified = policy.decide(
        _evidence(VerificationStatus.verified, complete: true),
      );
      expect(verified.status, AssistantStatus.success);
      expect(verified.label, ConfidenceLabel.high);
      expect(verified.score, isNull);

      final fallback = policy.decide(
        _evidence(
          VerificationStatus.verified,
          complete: true,
          modelUnavailable: true,
        ),
      );
      expect(fallback.status, AssistantStatus.partial);
      expect(fallback.warnings, contains('MODEL_UNAVAILABLE'));
      expect(fallback.score, isNull);

      final mismatch = policy.decide(
        _evidence(
          VerificationStatus.mismatch,
          complete: false,
          modelMismatch: true,
          withCitation: true,
        ),
      );
      expect(mismatch.status, AssistantStatus.partial);
      expect(mismatch.label, ConfidenceLabel.low);
      expect(mismatch.warnings, contains('VERIFICATION_MISMATCH'));
      expect(mismatch.score, isNull);

      final cancelled = policy.decide(
        _evidence(VerificationStatus.verified, complete: true, cancelled: true),
      );
      expect(cancelled.status, AssistantStatus.error);
      expect(cancelled.label, ConfidenceLabel.low);
      expect(cancelled.score, isNull);

      final invalid = policy.decide(
        _evidence(VerificationStatus.invalidInput, complete: true),
      );
      expect(invalid.status, AssistantStatus.needsClarification);
      expect(invalid.label, ConfidenceLabel.low);

      final coreError = policy.decide(
        _evidence(VerificationStatus.coreError, complete: true),
      );
      expect(coreError.status, AssistantStatus.error);
      expect(coreError.label, ConfidenceLabel.low);
      expect(coreError.warnings, contains('CORE_ERROR'));
    });
  });

  group('RequestOrchestrator confidence integration', () {
    final libraryPath = NativeEngine.instance.libraryPath;
    late CoreBridge bridge;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test('verified answer is HIGH with null score; mismatch is LOW', () async {
      final goodProvider = MockModelProvider(
        chunks: const ['The answer is x = 3.'],
      );
      final good = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: goodProvider,
      );
      addTearDown(good.dispose);
      final goodEvents = <OrchestratorEvent>[];
      await for (final event in good.run(
        const AssistantRequest(text: 'solve 2*x+3=9', requestId: 'req-good'),
      )) {
        goodEvents.add(event);
      }
      final goodDecision = goodEvents.whereType<ConfidenceEvent>().single.decision;
      expect(goodDecision.label, ConfidenceLabel.high);
      expect(goodDecision.score, isNull);
      expect(goodDecision.status, AssistantStatus.success);

      final badProvider = MockModelProvider(
        chunks: const ['The answer is x = 5.'],
      );
      final bad = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: badProvider,
      );
      addTearDown(bad.dispose);
      final badEvents = <OrchestratorEvent>[];
      await for (final event in bad.run(
        const AssistantRequest(text: 'solve 2*x+3=9', requestId: 'req-bad'),
      )) {
        badEvents.add(event);
      }
      final badDecision = badEvents.whereType<ConfidenceEvent>().single.decision;
      expect(badDecision.label, ConfidenceLabel.low);
      expect(badDecision.score, isNull);
      expect(badDecision.warnings, contains('VERIFICATION_MISMATCH'));
    });
  });
}
