import '../harness/intent_router.dart';

/// The prompt+context bundle that is actually sent for one turn.
class PackedContext {
  const PackedContext({
    required this.basePrefix,
    required this.toolSchemas,
    required this.notebookEnv,
    required this.activeContext,
    required this.route,
    this.referenceContext,
  });

  final String basePrefix;
  final String toolSchemas;
  final Map<String, dynamic> notebookEnv;
  final Map<String, dynamic>? activeContext;
  final AssistantRoute route;

  /// Excerpt from the offline study library, or the own-knowledge policy when
  /// the library has no match. Appended only to the current user turn.
  final Map<String, dynamic>? referenceContext;

  String get systemPrompt =>
      toolSchemas.isEmpty ? basePrefix : '$basePrefix\n\n$toolSchemas';

  /// Rough guard used by tests: the base prefix stays small enough to keep the
  /// native KV-cache useful across route switches.
  int get estimatedPrefixTokens =>
      RegExp(r'\S+').allMatches(basePrefix).length * 4 ~/ 3;
}

/// Keeps the stable system prefix small and injects metadata lazily.
///
/// The full tool catalogue, notebook environment and result context are only
/// appended when the router chose a lane that actually needs them.
class ContextPacker {
  const ContextPacker();

  static const basePrefix = '''
You are the Infinit math reasoning assistant. Answer in the user's language.
Never fabricate, approximate or invent a math result. When tools are provided,
use them for computation and rely on their exact output. If an exact core
reports that no closed form or result exists, say so plainly and explain the
limitation instead of guessing. Explain clearly and keep the answer focused on
the user's question. Greetings, thanks and casual chat are not math problems:
reply briefly and directly in the user's language without analysis, tools or
reasoning tags.
''';

  static const toolSchemas = '''
Tools available in this lane:
- calc_eval {"expr":"...","action":"auto|eval|integrate|solve|simplify|factor"}
- core_solve {"workbench":"ode|calculus|linalg|geometry|discrete|stats","payload":{...}}
For any integral, derivative, limit, equation, simplification or other computation you MUST call calc_eval or core_solve first and rely on its exact result. Never answer a computation from memory, even if you think you know it. To call a tool emit exactly one <tool_call>...</tool_call> block. Emit <answer> only when no computation is needed, followed by the explanation. Never request internal files, modules or functions.
''';

  PackedContext pack({
    required AssistantRoute route,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? activeContext,
    Map<String, dynamic>? pageMetadata,
    Map<String, dynamic>? referenceContext,
  }) {
    final math = route == AssistantRoute.mathAgent;
    final context = <String, dynamic>{};
    if (route != AssistantRoute.fastChat) {
      if (activeContext != null && activeContext.isNotEmpty) {
        context.addAll(activeContext);
      }
      // Passive route/title metadata is informational only: it is attached
      // after routing (never used to set hasContext or force a lane) and is
      // omitted from fastChat so greetings stay tiny.
      if (pageMetadata != null && pageMetadata.isNotEmpty) {
        context['page'] = Map<String, dynamic>.from(pageMetadata);
      }
    }
    return PackedContext(
      route: route,
      basePrefix: basePrefix.trim(),
      toolSchemas: math ? toolSchemas.trim() : '',
      notebookEnv: math && notebookEnv.isNotEmpty
          ? Map<String, dynamic>.from(notebookEnv)
          : const <String, dynamic>{},
      activeContext: context.isEmpty ? null : context,
      referenceContext:
          route != AssistantRoute.fastChat &&
              referenceContext != null &&
              referenceContext.isNotEmpty
          ? Map<String, dynamic>.from(referenceContext)
          : null,
    );
  }
}
