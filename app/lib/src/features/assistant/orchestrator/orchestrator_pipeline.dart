part of 'request_orchestrator.dart';

extension _RequestOrchestratorPipeline on RequestOrchestrator {
  Stream<OrchestratorEvent> _pipeline(
    AssistantRequest request,
    _RunState state,
  ) async* {
    final requestId = request.requestId;
    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.receive,
      data: {'offline': request.options['offline'] == true},
    );
    _check(state);

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.inputGuard,
    );
    final inputDecision = await _inputGuard.evaluate(request);
    if (!inputDecision.allowed) {
      final response = AssistantResponse(
        requestId: requestId,
        sessionId: request.sessionId,
        status: inputDecision.status ?? AssistantStatus.rejected,
        text: inputDecision.message,
        error: AssistantError(
          code: inputDecision.code,
          message: inputDecision.message,
          recoverable: false,
        ),
        metadata: {'stage': 'input_guard'},
      );
      yield* _finishTerminal(requestId, state, response);
      return;
    }
    _check(state);

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.intentScope,
    );
    final text = inputDecision.text;
    final route = _router.route(
      text,
      hasContext: request.context.isNotEmpty,
    );
    final scope = await _domainScopeGuard.evaluate(
      request,
      normalizedText: text,
    );
    if (!scope.allowed) {
      final response = AssistantResponse(
        requestId: requestId,
        sessionId: request.sessionId,
        status: AssistantStatus.rejected,
        text: scope.reason,
        error: AssistantError(
          code: scope.code.isEmpty
              ? AssistantErrorCode.guardRejected
              : scope.code,
          message: scope.reason,
          recoverable: false,
        ),
        metadata: {
          'route': route.route.name,
          'scope': scope.scope.wireName,
        },
      );
      yield* _finishTerminal(requestId, state, response);
      return;
    }
    _check(state);

    final computeRequest = _router.isComputeRequest(text);
    final spec = _planner.plan(
      text,
      mathRoute: route.route == AssistantRoute.mathAgent || computeRequest,
    );
    final wantCore =
        spec != null &&
        (route.route == AssistantRoute.mathAgent || computeRequest);
    final retriever = _knowledgeRetriever;
    final wantDocs = retriever != null && route.route != AssistantRoute.fastChat;
    final webProvider = _webSearchProvider ?? const DisabledWebSearchProvider();
    final webRequested =
        request.options['web_search'] == true ||
        request.options['enable_web'] == true;
    final wantWeb = webProvider.enabled || webRequested;
    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.sourceSelection,
      data: {
        'route': route.route.name,
        'scope': scope.scope.wireName,
        'core': wantCore,
        'docs': wantDocs,
        'web': wantWeb,
      },
    );

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.sourceEval,
      data: {'core': wantCore, 'docs': wantDocs},
    );
    CoreReadResult? coreRead;
    String? coreWarning;
    if (wantCore) {
      _ensureCore();
      final token = _tryCreateCoreToken();
      state.coreToken = token;
      try {
        coreRead = spec.isOde
            ? await _coreReader!.readOde(spec.input, cancelToken: token)
            : await _coreReader!.readExpression(
                spec.expression,
                action: spec.action,
                cancelToken: token,
              );
      } on _Cancelled {
        rethrow;
      } catch (error) {
        if (state.cancelled) throw const _Cancelled();
        coreWarning = error is CoreBridgeException ? error.code : 'CORE_ERROR';
      }
      _check(state);
      if (coreRead != null && coreRead.ok) {
        yield CoreCardEvent(
          requestId: requestId,
          read: coreRead,
          card: OrchestratorContext.coreCard(coreRead),
          verified: coreRead.status == 'OK',
        );
      } else if (coreRead != null) {
        coreWarning ??= coreRead.errorCode.isEmpty
            ? 'CORE_ERROR'
            : coreRead.errorCode;
      }
    }

    var citations = const <SourceCitation>[];
    var docWarning = '';
    if (wantDocs) {
      try {
        final result = await retriever.retrieve(text, limit: 4);
        citations = [
          for (final citation in result.citations)
            if (retriever.verifyCitation(citation)) citation,
        ];
      } catch (_) {
        docWarning = 'DOCS_UNAVAILABLE';
      }
      _check(state);
    }
    yield SourcesEvent(requestId: requestId, citations: citations);
    _check(state);

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.webSearch,
      data: {'requested': wantWeb, 'enabled': webProvider.enabled},
    );
    WebSearchResult? webResult;
    var webUnavailable = false;
    if (wantWeb) {
      final token = WebSearchCancelToken();
      state.webToken = token;
      try {
        webResult = await webProvider.search(text, cancelToken: token);
      } catch (error) {
        webResult = WebSearchResult.unavailable(
          providerId: webProvider.id,
          message: '$error',
        );
      }
      _check(state);
      if (!webResult.available) webUnavailable = true;
      yield WebSearchEvent(requestId: requestId, result: webResult);
    }
    _check(state);

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.modelGeneration,
      data: {
        'provider': _modelProvider?.id,
        'core_available': coreRead?.ok == true,
        'citations': citations.length,
      },
    );
    var modelText = '';
    var modelUsed = false;
    var modelUnavailable = false;
    final provider = _modelProvider;
    if (provider == null) {
      modelUnavailable = true;
    } else {
      try {
        await provider.initialize();
        final health = await provider.healthCheck();
        if (!health.healthy) {
          modelUnavailable = true;
        } else {
          final summary = coreRead != null
              ? _summarizer.summarize(
                  coreRead,
                  verification: coreRead.ok
                      ? OrchestratorContext.coreVerification(coreRead)
                      : null,
                )
              : null;
          final prompt = OrchestratorContext.buildPrompt(
            question: text,
            coreSummary: summary,
            citations: citations,
            webHits: webResult?.hits ?? const [],
          );
          await for (final token in provider.stream(
            prompt,
            systemPrompt: OrchestratorContext.systemPrompt,
          )) {
            _check(state);
            if (token.isEmpty) continue;
            modelText += token;
            modelUsed = true;
            yield ModelTextDeltaEvent(requestId: requestId, delta: token);
          }
        }
      } on _Cancelled {
        rethrow;
      } catch (_) {
        if (state.cancelled) throw const _Cancelled();
        modelUnavailable = true;
        modelText = '';
        modelUsed = false;
      }
      if (!modelUnavailable && modelText.trim().isEmpty) {
        modelUnavailable = true;
        modelUsed = false;
      }
    }
    _check(state);

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.verification,
      data: {'model_used': modelUsed},
    );
    VerificationResult? verification;
    var mismatch = false;
    String? corrected;
    if (coreRead != null && coreRead.ok) {
      if (modelUsed && _verificationEngine != null) {
        final candidate =
            _claimExtractor.extract(modelText) ?? coreRead.primaryText;
        try {
          verification = await _claimVerifier.verify(
            _verificationEngine!,
            coreRead,
            candidate,
            cancelToken: state.coreToken,
          );
        } catch (_) {
          verification = OrchestratorContext.unverified(
            'verification engine failed',
          );
        }
        _check(state);
        if (verification.status == VerificationStatus.mismatch) {
          mismatch = true;
          corrected = OrchestratorContext.correctionText(coreRead);
        }
      } else {
        verification = OrchestratorContext.coreVerification(coreRead);
      }
    } else if (modelUsed) {
      verification = OrchestratorContext.unverified(
        'no exact core result to compare against',
      );
    }
    yield VerificationEvent(
      requestId: requestId,
      verification: verification,
      mismatch: mismatch,
      correctedText: corrected,
    );
    _check(state);

    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.confidencePolicy,
    );
    final decision = _confidencePolicy.decide(
      ConfidenceEvidence(
        verification: verification,
        coreRead: coreRead,
        citations: citations,
        modelUsed: modelUsed,
        modelUnavailable: modelUnavailable,
        modelMismatch: mismatch,
        webUnavailable: webUnavailable,
      ),
    );
    yield ConfidenceEvent(requestId: requestId, decision: decision);

    final textOut = mismatch && corrected != null
        ? corrected
        : (modelUsed && !modelUnavailable && modelText.trim().isNotEmpty
              ? modelText.trim()
              : OrchestratorContext.fallbackText(
                  coreRead: coreRead,
                  citations: citations,
                ));
    final warnings = <String>[
      ...decision.warnings,
      if (coreWarning != null) 'CORE_ERROR',
      if (docWarning.isNotEmpty) docWarning,
    ];
    AssistantResponse response = AssistantResponse(
      requestId: requestId,
      sessionId: request.sessionId,
      status: decision.status,
      text: textOut,
      verification: verification,
      citations: citations,
      warnings: warnings,
      core: coreRead == null
          ? null
          : coreRead.ok
          ? OrchestratorContext.coreMetadata(coreRead)
          : {
              'verified': false,
              'error_code': coreRead.errorCode,
              'error': coreRead.error,
            },
      metadata: {
        'route': route.route.name,
        'scope': scope.scope.wireName,
        'core_backend': coreRead?.backend,
        'model_provider': provider?.id,
        'model_used': modelUsed,
        'model_unavailable': modelUnavailable,
        'web_unavailable': webUnavailable,
        if (webResult != null)
          'web_query': webResult.queryUsed,
      },
    );
    if (modelUnavailable) {
      response = response.copyWith(
        error: AssistantError(
          code: AssistantErrorCode.modelUnavailable,
          message: coreRead?.ok == true || citations.isNotEmpty
              ? 'The model provider is unavailable; returning verified local '
                    'sources only.'
              : 'No model provider and no verified local source were available.',
          recoverable: true,
        ),
      );
    } else if (decision.status == AssistantStatus.error &&
        response.error == null) {
      response = response.copyWith(
        error: AssistantError(
          code: coreWarning ?? AssistantErrorCode.internal,
          message: decision.reasons.isEmpty
              ? 'The request could not produce a verified answer.'
              : decision.reasons.join('; '),
          recoverable: true,
        ),
      );
    }
    yield* _finishTerminal(requestId, state, response);
  }

  Stream<OrchestratorEvent> _finishTerminal(
    String requestId,
    _RunState state,
    AssistantResponse response,
  ) async* {
    var current = response;
    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.outputGuard,
    );
    try {
      final guarded = await _outputGuard.evaluate(
        OutputGuardInput(
          response: current,
          verifyCitation: _knowledgeRetriever?.verifyCitation,
        ),
      );
      if (guarded.allowed) {
        current = guarded.response;
      } else {
        current = guarded.response.copyWith(
          status: AssistantStatus.error,
          error: guarded.error ?? current.error,
        );
      }
    } catch (_) {
      current = current.copyWith(
        status: AssistantStatus.error,
        error: const AssistantError(
          code: AssistantErrorCode.internal,
          message: 'output guard failed',
        ),
      );
    }
    yield OrchestratorStageEvent(
      requestId: requestId,
      stage: OrchestratorStage.responseComposer,
    );
    yield OrchestratorResponseEvent(
      requestId: requestId,
      response: current,
    );
  }

  AssistantResponse _cancelledResponse(AssistantRequest request) =>
      AssistantResponse(
        requestId: request.requestId,
        sessionId: request.sessionId,
        status: AssistantStatus.error,
        text: '',
        warnings: const ['CANCELLED'],
        error: const AssistantError(
          code: AssistantErrorCode.cancelled,
          message: 'The request was cancelled.',
          recoverable: true,
        ),
        metadata: const {'stage': 'cancelled'},
      );
}
