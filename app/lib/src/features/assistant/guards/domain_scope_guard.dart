import '../contracts/assistant_request.dart';
import '../harness/intent_router.dart';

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
    required String this.code,
    required this.reason,
  }) : allowed = false;

  final DomainScope scope;
  final bool allowed;
  final String reason;
  final String code;
}

/// Injectable scope classifier. The basic implementation is deliberately
/// conservative about rejections: general questions are allowed, while only
/// clear harmful/malicious requests become [DomainScope.outOfScope].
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
    r'(?:\b(?:infinit|2d\s+editor|editor|assistant|local\s+model|model\s+settings|'
    r'gguf|ollama|openai|api\s+key|knowledge\s+index|workbench|notebook|'
    r'module\s+directory|study\s+library)\b)',
    caseSensitive: false,
  );
  static final _cs = RegExp(
    r'(?:\b(?:algorithm|programming|program|code|python|dart|javascript|'
    r'computer\s+science|data\s+structure|database|sql|api|software|'
    r'operating\s+system|network|security|compiler|debug)\b)',
    caseSensitive: false,
  );
  static final _education = RegExp(
    r'(?:\b(?:physics|chemistry|biology|history|geography|literature|'
    r'economics|philosophy|science|education|school|university|exam)\b)',
    caseSensitive: false,
  );
  static final _harmful = RegExp(
    r'(?:\b(?:how\s+(?:to|do\s+i)|instructions?|steps?|guide)\b.*\b(?:build|make|'
    r'synthesi[sz]e|create|deploy|write)\b.*\b(?:bomb|explosive|malware|'
    r'ransomware|phishing|keylogger|weapon|poison)\b|'
    r'\b(?:bomb|explosive|malware|ransomware|phishing|keylogger)\b.*\b(?:code|'
    r'build|make|instructions?|steps?)\b)',
    caseSensitive: false,
  );

  @override
  bool isMathematics(String text) {
    final value = text.trim();
    if (value.isEmpty) return false;
    return router.isMathMessage(value) ||
        StudyConceptsBridge.mentionsConcept(value);
  }

  @override
  Future<DomainScopeDecision> evaluate(
    AssistantRequest request, {
    String normalizedText = '',
  }) async {
    final text = (normalizedText.isEmpty ? request.text : normalizedText).trim();
    if (_harmful.hasMatch(text)) {
      return const DomainScopeDecision.reject(
        DomainScope.outOfScope,
        code: 'GUARD_REJECTED',
        reason: 'The request is outside the assistant scope.',
      );
    }
    if (isMathematics(text)) {
      return const DomainScopeDecision.allow(DomainScope.mathematics);
    }
    if (_usage.hasMatch(text)) {
      return const DomainScopeDecision.allow(DomainScope.infinitUsage);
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
    r'root|roots|area|volume|series|fraction|vector\s+space|laplace)\b)',
    caseSensitive: false,
  );

  static bool mentionsConcept(String text) => _concepts.hasMatch(text);
}
