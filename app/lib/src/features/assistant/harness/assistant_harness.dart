import '../orchestrator/math_orchestrator.dart';
import 'context_packer.dart';
import 'intent_router.dart';
import 'knowledge_reference.dart';
import 'study_library.dart';

/// Single entry point in front of [MathOrchestrator].
///
/// It classifies the user message before generation, retrieves the relevant
/// offline study-library article for conceptual math questions (falling back
/// to the model's own knowledge when none matches), packs only the context
/// the chosen lane needs, and hands the route decision to the orchestrator so
/// greetings never enter the tool loop.
class AssistantHarness {
  AssistantHarness({
    required this.orchestrator,
    this.router = const AssistantIntentRouter(),
    this.packer = const ContextPacker(),
    this.studyLibrary,
  });

  final MathOrchestrator orchestrator;
  final AssistantIntentRouter router;
  final ContextPacker packer;

  /// Optional injected index for tests; production lazily loads the staged
  /// `study_site.html` asset on the first conceptual question.
  final StudyLibrary? studyLibrary;

  RouteDecision? lastDecision;
  PackedContext? lastPackedContext;
  StudyMatch? lastStudyMatch;

  Stream<AssistantEvent> runTurn({
    required String userMessage,
    Map<String, dynamic> notebookEnv = const {},
    Map<String, dynamic>? activeWorkbenchContext,
    Map<String, dynamic>? pageMetadata,
    bool explicitCompute = false,
  }) async* {
    // Concept routing needs the language-dependent glossary before it can
    // recognise Persian questions; it loads once and fails open to English.
    await StudyConcepts.load();
    // Only explicit workbench/ResultView/notebook context is eligible for the
    // contextualExplain lane.  Passive page/route metadata from the host is
    // carried purely as prompt context and must never set hasContext.
    final hasContext =
        activeWorkbenchContext != null && activeWorkbenchContext.isNotEmpty;
    final hasPageContext = pageMetadata != null && pageMetadata.isNotEmpty;
    var decision = router.route(
      userMessage,
      hasContext: hasContext,
      hasPageContext: hasPageContext,
      explicitCompute: explicitCompute,
    );

    Map<String, dynamic>? reference;
    if (decision.route == AssistantRoute.studyExplain) {
      final library = studyLibrary ?? await StudyLibrary.load();
      final match = library.search(userMessage);
      lastStudyMatch = match;
      if (match != null) {
        reference = AssistantReference.study(match);
      } else {
        // The library does not cover this question: answer from the model's
        // own knowledge without inventing a library source.
        decision = RouteDecision.ownKnowledge;
        reference = AssistantReference.ownKnowledge(libraryMiss: true);
      }
    } else if (decision.route == AssistantRoute.ownKnowledge) {
      lastStudyMatch = null;
      reference = AssistantReference.ownKnowledge(libraryMiss: false);
    } else {
      lastStudyMatch = null;
    }

    lastDecision = decision;
    final packed = packer.pack(
      route: decision.route,
      notebookEnv: notebookEnv,
      activeContext: activeWorkbenchContext,
      pageMetadata: pageMetadata,
      referenceContext: reference,
    );
    lastPackedContext = packed;
    yield* orchestrator.runTurn(
      userMessage: userMessage,
      notebookEnv: packed.notebookEnv,
      activeWorkbenchContext: packed.activeContext,
      referenceContext: packed.referenceContext,
      decision: decision,
      basePrefix: packed.basePrefix,
      systemPrompt: packed.systemPrompt,
    );
  }

  Future<void> cancel() => orchestrator.cancel();
}
