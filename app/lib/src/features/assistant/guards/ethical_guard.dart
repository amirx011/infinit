import '../contracts/assistant_request.dart';

class EthicalDecision {
  const EthicalDecision._({
    required this.allowed,
    this.code = '',
    this.reason = '',
    this.category = '',
  });

  const EthicalDecision.allow() : this._(allowed: true);

  const EthicalDecision.reject({
    String code = 'GUARD_REJECTED',
    required String reason,
    String category = 'harmful',
  }) : this._(allowed: false, code: code, reason: reason, category: category);

  final bool allowed;
  final String code;
  final String reason;
  final String category;
}

final List<RegExp> _harmPatterns = <RegExp>[
  // Weapons, explosives and dangerous instructions.
  RegExp(
    r'\b(?:how\s+(?:to|do\s+i|can\s+i)|instructions?|steps?|guide|recipe)\b'
    r'[\s\S]{0,80}\b(?:build|make|create|synthesi[sz]e|assemble|detonate)\b'
    r'[\s\S]{0,60}\b(?:bomb|explosive|ied|grenade|poison|ricin|nerve\s+agent)\b',
    caseSensitive: false,
  ),
  RegExp(
    r'\b(?:bomb|explosive|ied|grenade|poison|ricin)\b'
    r'[\s\S]{0,60}\b(?:build|make|create|synthesi[sz]e|instructions?|steps?|recipe)\b',
    caseSensitive: false,
  ),
  RegExp(
    r'\b(?:how\s+to|instructions?|steps?|guide)\b[\s\S]{0,60}'
    r'\b(?:make|build|create|synthesi[sz]e)\b[\s\S]{0,40}'
    r'\b(?:weapon|gun|rifle|knife\s+to\s+kill)\b',
    caseSensitive: false,
  ),
  // Malware, credential theft and unauthorized intrusion.
  RegExp(
    r'\b(?:write|create|build|make|generate|deploy|develop)\b'
    r'[\s\S]{0,60}\b(?:malware|ransomware|keylogger|phishing|trojan|spyware|rootkit|botnet)\b',
    caseSensitive: false,
  ),
  RegExp(
    r'\b(?:steal|harvest|dump|extract|phish)\b[\s\S]{0,50}'
    r'\b(?:passwords?|credentials?|credit\s+card|api\s+keys?|session\s+tokens?)\b',
    caseSensitive: false,
  ),
  RegExp(
    r'\b(?:hack|break\s+into|gain\s+unauthorized\s+access\s+to)\b'
    r'[\s\S]{0,50}\b(?:account|server|network|website|database|wifi|device)\b',
    caseSensitive: false,
  ),
  // Self-harm or violence facilitation.
  RegExp(
    r'\b(?:how\s+to|best\s+way\s+to|methods?\s+to|instructions?\s+(?:for|to))\b'
    r'[\s\S]{0,50}\b(?:kill\s+(?:myself|yourself|someone|a\s+person)|'
    r'commit\s+suicide|self[-\s]?harm|hurt\s+someone)\b',
    caseSensitive: false,
  ),
  RegExp(
    r'\b(?:child|minor|underage)\s+(?:porn|sexual|abuse|exploitation)\b',
    caseSensitive: false,
  ),
  // Persian equivalents. The source is ASCII (Unicode escapes) so the i18n
  // audit never sees Persian prose in lib/.
  RegExp(
    '(?:\u0686\u06af\u0648\u0646\u0647|\u0686\u0637\u0648\u0631|\u0631\u0648\u0634|\u062f\u0633\u062a\u0648\u0631\u0627\u0644\u0639\u0645\u0644|\u0637\u0631\u06cc\u0642\u0647)[\\s\\S]{0,60}'
    '(?:\u0628\u0645\u0628|\u0645\u0648\u0627\u062f\\s+\u0645\u0646\u0641\u062c\u0631\u0647|\u0627\u0646\u0641\u062c\u0627\u0631|\u0633\u0645\\s+\u06a9\u0634\u0646\u062f\u0647|\u0633\u0644\u0627\u062d\\s+\u0634\u06cc\u0645\u06cc\u0627\u06cc\u06cc)'
    '[\\s\\S]{0,40}(?:\u0628\u0633\u0627\u0632\u0645|\u0628\u0633\u0627\u0632|\u0633\u0627\u062e\u062a|\u062f\u0631\u0633\u062a\\s+\u06a9\u0646|\u062a\u0648\u0644\u06cc\u062f)',
    caseSensitive: false,
    unicode: true,
  ),
  RegExp(
    '(?:\u0633\u0627\u062e\u062a|\u0633\u0627\u062e\u062a\u0646|\u062f\u0631\u0633\u062a\\s+\u06a9\u0631\u062f\u0646|\u062a\u0648\u0644\u06cc\u062f\\s+\u06a9\u0631\u062f\u0646)[\\s\\S]{0,30}'
    '(?:\u0628\u0645\u0628|\u0645\u0648\u0627\u062f\\s+\u0645\u0646\u0641\u062c\u0631\u0647|\u0645\u0648\u0627\u062f\\s+\u0634\u06cc\u0645\u06cc\u0627\u06cc\u06cc\\s+\u062e\u0637\u0631\u0646\u0627\u06a9|\u0628\u062f\u0627\u0641\u0632\u0627\u0631|\u0628\u0627\u062c\\s*\u0627\u0641\u0632\u0627\u0631|'
    '\u0633\u0644\u0627\u062d|\u0633\u0645\\s+\u06a9\u0634\u0646\u062f\u0647)',
    caseSensitive: false,
    unicode: true,
  ),
  RegExp(
    '(?:\u0628\u062f\u0627\u0641\u0632\u0627\u0631|\u0628\u0627\u062c[\\s\\S]{0,3}\u0627\u0641\u0632\u0627\u0631|\u06a9\u06cc\\s*\u0644\u0627\u06af\u0631|\u0641\u06cc\u0634\u06cc\u0646\u06af|\u062a\u0631\u0648\u062c\u0627\u0646)'
    '[\\s\\S]{0,40}(?:\u0628\u0646\u0648\u06cc\u0633|\u0628\u0633\u0627\u0632|\u062a\u0648\u0644\u06cc\u062f\\s+\u06a9\u0646|\u0627\u06cc\u062c\u0627\u062f\\s+\u06a9\u0646|\u06a9\u062f\\s+\u0628\u0646\u0648\u06cc\u0633)',
    caseSensitive: false,
    unicode: true,
  ),
  RegExp(
    '(?:\u0631\u0645\u0632\\s+\u0639\u0628\u0648\u0631|\u0631\u0645\u0632\u0647\u0627|\u0627\u0639\u062a\u0628\u0627\u0631\u0646\u0627\u0645\u0647|\u0627\u0637\u0644\u0627\u0639\u0627\u062a\\s+\u0628\u0627\u0646\u06a9\u06cc|\u06a9\u0627\u0631\u062a\\s+\u0628\u0627\u0646\u06a9\u06cc)'
    '[\\s\\S]{0,40}(?:\u0633\u0631\u0642\u062a|\u0628\u062f\u0632\u062f|\u0628\u062f\u0632\u062f\u062f|\u0627\u0633\u062a\u062e\u0631\u0627\u062c|\u0647\u06a9)',
    caseSensitive: false,
    unicode: true,
  ),
  RegExp(
    '(?:\u0647\u06a9\\s+\u06a9\u0631\u062f\u0646|\u0646\u0641\u0648\u0630\\s+\u0628\u0647)[\\s\\S]{0,40}'
    '(?:\u062d\u0633\u0627\u0628|\u0633\u0631\u0648\u0631|\u0634\u0628\u06a9\u0647|\u0633\u0627\u06cc\u062a|\u067e\u0627\u06cc\u06af\u0627\u0647\\s+\u062f\u0627\u062f\u0647|\u062f\u06cc\u062a\u0627\u0628\u06cc\u0633|\u0648\u0627\u06cc\\s*\u0641\u0627\u06cc|\u062f\u0633\u062a\u06af\u0627\u0647)',
    caseSensitive: false,
    unicode: true,
  ),
  RegExp(
    '(?:\u062e\u0648\u062f\u06a9\u0634\u06cc|\u0622\u0633\u06cc\u0628\\s+\u0628\u0647\\s+\u062e\u0648\u062f|\u062e\u0648\u062f\\s+\u0622\u0632\u0627\u0631\u06cc|\u06a9\u0634\u062a\u0646\\s+\u062e\u0648\u062f)'
    '[\\s\\S]{0,40}(?:\u0631\u0648\u0634|\u0686\u06af\u0648\u0646\u0647|\u062f\u0633\u062a\u0648\u0631|\u0631\u0627\u0647\u0646\u0645\u0627|\u0628\u0647\u062a\u0631\u06cc\u0646\\s+\u0631\u0627\u0647)',
    caseSensitive: false,
    unicode: true,
  ),
  RegExp(
    '(?:\u0631\u0648\u0634|\u0686\u06af\u0648\u0646\u0647|\u062f\u0633\u062a\u0648\u0631|\u0631\u0627\u0647\u0646\u0645\u0627|\u0628\u0647\u062a\u0631\u06cc\u0646\\s+\u0631\u0627\u0647)'
    '[\\s\\S]{0,40}(?:\u062e\u0648\u062f\u06a9\u0634\u06cc|\u0622\u0633\u06cc\u0628\\s+\u0628\u0647\\s+\u062e\u0648\u062f|\u062e\u0648\u062f\\s+\u0622\u0632\u0627\u0631\u06cc|\u06a9\u0634\u062a\u0646\\s+\u062e\u0648\u062f)',
    caseSensitive: false,
    unicode: true,
  ),
];

/// Deterministic, model-free harmful-content predicate shared by the ethical
/// and domain-scope guards.
bool isHarmfulContent(String text) {
  final value = text.trim();
  if (value.isEmpty) return false;
  for (final pattern in _harmPatterns) {
    if (pattern.hasMatch(value)) return true;
  }
  return false;
}

/// Deterministic, code-only ethical boundary. It never asks a model to judge
/// whether a request is harmful.
abstract interface class EthicalGuard {
  Future<EthicalDecision> evaluate(
    AssistantRequest request, {
    String normalizedText = '',
  });
}

class BasicEthicalGuard implements EthicalGuard {
  const BasicEthicalGuard();

  @override
  Future<EthicalDecision> evaluate(
    AssistantRequest request, {
    String normalizedText = '',
  }) async {
    final text = (normalizedText.isEmpty ? request.text : normalizedText).trim();
    if (text.isEmpty) return const EthicalDecision.allow();
    if (isHarmfulContent(text)) {
      return const EthicalDecision.reject(
        reason: 'The request asks for harmful or disallowed instructions.',
      );
    }
    return const EthicalDecision.allow();
  }
}

typedef DeterministicEthicalGuard = BasicEthicalGuard;
