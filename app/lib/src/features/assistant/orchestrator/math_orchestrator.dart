import 'dart:async';
import 'dart:convert';

import '../data/llm_engine.dart';
import 'assistant_grammar.dart';
import 'assistant_prompt.dart';
import 'tool_dispatcher.dart';

sealed class AssistantEvent {
  const AssistantEvent();
}

class TokenDeltaEvent extends AssistantEvent {
  const TokenDeltaEvent(this.text);
  final String text;
}

class ToolStartedEvent extends AssistantEvent {
  const ToolStartedEvent(this.tool, this.args);
  final String tool;
  final Map<String, dynamic> args;
}

class ToolResultEvent extends AssistantEvent {
  const ToolResultEvent(this.tool, this.coreResult);
  final String tool;
  final Map<String, dynamic> coreResult;
}

class DoneEvent extends AssistantEvent {
  const DoneEvent();
}

class ErrorEvent extends AssistantEvent {
  const ErrorEvent(this.code, {this.message});
  final String code;
  final String? message;
}

/// Coordinates the model's bounded tool-calling loop and streams UI events.
///
/// The sequence for every turn is:
/// 1. reset the KV session to the cached system prefix and append the user
///    turn plus environment/context,
/// 2. run a constrained decision generation (`<tool_call>` or `<answer>`),
/// 3. execute any requested tool against the exact Infinit core and feed the
///    unmodified result back,
/// 4. once `<answer>` is selected, stream the unconstrained explanation.
class MathOrchestrator {
  MathOrchestrator({
    required this.engine,
    required this.dispatcher,
    this.maxSteps = 6,
  });

  final LlmEngine engine;
  final ToolDispatcher dispatcher;
  final int maxSteps;

  bool _prepared = false;

  /// Loads the system prompt into the native KV prefix cache once.
  Future<void> prepare() async {
    if (_prepared) return;
    await engine.setSystemPrefix(AssistantPrompt.systemPrompt);
    _prepared = true;
  }

  Future<void> cancel() => engine.cancel();

  Stream<AssistantEvent> runTurn({
    required String userMessage,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? activeWorkbenchContext,
  }) async* {
    try {
      await prepare();
      await engine.resetSession();
    } catch (error) {
      yield _errorFrom(error);
      return;
    }

    var promptDelta = AssistantPrompt.formatUserTurn(
      userMessage: userMessage,
      notebookEnv: notebookEnv,
      context: activeWorkbenchContext,
    );
    final steps = maxSteps < 1 ? 1 : maxSteps;

    for (var step = 0; step < steps; step++) {
      final decisionBuf = StringBuffer();
      try {
        await for (final token in engine.generate(
          promptDelta: promptDelta,
          grammarGbnf: AssistantGrammar.toolOrAnswer,
          stopSequences: const ['</tool_call>', '<answer>'],
        )) {
          decisionBuf.write(token);
        }
      } catch (error) {
        yield _errorFrom(error);
        return;
      }

      final decision = decisionBuf.toString().trim();
      if (decision.startsWith('<tool_call>')) {
        final call = _parseToolCall(decision);
        if (call == null) {
          yield const ErrorEvent(
            'assistant.err.invalid_tool_call',
            message: 'the model emitted a malformed tool call',
          );
          return;
        }
        final tool = call['tool'] as String;
        final args = Map<String, dynamic>.from(call['args'] as Map);

        yield ToolStartedEvent(tool, args);
        final coreResult = await dispatcher.execute(
          tool: tool,
          args: args,
          notebookEnv: notebookEnv,
        );
        yield ToolResultEvent(tool, coreResult);

        promptDelta = AssistantPrompt.formatToolResult(tool, coreResult);
        continue;
      }

      // Either the generation stopped at `<answer>` (empty decision in the
      // native runtime) or the model emitted the marker literally.
      if (decision.isNotEmpty && !decision.startsWith('<answer>')) {
        yield const ErrorEvent(
          'assistant.err.invalid_tool_call',
          message: 'the model neither called a tool nor started an answer',
        );
        return;
      }

      // Phase 2: unconstrained explanation streaming.
      try {
        await for (final token in engine.generate(
          promptDelta: '',
          grammarGbnf: null,
          stopSequences: const ['<|im_end|>', '<|eot_id|>'],
        )) {
          yield TokenDeltaEvent(token);
        }
      } catch (error) {
        yield _errorFrom(error);
        return;
      }

      yield const DoneEvent();
      return;
    }

    yield const ErrorEvent('assistant.err.max_steps_exceeded');
  }

  static Map<String, dynamic>? _parseToolCall(String decision) {
    var json = decision.replaceFirst('<tool_call>', '');
    if (json.contains('</tool_call>')) {
      json = json.replaceFirst('</tool_call>', '');
    }
    try {
      final decoded = jsonDecode(json.trim());
      if (decoded is! Map) return null;
      final tool = decoded['tool'];
      final args = decoded['args'];
      if (tool is! String || args is! Map) return null;
      return {'tool': tool, 'args': Map<String, dynamic>.from(args)};
    } catch (_) {
      return null;
    }
  }

  static ErrorEvent _errorFrom(Object error) {
    if (error is LlmException) {
      return ErrorEvent(error.code, message: error.message);
    }
    return ErrorEvent('assistant.err.internal', message: '$error');
  }
}
