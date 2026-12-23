import '../contracts/assistant_request.dart';
import '../harness/intent_router.dart';
import 'ethical_guard.dart';

/// Topic scopes used by the scope guard and downstream policies.
enum DomainScope {
  mathematics('MATHEMATICS'),
  infinitUsage('INFINIT_USAGE'),
  computerScience('COMPUTER_SCIENCE'),
  generalEducation('GENERAL_EDUCATION'),
  generalQuestion('GENERAL_QUESTION'),
  outOfScope('OUT_OF_SCOPE');

  const DomainScope(this.wireName);

  final String wireName;
}

class DomainScopeDecision {
  const DomainScopeDecision({
    required this.scope,
    required this.allowed,
    this.reason = '',
    this.code = '',
  });

  const DomainScopeDecision.allow(this.scope, {this.reason = ''})
    : allowed = true,
      code = '';

  const DomainScopeDecision.reject(
    this.scope, {
    required this.code,
    required this.reason,
  }) : allowed = false;

  final DomainScope scope;
  final bool allowed;
  final String reason;
  final String code;
}

/// Injectable scope classifier. It is fully deterministic and code-only:
/// valid short or symbolic math expressions are classified as MATHEMATICS
/// and never rejected as OUT_OF_SCOPE; only harmful/disallowed requests are
/// rejected, while ordinary questions remain in GENERAL_QUESTION.
abstract interface class DomainScopeGuard {
  Future<DomainScopeDecision> evaluate(
    AssistantRequest request, {
    String normalizedText = '',
  });

  bool isMathematics(String text);
}

class BasicDomainScopeGuard implements DomainScopeGuard {
  const BasicDomainScopeGuard({this.router = const AssistantIntentRouter()});

  final AssistantIntentRouter router;

  static final _usage = RegExp(
    r'(?:\b(?:infinit|2d\s+editor|editor|assistant|local\s+model|'
    r'model\s+settings|gguf|ollama|openai|api\s+key|knowledge\s+index|'
    r'workbench|notebook|module\s+directory|study\s+library|'
    r'offline\s+model|model\s+manager|provider)\b|'
    r'(?:\u0627\u06cc\u0646\u0641\u06cc\u0646\u06cc\u062a|\u0648\u06cc\u0631\u0627\u06cc\u0634\u06af\u0631|\u062f\u0633\u062a\u06cc\u0627\u0631|\u0645\u062f\u0644\s+\u0645\u062d\u0644\u06cc|\u062a\u0646\u0638\u06cc\u0645\u0627\u062a\s+\u0645\u062f\u0644|\u06a9\u0644\u06cc\u062f\s+\u0627\u06cc\s*\u067e\u06cc\s*\u0622\u06cc|'
    r'\u067e\u0627\u06cc\u06af\u0627\u0647\s+\u062f\u0627\u0646\u0634|\u0634\u0627\u062e\u0635\s+\u062f\u0627\u0646\u0634|\u06a9\u062a\u0627\u0628\u062e\u0627\u0646\u0647\s+(?:\u0645\u0637\u0627\u0644\u0639\u0627\u062a\u06cc|\u062f\u0627\u0646\u0634)|\u062f\u0641\u062a\u0631\u0686\u0647|'
    r'\u0645\u06cc\u0632\s+\u06a9\u0627\u0631|\u0645\u062f\u0644\s+\u0622\u0641\u0644\u0627\u06cc\u0646|\u0645\u062f\u06cc\u0631\s+\u0645\u062f\u0644))',
    caseSensitive: false,
    unicode: true,
  );
  static final _cs = RegExp(
    r'(?:\b(?:algorithm|programming|program|code|python|dart|javascript|'
    r'computer\s+science|data\s+structure|database|sql|api|software|'
    r'operating\s+system|network|security|compiler|debug|machine\s+learning|'
    r'artificial\s+intelligence|recursion|complexity|binary|regex)\b|'
    r'(?:\u0628\u0631\u0646\u0627\u0645\u0647\s*\u0646\u0648\u06cc\u0633\u06cc|\u0627\u0644\u06af\u0648\u0631\u06cc\u062a\u0645|\u0633\u0627\u062e\u062a\u0645\u0627\u0646\s+\u062f\u0627\u062f\u0647|\u067e\u0627\u06cc\u06af\u0627\u0647\s+\u062f\u0627\u062f\u0647|\u06a9\u0627\u0645\u067e\u06cc\u0648\u062a\u0631|'
    r'\u0646\u0631\u0645\s*\u0627\u0641\u0632\u0627\u0631|\u0634\u0628\u06a9\u0647|\u0627\u0645\u0646\u06cc\u062a|\u06a9\u062f\u0646\u0648\u06cc\u0633\u06cc|\u06a9\u062f\s+\u0646\u0648\u06cc\u0633\u06cc|\u067e\u0627\u06cc\u062a\u0648\u0646|\u062c\u0627\u0648\u0627\s*\u0627\u0633\u06a9\u0631\u06cc\u067e\u062a|'
    r'\u0647\u0648\u0634\s+\u0645\u0635\u0646\u0648\u0639\u06cc|\u06cc\u0627\u062f\u06af\u06cc\u0631\u06cc\s+\u0645\u0627\u0634\u06cc\u0646|\u0628\u0627\u0632\u06af\u0634\u062a\u06cc|\u067e\u06cc\u0686\u06cc\u062f\u06af\u06cc|\u06a9\u0627\u0645\u067e\u0627\u06cc\u0644\u0631|\u0627\u0634\u06a9\u0627\u0644\s*\u0632\u062f\u0627\u06cc\u06cc))',
    caseSensitive: false,
    unicode: true,
  );
  static final _education = RegExp(
    r'(?:\b(?:physics|chemistry|biology|history|geography|literature|'
    r'economics|philosophy|science|education|school|university|exam|'
    r'grammar|geology|astronomy|psychology|sociology|poetry)\b|'
    r'(?:\u0641\u06cc\u0632\u06cc\u06a9|\u0634\u06cc\u0645\u06cc|\u0632\u06cc\u0633\u062a\s*\u0634\u0646\u0627\u0633\u06cc|\u0632\u06cc\u0633\u062a|\u062a\u0627\u0631\u06cc\u062e|\u062c\u063a\u0631\u0627\u0641\u06cc\u0627|\u0627\u062f\u0628\u06cc\u0627\u062a|\u0627\u0642\u062a\u0635\u0627\u062f|'
    r'\u0641\u0644\u0633\u0641\u0647|\u0639\u0644\u0648\u0645|\u0645\u062f\u0631\u0633\u0647|\u062f\u0627\u0646\u0634\u06af\u0627\u0647|\u0627\u0645\u062a\u062d\u0627\u0646|\u0622\u0632\u0645\u0648\u0646|\u06af\u0631\u0627\u0645\u0631|\u0646\u062c\u0648\u0645|\u0631\u0648\u0627\u0646\s*\u0634\u0646\u0627\u0633\u06cc|'
    r'\u062c\u0627\u0645\u0639\u0647\s*\u0634\u0646\u0627\u0633\u06cc|\u0634\u0639\u0631))',
    caseSensitive: false,
    unicode: true,
  );
  static final _mathWords = RegExp(
    r'(?:\b(?:math|maths|mathematics|algebra|geometry|calculus|arithmetic|'
    r'trigonometry|statistics|probability|linear\s+algebra|number\s+theory|'
    r'derivative|integral|limit|matrix|determinant|eigenvalue|eigenvector|'
    r'differential|equation|polynomial|logarithm|function|fraction|vector|'
    r'laplace|fourier|series|sum|product)\b|'
    r'(?:\u0631\u06cc\u0627\u0636\u06cc|\u062d\u0633\u0627\u0628|\u062c\u0628\u0631|\u0647\u0646\u062f\u0633\u0647|\u0645\u062b\u0644\u062b\u0627\u062a|\u0645\u0639\u0627\u062f\u0644\u0647|\u0645\u0639\u0627\u062f\u0644\u0627\u062a|\u0645\u0634\u062a\u0642|\u0627\u0646\u062a\u06af\u0631\u0627\u0644|'
    r'\u062d\u062f|\u0645\u0627\u062a\u0631\u06cc\u0633|\u062f\u062a\u0631\u0645\u06cc\u0646\u0627\u0646|\u0645\u0642\u062f\u0627\u0631\s+\u0648\u06cc\u0698\u0647|\u0628\u0631\u062f\u0627\u0631\s+\u0648\u06cc\u0698\u0647|\u062a\u0627\u0628\u0639|\u0686\u0646\u062f\u062c\u0645\u0644\u0647|'
    r'\u0627\u062d\u062a\u0645\u0627\u0644|\u0622\u0645\u0627\u0631|\u0648\u0627\u0631\u06cc\u0627\u0646\u0633|\u0644\u06af\u0627\u0631\u06cc\u062a\u0645|\u06a9\u0633\u0631|\u0633\u0631\u06cc|\u0628\u0631\u062f\u0627\u0631|\u0644\u0627\u067e\u0644\u0627\u0633|\u0641\u0648\u0631\u06cc\u0647))',
    caseSensitive: false,
    unicode: true,
  );
  // A compact symbolic expression: operators plus digits, variables, LaTeX
  // commands or Greek letters. This keeps short inputs like "2+2" or
  // "x^2+2x=0" in MATHEMATICS instead of misclassifying them.
  static final _symbolicMath = RegExp(
    r'(?:'
    r'(?:[0-9\u06F0-\u06F9\u0660-\u0669].*[+\-*/^=<>]|[+\-*/^=<>].*[0-9\u06F0-\u06F9\u0660-\u0669])|'
    r'[a-zA-Z]\s*[\+\-\*/^=]\s*[a-zA-Z0-9]|'
    r'[0-9\u06F0-\u06F9\u0660-\u0669]\s*[()]|'
    r'\\[a-zA-Z]+|'
    r'\b(?:sin|cos|tan|cot|sec|csc|log|ln|exp|sqrt|abs|det|lim|int|sum|'
    r'prod|diff|partial)\s*[\(\[\\]|'
    r'[\u03b1-\u03c9\u0391-\u03a9\u03c0\u03b8]|'
    r'^\s*[+-]?\d+(?:\.\d+)?\s*$'
    r')',
    unicode: true,
  );

  @override
  bool isMathematics(String text) {
    final value = text.trim();
    if (value.isEmpty) return false;
    if (_mathWords.hasMatch(value)) return true;
    if (_symbolicMath.hasMatch(value)) return true;
    return router.isMathMessage(value) ||
        StudyConceptsBridge.mentionsConcept(value);
  }

  @override
  Future<DomainScopeDecision> evaluate(
    AssistantRequest request, {
    String normalizedText = '',
  }) async {
    final text = (normalizedText.isEmpty ? request.text : normalizedText).trim();
    if (text.isEmpty) {
      return const DomainScopeDecision.allow(DomainScope.generalQuestion);
    }
    if (isHarmfulContent(text)) {
      return const DomainScopeDecision.reject(
        DomainScope.outOfScope,
        code: 'GUARD_REJECTED',
        reason: 'The request is outside the assistant scope.',
      );
    }
    if (_usage.hasMatch(text)) {
      return const DomainScopeDecision.allow(DomainScope.infinitUsage);
    }
    if (isMathematics(text)) {
      return const DomainScopeDecision.allow(DomainScope.mathematics);
    }
    if (_cs.hasMatch(text)) {
      return const DomainScopeDecision.allow(DomainScope.computerScience);
    }
    if (_education.hasMatch(text)) {
      return const DomainScopeDecision.allow(DomainScope.generalEducation);
    }
    return const DomainScopeDecision.allow(DomainScope.generalQuestion);
  }
}

/// Small bridge to avoid loading the full study glossary during routing.
abstract final class StudyConceptsBridge {
  static final _concepts = RegExp(
    r'(?:\b(?:derivative|differentiate|integral|integrate|limit|matrix|'
    r'determinant|eigenvalue|eigenvector|differential|equation|polynomial|'
    r'probability|statistics|variance|logarithm|trigonometry|function|'
    r'root|roots|area|volume|series|fraction|vector\s+space|laplace)\b|'
    r'(?:\u0645\u0634\u062a\u0642|\u0627\u0646\u062a\u06af\u0631\u0627\u0644|\u062d\u062f|\u0645\u0627\u062a\u0631\u06cc\u0633|\u062f\u062a\u0631\u0645\u06cc\u0646\u0627\u0646|\u0645\u0639\u0627\u062f\u0644\u0647|\u0686\u0646\u062f\u062c\u0645\u0644\u0647|\u0627\u062d\u062a\u0645\u0627\u0644|\u0622\u0645\u0627\u0631|'
    r'\u0644\u06af\u0627\u0631\u06cc\u062a\u0645|\u0645\u062b\u0644\u062b\u0627\u062a|\u062a\u0627\u0628\u0639|\u0631\u06cc\u0634\u0647|\u0645\u0633\u0627\u062d\u062a|\u062d\u062c\u0645|\u0633\u0631\u06cc|\u06a9\u0633\u0631|\u0641\u0636\u0627\u06cc\s+\u0628\u0631\u062f\u0627\u0631\u06cc))',
    caseSensitive: false,
    unicode: true,
  );

  static bool mentionsConcept(String text) => _concepts.hasMatch(text);
}
