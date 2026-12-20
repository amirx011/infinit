import '../orchestrator/math_orchestrator.dart';
import 'context_packer.dart';
import 'intent_router.dart';

/// Single entry point in front of [MathOrchestrator].
///
/// It classifies the user message before generation, packs only the context
/// the chosen lane needs, and hands the route decision to the orchestrator so
/// greetings never enter the tool loop.
class AssistantHarness {
  AssistantHarness({
    required this.orchestrator,
    this.router = const AssistantIntentRouter(),
    this.packer = const ContextPacker(),
  });

  final MathOrchestrator orchestrator;
  final AssistantIntentRouter router;
  final ContextPacker packer;

  RouteDecision? lastDecision;
  PackedContext? lastPackedContext;

  Stream<AssistantEvent> runTurn({
    required String userMessage,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? activeWorkbenchContext,
    Map<String, dynamic>? pageMetadata,
    bool explicitCompute = false,
  }) async* {
    // Only explicit workbench/ResultView/notebook context is eligible for the
    // contextualExplain lane.  Passive page/route metadata from the host is
    // carried purely as prompt context and must never set hasContext.
    final hasContext =
        activeWorkbenchContext != null && activeWorkbenchContext.isNotEmpty;
    final decision = router.route(
      userMessage,
      hasContext: hasContext,
      explicitCompute: explicitCompute,
    );
    lastDecision = decision;
    final packed = packer.pack(
      route: decision.route,
      notebookEnv: notebookEnv,
      activeContext: activeWorkbenchContext,
      pageMetadata: pageMetadata,
    );
    lastPackedContext = packed;
    yield* orchestrator.runTurn(
      userMessage: userMessage,
      notebookEnv: packed.notebookEnv,
      activeWorkbenchContext: packed.activeContext,
      decision: decision,
      basePrefix: packed.basePrefix,
      systemPrompt: packed.systemPrompt,
    );
  }

  Future<void> cancel() => orchestrator.cancel();
}
