import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../guards/confidence_policy.dart';
import '../reader/core_reader.dart';
import '../web/web_search_provider.dart';

/// Deterministic pipeline stages in execution order.
enum OrchestratorStage {
  receive('RECEIVE'),
  inputGuard('INPUT_GUARD'),
  intentScope('INTENT_SCOPE'),
  sourceSelection('SOURCE_SELECTION'),
  sourceEval('SOURCE_EVAL'),
  webSearch('WEB_SEARCH'),
  modelGeneration('MODEL_GENERATION'),
  verification('VERIFICATION'),
  confidencePolicy('CONFIDENCE_POLICY'),
  outputGuard('OUTPUT_GUARD'),
  responseComposer('RESPONSE_COMPOSER');

  const OrchestratorStage(this.wireName);
  final String wireName;
}

sealed class OrchestratorEvent {
  const OrchestratorEvent({required this.requestId, required this.stage});

  final String requestId;
  final OrchestratorStage stage;
}

class OrchestratorStageEvent extends OrchestratorEvent {
  const OrchestratorStageEvent({
    required super.requestId,
    required super.stage,
    this.data = const {},
  });

  final Map<String, dynamic> data;
}

/// Immediate card for an exact C++ core result.  Emitted before any model
/// token so the UI can show verified mathematics independently of the LLM.
class CoreCardEvent extends OrchestratorEvent {
  const CoreCardEvent({
    required super.requestId,
    required this.read,
    required this.card,
    required this.verified,
  }) : super(stage: OrchestratorStage.sourceEval);

  final CoreReadResult read;
  final Map<String, dynamic> card;
  final bool verified;
}

class SourcesEvent extends OrchestratorEvent {
  const SourcesEvent({
    required super.requestId,
    required this.citations,
  }) : super(stage: OrchestratorStage.sourceEval);

  final List<SourceCitation> citations;
}

class WebSearchEvent extends OrchestratorEvent {
  const WebSearchEvent({
    required super.requestId,
    required this.result,
  }) : super(stage: OrchestratorStage.webSearch);

  final WebSearchResult result;
}

/// One streamed piece of the model explanation.  These deltas are provisional
/// until verification and the final [OrchestratorResponseEvent].
class ModelTextDeltaEvent extends OrchestratorEvent {
  const ModelTextDeltaEvent({
    required super.requestId,
    required this.delta,
  }) : super(stage: OrchestratorStage.modelGeneration);

  final String delta;
}

class VerificationEvent extends OrchestratorEvent {
  const VerificationEvent({
    required super.requestId,
    required this.verification,
    required this.mismatch,
    this.correctedText,
  }) : super(stage: OrchestratorStage.verification);

  final VerificationResult? verification;
  final bool mismatch;
  final String? correctedText;
}

class ConfidenceEvent extends OrchestratorEvent {
  const ConfidenceEvent({
    required super.requestId,
    required this.decision,
  }) : super(stage: OrchestratorStage.confidencePolicy);

  final ConfidenceDecision decision;
}

class OrchestratorResponseEvent extends OrchestratorEvent {
  const OrchestratorResponseEvent({
    required super.requestId,
    required this.response,
  }) : super(stage: OrchestratorStage.responseComposer);

  final AssistantResponse response;
}
