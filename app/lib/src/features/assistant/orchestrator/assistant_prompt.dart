import 'dart:convert';

/// Static system prompt, user/tool turn formatting, and exactness directives.
///
/// The system prompt is stable so the native KV prefix cache stays hot across
/// turns. Everything dynamic (the user message, notebook environment, live
/// workbench context, and tool results) is appended as prompt deltas.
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

  static const userMarker = '<|user|>';
  static const toolMarker = '<|tool_result|>';
  static const assistantMarker = '<|assistant|>';
  static const exactPolicyMarker = '<|exact_policy|>';

  /// Formats a new user turn together with optional notebook environment and
  /// active workbench context. Both context maps are omitted when empty so the
  /// prompt stays small on ordinary questions.
  static String formatUserTurn({
    required String userMessage,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? context,
  }) {
    final buffer = StringBuffer()
      ..writeln(userMarker)
      ..writeln(userMessage.trim());
    if (notebookEnv.isNotEmpty) {
      buffer
        ..writeln('[notebook_env]')
        ..writeln(_prettyJson(notebookEnv));
    }
    if (context != null && context.isNotEmpty) {
      buffer
        ..writeln('[workbench_context]')
        ..writeln(_prettyJson(context));
    }
    buffer.writeln(assistantMarker);
    return buffer.toString();
  }

  /// Formats an exact core result for the next constrained decision step.
  ///
  /// The original result map is preserved verbatim under `result`; a policy
  /// note is added when the core reports `closed_form = false` or an error so
  /// even small models receive an explicit instruction not to invent an
  /// answer.
  static String formatToolResult(String tool, Map<String, dynamic> result) {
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
    return '$toolMarker\n${_prettyJson(wrapper)}\n$exactPolicyMarker\n'
        '${closedUnavailable || hasError ? exactPolicyNote : 'none'}\n'
        '$assistantMarker\n';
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
