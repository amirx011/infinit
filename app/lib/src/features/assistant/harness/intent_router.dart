import 'study_library.dart';

/// Deterministic pre-LLM routing for the assistant.
///
/// The router runs before a single token is generated, so greetings and plain
/// questions never pay for the GBNF tool loop and math requests keep the full
/// exact-core budget.
enum AssistantRoute {
  /// Greetings, thanks and meta-chat (for example hi, salam, mamnun).
  fastChat,

  /// Conceptual or "Explain with Assistant" questions about supplied context.
  contextualExplain,

  /// Definition or "what is" math questions grounded in the offline study
  /// library. Falls back to [ownKnowledge] when the library has no match.
  studyExplain,

  /// General questions answered from the model's own knowledge when the app
  /// data does not cover them.
  ownKnowledge,

  /// Equations, expressions, notebook references and compute requests.
  mathAgent,
}

class RouteDecision {
  const RouteDecision({
    required this.route,
    required this.enableTools,
    required this.enableThinking,
    required this.maxOutputTokens,
    required this.maxThinkTokens,
  });

  final AssistantRoute route;
  final bool enableTools;
  final bool enableThinking;
  final int maxOutputTokens;
  final int maxThinkTokens;

  static const fastChat = RouteDecision(
    route: AssistantRoute.fastChat,
    enableTools: false,
    enableThinking: false,
    maxOutputTokens: 192,
    maxThinkTokens: 0,
  );

  static const contextualExplain = RouteDecision(
    route: AssistantRoute.contextualExplain,
    enableTools: false,
    enableThinking: true,
    maxOutputTokens: 768,
    maxThinkTokens: 256,
  );

  static const studyExplain = RouteDecision(
    route: AssistantRoute.studyExplain,
    enableTools: false,
    enableThinking: false,
    maxOutputTokens: 768,
    maxThinkTokens: 0,
  );

  static const ownKnowledge = RouteDecision(
    route: AssistantRoute.ownKnowledge,
    enableTools: false,
    enableThinking: true,
    maxOutputTokens: 768,
    maxThinkTokens: 256,
  );

  static const mathAgent = RouteDecision(
    route: AssistantRoute.mathAgent,
    enableTools: true,
    enableThinking: true,
    maxOutputTokens: 1024,
    maxThinkTokens: 512,
  );
}

class AssistantIntentRouter {
  const AssistantIntentRouter();

  static final _computeRequest = RegExp(
    r'(?:\b(?:solve|compute|calculate|evaluate|integrate|differentiate|'
    r'derive|simplify|factor|expand|limit|determinant|inverse|multiply|'
    r'add|subtract|divide|find|show that|prove)\b|'
    '(?:\u062d\u0633\u0627\u0628\\s*\u06a9\u0646|\u0645\u062d\u0627\u0633\u0628\u0647\\s*\u06a9\u0646|\u0627\u0631\u0632\u06cc\u0627\u0628\u06cc\\s*\u06a9\u0646|\u062d\u0644\\s*\u06a9\u0646|\u0627\u0646\u062a\u06af\u0631\u0627\u0644\\s*\u0628\u06af\u06cc\u0631|'
    '\u0645\u0634\u062a\u0642\\s*\u0628\u06af\u06cc\u0631|\u0633\u0627\u062f\u0647\\s*\u06a9\u0646|\u062a\u062c\u0632\u06cc\u0647\\s*\u06a9\u0646|\u062d\u062f\\s*\u0628\u06af\u06cc\u0631|\u062f\u062a\u0631\u0645\u06cc\u0646\u0627\u0646\\s*\u0631\u0627?|'
    '\u0648\u0627\u0631\u0648\u0646\\s*\u0631\u0627?|\u0636\u0631\u0628\\s*\u06a9\u0646|\u062c\u0645\u0639\\s*\u06a9\u0646|\u062a\u0641\u0631\u06cc\u0642\\s*\u06a9\u0646|\u062a\u0642\u0633\u06cc\u0645\\s*\u06a9\u0646|'
    '\u067e\u06cc\u062f\u0627\\s*\u06a9\u0646|\u0628\u0647\\s*\u062f\u0633\u062a\\s*\u0628\u06cc\u0627\u0631|\u0646\u0634\u0627\u0646\\s*\u0628\u062f\u0647|\u0627\u062b\u0628\u0627\u062a\\s*\u06a9\u0646))',
    caseSensitive: false,
    unicode: true,
  );

  static final _directCompute = RegExp(
    r'^(?:please\s+|can you\s+|could you\s+|would you\s+|now\s+)?'
    r'(?:solve|compute|calculate|evaluate|integrate|differentiate|'
    r'derive|simplify|factor|expand|limit|determinant|inverse|multiply|'
    r'add|subtract|divide|find|show that|prove)\b|'
    '(?:\u062d\u0633\u0627\u0628\\s*\u06a9\u0646|\u0645\u062d\u0627\u0633\u0628\u0647\\s*\u06a9\u0646|\u0627\u0631\u0632\u06cc\u0627\u0628\u06cc\\s*\u06a9\u0646|\u062d\u0644\\s*\u06a9\u0646|\u0627\u0646\u062a\u06af\u0631\u0627\u0644\\s*\u0628\u06af\u06cc\u0631|'
    '\u0645\u0634\u062a\u0642\\s*\u0628\u06af\u06cc\u0631|\u0633\u0627\u062f\u0647\\s*\u06a9\u0646|\u062a\u062c\u0632\u06cc\u0647\\s*\u06a9\u0646|\u062d\u062f\\s*\u0628\u06af\u06cc\u0631|\u062f\u062a\u0631\u0645\u06cc\u0646\u0627\u0646\\s*\u0631\u0627?|'
    '\u0648\u0627\u0631\u0648\u0646\\s*\u0631\u0627?|\u0636\u0631\u0628\\s*\u06a9\u0646|\u062c\u0645\u0639\\s*\u06a9\u0646|\u062a\u0641\u0631\u06cc\u0642\\s*\u06a9\u0646|\u062a\u0642\u0633\u06cc\u0645\\s*\u06a9\u0646|'
    '\u067e\u06cc\u062f\u0627\\s*\u06a9\u0646|\u0628\u0647\\s*\u062f\u0633\u062a\\s*\u0628\u06cc\u0627\u0631|\u0646\u0634\u0627\u0646\\s*\u0628\u062f\u0647|\u0627\u062b\u0628\u0627\u062a\\s*\u06a9\u0646)',
    caseSensitive: false,
    unicode: true,
  );

  static final _mathKeyword = RegExp(
    r'(?:\b(?:integral|integrate|derivative|differentiate|equation|'
    r'equations|solve|simplify|factor|expand|limit|matrix|matrices|'
    r'determinant|eigenvalue|eigenvector|ode|differential|polynomial|'
    r'probability|statistics|variance|mean|logarithm|trigonometry|'
    r'function|root|roots|area|volume|sum|product|series|fraction)\b|'
    '(?:\u0627\u0646\u062a\u06af\u0631\u0627\u0644|\u0645\u0634\u062a\u0642|\u0645\u0639\u0627\u062f\u0644\u0647|\u0645\u0639\u0627\u062f\u0644\u0627\u062a|\u062d\u0644|\u0645\u062d\u0627\u0633\u0628\u0647|\u062d\u0633\u0627\u0628|\u0633\u0627\u062f\u0647|\u062a\u062c\u0632\u06cc\u0647|\u0628\u0633\u0637|'
    '\u062d\u062f|\u0645\u0627\u062a\u0631\u06cc\u0633|\u062f\u062a\u0631\u0645\u06cc\u0646\u0627\u0646|\u0645\u0642\u062f\u0627\u0631 \u0648\u06cc\u0698\u0647|\u0628\u0631\u062f\u0627\u0631 \u0648\u06cc\u0698\u0647|\u062f\u06cc\u0641\u0631\u0627\u0646\u0633\u06cc\u0644|\u0686\u0646\u062f\u062c\u0645\u0644\u0647|'
    '\u0686\u0646\u062f\\s*\u062c\u0645\u0644\u0647|\u0627\u062d\u062a\u0645\u0627\u0644|\u0622\u0645\u0627\u0631|\u0648\u0627\u0631\u06cc\u0627\u0646\u0633|\u0645\u06cc\u0627\u0646\u06af\u06cc\u0646|\u0644\u06af\u0627\u0631\u06cc\u062a\u0645|\u0645\u062b\u0644\u062b\u0627\u062a|\u062a\u0627\u0628\u0639|'
    '\u0631\u06cc\u0634\u0647|\u0645\u0633\u0627\u062d\u062a|\u062d\u062c\u0645|\u0645\u062c\u0645\u0648\u0639|\u062d\u0627\u0635\u0644\\s*\u0636\u0631\u0628|\u06a9\u0633\u0631|\u0627\u0646\u062a\u06af\u0631\u0627\u0644\u200c\u0633\u0627\u0632|\u0639\u0627\u0645\u0644\\s*\u0627\u0646\u062a\u06af\u0631\u0627\u0644))',
    caseSensitive: false,
    unicode: true,
  );

  static final _notebookRef = RegExp(
    '(?:\\bout\\s*\\[|\\bin\\s*\\[|\\bnotebook\\b|\u062f\u0641\u062a\u0631\u0686\u0647|\u0633\u0644\u0648\u0644)',
    caseSensitive: false,
    unicode: true,
  );

  static final _mathSymbol = RegExp(
    r'(?:[0-9]|[+\-*/^=<>]|\\[a-zA-Z]+|\b[a-zA-Z]\s*[\+\-\*/^=]\s*[a-zA-Z0-9]|'
    r'\b(?:sin|cos|tan|cot|sec|csc|log|ln|exp|sqrt|abs|det|lim)\s*\(|'
    r'[α-ωΑ-Ωπθ])',
    unicode: true,
  );

  static final _greetingOrMeta = RegExp(
    r'^(?:hi|hello|hey|yo|sup|salam|salām|thanks|thank you|thx|ok|okay|'
    r'sure|bye|goodbye|good morning|good evening|how are you|who are you|'
    'what can you do|\u0633\u0644\u0627\u0645|\u062f\u0631\u0648\u062f|\u0633\u0644\u0627\u0645 \u0639\u0644\u06cc\u06a9\u0645|\u0635\u0628\u062d \u0628\u062e\u06cc\u0631|\u0639\u0635\u0631 \u0628\u062e\u06cc\u0631|\u0634\u0628 \u0628\u062e\u06cc\u0631|'
    '\u0648\u0642\u062a \u0628\u062e\u06cc\u0631|\u0645\u0645\u0646\u0648\u0646|\u0645\u0631\u0633\u06cc|\u0645\u062a\u0634\u06a9\u0631\u0645|\u0633\u067e\u0627\u0633|\u062a\u0634\u06a9\u0631|\u062e\u062f\u0627\u0646\u06af\u0647\u062f\u0627\u0631|\u062e\u062f\u0627\u062d\u0627\u0641\u0638|'
    '\u0628\u0627\u0634\u0647|\u0627\u0648\u06a9\u06cc|\u0686\u0637\u0648\u0631\u06cc|\u062d\u0627\u0644\u062a \u0686\u0637\u0648\u0631\u0647|\u062e\u0648\u0628\u06cc|\u062a\u0648 \u06a9\u06cc \u0647\u0633\u062a\u06cc|\u06a9\u06cc \u0647\u0633\u062a\u06cc|'
    '\u0686\u0647 \u06a9\u0627\u0631\u06cc \u0645\u06cc\u062a\u0648\u0646\u06cc \u0627\u0646\u062c\u0627\u0645 \u0628\u062f\u06cc|\u0686\u0647 \u06a9\u0627\u0631 \u0645\u06cc\u200c\u06a9\u0646\u06cc)[\\s!.,?\u061f\u060c\u061b:]*\$',
    caseSensitive: false,
    unicode: true,
  );

  static final _greetingPrefix = RegExp(
    '^(?:hi|hello|hey|\u0633\u0644\u0627\u0645|\u062f\u0631\u0648\u062f|\u0645\u0645\u0646\u0648\u0646|\u0645\u0631\u0633\u06cc|\u0633\u067e\u0627\u0633|\u062a\u0634\u06a9\u0631|\u062e\u062f\u0627\u062d\u0627\u0641\u0638|'
    '\u062e\u062f\u0627\u0646\u06af\u0647\u062f\u0627\u0631)\\b',
    caseSensitive: false,
    unicode: true,
  );

  static final _introspection = RegExp(
    r'(?:\b(?:list|show|print|dump|expose|enumerate)\b.*\b(?:internal|'
    r'core\s+functions?|functions?|files?|modules?|source|internals?|'
    r'tools?|app\s+internals?)\b|'
    r'\b(?:internal|core)\s+functions?\b|'
    '(?:\u0644\u06cc\u0633\u062a|\u0646\u0645\u0627\u06cc\u0634|\u0686\u0627\u067e|\u0641\u0647\u0631\u0633\u062a)\\s*.*(?:\u062a\u0648\u0627\u0628\u0639|\u0641\u0627\u06cc\u0644|\u0645\u0627\u0698\u0648\u0644|\u0633\u0648\u0631\u0633|\u062f\u0627\u062e\u0644\u06cc)|'
    '\u062a\u0648\u0627\u0628\u0639\\s+\u062f\u0627\u062e\u0644\u06cc|\u0633\u0627\u062e\u062a\u0627\u0631\\s+\u062f\u0627\u062e\u0644\u06cc|\u0641\u0627\u06cc\u0644\\s+\u0647\u0627\u06cc\\s+\u0628\u0631\u0646\u0627\u0645\u0647)',
    caseSensitive: false,
    unicode: true,
  );

  static final _explainQuestion = RegExp(
    r'(?:\b(?:why|how|explain|reason|justify|describe|interpret|comment)\b|'
    '(?:\u0686\u0631\u0627|\u0686\u06af\u0648\u0646\u0647|\u0686\u0637\u0648\u0631|\u062a\u0648\u0636\u06cc\u062d|\u0634\u0631\u062d|\u0628\u0633\u0637|\u062f\u0644\u06cc\u0644|\u062a\u0641\u0633\u06cc\u0631|\u0628\u06cc\u0627\u0646\\s*\u06a9\u0646))',
    caseSensitive: false,
    unicode: true,
  );

  static final _questionMark = RegExp('[?\u061f]');

  static final _concreteExpression = RegExp(
    r'(?:\d|[\u06F0-\u06F9\u0660-\u0669]|\\[a-zA-Z]+|'
    r'\b(?:sin|cos|tan|cot|sec|csc|log|ln|exp|sqrt|det|lim|int|sum|prod)\s*\(|'
    r'[=^*/+<>]|[\u0370-\u03ff]|'
    r'(?:^|\s)[a-zA-Z]\s*[+\-*/=]\s*[a-zA-Z0-9])',
    unicode: true,
  );

  /// Definition or explanation framing, in English and Persian.
  static final _definitionQuestion = RegExp(
    r"(?:\b(?:what\s+(?:is|are|does|do)|what's|define|definition\s+of|"
    r'meaning\s+of|explain|describe|concept\s+of|tell\s+me\s+about|'
    r'difference\s+between|how\s+(?:does|do|is|are|can))\b|'
    '(\u0686\u06cc\u0633\u062a|\u0686\u06cc\u0647|\u06cc\u0639\u0646\u06cc\\s*\u0686\u06cc|'
    '\u06cc\u0639\u0646\u06cc\\s*\u0686\u0647|\u062a\u0639\u0631\u06cc\u0641|\u062a\u0648\u0636\u06cc\u062d|'
    '\u0634\u0631\u062d|\u0628\u0633\u0637|\u0628\u06cc\u0627\u0646|\u0641\u0631\u0642|\u062a\u0641\u0627\u0648\u062a|'
    '\u0686\u06af\u0648\u0646\u0647|\u0686\u0637\u0648\u0631))',
    caseSensitive: false,
    unicode: true,
  );

  /// General question words that should not be treated as small talk.
  static final _questionWords = RegExp(
    r'(?:\b(?:who|whom|whose|where|when|which|summarize|summarise|summary|'
    r'overview|meaning)\b|'
    '(\u06a9\u062c\u0627|\u06a9\u06cc|\u0686\u0646\u062f|\u0686\u0647\\s*\u06a9\u0627\u0631|'
    '\u062e\u0644\u0627\u0635\u0647|\u062c\u0645\u0639\\s*\u0628\u0646\u062f\u06cc|\u0628\u0631\u0631\u0633\u06cc|'
    '\u0628\u0647\\s*\u0645\u0646\\s*\u0628\u06af\u0648|\u0628\u0647\\s*\u0645\u0646\\s*\u0628\u06af\u0648\u06cc\u062f))',
    caseSensitive: false,
    unicode: true,
  );

  /// Requests about the current page or the visible result on it.
  static final _pageQuestion = RegExp(
    r'(?:\b(?:this|current)\s+(?:page|screen|result|answer|step|problem|'
    r'section|graph|chart|notebook|article)\b|'
    '(\u0627\u06cc\u0646\\s*(\u0635\u0641\u062d\u0647|\u0646\u062a\u06cc\u062c\u0647|\u062c\u0648\u0627\u0628|'
    '\u0642\u0633\u0645\u062a|\u0628\u062e\u0634|\u0645\u0631\u062d\u0644\u0647|\u0645\u0633\u0626\u0644\u0647|'
    '\u0641\u0631\u0645\u0648\u0644|\u0646\u0645\u0648\u062f\u0627\u0631|\u062f\u0641\u062a\u0631\u0686\u0647|'
    '\u0645\u0642\u0627\u0644\u0647))|'
    '(\u0622\u0646\\s*\u0635\u0641\u062d\u0647|\u0622\u0646\\s*\u0646\u062a\u06cc\u062c\u0647))',
    caseSensitive: false,
    unicode: true,
  );

  bool isComputeRequest(String message) => _computeRequest.hasMatch(message);

  /// True for a conceptual math question ("what is a determinant?",
  /// "explain the Laplace transform") rather than a compute request.
  bool isStudyConceptQuestion(String message) {
    final text = _clean(message);
    if (text.isEmpty) return false;
    if (_directCompute.hasMatch(text)) return false;
    if (_concreteExpression.hasMatch(message)) return false;
    final definitional =
        _definitionQuestion.hasMatch(text) || _explainQuestion.hasMatch(text);
    if (!definitional) return false;
    // A bare compute verb in a conceptual question ("what is a determinant?")
    // is the topic, not a request to run the core.  The imperative form was
    // already rejected by _directCompute, and concrete expressions above.
    return StudyConcepts.mentionsConcept(message) ||
        _mathKeyword.hasMatch(text);
  }

  bool _isGeneralQuestion(String text, String raw) {
    return _definitionQuestion.hasMatch(text) ||
        _questionWords.hasMatch(text) ||
        _questionMark.hasMatch(raw) ||
        _explainQuestion.hasMatch(text) ||
        _pageQuestion.hasMatch(text);
  }

  bool isMathMessage(String message) {
    if (isComputeRequest(message)) return true;
    if (_mathKeyword.hasMatch(message)) return true;
    if (_notebookRef.hasMatch(message)) return true;
    return _mathSymbol.hasMatch(message);
  }

  bool isGreeting(String message) {
    final trimmed = _clean(message);
    if (trimmed.isEmpty) return false;
    if (_greetingOrMeta.hasMatch(trimmed)) return true;
    // A greeting followed by a question is still chat ("hi, how are you?"),
    // but a greeting followed by a math request is handled by the math lane
    // before this predicate is consulted.
    return _greetingPrefix.hasMatch(trimmed) && trimmed.length <= 48;
  }

  RouteDecision route(
    String message, {
    bool hasContext = false,
    bool hasPageContext = false,
    bool explicitCompute = false,
  }) {
    final text = _clean(message);
    if (text.isEmpty) return RouteDecision.fastChat;

    // Introspection is never allowed to reach tools or the exact core.
    if (_introspection.hasMatch(text)) return RouteDecision.fastChat;

    if (explicitCompute) return RouteDecision.mathAgent;

    // Pure greetings/meta-chat always take the zero-tool fastChat lane, even
    // when a host provides passive page metadata.  A greeting that also asks
    // a math question still falls through to the compute lane below.
    if (isGreeting(text) && !isMathMessage(text)) {
      return RouteDecision.fastChat;
    }

    final explain = _explainQuestion.hasMatch(text);
    final direct = _directCompute.hasMatch(text);
    // "Why was the integrating factor used?" carries math vocabulary but is a
    // question about supplied steps, not a request to recompute.  Only an
    // imperative compute request overrides the contextual explanation lane.
    if (hasContext && explain && !explicitCompute && !direct) {
      return RouteDecision.contextualExplain;
    }

    // An explicit question about the visible page/result explains that
    // context instead of going to lookup.  Passive page metadata alone never
    // forces this lane for an unrelated question.
    if (hasPageContext && !direct && _pageQuestion.hasMatch(text)) {
      return RouteDecision.contextualExplain;
    }

    // Conceptual math questions go to the offline study library first; the
    // harness falls back to the model's own knowledge when no article matches.
    if (isStudyConceptQuestion(message)) {
      return RouteDecision.studyExplain;
    }

    if (isMathMessage(text)) return RouteDecision.mathAgent;

    if (isGreeting(text)) return RouteDecision.fastChat;

    if (hasContext) return RouteDecision.contextualExplain;

    // Everything else that is a real question — math or not — may be answered
    // from the model's own knowledge instead of being limited to app data.
    // The packer still attaches passive page metadata to this lane.
    if (_isGeneralQuestion(text, message)) return RouteDecision.ownKnowledge;

    return RouteDecision.fastChat;
  }

  static String _clean(String value) => value
      .replaceAll('\u200c', ' ') // ZWNJ used heavily in Persian compounds
      .replaceAll('\u200f', '')
      .replaceAll('\u200e', '')
      .replaceAll(RegExp(r'\s+'), ' ')
      .trim()
      .toLowerCase();
}
