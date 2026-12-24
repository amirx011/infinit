// ignore_for_file: prefer_initializing_formals
import 'dart:async';

import '../contracts/assistant_error.dart';
import '../contracts/assistant_request.dart';
import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';
import '../core/core_bridge.dart';
import '../data/llm_engine.dart';
import '../guards/confidence_policy.dart';
import '../guards/domain_scope_guard.dart';
import '../guards/ethical_guard.dart';
import '../guards/input_guard.dart';
import '../guards/output_guard.dart';
import '../harness/intent_router.dart';
import '../knowledge/knowledge_retriever.dart';
import '../model/model_provider.dart';
import '../reader/core_reader.dart';
import '../recovery/error_recovery.dart';
import '../security/privacy_policy.dart';
import '../security/sensitive_data_redactor.dart';
import '../summarizer/context_summarizer.dart';
import '../verification/verification_engine.dart';
import '../web/web_search_provider.dart';
import 'core_claim_verifier.dart';
import 'core_request_planner.dart';
import 'orchestrator_context.dart';
import 'orchestrator_events.dart';

part 'orchestrator_pipeline.dart';

class _RunState {
  _RunState(this.requestId);

  final String requestId;
  bool cancelled = false;
  CoreCancelToken? coreToken;
  WebSearchCancelToken? webToken;
}

class _Cancelled implements Exception {
  const _Cancelled();
}

/// Deterministic request pipeline.  Every source is selected and executed by
/// this orchestrator; the model only explains the compact context it is given
/// and never chooses tools.
class RequestOrchestrator {
  RequestOrchestrator({
    CoreReader? coreReader,
    VerificationEngine? verificationEngine,
    KnowledgeRetriever? knowledgeRetriever,
    WebSearchProvider? webSearchProvider,
    ModelProvider? modelProvider,
    InputGuard inputGuard = const BasicInputGuard(),
    EthicalGuard ethicalGuard = const BasicEthicalGuard(),
    DomainScopeGuard domainScopeGuard = const BasicDomainScopeGuard(),
    ConfidencePolicy confidencePolicy = const BasicConfidencePolicy(),
    OutputGuard outputGuard = const BasicOutputGuard(),
    PrivacyGate? privacyGate,
    AssistantIntentRouter router = const AssistantIntentRouter(),
    ContextSummarizer summarizer = const ContextSummarizer(),
    CoreRequestPlanner planner = const CoreRequestPlanner(),
    ModelClaimExtractor claimExtractor = const ModelClaimExtractor(),
    CoreClaimVerifier claimVerifier = const CoreClaimVerifier(),
  }) : _coreReader = coreReader,
       _verificationEngine = verificationEngine,
       _knowledgeRetriever = knowledgeRetriever,
       _webSearchProvider = webSearchProvider,
       _modelProvider = modelProvider,
       _inputGuard = inputGuard,
       _ethicalGuard = ethicalGuard,
       _domainScopeGuard = domainScopeGuard,
       _confidencePolicy = confidencePolicy,
       _outputGuard = outputGuard,
       _privacyGate = privacyGate,
       _router = router,
       _summarizer = summarizer,
       _planner = planner,
       _claimExtractor = claimExtractor,
       _claimVerifier = claimVerifier;

  CoreReader? _coreReader;
  VerificationEngine? _verificationEngine;
  final KnowledgeRetriever? _knowledgeRetriever;
  final WebSearchProvider? _webSearchProvider;
  final ModelProvider? _modelProvider;
  final InputGuard _inputGuard;
  final EthicalGuard _ethicalGuard;
  final DomainScopeGuard _domainScopeGuard;
  final ConfidencePolicy _confidencePolicy;
  final OutputGuard _outputGuard;
  final PrivacyGate? _privacyGate;
  final AssistantIntentRouter _router;
  final ContextSummarizer _summarizer;
  final CoreRequestPlanner _planner;
  final ModelClaimExtractor _claimExtractor;
  final CoreClaimVerifier _claimVerifier;
  CoreBridge? _ownedBridge;
  _RunState? _active;

  void _ensureCore() {
    final reader = _coreReader;
    final verifier = _verificationEngine;
    if (reader != null && verifier != null) return;
    if (reader != null) {
      _verificationEngine = VerificationEngine(bridge: reader.bridge);
      return;
    }
    if (verifier != null) {
      _coreReader = CoreReader(bridge: verifier.bridge);
      return;
    }
    final bridge = CoreBridge();
    _ownedBridge = bridge;
    _coreReader = CoreReader(bridge: bridge);
    _verificationEngine = VerificationEngine(bridge: bridge);
  }

  Stream<OrchestratorEvent> run(AssistantRequest request) async* {
    final state = _RunState(request.requestId);
    _active = state;
    try {
      await for (final event in _pipeline(request, state)) {
        yield event;
      }
    } on _Cancelled {
      final response = _cancelledResponse(request);
      yield OrchestratorStageEvent(
        requestId: request.requestId,
        stage: OrchestratorStage.responseComposer,
        data: const {'cancelled': true},
      );
      yield OrchestratorResponseEvent(
        requestId: request.requestId,
        response: response,
      );
    } finally {
      state.coreToken?.dispose();
      if (identical(_active, state)) _active = null;
    }
  }

  Future<AssistantResponse> respond(AssistantRequest request) async {
    AssistantResponse? response;
    await for (final event in run(request)) {
      if (event is OrchestratorResponseEvent) response = event.response;
    }
    return response ??
        AssistantResponse(
          requestId: request.requestId,
          sessionId: request.sessionId,
          status: AssistantStatus.error,
          text: '',
          error: const AssistantError(
            code: AssistantErrorCode.internal,
            message: 'orchestrator produced no response',
          ),
        );
  }

  Future<void> cancel() async {
    final state = _active;
    if (state == null) return;
    state.cancelled = true;
    state.coreToken?.cancel();
    state.webToken?.cancel();
    try {
      await _modelProvider?.cancel();
    } catch (_) {}
    try {
      await _webSearchProvider?.cancel();
    } catch (_) {}
  }

  Future<void> dispose() async {
    await cancel();
    final bridge = _ownedBridge;
    _ownedBridge = null;
    if (bridge != null) {
      try {
        await bridge.dispose();
      } catch (_) {}
    }
    _coreReader = null;
    _verificationEngine = null;
  }

  void _check(_RunState state) {
    if (state.cancelled) throw const _Cancelled();
  }

  CoreCancelToken? _tryCreateCoreToken() {
    try {
      return _coreReader?.bridge.createCancelToken();
    } catch (_) {
      return null;
    }
  }
}
