import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/ffi_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/gguf_inspector.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/harness/assistant_harness.dart';
import 'package:infinit/src/features/assistant/harness/intent_router.dart';
import 'package:infinit/src/features/assistant/harness/tool_gatekeeper.dart';
import 'package:infinit/src/features/assistant/orchestrator/chat_template.dart';
import 'package:infinit/src/features/assistant/orchestrator/math_orchestrator.dart';
import 'package:infinit/src/features/assistant/orchestrator/tool_dispatcher.dart';

/// Real-GGUF smoke harness for the four Section 5 scenarios.
///
/// Run from `app/` with a local model and the native/LLM libraries built:
///
/// ```
/// INFINIT_LLM_TEST_MODEL=/path/to/model.gguf \
///   flutter test tool/assistant_real_gguf_smoke_test.dart
/// ```
///
/// Set `INFINIT_LLM_TEST_MODEL_ID` when the file is not one of the curated
/// catalogue files so the right `thinking_mode` is selected.
String _withoutModelMarkers(String text) {
  final lower = text.toLowerCase();
  for (final marker in const [
    '<think',
    '</think',
    '<thinking',
    '<thought',
    '<|think|>',
    '<|/think|>',
    '<|thought|>',
    '<|/thought|>',
    '<|im_start|>',
    '<|im_end|>',
  ]) {
    expect(lower, isNot(contains(marker)), reason: 'leaked marker $marker');
  }
  return text;
}

String _normalize(String text) =>
    text.replaceAll(RegExp(r'\s+'), '').toLowerCase();

void main() {
  final modelPath = Platform.environment['INFINIT_LLM_TEST_MODEL'];
  final configuredId = Platform.environment['INFINIT_LLM_TEST_MODEL_ID'];
  final skipReason = modelPath == null || modelPath.isEmpty
      ? 'set INFINIT_LLM_TEST_MODEL to a real .gguf file'
      : false;

  test(
    'real GGUF smoke: greetings, exact integral and follow-up',
    () async {
      final path = modelPath!;
      expect(File(path).existsSync(), isTrue, reason: path);

      final info = await inspectGguf(path);
      expect(info.valid, isTrue, reason: '${info.error}');

      ModelSpec? spec;
      if (configuredId != null && configuredId.isNotEmpty) {
        for (final candidate in kModelCatalog) {
          if (candidate.id == configuredId) {
            spec = candidate;
            break;
          }
        }
        expect(spec, isNotNull, reason: 'unknown model id $configuredId');
      } else {
        final basename = path.split(Platform.pathSeparator).last.toLowerCase();
        for (final candidate in kModelCatalog) {
          if (candidate.filename.toLowerCase() == basename) {
            spec = candidate;
            break;
          }
        }
        spec ??= _inferSpec(basename);
      }

      final templateMode = resolveChatTemplateMode(
        kChatTemplateAuto,
        ggufChatTemplate: info.hasChatTemplate ? info.chatTemplate : '',
        architecture: info.architecture,
      );
      final thinkingMode = spec?.thinkingMode ?? kThinkingModeNone;
      final engine = FfiLlmEngine();
      final bridge = NativeMathCoreBridge();
      final orchestrator = MathOrchestrator(
        engine: engine,
        dispatcher: ToolDispatcher(bridge: bridge),
        maxSteps: 6,
        enableToolCalling: spec?.supportsToolCalling ?? true,
        enableThinking: false,
        thinkingMode: thinkingMode,
        chatTemplateMode: templateMode,
        ggufChatTemplate: info.hasChatTemplate ? info.chatTemplate : '',
        architecture: info.architecture,
        gatekeeper: ToolGatekeeper(),
      );
      final harness = AssistantHarness(orchestrator: orchestrator);

      final threads = Platform.numberOfProcessors.clamp(2, 8);
      await engine.loadModel(
        path,
        LlmParams(
          nCtx: 2048,
          nThreads: threads,
          nBatch: 256,
          temperature: 0.2,
          topP: 0.9,
          seed: 42,
        ),
      );

      final transcript = StringBuffer();

      Future<
        ({
          RouteDecision? decision,
          String answer,
          String thought,
          List<ToolStartedEvent> tools,
          List<ToolResultEvent> results,
          List<ErrorEvent> errors,
        })
      >
      runAndRecord(String message) async {
        final events = await harness.runTurn(userMessage: message).toList();
        final answer = events
            .whereType<TokenDeltaEvent>()
            .map((event) => event.text)
            .join();
        final thought = events
            .whereType<ThoughtDeltaEvent>()
            .map((event) => event.text)
            .join();
        final tools = events.whereType<ToolStartedEvent>().toList();
        final results = events.whereType<ToolResultEvent>().toList();
        final errors = events.whereType<ErrorEvent>().toList();
        final block = StringBuffer()
          ..writeln('--- $message')
          ..writeln('route: ${harness.lastDecision?.route.name}')
          ..writeln(
            'tools: ${tools.map((tool) => '${tool.tool} ${jsonEncode(tool.args)}').join(' | ')}',
          )
          ..writeln('answer(${answer.length}): $answer')
          ..writeln('thought(${thought.length}): $thought')
          ..writeln(
            'errors: ${errors.map((error) => '${error.code}:${error.message ?? ''}').join(', ')}',
          );
        transcript.write(block);
        // ignore: avoid_print
        print(block);
        return (
          decision: harness.lastDecision,
          answer: answer,
          thought: thought,
          tools: tools,
          results: results,
          errors: errors,
        );
      }

      try {
        // 1) Greeting: zero tools, zero reasoning, clean short answer.
        final hi = await runAndRecord('hi');
        expect(hi.decision?.route, AssistantRoute.fastChat);
        expect(hi.decision?.enableTools, isFalse);
        expect(hi.decision?.enableThinking, isFalse);
        expect(hi.errors, isEmpty);
        expect(hi.tools, isEmpty);
        expect(hi.results, isEmpty);
        expect(hi.thought, isEmpty);
        expect(hi.answer.trim(), isNotEmpty);
        expect(hi.answer.trim().length, lessThanOrEqualTo(400));
        expect(_withoutModelMarkers(hi.answer), isNot(contains('core_solve')));
        expect(_withoutModelMarkers(hi.answer), isNot(contains('calc_eval')));
        expect(hi.answer.toLowerCase(), isNot(contains('thinking')));

        // 2) Persian greeting: same zero-tool fast lane and no think leakage.
        final salam = await runAndRecord('سلام');
        expect(salam.decision?.route, AssistantRoute.fastChat);
        expect(salam.decision?.enableTools, isFalse);
        expect(salam.errors, isEmpty);
        expect(salam.tools, isEmpty);
        expect(salam.results, isEmpty);
        expect(salam.thought, isEmpty);
        expect(salam.answer.trim(), isNotEmpty);
        expect(
          _withoutModelMarkers(salam.answer),
          isNot(contains('calc_eval')),
        );
        expect(
          _withoutModelMarkers(salam.answer).toLowerCase(),
          isNot(contains('thinking')),
        );

        // 3) Integral: exact calc_eval tool result plus a clean explanation.
        final integral = await runAndRecord('انتگرال x*exp(x) چیه؟');
        expect(integral.decision?.route, AssistantRoute.mathAgent);
        expect(integral.errors, isEmpty);
        expect(integral.thought, isEmpty, reason: 'thinking_mode is none');
        expect(
          integral.tools.any((tool) => tool.tool == 'calc_eval'),
          isTrue,
          reason:
              'expected calc_eval, got ${integral.tools.map((t) => t.tool)}',
        );
        final calc = integral.results.firstWhere(
          (result) => result.tool == 'calc_eval',
        );
        expect(calc.coreResult['ok'], isTrue);
        expect(calc.coreResult['closed_form'], isNot(false));
        final exact = '${calc.coreResult['result_expr'] ?? ''}';
        expect(exact, isNotEmpty);
        expect(exact, contains('exp(x)'));
        expect(integral.answer.trim(), isNotEmpty);
        final cleanIntegral = _withoutModelMarkers(integral.answer);
        expect(cleanIntegral, isNot(contains('<tool_call>')));
        expect(cleanIntegral, isNot(contains('<answer>')));
        expect(integral.thought, isEmpty);

        // 4) Turn 2 follow-up on the same KV session: must stay coherent and
        // leak no protocol markers or model reasoning.
        final followUp = await runAndRecord('حالا مشتق جواب چیه؟');
        expect(followUp.errors, isEmpty);
        expect(followUp.decision?.route, AssistantRoute.mathAgent);
        expect(followUp.thought, isEmpty);
        expect(followUp.answer.trim(), isNotEmpty);
        expect(followUp.answer.trim().length, lessThanOrEqualTo(1200));
        final cleanFollowUp = _withoutModelMarkers(followUp.answer);
        expect(cleanFollowUp, isNot(contains('<tool_call>')));
        expect(cleanFollowUp, isNot(contains('<answer>')));
        expect(
          _normalize(followUp.answer),
          isNot(_normalize(integral.answer)),
          reason: 'follow-up repeated the previous answer verbatim',
        );
        expect(
          _normalize(followUp.answer),
          contains('e^x'),
          reason: 'follow-up should build on the exact integral result',
        );
        expect(orchestrator.history, hasLength(4));
        for (final turn in orchestrator.history) {
          _withoutModelMarkers(turn.assistantAnswer);
          expect(
            turn.assistantAnswer.toLowerCase(),
            isNot(contains('thinking')),
          );
        }

        expect(transcript.toString(), isNotEmpty);
      } finally {
        await bridge.dispose();
        await engine.dispose();
      }
    },
    skip: skipReason,
    timeout: const Timeout(Duration(minutes: 5)),
  );
}

ModelSpec? _inferSpec(String basename) {
  String? id;
  if (basename.contains('openmath')) {
    id = 'openmath-nemotron-1.5b-q4km';
  } else if (basename.contains('openreasoning')) {
    id = 'openreasoning-nemotron-1.5b-q4km';
  } else if (basename.contains('qwen3-8b')) {
    id = 'qwen3-8b-q4km';
  } else if (basename.contains('qwen3.5-4b')) {
    id = 'qwen3.5-4b-q4km';
  } else if (basename.contains('qwen3.5-2b')) {
    id = 'qwen3.5-2b-q4km';
  } else if (basename.contains('qwen3-1.7b')) {
    id = 'qwen3-1.7b-q4km';
  }
  if (id == null) return null;
  for (final candidate in kModelCatalog) {
    if (candidate.id == id) return candidate;
  }
  return null;
}
