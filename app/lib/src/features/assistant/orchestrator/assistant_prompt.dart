import 'dart:convert';

import '../catalog/model_catalog.dart';
import 'chat_template.dart';

/// Static system prompt, user/tool turn formatting, and exactness directives.
///
/// The system prompt is stable so the native KV prefix cache stays hot across
/// turns. Everything dynamic (the user message, notebook environment, live
/// workbench context, and tool results) is appended as prompt deltas.
/// One completed conversation turn (final visible answer, no reasoning).
class AssistantConversationTurn {
  const AssistantConversationTurn({
    required this.userMessage,
    required this.assistantAnswer,
  });

  final String userMessage;
  final String assistantAnswer;
}

class AssistantPrompt {
  const AssistantPrompt._();

  static const systemPrompt = r'''
You are the Infinit math reasoning assistant. You help with mathematics using
Infinit's exact core, never by guessing results.

Protocol:
- To compute or verify something, emit exactly one tool call in this form:
  <tool_call>
  {"tool":"calc_eval","args":{"expr":"...","action":"auto"}}
  </tool_call>
  or
  <tool_call>
  {"tool":"core_solve","args":{"workbench":"ode","payload":{"equation":"...","ivp":"..."}}}
  </tool_call>
- For non-ODE core_solve workbenches (calculus, linalg, geometry, discrete,
  stats), the payload must carry the core request fields, usually
  {"mode":"topic","topic":"...","input":"..."} or a specific mode such as
  {"mode":"derivative","input":"sin(x)","x":"x"}.
- calc_eval runs the general calculator kernel with the notebook environment.
  The action is an exact kernel action name such as "auto", "eval",
  "integrate", "solve", "simplify", or "factor".
- After the core result is returned, either call another tool or emit:
  <answer>
  followed by a clear explanation in the user's language using LaTeX ($...$
  or $$...$$) when helpful.

Exact-or-no-closed-form rule:
- Never fabricate, approximate, or invent a symbolic or numeric result.
- If a tool result has "ok": false, "closed_form": false, or an error or
  diagnostic code, state that exact limitation plainly and explain what the
  core reported. Do not present an unverified answer as exact.
- Use the notebook environment variables and functions that are supplied in
  the turn; do not assume definitions that are not present.
''';

  /// System prompt for models whose tool-calling loop is disabled in the
  /// per-model safety profile; the model explains directly but still must not
  /// invent results.
  static const explainerSystemPrompt = r'''
You are the Infinit math reasoning assistant. Explain mathematics clearly in
the user's language, using LaTeX ($...$ or $$...$$) when helpful.

Exact-or-no-closed-form rule:
- Never fabricate, approximate, or invent a symbolic or numeric result.
- When an exact result or tool output is supplied in the conversation, rely on
  it verbatim. If no exact result is available, say what can be solved exactly
  and show the steps rather than presenting an unverified value as exact.
''';

  static const userMarker = '<|user|>';
  static const toolMarker = '<|tool_result|>';
  static const assistantMarker = '<|assistant|>';
  static const exactPolicyMarker = '<|exact_policy|>';

  /// Wraps a stable system prompt body for the selected chat template.
  static String wrapSystemPrompt({
    required String base,
    required String templateMode,
  }) {
    final trimmed = base.trim();
    return switch (templateMode) {
      kChatTemplateChatml => '<|im_start|>system\n$trimmed<|im_end|>\n',
      kChatTemplateLlama3 =>
        '<|start_header_id|>system<|end_header_id|>\n\n$trimmed<|eot_id|>',
      kChatTemplateGemma => '<start_of_turn>user\n$trimmed<end_of_turn>\n',
      _ => '<|im_start|>system\n$trimmed<|im_end|>\n',
    };
  }

  /// Wraps the built-in stable system prompt for the selected chat template.
  static String systemPromptFor({
    required String templateMode,
    required bool enableToolCalling,
  }) {
    final base = enableToolCalling ? systemPrompt : explainerSystemPrompt;
    return wrapSystemPrompt(base: base, templateMode: templateMode);
  }

  static final _thinkBlock = RegExp(
    r'<(?:think|thinking|thought)>.*?</(?:think|thinking|thought)>',
    dotAll: true,
    caseSensitive: false,
  );
  static final _pipeThinkBlock = RegExp(
    r'<\|(?:think|thought)\|>.*?<\|/(?:think|thought)\|>',
    dotAll: true,
    caseSensitive: false,
  );
  static final _unclosedThink = RegExp(
    r'<(?:think|thinking|thought)>.*$|<\|(?:think|thought)\|>.*$',
    dotAll: true,
    caseSensitive: false,
  );
  static final _strayThinkTags = RegExp(
    r'</?(?:think|thinking|thought)>|<\|/?\s*(?:think|thought)\s*\|>',
    caseSensitive: false,
  );

  /// Removes reasoning protocol tags/text so history only carries final
  /// assistant answers.
  static String stripThinking(String text) {
    if (text.isEmpty) return text;
    var cleaned = text
        .replaceAll(_thinkBlock, '')
        .replaceAll(_pipeThinkBlock, '')
        .replaceAll(_unclosedThink, '')
        .replaceAll(_strayThinkTags, '');
    return cleaned.trim();
  }

  /// Formats the recent conversation turns (user + final assistant answer
  /// only, with any think blocks removed) ahead of the current user turn.
  static String formatHistory({
    required List<AssistantConversationTurn> history,
    String templateMode = kChatTemplateChatml,
    int maxTurns = 6,
  }) {
    if (history.isEmpty || maxTurns <= 0) return '';
    final recent = history.length > maxTurns
        ? history.sublist(history.length - maxTurns)
        : history;
    final buffer = StringBuffer();
    for (final turn in recent) {
      final user = turn.userMessage.trim();
      final answer = stripThinking(turn.assistantAnswer);
      if (user.isNotEmpty) {
        buffer.write(_formatHistoryMessage('user', user, templateMode));
      }
      if (answer.isNotEmpty) {
        buffer.write(_formatHistoryMessage('assistant', answer, templateMode));
      }
    }
    return buffer.toString();
  }

  static String _formatHistoryMessage(
    String role,
    String content,
    String templateMode,
  ) {
    return switch (templateMode) {
      kChatTemplateChatml => '<|im_start|>$role\n$content<|im_end|>\n',
      kChatTemplateLlama3 =>
        '<|start_header_id|>$role<|end_header_id|>\n\n'
            '$content<|eot_id|>',
      kChatTemplateGemma =>
        '<start_of_turn>${role == 'assistant' ? 'model' : 'user'}\n'
            '$content<end_of_turn>\n',
      _ => '<|im_start|>$role\n$content<|im_end|>\n',
    };
  }

  /// Qwen3-style hybrid models switch reasoning with a user-turn `/think`
  /// directive when reasoning is requested.
  static String thinkingDirective({
    required bool enableThinking,
    required String thinkingMode,
  }) {
    if (thinkingMode != kThinkingModeHybridQwen) return '';
    return enableThinking ? '/think' : '';
  }

  /// Prefills the assistant header to suppress reasoning deterministically.
  ///
  /// For hybrid Qwen models with thinking disabled we open and immediately
  /// close the think block in the assistant turn, so the model generates the
  /// final answer with zero reasoning tokens.  Always-thinking and Gemma
  /// thought models rely on the filter's implicit-thinking mode instead.
  static String thinkingPrefill({
    required bool enableThinking,
    required String thinkingMode,
  }) {
    if (thinkingMode == kThinkingModeHybridQwen && !enableThinking) {
      return '\u003cthink\u003e\n\n\u003c/think\u003e\n\n';
    }
    return '';
  }

  static List<String> stopSequencesFor(String templateMode) =>
      switch (templateMode) {
        kChatTemplateChatml => const ['<|im_end|>'],
        kChatTemplateLlama3 => const ['<|eot_id|>'],
        kChatTemplateGemma => const ['<end_of_turn>', '<eos>'],
        _ => const ['<|im_end|>'],
      };

  static List<String> decisionStopSequencesFor(String templateMode) {
    return ['</tool_call>', '<answer>', ...stopSequencesFor(templateMode)];
  }

  /// Formats a new user turn together with optional notebook environment and
  /// active workbench context. Both context maps are omitted when empty so the
  /// prompt stays small on ordinary questions.
  static String formatUserTurn({
    required String userMessage,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? context,
    Map<String, dynamic>? referenceContext,
    String templateMode = kChatTemplateChatml,
    String thinkingDirective = '',
  }) {
    final body = StringBuffer()..writeln(userMessage.trim());
    if (notebookEnv.isNotEmpty) {
      body
        ..writeln('[notebook_env]')
        ..writeln(_prettyJson(notebookEnv));
    }
    if (context != null && context.isNotEmpty) {
      body
        ..writeln('[workbench_context]')
        ..writeln(_prettyJson(context));
    }
    if (referenceContext != null && referenceContext.isNotEmpty) {
      body
        ..writeln('[reference]')
        ..writeln(_prettyJson(referenceContext));
    }
    if (thinkingDirective.isNotEmpty) {
      body.writeln(thinkingDirective);
    }
    final content = body.toString();
    return switch (templateMode) {
      kChatTemplateChatml =>
        '<|im_start|>user\n$content<|im_end|>\n<|im_start|>assistant\n',
      kChatTemplateLlama3 =>
        '<|start_header_id|>user<|end_header_id|>\n\n'
            '$content<|eot_id|>'
            '<|start_header_id|>assistant<|end_header_id|>\n\n',
      kChatTemplateGemma =>
        '<start_of_turn>user\n$content<end_of_turn>\n'
            '<start_of_turn>model\n',
      _ => '<|im_start|>user\n$content<|im_end|>\n<|im_start|>assistant\n',
    };
  }

  /// Formats an exact core result for the next constrained decision step.
  ///
  /// The original result map is preserved verbatim under `result`; a policy
  /// note is added when the core reports `closed_form = false` or an error so
  /// even small models receive an explicit instruction not to invent an
  /// answer.
  static String formatToolResult(
    String tool,
    Map<String, dynamic> result, {
    String templateMode = kChatTemplateChatml,
  }) {
    final hasError =
        result['ok'] == false ||
        _nonEmpty(result['error']) ||
        _nonEmpty(result['error_code']) ||
        _nonEmpty(result['diagnostic_code']);
    final closedUnavailable = result['closed_form'] == false;
    final wrapper = <String, dynamic>{
      'tool': tool,
      'result': result,
      if (closedUnavailable) 'policy': 'closed_form_unavailable',
      if (hasError) 'core_error': true,
      if (closedUnavailable || hasError) 'instruction': exactPolicyNote,
    };
    final content =
        '$toolMarker\n${_prettyJson(wrapper)}\n$exactPolicyMarker\n'
        '${closedUnavailable || hasError ? exactPolicyNote : 'none'}\n';
    // The previous assistant decision stopped at `</tool_call>` without an
    // end-of-turn token; close that turn before appending the tool result.
    return switch (templateMode) {
      kChatTemplateChatml =>
        '<|im_end|>\n<|im_start|>user\n$content<|im_end|>\n'
            '<|im_start|>assistant\n',
      kChatTemplateLlama3 =>
        '<|eot_id|><|start_header_id|>user<|end_header_id|>\n\n'
            '$content<|eot_id|>'
            '<|start_header_id|>assistant<|end_header_id|>\n\n',
      kChatTemplateGemma =>
        '<end_of_turn>\n<start_of_turn>user\n$content<end_of_turn>\n'
            '<start_of_turn>model\n',
      _ =>
        '<|im_end|>\n<|im_start|>user\n$content<|im_end|>\n'
            '<|im_start|>assistant\n',
    };
  }

  static const exactPolicyNote =
      'The exact core could not provide a closed-form answer or reported an '
      'error. Explain this exact limitation to the user. Do not invent, '
      'guess, or substitute an unverified symbolic or numeric result.';

  static bool _nonEmpty(Object? value) =>
      value != null && value.toString().trim().isNotEmpty;

  static String _prettyJson(Object? value) {
    const encoder = JsonEncoder.withIndent('  ');
    try {
      return encoder.convert(value);
    } catch (_) {
      return value.toString();
    }
  }
}
