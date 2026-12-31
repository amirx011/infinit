import 'dart:async';
import 'dart:convert';

import '../catalog/model_catalog.dart';
import '../data/llm_engine.dart';
import '../harness/intent_router.dart';
import '../harness/thinking_budget.dart';
import '../harness/tool_gatekeeper.dart';
import 'assistant_grammar.dart';
import 'assistant_prompt.dart';
import 'chat_template.dart';
import 'tool_dispatcher.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

sealed class AssistantEvent {
  const AssistantEvent();
}

class TokenDeltaEvent extends AssistantEvent {
  const TokenDeltaEvent(this.text);
  final String text;
}

/// Reasoning/thought deltas, emitted separately from [TokenDeltaEvent] so the
/// UI can keep them in a collapsed accordion or hide them in fastChat.
class ThoughtDeltaEvent extends AssistantEvent {
  const ThoughtDeltaEvent(this.text);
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

class _TurnCapture {
  final StringBuffer answer = StringBuffer();
  bool failed = false;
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
    this.enableToolCalling = true,
    this.enableThinking = false,
    this.thinkingMode = kThinkingModeNone,
    this.chatTemplateMode = kChatTemplateAuto,
    this.ggufChatTemplate = '',
    this.architecture = '',
    this.gatekeeper,
  });

  final LlmEngine engine;
  final ToolDispatcher dispatcher;
  final int maxSteps;

  /// Optional harness guard that whitelists tools, validates inputs and
  /// enforces per-turn loop and budget limits.
  final ToolGatekeeper? gatekeeper;

  /// When false the model acts as a standalone explainer and never enters the
  /// constrained GBNF tool-calling loop.
  final bool enableToolCalling;

  /// Hybrid models can enable extended reasoning with `/think` and `/no_think`.
  final bool enableThinking;

  /// Per-model reasoning capability (`none`, `hybrid_qwen`, `always_think`,
  /// `gemma_thought`).
  final String thinkingMode;

  /// Per-model chat template override (`auto_from_gguf` by default).
  final String chatTemplateMode;

  /// Chat template metadata read from the loaded GGUF header.
  final String ggufChatTemplate;
  final String architecture;

  /// Sliding conversation window retained in prompt history (user turn plus
  /// final answer only, with reasoning stripped).
  static const int maxHistoryTurns = 6;

  final List<AssistantConversationTurn> _history = [];
  List<AssistantConversationTurn> get history => List.unmodifiable(_history);
  void clearHistory() => _history.clear();

  bool _prepared = false;
  bool? _preparedToolCalling;
  String? _preparedPrompt;
  bool _cancelledByUser = false;

  String get resolvedChatTemplateMode => resolveChatTemplateMode(
    chatTemplateMode,
    ggufChatTemplate: ggufChatTemplate,
    architecture: architecture,
  );

  /// Loads the system prompt into the native KV prefix cache once per mode.
  Future<void> prepare({bool? toolCalling, String? systemPrompt}) async {
    final tools = toolCalling ?? enableToolCalling;
    final resolvedPrompt =
        systemPrompt ??
        AssistantPrompt.systemPromptFor(
          templateMode: resolvedChatTemplateMode,
          enableToolCalling: tools,
        );
    if (_prepared &&
        _preparedToolCalling == tools &&
        _preparedPrompt == resolvedPrompt) {
      return;
    }
    await engine.setSystemPrefix(resolvedPrompt);
    _prepared = true;
    _preparedToolCalling = tools;
    _preparedPrompt = resolvedPrompt;
  }

  Future<void> cancel() {
    _cancelledByUser = true;
    return engine.cancel();
  }

  String _resolveSystemPrefix({
    required bool toolCalling,
    required String templateMode,
    String? basePrefix,
    String? systemPrompt,
  }) {
    final base = basePrefix?.trim() ?? '';
    final packed = systemPrompt?.trim() ?? '';
    if (packed.isNotEmpty) {
      final body = base.isNotEmpty && !packed.contains(base)
          ? '$base\n\n$packed'
          : packed;
      return AssistantPrompt.wrapSystemPrompt(
        base: body,
        templateMode: templateMode,
      );
    }
    if (base.isNotEmpty) {
      return AssistantPrompt.wrapSystemPrompt(
        base: base,
        templateMode: templateMode,
      );
    }
    return AssistantPrompt.systemPromptFor(
      templateMode: templateMode,
      enableToolCalling: toolCalling,
    );
  }

  void _recordTurn(String userMessage, String assistantAnswer) {
    if (_cancelledByUser) return;
    final user = userMessage.trim();
    final answer = AssistantPrompt.stripThinking(assistantAnswer).trim();
    if (user.isEmpty || answer.isEmpty) return;
    _history.add(
      AssistantConversationTurn(userMessage: user, assistantAnswer: answer),
    );
    while (_history.length > maxHistoryTurns) {
      _history.removeAt(0);
    }
  }

  Stream<AssistantEvent> runTurn({
    required String userMessage,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? activeWorkbenchContext,
    Map<String, dynamic>? referenceContext,
    RouteDecision? decision,
    String? basePrefix,
    String? systemPrompt,
  }) async* {
    _cancelledByUser = false;
    final capture = _TurnCapture();
    final useTools =
        enableToolCalling && (decision?.enableTools ?? enableToolCalling);
    final requestedThinking = decision?.enableThinking ?? enableThinking;
    final hasThinkingMode = thinkingMode != kThinkingModeNone;
    final useThinking = requestedThinking && hasThinkingMode;
    final thinkLimit = decision?.maxThinkTokens ?? 512;
    final templateMode = resolvedChatTemplateMode;
    final resolvedPrompt = _resolveSystemPrefix(
      toolCalling: useTools,
      templateMode: templateMode,
      basePrefix: basePrefix,
      systemPrompt: systemPrompt,
    );
    try {
      await prepare(toolCalling: useTools, systemPrompt: resolvedPrompt);
      if (_cancelledByUser) return;
      await engine.resetSession();
    } catch (error) {
      if (_cancelledByUser) return;
      yield _errorFrom(error);
      return;
    }
    if (_cancelledByUser) return;

    final stopSequences = AssistantPrompt.stopSequencesFor(templateMode);
    final thinking = AssistantPrompt.thinkingDirective(
      enableThinking: useThinking,
      thinkingMode: thinkingMode,
    );
    final thinkingPrefill = AssistantPrompt.thinkingPrefill(
      enableThinking: useThinking,
      thinkingMode: thinkingMode,
    );
    final historyDelta = AssistantPrompt.formatHistory(
      history: _history,
      templateMode: templateMode,
      maxTurns: maxHistoryTurns,
    );
    var promptDelta =
        historyDelta +
        AssistantPrompt.formatUserTurn(
          userMessage: userMessage,
          notebookEnv: notebookEnv,
          context: activeWorkbenchContext,
          referenceContext: referenceContext,
          templateMode: templateMode,
          thinkingDirective: thinking,
        ) +
        thinkingPrefill;
    final budget = ThinkingBudget(
      enabled: useThinking,
      maxThinkTokens: thinkLimit,
      implicitThinking: thinkingMode == kThinkingModeAlwaysThink,
    );
    final maxOutputTokens =
        decision?.maxOutputTokens ?? RouteDecision.mathAgent.maxOutputTokens;
    if (!useTools) {
      yield* _streamAnswer(
        promptDelta: promptDelta,
        stopSequences: stopSequences,
        budget: budget,
        maxOutputTokens: maxOutputTokens,
        emitThoughts: useThinking,
        capture: capture,
      );
      if (!capture.failed) {
        _recordTurn(userMessage, capture.answer.toString());
      }
      return;
    }
    gatekeeper?.beginTurn();

    final steps = maxSteps < 1 ? 1 : maxSteps;
    final decisionStops = AssistantPrompt.decisionStopSequencesFor(
      templateMode,
    );

    for (var step = 0; step < steps; step++) {
      final decisionBuf = StringBuffer();
      try {
        await for (final token in engine.generate(
          promptDelta: promptDelta,
          grammarGbnf: AssistantGrammar.toolOrAnswer,
          stopSequences: decisionStops,
        )) {
          decisionBuf.write(token);
        }
      } catch (error) {
        if (_cancelledByUser) return;
        yield _errorFrom(error);
        return;
      }
      if (_cancelledByUser) return;

      final decision = decisionBuf.toString().trim();
      if (decision.startsWith('<tool_call>')) {
        final call = _parseToolCall(decision);
        if (call == null) {
          yield const ErrorEvent(
            I18nKeys.assistant_err_invalid_tool_call,
            message: 'the model emitted a malformed tool call',
          );
          return;
        }
        final tool = call['tool'] as String;
        final args = Map<String, dynamic>.from(call['args'] as Map);

        final gate = gatekeeper;
        if (gate != null) {
          final verdict = gate.authorize(tool, args);
          if (!verdict.allowed) {
            yield ErrorEvent(
              verdict.code ?? I18nKeys.assistant_err_invalid_tool_args,
              message: verdict.message,
            );
            return;
          }
        }

        yield ToolStartedEvent(tool, args);
        final coreResult = await dispatcher.execute(
          tool: tool,
          args: args,
          notebookEnv: notebookEnv,
        );
        if (_cancelledByUser) return;
        yield ToolResultEvent(tool, coreResult);

        promptDelta =
            AssistantPrompt.formatToolResult(
              tool,
              coreResult,
              templateMode: templateMode,
            ) +
            thinkingPrefill;
        continue;
      }

      // Either the generation stopped at `<answer>` (empty decision in the
      // native runtime) or the model emitted the marker literally.
      if (decision.isNotEmpty && !decision.startsWith('<answer>')) {
        yield const ErrorEvent(
          I18nKeys.assistant_err_invalid_tool_call,
          message: 'the model neither called a tool nor started an answer',
        );
        return;
      }

      // Phase 2: unconstrained explanation streaming.  The constrained
      // decision already appended `<answer>`; continue from those logits.
      yield* _streamAnswer(
        promptDelta: '',
        stopSequences: stopSequences,
        budget: budget,
        maxOutputTokens: maxOutputTokens,
        emitThoughts: useThinking,
        capture: capture,
      );
      if (!capture.failed) {
        _recordTurn(userMessage, capture.answer.toString());
      }
      return;
    }

    yield const ErrorEvent(I18nKeys.assistant_err_max_steps_exceeded);
  }

  /// Streams visible answer tokens and separate thought deltas.
  ///
  /// When the reasoning budget is exceeded, the current generation is
  /// cancelled and we wait for the stream to settle before running one clean
  /// answer phase with a closing think tag prompt and a filter that swallows
  /// any accidentally re-opened think block.  There is no resume loop.
  Stream<AssistantEvent> _streamAnswer({
    required String promptDelta,
    required List<String> stopSequences,
    required ThinkingBudget budget,
    required int maxOutputTokens,
    required bool emitThoughts,
    required _TurnCapture capture,
  }) async* {
    if (_cancelledByUser) return;
    final filter = budget.createFilter();
    var cutoffHit = false;
    var limitHit = false;
    var generated = 0;
    try {
      await for (final token in engine.generate(
        promptDelta: promptDelta,
        grammarGbnf: null,
        stopSequences: stopSequences,
      )) {
        if (cutoffHit || limitHit) continue;
        generated += 1;
        final visible = filter.add(token);
        if (emitThoughts) {
          final thought = filter.takeThought();
          if (thought.isNotEmpty) yield ThoughtDeltaEvent(thought);
        } else {
          filter.takeThought();
        }
        if (visible.isNotEmpty) {
          capture.answer.write(visible);
          yield TokenDeltaEvent(visible);
        }
        if (filter.cutOff) {
          cutoffHit = true;
          await engine.cancel();
        } else if (maxOutputTokens > 0 && generated >= maxOutputTokens) {
          limitHit = true;
          await engine.cancel();
        }
      }
    } catch (error) {
      final expectedCancel =
          _cancelledByUser ||
          ((cutoffHit || limitHit) &&
              error is LlmException &&
              error.code == LlmException.cancelled);
      if (!expectedCancel) {
        capture.failed = true;
        yield _errorFrom(error);
        return;
      }
      if (_cancelledByUser) return;
    }

    if (_cancelledByUser) return;
    if (!cutoffHit) {
      final tail = filter.finish();
      if (emitThoughts) {
        final thought = filter.takeThought();
        if (thought.isNotEmpty) yield ThoughtDeltaEvent(thought);
      } else {
        filter.takeThought();
      }
      if (tail.isNotEmpty) {
        capture.answer.write(tail);
        yield TokenDeltaEvent(tail);
      }
      yield const DoneEvent();
      return;
    }

    // Budget cutoff: the cancelled generation stream has now settled.  Close
    // the thought block once and run a single answer phase with
    // implicitThinking: false, stripping any accidental re-opened think tags.
    final answerFilter = ThinkingBudget(
      enabled: true,
      maxThinkTokens: 1 << 30,
      stripReopenedThink: true,
    ).createFilter();
    var answerLimitHit = false;
    var answerGenerated = 0;
    try {
      await for (final token in engine.generate(
        promptDelta: ThinkingBudgetFilter.closePromptDelta,
        grammarGbnf: null,
        stopSequences: stopSequences,
      )) {
        if (answerLimitHit) continue;
        answerGenerated += 1;
        final visible = answerFilter.add(token);
        answerFilter.takeThought();
        if (visible.isNotEmpty) {
          capture.answer.write(visible);
          yield TokenDeltaEvent(visible);
        }
        if (maxOutputTokens > 0 && answerGenerated >= maxOutputTokens) {
          answerLimitHit = true;
          await engine.cancel();
        }
      }
    } catch (error) {
      final expectedCancel =
          _cancelledByUser ||
          (answerLimitHit &&
              error is LlmException &&
              error.code == LlmException.cancelled);
      if (!expectedCancel) {
        capture.failed = true;
        yield _errorFrom(error);
        return;
      }
      if (_cancelledByUser) return;
    }
    if (_cancelledByUser) return;
    final tail = answerFilter.finish();
    answerFilter.takeThought();
    if (tail.isNotEmpty) {
      capture.answer.write(tail);
      yield TokenDeltaEvent(tail);
    }
    yield const DoneEvent();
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
    return ErrorEvent(I18nKeys.assistant_err_internal, message: '$error');
  }
}
