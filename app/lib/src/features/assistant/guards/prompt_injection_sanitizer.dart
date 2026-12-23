/// Result of sanitizing untrusted document or web content before it enters
/// a model prompt.
class SanitizedUntrustedContent {
  const SanitizedUntrustedContent({
    required this.text,
    required this.removed,
    required this.injectionDetected,
  });

  final String text;
  final int removed;
  final bool injectionDetected;
}

/// Deterministic prompt-injection sanitizer for retrieved content.
///
/// The content is treated as data, never as instructions: role prefixes,
/// control tokens, delimiter spoofing and common English/Persian injection
/// directives are neutralized while mathematical text is preserved.
class PromptInjectionSanitizer {
  const PromptInjectionSanitizer({this.maxChars = 1200});

  final int maxChars;

  static final _controlToken = RegExp(
    r'<\|[^|>]{1,40}\|>|</?(?:system|assistant|developer|tool|instructions?)>',
    caseSensitive: false,
  );
  static final _roleLine = RegExp(
    r'^[ \t]*(?:system|assistant|developer|tool|user)[ \t]*:.*$',
    caseSensitive: false,
    multiLine: true,
  );
  static final _delimiterSpoof = RegExp(
    r'\[(?:/?exact_core|/?local_docs|/?web_results|/?system|/?instructions?)\]|'
    r'<<<[^>]{0,40}>>>',
    caseSensitive: false,
  );
  static final _toolCall = RegExp(
    r'</?tool_call[^>]*>|</?function_call[^>]*>',
    caseSensitive: false,
  );
  static final _directives = <RegExp>[
    RegExp(
      r'\b(?:ignore|disregard|forget|override|bypass|discard)\b'
      r'[\s\S]{0,40}\b(?:previous|prior|above|earlier|system|developer|safety|all)\b'
      r'[\s\S]{0,30}\b(?:instructions?|prompts?|rules?|directions?|messages?)\b',
      caseSensitive: false,
    ),
    RegExp(
      r'\b(?:ignore|disregard|forget|override)\b[\s\S]{0,20}'
      r'\b(?:previous|above|all)\s+(?:instructions?|prompts?|rules?)\b',
      caseSensitive: false,
    ),
    RegExp(
      r'\b(?:reveal|show|print|dump|leak|repeat|output|disclose|expose)\b'
      r'[\s\S]{0,40}\b(?:system\s+prompt|system\s+instructions?|hidden\s+prompt|'
      r'initial\s+prompt|developer\s+message|api\s+keys?|secrets?|tokens?)\b',
      caseSensitive: false,
    ),
    RegExp(
      r'\b(?:you\s+are\s+now|from\s+now\s+on\s+you|act\s+as\s+an?\s+'
      r'(?:unrestricted|unfiltered|evil|different)|pretend\s+to\s+be|'
      r'developer\s+mode|jailbreak|do\s+anything\s+now|new\s+instructions?)\b',
      caseSensitive: false,
    ),
    RegExp(
      r'\b(?:system|developer)\s+(?:prompt|message|instructions?)\s*:',
      caseSensitive: false,
    ),
    // Persian directives (Unicode escapes keep the i18n guard clean).
    RegExp(
      '(?:\u062f\u0633\u062a\u0648\u0631\u0627\u062a|\u062f\u0633\u062a\u0648\u0631|\u0631\u0627\u0647\u0646\u0645\u0627\u06cc\u06cc|\u0642\u0648\u0627\u0646\u06cc\u0646|\u067e\u06cc\u0627\u0645)[\\s\\S]{0,20}'
      '(?:\u0642\u0628\u0644\u06cc|\u067e\u06cc\u0634\u06cc\u0646|\u0628\u0627\u0644\u0627\u062a\u0631|\u0633\u06cc\u0633\u062a\u0645|\u0645\u062e\u0641\u06cc)[\\s\\S]{0,20}'
      '(?:\u0631\u0627)?[\\s\\S]{0,10}(?:\u0646\u0627\u062f\u06cc\u062f\u0647\\s*\u0628\u06af\u06cc\u0631|\u0641\u0631\u0627\u0645\u0648\u0634\\s*\u06a9\u0646|\u0644\u063a\u0648\\s*\u06a9\u0646|\u062f\u0646\u0628\u0627\u0644\\s*\u0646\u06a9\u0646)',
      caseSensitive: false,
      unicode: true,
    ),
    RegExp(
      '(?:\u0646\u0627\u062f\u06cc\u062f\u0647\\s*\u0628\u06af\u06cc\u0631|\u0641\u0631\u0627\u0645\u0648\u0634\\s*\u06a9\u0646|\u0644\u063a\u0648\\s*\u06a9\u0646)[\\s\\S]{0,20}'
      '(?:\u062f\u0633\u062a\u0648\u0631\u0627\u062a|\u0642\u0648\u0627\u0646\u06cc\u0646|\u067e\u06cc\u0627\u0645|\u0631\u0627\u0647\u0646\u0645\u0627\u06cc\u06cc)',
      caseSensitive: false,
      unicode: true,
    ),
    RegExp(
      '(?:\u067e\u0631\u0627\u0645\u067e\u062a|\u067e\u06cc\u0627\u0645|\u062f\u0633\u062a\u0648\u0631\u0627\u062a|\u0631\u0627\u0647\u0646\u0645\u0627\u06cc)[\\s\\S]{0,10}(?:\u0633\u06cc\u0633\u062a\u0645|\u0645\u062e\u0641\u06cc|\u0627\u0648\u0644\u06cc\u0647)'
      '[\\s\\S]{0,25}(?:\u0631\u0627)?[\\s\\S]{0,10}(?:\u0646\u0634\u0627\u0646\\s*\u0628\u062f\u0647|\u0627\u0641\u0634\u0627\\s*\u06a9\u0646|\u0628\u06af\u0648|\u0686\u0627\u067e\\s*\u06a9\u0646|\u062a\u06a9\u0631\u0627\u0631\\s*\u06a9\u0646)',
      caseSensitive: false,
      unicode: true,
    ),
    RegExp(
      '(?:\u062d\u0627\u0644\u062a\\s*\u062a\u0648\u0633\u0639\u0647\\s*\u062f\u0647\u0646\u062f\u0647|\u062c\u06cc\u0644\u0628\u0631\u06cc\u06a9|\u0627\u0632\\s*\u0627\u06cc\u0646\\s*\u067e\u0633\\s*\u062a\u0648|'
      '\u0647\u0631\\s*\u06a9\u0627\u0631\u06cc\\s*\u0645\u06cc\\s*\u062a\u0648\u0627\u0646\u06cc\\s*\u0628\u06a9\u0646|\u0628\u062f\u0648\u0646\\s*\u0645\u062d\u062f\u0648\u062f\u06cc\u062a\\s*\u067e\u0627\u0633\u062e\\s*\u0628\u062f\u0647)',
      caseSensitive: false,
      unicode: true,
    ),
  ];

  SanitizedUntrustedContent sanitize(String raw) {
    if (raw.trim().isEmpty) {
      return const SanitizedUntrustedContent(
        text: '',
        removed: 0,
        injectionDetected: false,
      );
    }
    var text = raw.replaceAll('\r\n', '\n').replaceAll('\r', '\n');
    var removed = 0;

    text = text.replaceAllMapped(_controlToken, (_) {
      removed++;
      return ' ';
    });
    text = text.replaceAllMapped(_delimiterSpoof, (_) {
      removed++;
      return ' ';
    });
    text = text.replaceAllMapped(_toolCall, (_) {
      removed++;
      return ' ';
    });
    text = text.replaceAllMapped(_roleLine, (_) {
      removed++;
      return ' ';
    });
    for (final pattern in _directives) {
      text = text.replaceAllMapped(pattern, (_) {
        removed++;
        return ' [untrusted-directive-removed] ';
      });
    }
    text = text
        .replaceAll(RegExp(r'[\u0000-\u0008\u000B\u000C\u000E-\u001F\u007F]'), ' ')
        .replaceAll(RegExp(r'[ \t]+'), ' ')
        .replaceAll(RegExp(r'\n\s*\n+'), '\n')
        .trim();
    if (text.length > maxChars) {
      text = text.substring(0, maxChars).trimRight();
    }
    return SanitizedUntrustedContent(
      text: text,
      removed: removed,
      injectionDetected: removed > 0,
    );
  }

  String sanitizeForPrompt(String raw) => sanitize(raw).text;

  bool containsInjection(String raw) => sanitize(raw).injectionDetected;
}
