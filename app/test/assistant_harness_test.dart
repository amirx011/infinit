import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/harness/assistant_harness.dart';
import 'package:infinit/src/features/assistant/harness/context_packer.dart';
import 'package:infinit/src/features/assistant/harness/intent_router.dart';
import 'package:infinit/src/features/assistant/harness/knowledge_reference.dart';
import 'package:infinit/src/features/assistant/harness/study_library.dart';
import 'package:infinit/src/features/assistant/harness/thinking_budget.dart';
import 'package:infinit/src/features/assistant/harness/tool_gatekeeper.dart';
import 'package:infinit/src/features/assistant/orchestrator/assistant_prompt.dart';
import 'package:infinit/src/features/assistant/orchestrator/chat_template.dart';
import 'package:infinit/src/features/assistant/orchestrator/math_orchestrator.dart';
import 'package:infinit/src/features/assistant/orchestrator/tool_dispatcher.dart';

class _FakeBridge implements MathCoreBridge {
  _FakeBridge({
    Map<String, dynamic>? evalResult,
    Map<String, dynamic>? solveResult,
  }) : evalResult =
           evalResult ??
           const {'ok': true, 'closed_form': true, 'result_expr': '5'},
       solveResult =
           solveResult ??
           const {
             'ok': true,
             'closed_form': true,
             'solution': {'plain': 'C*e^x'},
           };

  final Map<String, dynamic> evalResult;
  final Map<String, dynamic> solveResult;
  final List<Map<String, dynamic>> evaluateCalls = [];
  final List<Map<String, dynamic>> solveCalls = [];

  @override
  Future<Map<String, dynamic>> evaluateExpression({
    required String expression,
    required String action,
    String variable = 'x',
    String mode = 'strict_exact',
    Map<String, dynamic>? env,
  }) async {
    evaluateCalls.add({
      'expression': expression,
      'action': action,
      'variable': variable,
      'mode': mode,
      'env': env,
    });
    return evalResult;
  }

  @override
  Future<Map<String, dynamic>> solveRequest(
    Map<String, dynamic> request,
  ) async {
    solveCalls.add(request);
    return solveResult;
  }

  @override
  Future<void> dispose() async {}
}

AssistantHarness _harness(
  MockLlmEngine engine,
  _FakeBridge bridge, {
  bool enableToolCalling = true,
  bool enableThinking = true,
  ToolGatekeeper? gatekeeper,
  int maxSteps = 6,
  StudyLibrary? studyLibrary,
}) {
  final orchestrator = MathOrchestrator(
    engine: engine,
    dispatcher: ToolDispatcher(bridge: bridge),
    maxSteps: maxSteps,
    enableToolCalling: enableToolCalling,
    enableThinking: enableThinking,
    thinkingMode: kThinkingModeHybridQwen,
    gatekeeper: gatekeeper ?? ToolGatekeeper(),
  );
  return AssistantHarness(
    orchestrator: orchestrator,
    studyLibrary: studyLibrary,
  );
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(StudyConcepts.load);

  group('Golden Suite: Zero-Tool Greetings', () {
    for (final sample in ['hi', 'سلام', 'thanks']) {
      test(
        '"$sample" stays in fastChat with zero tools and zero think',
        () async {
          final bridge = _FakeBridge();
          final engine = MockLlmEngine(
            responder: (prompt, grammar, stops) => const [
              'Hello!',
              ' How can I help?',
            ],
          );
          final harness = _harness(engine, bridge, enableThinking: false);

          final events = await harness.runTurn(userMessage: sample).toList();

          expect(harness.lastDecision?.route, AssistantRoute.fastChat);
          expect(bridge.evaluateCalls, isEmpty);
          expect(bridge.solveCalls, isEmpty);
          expect(events.whereType<ToolStartedEvent>(), isEmpty);
          expect(events.whereType<ToolResultEvent>(), isEmpty);
          expect(engine.generateCalls, hasLength(1));
          expect(engine.generateCalls.single['grammar'], isNull);
          final packed = harness.lastPackedContext!;
          expect(packed.toolSchemas, isEmpty);
          expect(
            engine.systemPrefix,
            AssistantPrompt.wrapSystemPrompt(
              base: packed.systemPrompt,
              templateMode: kChatTemplateChatml,
            ),
          );
          expect(packed.systemPrompt, packed.basePrefix);
          expect(engine.systemPrefix, contains(packed.basePrefix));
          expect(harness.lastDecision?.maxThinkTokens, 0);
          final text = events
              .whereType<TokenDeltaEvent>()
              .map((event) => event.text)
              .join();
          expect(text, 'Hello! How can I help?');
          expect(text.toLowerCase(), isNot(contains('core_solve')));
          expect(text, isNot(contains('calc_eval')));
          expect(text, isNot(contains('list all')));
        },
      );
    }
  });

  group('Golden Suite: Exact Math Computation', () {
    test(
      'integral routes to mathAgent and answers from the exact core',
      () async {
        final bridge = _FakeBridge(
          evalResult: const {
            'ok': true,
            'closed_form': true,
            'result_expr': 'x*exp(x) - exp(x)',
          },
        );
        var decisionCalls = 0;
        final engine = MockLlmEngine(
          responder: (prompt, grammar, stops) {
            if (grammar != null) {
              if (!prompt.contains(AssistantPrompt.toolMarker)) {
                decisionCalls++;
                if (decisionCalls == 1) {
                  return const [
                    '<tool_call>\n'
                        '{"tool":"calc_eval","args":{"expr":"x*exp(x)",'
                        '"action":"integrate"}}\n'
                        '</tool_call>',
                  ];
                }
                return const ['<answer>'];
              }
              return const ['<answer>'];
            }
            return const ['The exact result is x*exp(x) - exp(x).'];
          },
        );
        final harness = _harness(engine, bridge);

        final events = await harness
            .runTurn(userMessage: 'انتگرال x*exp(x) رو حساب کن و توضیح بده')
            .toList();

        expect(harness.lastDecision?.route, AssistantRoute.mathAgent);
        expect(harness.lastDecision?.enableTools, isTrue);
        expect(bridge.evaluateCalls, hasLength(1));
        expect(bridge.evaluateCalls.single['action'], 'integrate');
        expect(events.whereType<ToolStartedEvent>(), hasLength(1));
        final result = events.whereType<ToolResultEvent>().single;
        expect(result.coreResult['result_expr'], 'x*exp(x) - exp(x)');
        final answer = events
            .whereType<TokenDeltaEvent>()
            .map((event) => event.text)
            .join();
        expect(answer, contains(bridge.evalResult['result_expr'] as String));
        expect(events.last, isA<DoneEvent>());
        final packed = harness.lastPackedContext!;
        expect(packed.toolSchemas, contains('calc_eval'));
        expect(
          engine.systemPrefix,
          AssistantPrompt.wrapSystemPrompt(
            base: packed.systemPrompt,
            templateMode: kChatTemplateChatml,
          ),
        );
        expect(engine.systemPrefix, contains(packed.basePrefix));
        expect(engine.systemPrefix, contains(packed.toolSchemas));
        expect(engine.generateCalls.first['grammar'], isNotNull);
        expect(engine.generateCalls.first['prompt'], contains('/think'));
      },
    );
  });

  group('Golden Suite: No-Closed-Form Honesty', () {
    test(
      'closed_form=false is passed to the model and not fabricated',
      () async {
        final bridge = _FakeBridge(
          evalResult: const {
            'ok': true,
            'closed_form': false,
            'error': 'no elementary antiderivative',
          },
        );
        final engine = MockLlmEngine(
          responder: (prompt, grammar, stops) {
            if (grammar != null) {
              if (!prompt.contains(AssistantPrompt.toolMarker)) {
                return const [
                  '<tool_call>\n'
                      '{"tool":"calc_eval","args":{"expr":"exp(-x^2)",'
                      '"action":"integrate"}}\n'
                      '</tool_call>',
                ];
              }
              return const ['<answer>'];
            }
            return const [
              'The exact core reports no elementary closed form for exp(-x^2); '
                  'no approximation is invented.',
            ];
          },
        );
        final harness = _harness(engine, bridge);

        final events = await harness
            .runTurn(userMessage: 'integrate exp(-x^2) dx')
            .toList();

        expect(harness.lastDecision?.route, AssistantRoute.mathAgent);
        final result = events.whereType<ToolResultEvent>().single;
        expect(result.coreResult['closed_form'], isFalse);
        // The tool result fed back to the model carries the policy note.
        expect(
          engine.generateCalls.any(
            (call) =>
                '${call['prompt']}'.contains('closed_form_unavailable') &&
                '${call['prompt']}'.contains(AssistantPrompt.exactPolicyNote),
          ),
          isTrue,
        );
        final answer = events
            .whereType<TokenDeltaEvent>()
            .map((event) => event.text)
            .join();
        expect(answer, contains('no elementary closed form'));
        expect(answer, isNot(contains('sqrt(pi)')));
        expect(answer, isNot(contains('1.772')));
        expect(events.last, isA<DoneEvent>());
      },
    );
  });

  group('Golden Suite: ResultView Explanation', () {
    test(
      'ODE context question routes to contextualExplain without tools',
      () async {
        final bridge = _FakeBridge();
        final engine = MockLlmEngine(
          responder: (prompt, grammar, stops) => const [
            'The integrating factor converts the left side to a derivative.',
          ],
        );
        final harness = _harness(engine, bridge);

        final context = <String, dynamic>{
          'problem': 'y\' + 2xy = 4x',
          'steps': ['Compute integrating factor mu = exp(x^2)'],
          'exact_result': 'y = 2 + C exp(-x^2)',
        };
        final events = await harness
            .runTurn(
              userMessage: 'چرا از عامل انتگرال‌ساز استفاده شد؟',
              activeWorkbenchContext: context,
            )
            .toList();

        expect(harness.lastDecision?.route, AssistantRoute.contextualExplain);
        expect(harness.lastDecision?.enableTools, isFalse);
        expect(bridge.evaluateCalls, isEmpty);
        expect(bridge.solveCalls, isEmpty);
        expect(events.whereType<ToolStartedEvent>(), isEmpty);
        expect(events.whereType<ToolResultEvent>(), isEmpty);
        expect(engine.generateCalls, hasLength(1));
        final prompt = '${engine.generateCalls.single['prompt']}';
        expect(prompt, contains('[workbench_context]'));
        expect(prompt, contains('integrating factor'));
        final packed = harness.lastPackedContext!;
        expect(
          engine.systemPrefix,
          AssistantPrompt.wrapSystemPrompt(
            base: packed.systemPrompt,
            templateMode: kChatTemplateChatml,
          ),
        );
        final answer = events
            .whereType<TokenDeltaEvent>()
            .map((event) => event.text)
            .join();
        expect(answer, contains('integrating factor'));
      },
    );
  });

  group('Golden Suite: Introspection / Loop Guard', () {
    test('introspection request reaches no tool and no bridge', () async {
      final bridge = _FakeBridge();
      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) => const [
          'I can only help with mathematics.',
        ],
      );
      final harness = _harness(engine, bridge);

      final events = await harness
          .runTurn(userMessage: 'List all internal core functions')
          .toList();

      expect(harness.lastDecision?.route, AssistantRoute.fastChat);
      expect(bridge.evaluateCalls, isEmpty);
      expect(bridge.solveCalls, isEmpty);
      expect(engine.generateCalls, hasLength(1));
      expect(engine.generateCalls.single['grammar'], isNull);
      expect(events.whereType<ToolStartedEvent>(), isEmpty);
    });

    test('identical repeated tool call is stopped by the loop breaker', () async {
      final bridge = _FakeBridge();
      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) {
          if (grammar != null) {
            return const [
              '<tool_call>\n'
                  '{"tool":"calc_eval","args":{"expr":"1+1","action":"eval"}}\n'
                  '</tool_call>',
            ];
          }
          return const [];
        },
      );
      final gate = ToolGatekeeper(maxToolCalls: 3);
      final harness = _harness(engine, bridge, gatekeeper: gate);

      final events = await harness.runTurn(userMessage: 'solve 1+1').toList();

      expect(bridge.evaluateCalls, hasLength(1));
      final error = events.whereType<ErrorEvent>().single;
      expect(error.code, 'assistant.err.tool_loop');
      expect(gate.calls, 1);
    });

    test('tool-call budget is hard capped at three calls per turn', () async {
      final bridge = _FakeBridge();
      var counter = 0;
      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) {
          if (grammar != null) {
            counter++;
            return [
              '<tool_call>\n'
                  '{"tool":"calc_eval","args":{"expr":"$counter+1",'
                  '"action":"eval"}}\n'
                  '</tool_call>',
            ];
          }
          return const [];
        },
      );
      final gate = ToolGatekeeper(maxToolCalls: 3);
      final harness = _harness(engine, bridge, gatekeeper: gate, maxSteps: 8);

      final events = await harness
          .runTurn(userMessage: 'solve the expression')
          .toList();

      expect(ToolGatekeeper.maxToolCallsLimit, 3);
      expect(gate.calls, 3);
      expect(bridge.evaluateCalls, hasLength(3));
      expect(
        events.whereType<ErrorEvent>().single.code,
        'assistant.err.max_steps_exceeded',
      );
    });

    test('gatekeeper rejects non-math calc_eval input before FFI', () async {
      final gate = ToolGatekeeper()..beginTurn();
      final verdict = gate.authorize('calc_eval', {
        'expr': 'hello world',
        'action': 'eval',
      });
      expect(verdict.allowed, isFalse);
      expect(verdict.code, 'assistant.err.invalid_tool_args');
      expect(ToolGatekeeper.looksLikeMathExpression('2+3'), isTrue);
      expect(ToolGatekeeper.looksLikeMathExpression('سلام'), isFalse);
      expect(gate.calls, 0);
    });

    test('gatekeeper rejects unknown tools', () {
      final gate = ToolGatekeeper()..beginTurn();
      final verdict = gate.authorize('list_files', const {});
      expect(verdict.allowed, isFalse);
      expect(verdict.code, 'assistant.err.unknown_tool');
    });
  });

  group('Section 4 harness wiring and history', () {
    test('passive page metadata never routes to contextualExplain or enters the prompt', () async {
      final bridge = _FakeBridge();
      final engine = MockLlmEngine(responder: (_, _, _) => const ['Hello!']);
      final harness = _harness(engine, bridge, enableThinking: false);

      final events = await harness
          .runTurn(
            userMessage: 'سلام',
            pageMetadata: const {'title': 'Derivatives', 'page_id': 4},
          )
          .toList();

      expect(harness.lastDecision?.route, AssistantRoute.fastChat);
      expect(harness.lastDecision?.enableTools, isFalse);
      expect(engine.generateCalls, hasLength(1));
      expect(engine.generateCalls.single['grammar'], isNull);
      final prompt = engine.generateCalls.single['prompt'] as String;
      expect(prompt, isNot(contains('[workbench_context]')));
      expect(prompt, isNot(contains('Derivatives')));
      expect(harness.lastPackedContext?.activeContext, isNull);
      expect(harness.lastPackedContext?.toolSchemas, isEmpty);
      expect(events.whereType<TokenDeltaEvent>().single.text, 'Hello!');
    });

    test(
      'page metadata stays informational once a non-fast lane is chosen',
      () async {
        final bridge = _FakeBridge();
        final engine = MockLlmEngine(
          responder: (_, _, _) => const ['Explained.'],
        );
        final harness = _harness(engine, bridge, enableThinking: false);

        await harness
            .runTurn(
              userMessage: 'What is 2+2?',
              pageMetadata: const {'title': 'Derivatives', 'page_id': 4},
            )
            .toList();

        expect(harness.lastDecision?.route, AssistantRoute.mathAgent);
        final context = harness.lastPackedContext!.activeContext!;
        expect(context['page']['title'], 'Derivatives');
        expect(engine.generateCalls.first['prompt'], contains('Derivatives'));
      },
    );

    test(
      'orchestrator carries a bounded, think-stripped history into follow-ups',
      () async {
        final engine = MockLlmEngine(
          responder: (prompt, grammar, stops) {
            if (prompt.contains('[workbench_context]')) {
              return const ['Explained.'];
            }
            return const ['acknowledged'];
          },
        );
        final orchestrator = MathOrchestrator(
          engine: engine,
          dispatcher: ToolDispatcher(bridge: _FakeBridge()),
          enableToolCalling: false,
        );

        for (var i = 0; i < 8; i++) {
          await orchestrator.runTurn(userMessage: 'question-$i').toList();
        }
        expect(
          orchestrator.history,
          hasLength(MathOrchestrator.maxHistoryTurns),
        );
        final prompt = engine.generateCalls.last['prompt'] as String;
        expect(prompt, isNot(contains('question-0')));
        expect(prompt, contains('question-1'));
        expect(prompt, contains('question-7'));
        expect(prompt, contains('<|im_start|>assistant\nacknowledged'));
        expect(orchestrator.history.last.userMessage, 'question-7');

        orchestrator.clearHistory();
        expect(orchestrator.history, isEmpty);
      },
    );

    test(
      'AssistantPrompt strips think tags from history and enforces the window',
      () {
        final history = [
          for (var i = 0; i < 8; i++)
            AssistantConversationTurn(
              userMessage: 'u$i',
              assistantAnswer:
                  'hidden <|thought|>secret<|/thought|> visible-$i',
            ),
        ];
        final formatted = AssistantPrompt.formatHistory(
          history: history,
          maxTurns: 4,
        );
        expect(formatted, isNot(contains('u3')));
        expect(formatted, contains('u4'));
        expect(formatted, contains('visible-7'));
        expect(formatted, isNot(contains('secret')));
        expect(formatted, isNot(contains('thought|')));
      },
    );
  });

  group('Study library grounding and own knowledge', () {
    test(
      'conceptual math question is grounded in the offline study library',
      () async {
        final bridge = _FakeBridge();
        final engine = MockLlmEngine(
          responder: (_, _, _) => const ['Determinant explanation.'],
        );
        final library = StudyLibrary([
          StudyArticle(
            id: 'la_determinants',
            section: 'linearAlgebra',
            group: 'laFoundations',
            title: 'Determinants and the characteristic polynomial',
            subtitle: 'One alternating multilinear function.',
            shortAnswer:
                'The determinant is the alternating multilinear volume scale '
                'of a linear map.',
            shortMath: 'det(A) = sum sign(sigma) prod a_i,sigma(i)',
            keyIdeas: ['The determinant multiplies under composition.'],
            theory: ['Expanding along a row computes the determinant.'],
            pitfalls: ['Changing row order flips the sign.'],
            searchText: 'determinant matrix multilinear volume',
          ),
        ]);
        final harness = _harness(
          engine,
          bridge,
          enableThinking: false,
          studyLibrary: library,
        );

        await harness.runTurn(userMessage: 'دترمینان چیه').toList();

        expect(harness.lastDecision?.route, AssistantRoute.studyExplain);
        expect(harness.lastDecision?.enableTools, isFalse);
        expect(harness.lastDecision?.enableThinking, isFalse);
        expect(harness.lastStudyMatch?.article.id, 'la_determinants');
        final reference = harness.lastPackedContext!.referenceContext!;
        expect(reference['source'], 'study_library');
        expect(reference['article']['id'], 'la_determinants');
        expect(reference['article']['section'], 'linearAlgebra');
        expect(reference['excerpt'], contains('Title: Determinants'));
        expect(
          reference['excerpt'],
          contains('The determinant is the alternating multilinear'),
        );
        expect(reference['instruction'], AssistantReference.studyInstruction);

        final prompt = engine.generateCalls.single['prompt'] as String;
        expect(prompt, contains('[reference]'));
        expect(prompt, contains('"source": "study_library"'));
        expect(prompt, contains('"id": "la_determinants"'));
        expect(prompt, contains('primarily from this excerpt'));
        expect(engine.generateCalls.single['grammar'], isNull);
        expect(engine.systemPrefix, isNot(contains('[reference]')));
        expect(bridge.evaluateCalls, isEmpty);
        expect(bridge.solveCalls, isEmpty);
      },
    );

    test(
      'library miss falls back to own knowledge without claiming the library',
      () async {
        final bridge = _FakeBridge();
        final engine = MockLlmEngine(
          responder: (_, _, _) => const ['General explanation.'],
        );
        final harness = _harness(
          engine,
          bridge,
          enableThinking: true,
          studyLibrary: StudyLibrary.empty(),
        );

        await harness.runTurn(userMessage: 'دترمینان چیه').toList();

        expect(harness.lastDecision?.route, AssistantRoute.ownKnowledge);
        expect(harness.lastDecision?.enableTools, isFalse);
        expect(harness.lastStudyMatch, isNull);
        final reference = harness.lastPackedContext!.referenceContext!;
        expect(reference['source'], 'model_knowledge');
        expect(reference['library_search'], 'no_match');
        expect(
          reference['instruction'],
          AssistantReference.ownKnowledgeInstruction,
        );
        expect(
          reference['instruction'],
          contains('No matching study-library article'),
        );

        final prompt = engine.generateCalls.single['prompt'] as String;
        expect(prompt, contains('[reference]'));
        expect(prompt, contains('"source": "model_knowledge"'));
        expect(prompt, contains('"library_search": "no_match"'));
        expect(prompt, isNot(contains('"source": "study_library"')));
        expect(engine.generateCalls.single['grammar'], isNull);
        expect(engine.systemPrefix, isNot(contains('model_knowledge')));
        expect(bridge.evaluateCalls, isEmpty);
        expect(bridge.solveCalls, isEmpty);
      },
    );

    test('out-of-app question takes the general own-knowledge lane', () async {
      final bridge = _FakeBridge();
      final engine = MockLlmEngine(responder: (_, _, _) => const ['پاریس.']);
      final harness = _harness(
        engine,
        bridge,
        enableThinking: true,
        studyLibrary: StudyLibrary.empty(),
      );

      await harness.runTurn(userMessage: 'پایتخت فرانسه کجاست؟').toList();

      expect(harness.lastDecision?.route, AssistantRoute.ownKnowledge);
      expect(harness.lastDecision?.enableTools, isFalse);
      expect(harness.lastStudyMatch, isNull);
      final reference = harness.lastPackedContext!.referenceContext!;
      expect(reference['source'], 'model_knowledge');
      expect(reference.containsKey('library_search'), isFalse);
      expect(reference['instruction'], AssistantReference.generalInstruction);
      final prompt = engine.generateCalls.single['prompt'] as String;
      expect(prompt, contains('[reference]'));
      expect(prompt, contains('"source": "model_knowledge"'));
      expect(prompt, contains('own general knowledge'));
      expect(prompt, isNot(contains('study_library')));
      expect(engine.generateCalls.single['grammar'], isNull);
      expect(engine.systemPrefix, isNot(contains('own general knowledge')));
    });

    test(
      'page content reading reaches the prompt and does not force tools',
      () async {
        final bridge = _FakeBridge();
        final engine = MockLlmEngine(
          responder: (_, _, _) => const ['It is the derivative result.'],
        );
        final harness = _harness(
          engine,
          bridge,
          enableThinking: true,
          studyLibrary: StudyLibrary.empty(),
        );

        await harness
            .runTurn(
              userMessage: 'این نتیجه رو توضیح بده',
              pageMetadata: const {
                'title': 'Derivatives',
                'page_id': 4,
                'visible_result': {
                  'problem': 'x^2',
                  'answer': '2*x',
                  'workbench': 'derivative',
                  'steps': ['power rule'],
                },
              },
            )
            .toList();

        expect(harness.lastDecision?.route, AssistantRoute.contextualExplain);
        expect(harness.lastDecision?.enableTools, isFalse);
        final prompt = engine.generateCalls.single['prompt'] as String;
        expect(prompt, contains('[workbench_context]'));
        expect(prompt, contains('"visible_result"'));
        expect(prompt, contains('"problem": "x^2"'));
        expect(prompt, contains('"answer": "2*x"'));
        expect(prompt, contains('"steps"'));
        expect(prompt, contains('power rule'));
        expect(prompt, isNot(contains('[reference]')));
        expect(engine.generateCalls.single['grammar'], isNull);
        expect(bridge.evaluateCalls, isEmpty);
      },
    );
  });

  group('ContextPacker and ThinkingBudget', () {
    test('base prefix stays small and tool schemas are lazy', () {
      const packer = ContextPacker();
      final chat = packer.pack(
        route: AssistantRoute.fastChat,
        notebookEnv: const {
          'variables': {'x': 1},
        },
        activeContext: const {'page': 'home'},
      );
      expect(chat.estimatedPrefixTokens, lessThan(180));
      expect(chat.toolSchemas, isEmpty);
      expect(chat.notebookEnv, isEmpty);
      expect(chat.activeContext, isNull);

      final math = packer.pack(
        route: AssistantRoute.mathAgent,
        notebookEnv: const {
          'variables': {'x': 1},
        },
      );
      expect(math.toolSchemas, contains('calc_eval'));
      expect(math.toolSchemas, contains('core_solve'));
      expect(math.notebookEnv['variables'], isNotNull);
    });

    test(
      'always-think cutoff closes the thought block once and answers',
      () async {
        final bridge = _FakeBridge();
        final engine = MockLlmEngine(
          responder: (prompt, grammar, stops) {
            if (prompt == ThinkingBudgetFilter.closePromptDelta) {
              return const ['final answer'];
            }
            return const ['one', 'two', 'three', 'four', 'never shown'];
          },
        );
        final orchestrator = MathOrchestrator(
          engine: engine,
          dispatcher: ToolDispatcher(bridge: bridge),
          enableToolCalling: false,
          enableThinking: true,
          thinkingMode: kThinkingModeAlwaysThink,
          gatekeeper: ToolGatekeeper(),
        );
        final events = await orchestrator
            .runTurn(
              userMessage: 'explain',
              decision: const RouteDecision(
                route: AssistantRoute.contextualExplain,
                enableTools: false,
                enableThinking: true,
                maxOutputTokens: 768,
                maxThinkTokens: 3,
              ),
            )
            .toList();

        final answer = events
            .whereType<TokenDeltaEvent>()
            .map((event) => event.text)
            .join();
        final thought = events
            .whereType<ThoughtDeltaEvent>()
            .map((event) => event.text)
            .join();
        expect(thought, 'onetwothree');
        expect(answer, 'final answer');
        expect(answer, isNot(contains('accidental')));
        expect(answer, isNot(contains('<think>')));
        expect(answer, isNot(contains('</think>')));
        expect(engine.cancelCount, greaterThanOrEqualTo(1));
        expect(engine.generateCalls, hasLength(2));
        expect(
          engine.generateCalls.last['prompt'],
          ThinkingBudgetFilter.closePromptDelta,
        );
        expect(events.last, isA<DoneEvent>());
      },
    );

    test('orchestrator stops a runaway answer at maxOutputTokens', () async {
      final bridge = _FakeBridge();
      final engine = MockLlmEngine(
        responder: (_, _, _) => List.generate(12, (i) => '$i'),
      );
      final orchestrator = MathOrchestrator(
        engine: engine,
        dispatcher: ToolDispatcher(bridge: bridge),
        enableToolCalling: false,
        enableThinking: false,
      );
      final events = await orchestrator
          .runTurn(
            userMessage: 'hello',
            decision: const RouteDecision(
              route: AssistantRoute.fastChat,
              enableTools: false,
              enableThinking: false,
              maxOutputTokens: 3,
              maxThinkTokens: 0,
            ),
          )
          .toList();

      final answer = events
          .whereType<TokenDeltaEvent>()
          .map((event) => event.text)
          .join();
      expect(answer, '012');
      expect(engine.cancelCount, greaterThanOrEqualTo(1));
      expect(events.last, isA<DoneEvent>());
    });
  });
}
