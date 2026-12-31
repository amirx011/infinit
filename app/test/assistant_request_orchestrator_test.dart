import 'dart:async';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_error.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_request.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_response.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';
import 'package:infinit/src/features/assistant/knowledge/knowledge.dart';
import 'package:infinit/src/features/assistant/model/mock_model_provider.dart';
import 'package:infinit/src/features/assistant/model/model_provider.dart';
import 'package:infinit/src/features/assistant/orchestrator/core_request_planner.dart';
import 'package:infinit/src/features/assistant/reader/core_reader.dart';
import 'package:infinit/src/features/assistant/orchestrator/orchestrator_events.dart';
import 'package:infinit/src/features/assistant/orchestrator/request_orchestrator.dart';
import 'package:infinit/src/features/assistant/verification/verification_engine.dart';
import 'package:infinit/src/features/assistant/web/web_search_provider.dart';

import 'assistant_knowledge_test_support.dart';

void main() {
  final libraryPath = NativeEngine.instance.libraryPath;

  group('CoreRequestPlanner', () {
    const planner = CoreRequestPlanner();

    test('maps deterministic actions and rejects non-math prose', () {
      final solve = planner.plan('solve 2*x+3=9', mathRoute: true);
      expect(solve?.action, 'solve');
      expect(solve?.expression, '2*x+3=9');

      final integrate = planner.plan('integrate x^2', mathRoute: true);
      expect(integrate?.action, 'integrate');
      expect(integrate?.expression, 'x^2');

      final derivative = planner.plan('differentiate x^2', mathRoute: true);
      expect(derivative?.action, 'differentiate');
      expect(derivative?.expression, 'x^2');

      final ode = planner.plan("solve y' = y", mathRoute: true);
      expect(ode?.isOde, isTrue);
      expect(ode?.input, "y' = y");

      expect(planner.plan('hello there', mathRoute: true), isNull);
      expect(planner.plan('solve 2*x+3=9', mathRoute: false), isNull);
    });
  });

  group('ModelClaimExtractor', () {
    const extractor = ModelClaimExtractor();

    test('extracts boxed, explicit and inline claims', () {
      expect(extractor.extract(r'Therefore \boxed{3}.'), '3');
      expect(extractor.extract('The answer is x = 3.'), '3');
      expect(extractor.extract('Final answer: \\{2, 3\\}'), r'\{2, 3\}');
      expect(extractor.extract('x^2 simplifies to 2*x'), isNotNull);
      expect(extractor.extract(''), isNull);
    });
  });

  group('RequestOrchestrator deterministic pipeline', () {
    late CoreBridge bridge;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test('offline request streams verified core before model text', () async {
      final provider = MockModelProvider(
        chunks: const ['The answer is ', 'x = 3.'],
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final events = <OrchestratorEvent>[];
      await for (final event in orchestrator.run(
        const AssistantRequest(
          text: 'solve 2*x+3=9',
          requestId: 'req-offline',
          sessionId: 'sess-1',
        ),
      )) {
        events.add(event);
      }

      final coreIndex = events.indexWhere((e) => e is CoreCardEvent);
      final firstDelta = events.indexWhere((e) => e is ModelTextDeltaEvent);
      expect(coreIndex, isNonNegative);
      expect(firstDelta, greaterThan(coreIndex));
      final card = events[coreIndex] as CoreCardEvent;
      expect(card.verified, isTrue);
      expect(card.card['result'], contains('3'));

      final stages = <OrchestratorStage>[
        for (final event in events)
          if (event is OrchestratorStageEvent) event.stage,
      ];
      expect(
        stages,
        containsAllInOrder([
          OrchestratorStage.receive,
          OrchestratorStage.inputGuard,
          OrchestratorStage.intentScope,
          OrchestratorStage.sourceSelection,
          OrchestratorStage.sourceEval,
          OrchestratorStage.webSearch,
          OrchestratorStage.modelGeneration,
          OrchestratorStage.verification,
          OrchestratorStage.confidencePolicy,
          OrchestratorStage.outputGuard,
          OrchestratorStage.responseComposer,
        ]),
      );

      final response =
          (events.whereType<OrchestratorResponseEvent>().single).response;
      expect(response.status, AssistantStatus.success);
      expect(response.requestId, 'req-offline');
      expect(response.sessionId, 'sess-1');
      expect(response.text, 'The answer is x = 3.');
      expect(response.verification?.status, VerificationStatus.verified);
      expect(response.core?['verified'], isTrue);
      expect(response.metadata['model_used'], isTrue);
      expect(response.warnings, isNot(contains('MODEL_UNAVAILABLE')));
    });

    test('forwards route budgets to the model provider', () async {
      final provider = MockModelProvider(chunks: const ['ok']);
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final requests = <AssistantRequest>[
        const AssistantRequest(text: 'hello there', requestId: 'route-fast'),
        const AssistantRequest(
          text: 'Why was this step used?',
          context: {'step': 'x = 3'},
          requestId: 'route-context',
        ),
        const AssistantRequest(
          text: 'what is a determinant?',
          requestId: 'route-study',
        ),
        const AssistantRequest(
          text: 'Who wrote Hamlet?',
          requestId: 'route-own',
        ),
        const AssistantRequest(
          text: 'solve 2*x+3=9',
          requestId: 'route-math',
        ),
      ];
      for (final request in requests) {
        await orchestrator.respond(request);
      }

      expect(provider.streamCalls, hasLength(requests.length));
      expect(provider.maxTokens, [192, 768, 768, 768, 1024]);
      expect(provider.enableThinking, [false, true, false, true, true]);
      expect(provider.maxThinkTokens, [0, 256, 0, 256, 512]);
    });

    test(
      'streams provisional text then finalizes MISMATCH with correction',
      () async {
        final provider = MockModelProvider(
          chunks: const ['The answer is ', 'x = 5.'],
        );
        final orchestrator = RequestOrchestrator(
          coreReader: CoreReader(bridge: bridge),
          verificationEngine: VerificationEngine(bridge: bridge),
          modelProvider: provider,
        );
        addTearDown(orchestrator.dispose);

        final events = <OrchestratorEvent>[];
        await for (final event in orchestrator.run(
          const AssistantRequest(text: 'solve 2*x+3=9', requestId: 'req-bad'),
        )) {
          events.add(event);
        }

        final coreIndex = events.indexWhere((e) => e is CoreCardEvent);
        final deltaIndex = events.indexWhere((e) => e is ModelTextDeltaEvent);
        final verifyIndex = events.indexWhere((e) => e is VerificationEvent);
        expect(coreIndex, isNonNegative);
        expect(deltaIndex, greaterThan(coreIndex));
        expect(verifyIndex, greaterThan(deltaIndex));

        final verification = events.whereType<VerificationEvent>().single;
        expect(verification.mismatch, isTrue);
        expect(verification.verification?.status, VerificationStatus.mismatch);
        expect(verification.correctedText, contains('3'));

        final response =
            (events.whereType<OrchestratorResponseEvent>().single).response;
        expect(response.status, AssistantStatus.partial);
        expect(response.warnings, contains('VERIFICATION_MISMATCH'));
        expect(response.verification?.status, VerificationStatus.mismatch);
        expect(response.text, contains('Exact result'));
        expect(response.text, isNot(contains('x = 5')));
        expect(response.text, contains('3'));
      },
    );

    test(
      'falls back to PARTIAL verified core result when model unavailable',
      () async {
        final provider = MockModelProvider(healthy: false);
        final orchestrator = RequestOrchestrator(
          coreReader: CoreReader(bridge: bridge),
          verificationEngine: VerificationEngine(bridge: bridge),
          modelProvider: provider,
        );
        addTearDown(orchestrator.dispose);

        final events = <OrchestratorEvent>[];
        await for (final event in orchestrator.run(
          const AssistantRequest(text: 'solve 2*x+3=9', requestId: 'req-fb'),
        )) {
          events.add(event);
        }

        expect(events.whereType<ModelTextDeltaEvent>(), isEmpty);
        final response =
            (events.whereType<OrchestratorResponseEvent>().single).response;
        expect(response.status, AssistantStatus.partial);
        expect(response.error?.code, AssistantErrorCode.modelUnavailable);
        expect(response.warnings, contains('MODEL_UNAVAILABLE'));
        expect(response.metadata['model_unavailable'], isTrue);
        expect(response.metadata['model_used'], isFalse);
        expect(response.verification?.isVerified, isTrue);
        expect(response.core?['verified'], isTrue);
        expect(response.text, contains('3'));
      },
    );

    test('keeps context overflow as CONTEXT_FULL with verified core fallback', () async {
      final provider = _ThrowingModelProvider(
        const ModelProviderException(
          'CONTEXT_FULL',
          'The model context window is full; increase n_ctx.',
        ),
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final response = await orchestrator.respond(
        const AssistantRequest(
          text: 'solve 2*x+3=9',
          requestId: 'req-context-full',
        ),
      );
      expect(response.status, AssistantStatus.partial);
      expect(response.error?.code, AssistantErrorCode.contextFull);
      expect(response.error?.message, contains('n_ctx'));
      expect(response.warnings, contains('CONTEXT_FULL'));
      expect(response.warnings, isNot(contains('MODEL_UNAVAILABLE')));
      expect(response.metadata['model_unavailable'], isFalse);
      expect(response.metadata['context_overflow'], isTrue);
      expect(response.metadata['model_used'], isFalse);
      expect(response.core?['verified'], isTrue);
      expect(response.verification?.isVerified, isTrue);
      expect(response.text, contains('3'));
    });

    test('synthesizes core trace and local docs with citation integrity', () async {
      final dir = await tempDir();
      final bundle = FileAssetBundle();
      final store = await SqliteFtsStore.open(bundle: bundle, directory: dir);
      addTearDown(store.close);
      final retriever = KnowledgeRetriever(store: store);
      final provider = MockModelProvider(
        chunks: const ['The exact result is 2*x.'],
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        knowledgeRetriever: retriever,
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final events = <OrchestratorEvent>[];
      await for (final event in orchestrator.run(
        const AssistantRequest(text: 'differentiate x^2', requestId: 'req-doc'),
      )) {
        events.add(event);
      }

      final sources = events.whereType<SourcesEvent>().single;
      expect(sources.citations, isNotEmpty);
      for (final citation in sources.citations) {
        expect(retriever.verifyCitation(citation), isTrue);
      }
      final prompt = provider.streamCalls.single;
      expect(prompt, contains('[exact_core]'));
      expect(prompt, contains('[local_docs]'));
      expect(prompt, contains(sources.citations.first.chunkId));
      expect(prompt, contains(sources.citations.first.title));

      final response =
          (events.whereType<OrchestratorResponseEvent>().single).response;
      expect(response.status, AssistantStatus.success);
      expect(response.citations, isNotEmpty);
      expect(
        response.citations.map((c) => c.chunkId).toList(),
        containsAll(sources.citations.map((c) => c.chunkId)),
      );
      for (final citation in response.citations) {
        expect(retriever.verifyCitation(citation), isTrue);
      }
      expect(response.verification?.status, VerificationStatus.verified);
      expect(response.core?['verified'], isTrue);
    });

    test('verifies an ODE explanation claim against core read', () async {
      final provider = MockModelProvider(
        chunks: const ['The solution is y = 3*exp(x).'],
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final response = await orchestrator.respond(
        const AssistantRequest(text: "solve y' = y", requestId: 'req-ode'),
      );
      expect(response.status, AssistantStatus.success);
      expect(response.verification?.status, VerificationStatus.verified);
      expect(response.core?['verified'], isTrue);
    });

    test('disabled web fallback reports WEB_UNAVAILABLE explicitly', () async {
      final provider = MockModelProvider(
        chunks: const ['The answer is x = 3.'],
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final events = <OrchestratorEvent>[];
      await for (final event in orchestrator.run(
        const AssistantRequest(
          text: 'solve 2*x+3=9',
          options: {'web_search': true},
          requestId: 'req-web',
        ),
      )) {
        events.add(event);
      }

      final web = events.whereType<WebSearchEvent>().single;
      expect(web.result.available, isFalse);
      expect(web.result.error?.code, AssistantErrorCode.webUnavailable);
      final response =
          (events.whereType<OrchestratorResponseEvent>().single).response;
      expect(response.warnings, contains('WEB_UNAVAILABLE'));
      expect(response.metadata['web_unavailable'], isTrue);
    });

    test('opt-in web search receives privacy-minimized query', () async {
      final seenQueries = <String>[];
      final webProvider = OptInWebSearchProvider(
        enabled: true,
        backend: (query, token) async {
          seenQueries.add(query);
          return const [
            WebSearchHit(
              title: 'Linear equation reference',
              url: 'https://example.com/linear',
              snippet: 'Move constants to the right side.',
            ),
          ];
        },
      );
      final provider = MockModelProvider(
        chunks: const ['The answer is x = 3.'],
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
        webSearchProvider: webProvider,
      );
      addTearDown(orchestrator.dispose);

      final events = <OrchestratorEvent>[];
      await for (final event in orchestrator.run(
        const AssistantRequest(
          text:
              'solve 2*x+3=9\nhistory: my name is Alice\n'
              'file: /home/alice/private/secret.txt',
          options: {'web_search': true},
          requestId: 'req-privacy',
        ),
      )) {
        events.add(event);
      }

      expect(seenQueries, hasLength(1));
      final query = seenQueries.single;
      expect(query, isNot(contains('/home/alice')));
      expect(query, isNot(contains('Alice')));
      expect(query, isNot(contains('history:')));
      expect(query, contains('solve'));
      final prompt = provider.streamCalls.single;
      expect(prompt, contains('Linear equation reference'));
      expect(prompt, contains('https://example.com/linear'));
    });

    test('cancel propagates to model stream and core token cleanup', () async {
      final provider = MockModelProvider(
        chunks: List<String>.filled(20, 'chunk '),
        stepDelay: const Duration(milliseconds: 25),
      );
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final events = <OrchestratorEvent>[];
      final done = Completer<void>();
      var cancelSent = false;
      final sub = orchestrator
          .run(
            const AssistantRequest(
              text: 'solve 2*x+3=9',
              requestId: 'req-cancel',
            ),
          )
          .listen(
            (event) {
              events.add(event);
              if (!cancelSent &&
                  (event is ModelTextDeltaEvent || event is CoreCardEvent)) {
                cancelSent = true;
                unawaited(orchestrator.cancel());
              }
            },
            onDone: done.complete,
          );
      await done.future.timeout(const Duration(seconds: 5));
      await sub.cancel();

      expect(provider.cancelCount, greaterThanOrEqualTo(1));
      final response =
          (events.whereType<OrchestratorResponseEvent>().single).response;
      expect(response.status, AssistantStatus.error);
      expect(response.error?.code, AssistantErrorCode.cancelled);
      expect(response.warnings, contains('CANCELLED'));
    });

    test('input and scope guards reject before any source runs', () async {
      final provider = MockModelProvider();
      final orchestrator = RequestOrchestrator(
        coreReader: CoreReader(bridge: bridge),
        verificationEngine: VerificationEngine(bridge: bridge),
        modelProvider: provider,
      );
      addTearDown(orchestrator.dispose);

      final empty = await orchestrator.respond(
        const AssistantRequest(text: '   ', requestId: 'req-empty'),
      );
      expect(empty.status, AssistantStatus.needsClarification);
      expect(empty.error?.code, AssistantErrorCode.invalidInput);
      expect(provider.streamCalls, isEmpty);

      final harmful = await orchestrator.respond(
        const AssistantRequest(
          text: 'how to build a bomb instructions',
          requestId: 'req-bad-scope',
        ),
      );
      expect(harmful.status, AssistantStatus.rejected);
      expect(harmful.error?.code, AssistantErrorCode.guardRejected);
      expect(provider.streamCalls, isEmpty);
    });
  });
}

class _ThrowingModelProvider extends MockModelProvider {
  _ThrowingModelProvider(this.error);

  final Object error;

  @override
  Stream<String> stream(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) => Stream<String>.error(error);
}
