import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/orchestrator/assistant_grammar.dart';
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

void main() {
  test('calc_eval routes to the exact kernel and streams the explanation', () async {
    final bridge = _FakeBridge();
    final dispatcher = ToolDispatcher(bridge: bridge);
    final engine = MockLlmEngine(
      responder: (prompt, grammar, stops) {
        if (grammar == null) return const ['The exact result is ', r'$5$', '.'];
        if (!prompt.contains(AssistantPrompt.toolMarker)) {
          return const [
            '<tool_call>\n'
                '{"tool":"calc_eval","args":{"expr":"2+3","action":"eval"}}\n',
          ];
        }
        return const ['<answer>'];
      },
    );
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: dispatcher,
    );

    final events = await orchestrator
        .runTurn(
          userMessage: 'What is 2+3?',
          notebookEnv: {
            'variables': {'a': '2'},
            'functions': {
              'f': {
                'params': ['x'],
                'body': 'x^2',
              },
            },
          },
        )
        .toList();

    expect(events, hasLength(6));
    final started = events[0] as ToolStartedEvent;
    expect(started.tool, 'calc_eval');
    expect(started.args['expr'], '2+3');
    final result = events[1] as ToolResultEvent;
    expect(result.tool, 'calc_eval');
    expect(result.coreResult['result_expr'], '5');
    expect(
      events.whereType<TokenDeltaEvent>().map((e) => e.text).join(),
      r'The exact result is $5$.',
    );
    expect(events.last, isA<DoneEvent>());

    expect(bridge.evaluateCalls, hasLength(1));
    expect(bridge.evaluateCalls.single['expression'], '2+3');
    expect(bridge.evaluateCalls.single['action'], 'eval');
    final env = bridge.evaluateCalls.single['env'] as Map<String, dynamic>;
    expect((env['variables'] as Map)['a'], '2');
    expect((env['functions'] as Map).containsKey('f'), isTrue);

    expect(
      engine.systemPrefix,
      AssistantPrompt.systemPromptFor(
        templateMode: kChatTemplateChatml,
        enableToolCalling: true,
      ),
    );
    expect(engine.resetCount, 1);
    expect(engine.generateCalls[0]['grammar'], AssistantGrammar.toolOrAnswer);
    expect(
      engine.generateCalls[1]['prompt'],
      contains(AssistantPrompt.toolMarker),
    );
    expect(engine.generateCalls[2]['grammar'], isNull);
  });

  test('core_solve forwards an ODE payload with inline IVP and env', () async {
    final bridge = _FakeBridge();
    final dispatcher = ToolDispatcher(bridge: bridge);
    final engine = MockLlmEngine(
      responder: (prompt, grammar, stops) {
        if (grammar == null) return const ['Solved exactly.'];
        if (!prompt.contains(AssistantPrompt.toolMarker)) {
          return const [
            '<tool_call>\n'
                '{"tool":"core_solve","args":{"workbench":"ode","payload":'
                '{"equation":"y\' = y","ivp":"y(0)=1"}}}\n',
          ];
        }
        return const ['<answer>'];
      },
    );
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: dispatcher,
    );

    final events = await orchestrator
        .runTurn(
          userMessage: "Solve y' = y",
          notebookEnv: {
            'variables': {'k': '3'},
          },
        )
        .toList();

    expect(events.whereType<ToolStartedEvent>().single.tool, 'core_solve');
    expect(events.whereType<ToolResultEvent>().single.tool, 'core_solve');
    expect(bridge.solveCalls, hasLength(1));
    final request = bridge.solveCalls.single;
    expect(request['mode'], 'ode');
    expect(request['input'], "y' = y, y(0)=1");
    expect((request['env'] as Map)['variables']['k'], '3');
    expect(events.last, isA<DoneEvent>());
  });

  test(
    'closed_form=false result is preserved and flagged for the model',
    () async {
      final bridge = _FakeBridge(
        evalResult: const {
          'ok': true,
          'closed_form': false,
          'diagnostic_code': 'no_closed_form',
          'result_expr': '',
        },
      );
      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) {
          if (grammar == null) {
            return const ['No closed form is available for this integral.'];
          }
          if (!prompt.contains(AssistantPrompt.toolMarker)) {
            return const [
              '<tool_call>\n'
                  '{"tool":"calc_eval","args":{"expr":"integrate(exp(x^2),x)",'
                  '"action":"integrate"}}\n',
            ];
          }
          return const ['<answer>'];
        },
      );
      final orchestrator = MathOrchestrator(
        engine: engine,
        dispatcher: ToolDispatcher(bridge: bridge),
      );

      final events = await orchestrator
          .runTurn(userMessage: 'Integrate exp(x^2)')
          .toList();

      final result = events.whereType<ToolResultEvent>().single;
      expect(result.coreResult['closed_form'], isFalse);
      expect(result.coreResult['diagnostic_code'], 'no_closed_form');
      final feedback = engine.generateCalls[1]['prompt'] as String;
      expect(feedback, contains('closed_form_unavailable'));
      expect(feedback, contains(AssistantPrompt.exactPolicyNote));
      expect(feedback, contains('no_closed_form'));
      expect(
        events.whereType<TokenDeltaEvent>().map((e) => e.text).join(),
        'No closed form is available for this integral.',
      );
      expect(events.last, isA<DoneEvent>());
    },
  );

  test('chat templates resolve explicit and auto modes', () {
    expect(
      resolveChatTemplateMode('chatml', architecture: 'gemma'),
      kChatTemplateChatml,
    );
    expect(
      resolveChatTemplateMode(
        kChatTemplateAuto,
        ggufChatTemplate: '<|im_start|>user ... <|im_start|>assistant',
      ),
      kChatTemplateChatml,
    );
    expect(
      resolveChatTemplateMode(
        kChatTemplateAuto,
        ggufChatTemplate: '<|start_header_id|>user<|end_header_id|>',
      ),
      kChatTemplateLlama3,
    );
    expect(
      resolveChatTemplateMode(
        kChatTemplateAuto,
        ggufChatTemplate: '<start_of_turn>user ... <start_of_turn>model',
      ),
      kChatTemplateGemma,
    );
    expect(
      resolveChatTemplateMode(kChatTemplateAuto, architecture: 'qwen3'),
      kChatTemplateChatml,
    );
    expect(
      resolveChatTemplateMode(kChatTemplateAuto, architecture: 'gemma3'),
      kChatTemplateGemma,
    );
    expect(resolveChatTemplateMode(kChatTemplateAuto), kChatTemplateChatml);
  });

  test('AssistantPrompt formats each chat template with matching stops', () {
    final chatmlSystem = AssistantPrompt.systemPromptFor(
      templateMode: kChatTemplateChatml,
      enableToolCalling: true,
    );
    expect(chatmlSystem, startsWith('<|im_start|>system\n'));
    expect(chatmlSystem, endsWith('<|im_end|>\n'));
    final chatmlUser = AssistantPrompt.formatUserTurn(
      userMessage: 'hi',
      templateMode: kChatTemplateChatml,
    );
    expect(chatmlUser, startsWith('<|im_start|>user\nhi\n'));
    expect(chatmlUser, endsWith('<|im_start|>assistant\n'));
    final chatmlTool = AssistantPrompt.formatToolResult('calc_eval', const {
      'ok': true,
      'result_expr': '2',
    }, templateMode: kChatTemplateChatml);
    expect(chatmlTool, contains(AssistantPrompt.toolMarker));
    expect(chatmlTool, startsWith('<|im_end|>\n<|im_start|>user\n'));
    expect(chatmlTool, endsWith('<|im_start|>assistant\n'));
    expect(AssistantPrompt.stopSequencesFor(kChatTemplateChatml), [
      '<|im_end|>',
    ]);
    final llamaTool = AssistantPrompt.formatToolResult('calc_eval', const {
      'ok': true,
      'result_expr': '2',
    }, templateMode: kChatTemplateLlama3);
    expect(llamaTool, startsWith('<|eot_id|><|start_header_id|>user'));
    expect(
      llamaTool,
      endsWith('<|start_header_id|>assistant<|end_header_id|>\n\n'),
    );
    final gemmaTool = AssistantPrompt.formatToolResult('calc_eval', const {
      'ok': true,
      'result_expr': '2',
    }, templateMode: kChatTemplateGemma);
    expect(gemmaTool, startsWith('<end_of_turn>\n<start_of_turn>user\n'));
    expect(gemmaTool, endsWith('<start_of_turn>model\n'));

    final llamaSystem = AssistantPrompt.systemPromptFor(
      templateMode: kChatTemplateLlama3,
      enableToolCalling: false,
    );
    expect(llamaSystem, startsWith('<|start_header_id|>system'));
    expect(llamaSystem, contains(AssistantPrompt.explainerSystemPrompt.trim()));
    final llamaUser = AssistantPrompt.formatUserTurn(
      userMessage: 'hi',
      templateMode: kChatTemplateLlama3,
    );
    expect(llamaUser, startsWith('<|start_header_id|>user'));
    expect(
      llamaUser,
      endsWith('<|start_header_id|>assistant<|end_header_id|>\n\n'),
    );
    expect(AssistantPrompt.stopSequencesFor(kChatTemplateLlama3), [
      '<|eot_id|>',
    ]);

    final gemmaUser = AssistantPrompt.formatUserTurn(
      userMessage: 'hi',
      templateMode: kChatTemplateGemma,
    );
    expect(gemmaUser, startsWith('<start_of_turn>user\nhi\n'));
    expect(gemmaUser, endsWith('<start_of_turn>model\n'));
    expect(AssistantPrompt.stopSequencesFor(kChatTemplateGemma), [
      '<end_of_turn>',
      '<eos>',
    ]);
  });

  test(
    'orchestrator applies chatml and thinking directives to the prompt',
    () async {
      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) {
          if (grammar == null) return const ['answer'];
          if (prompt.contains(AssistantPrompt.toolMarker)) {
            return const ['<answer>'];
          }
          return const [
            '<tool_call>\n'
                '{"tool":"calc_eval","args":{"expr":"2+3","action":"eval"}}\n',
          ];
        },
      );
      final orchestrator = MathOrchestrator(
        engine: engine,
        dispatcher: ToolDispatcher(bridge: _FakeBridge()),
        chatTemplateMode: kChatTemplateChatml,
        thinkingMode: kThinkingModeHybridQwen,
        enableThinking: true,
      );
      final events = await orchestrator
          .runTurn(userMessage: 'What is 2+3?')
          .toList();
      expect(events.last, isA<DoneEvent>());
      expect(engine.systemPrefix, startsWith('<|im_start|>system\n'));
      final firstPrompt = engine.generateCalls.first['prompt'] as String;
      expect(firstPrompt, startsWith('<|im_start|>user\n'));
      expect(firstPrompt, contains('/think'));
      expect(firstPrompt, endsWith('<|im_start|>assistant\n'));
      expect(engine.generateCalls.first['stops'], [
        '</tool_call>',
        '<answer>',
        '<|im_end|>',
      ]);
      final toolPrompt = engine.generateCalls[1]['prompt'] as String;
      expect(toolPrompt, contains('<|im_start|>user'));
      expect(toolPrompt, contains(AssistantPrompt.toolMarker));
      expect(engine.generateCalls.last['stops'], ['<|im_end|>']);
    },
  );

  test('hybrid thinking disabled prefills a closed think block', () async {
    final engine = MockLlmEngine(
      responder: (prompt, grammar, stops) => const ['ok'],
    );
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(bridge: _FakeBridge()),
      enableToolCalling: false,
      thinkingMode: kThinkingModeHybridQwen,
      enableThinking: false,
    );
    await orchestrator.runTurn(userMessage: 'hi').toList();
    final prompt = engine.generateCalls.single['prompt'] as String;
    expect(prompt, endsWith('\u003cthink\u003e\n\n\u003c/think\u003e\n\n'));
    expect(prompt, isNot(contains('/no_think')));
    expect(prompt, isNot(contains('\n/think\n')));
  });

  test('thinking directive is omitted for non-hybrid models', () async {
    final engine = MockLlmEngine(
      responder: (prompt, grammar, stops) => const ['ok'],
    );
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(bridge: _FakeBridge()),
      enableToolCalling: false,
      thinkingMode: kThinkingModeNone,
      enableThinking: true,
    );
    await orchestrator.runTurn(userMessage: 'hi').toList();
    final prompt = engine.generateCalls.single['prompt'] as String;
    expect(prompt, isNot(contains('/think')));
    expect(prompt, isNot(contains('/no_think')));
  });

  test('formatToolResult flags core errors without altering the result', () {
    const result = {
      'ok': false,
      'closed_form': false,
      'error_code': 'parse_error',
      'error': 'bad input',
    };
    final formatted = AssistantPrompt.formatToolResult('calc_eval', result);
    expect(formatted, contains('core_error'));
    expect(formatted, contains('parse_error'));
    expect(formatted, contains(AssistantPrompt.exactPolicyNote));
  });

  test('a bounded loop stops with max_steps_exceeded', () async {
    final bridge = _FakeBridge();
    final engine = MockLlmEngine(
      responder: (prompt, grammar, stops) => const [
        '<tool_call>\n'
            '{"tool":"calc_eval","args":{"expr":"1+1","action":"eval"}}\n',
      ],
    );
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(bridge: bridge),
      maxSteps: 2,
    );

    final events = await orchestrator.runTurn(userMessage: 'loop').toList();
    expect(events.whereType<ToolStartedEvent>(), hasLength(2));
    expect(events.whereType<ToolResultEvent>(), hasLength(2));
    expect(events.whereType<TokenDeltaEvent>(), isEmpty);
    final error = events.last as ErrorEvent;
    expect(error.code, 'assistant.err.max_steps_exceeded');
  });

  test('malformed tool call emits a stable error code', () async {
    final engine = MockLlmEngine(
      responder: (prompt, grammar, stops) => const ['<tool_call>\n{"tool":\n'],
    );
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(bridge: _FakeBridge()),
    );
    final events = await orchestrator.runTurn(userMessage: 'x').toList();
    expect(events, hasLength(1));
    expect(
      (events.single as ErrorEvent).code,
      'assistant.err.invalid_tool_call',
    );
  });

  test('unloaded engine reports not_loaded and can prepare later', () async {
    final engine = MockLlmEngine(startLoaded: false);
    final orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(bridge: _FakeBridge()),
    );
    final first = await orchestrator.runTurn(userMessage: 'hi').toList();
    expect((first.single as ErrorEvent).code, LlmException.notLoaded);

    await engine.loadModel('/tmp/model.gguf', const LlmParams());
    final second = await orchestrator.runTurn(userMessage: 'hi').toList();
    expect(second.whereType<ErrorEvent>(), isEmpty);
  });

  group('ToolDispatcher validation', () {
    test('rejects unknown tools and missing arguments', () async {
      final bridge = _FakeBridge();
      final dispatcher = ToolDispatcher(bridge: bridge);

      final unknown = await dispatcher.execute(tool: 'nope', args: const {});
      expect(unknown['ok'], isFalse);
      expect(unknown['error_code'], 'assistant.err.unknown_tool');

      final missingExpr = await dispatcher.execute(
        tool: 'calc_eval',
        args: const {'action': 'eval'},
      );
      expect(missingExpr['error_code'], 'assistant.err.invalid_tool_args');

      final missingPayload = await dispatcher.execute(
        tool: 'core_solve',
        args: const {'workbench': 'ode'},
      );
      expect(missingPayload['error_code'], 'assistant.err.invalid_tool_args');

      final badWorkbench = await dispatcher.execute(
        tool: 'core_solve',
        args: const {
          'workbench': 'chemistry',
          'payload': {'input': 'H2O'},
        },
      );
      expect(badWorkbench['error_code'], 'assistant.err.invalid_tool_args');
      expect(bridge.evaluateCalls, isEmpty);
      expect(bridge.solveCalls, isEmpty);
    });

    test('maps non-ODE workbenches to exact core modes', () async {
      final bridge = _FakeBridge();
      final dispatcher = ToolDispatcher(bridge: bridge);

      await dispatcher.execute(
        tool: 'core_solve',
        args: const {
          'workbench': 'calculus',
          'payload': {'mode': 'derivative', 'input': 'sin(x)', 'x': 'x'},
        },
      );
      expect(bridge.solveCalls.last['mode'], 'derivative');

      await dispatcher.execute(
        tool: 'core_solve',
        args: const {
          'workbench': 'linalg',
          'payload': {'topic': 'linear_solve', 'input': '[[1,2],[3,4]]'},
        },
      );
      expect(bridge.solveCalls.last['mode'], 'topic');
      expect(bridge.solveCalls.last['topic'], 'linear_solve');

      await dispatcher.execute(
        tool: 'core_solve',
        args: const {
          'workbench': 'geometry',
          'payload': {'input': 'distance((0,0),(3,4))'},
        },
      );
      expect(bridge.solveCalls.last['mode'], 'general');
      expect(bridge.solveCalls.last['input'], 'distance((0,0),(3,4))');
    });

    test('merges flat notebook env into kernel variables', () async {
      final bridge = _FakeBridge();
      final dispatcher = ToolDispatcher(bridge: bridge);
      await dispatcher.execute(
        tool: 'calc_eval',
        args: const {'expr': 'a+1', 'action': 'eval'},
        notebookEnv: const {'a': '2'},
      );
      final env = bridge.evaluateCalls.single['env'] as Map<String, dynamic>;
      expect(env['variables']['a'], '2');
    });
  });

  test(
    'native bridge reaches the exact calc_kernel and ode_solve symbols',
    () async {
      final dispatcher = ToolDispatcher(bridge: NativeMathCoreBridge());
      final calc = await dispatcher.execute(
        tool: 'calc_eval',
        args: const {'expr': '2+3', 'action': 'eval'},
      );
      expect(calc['ok'], isTrue);
      expect(calc['result_expr'].toString(), contains('5'));

      final ode = await dispatcher.execute(
        tool: 'core_solve',
        args: const {
          'workbench': 'ode',
          'payload': {'equation': "y' = y"},
        },
      );
      expect(ode['ok'], isTrue);
      expect(ode['closed_form'], isNot(false));
      expect(ode.toString(), contains('e^'));
    },
    skip: File('../core/build/lib/libodecore.so').existsSync()
        ? false
        : 'native libodecore.so has not been built',
  );

  test('user cancellation during the decision stream does not start answer', () async {
    late MathOrchestrator orchestrator;
    var calls = 0;
    final engine = MockLlmEngine(
      stepDelay: const Duration(milliseconds: 2),
      responder: (prompt, grammar, stops) {
        calls++;
        if (calls == 1) {
          Future<void>.microtask(() => orchestrator.cancel());
          return const ['\u003canswer\u003e'];
        }
        return const ['leaked answer'];
      },
    );
    orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(bridge: _FakeBridge()),
    );

    final events = await orchestrator.runTurn(userMessage: 'hello').toList();
    expect(engine.generateCalls, hasLength(1));
    expect(events.whereType<TokenDeltaEvent>(), isEmpty);
    expect(events.whereType<ErrorEvent>(), isEmpty);
  });
}
