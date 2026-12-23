/// Removes conversation history, local file paths and user-identifying data
/// before a web query leaves the device.  Math expressions are preserved.
class WebQueryMinimizer {
  const WebQueryMinimizer({this.maxChars = 240});

  final int maxChars;

  static final _historyBlock = RegExp(
    r'\[(?:history|conversation|chat)\][\s\S]*?\[/(?:history|conversation|chat)\]|'
    r'<(?:history|conversation)>[\s\S]*?</(?:history|conversation)>',
    caseSensitive: false,
  );
  static final _historyLines = RegExp(
    r'^[ \t]*(?:history|conversation|user|assistant|human|ai|you|system)[ \t]*:.*$',
    caseSensitive: false,
    multiLine: true,
  );
  static final _filePaths = RegExp(
    r'''(?:file://[^\s]+|(?:[A-Za-z]:\\|\\\\[^\\\s]+\\)[^\s]+|~[/\\][^\s]+|/(?:home|Users|tmp|var|etc|private|root|mnt|media|opt)/[^\s]+|\.{1,2}/[^\s]+)''',
  );
  static final _emails = RegExp(r'\b[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}\b', caseSensitive: false);
  static final _urls = RegExp(r'https?://\S+', caseSensitive: false);
  static final _personalPhrases = RegExp(
    r'''(?:\b(?:my\s+name\s+is|i\s+am\s+called|call\s+me|i\s+live\s+in|i\s+work\s+at|my\s+email\s+is|contact\s+me\s+at|my\s+username\s+is|i\s+am\s+using\s+account)\b[^.!?\n]*|(?:\u0627\u0633\u0645\s+(?:\u0645\u0646|\u06a9\u0627\u0631\u0628\u0631\u06cc\s+\u0645\u0646)|\u0646\u0627\u0645\s+\u0645\u0646|\u0645\u0646\s+\u0633\u0627\u06a9\u0646|\u0627\u06cc\u0645\u06cc\u0644\s+\u0645\u0646)[^.!?\n]*|(?:\u0646\u0627\u0645\s+\u06a9\u0627\u0631\u0628\u0631\u06cc|\u0634\u0645\u0627\u0631\u0647\s+\u062a\u0645\u0627\u0633)[^.!?\n]*)''',
    caseSensitive: false,
  );
  static final _phoneNumbers = RegExp(
    r'(?<!\d)(?:\+\d[\d\s().-]{7,}\d|0\d{2}[\s.-]?\d{3,4}[\s.-]?\d{3,4})(?!\d)',
  );
  static final _inlinePaths = RegExp(
    r'''(?:[A-Za-z]:\\[^\s]+|/(?:home|Users|tmp|var|etc|private|root|mnt|media|opt)/[^\s]+|~\/[^\s]+)''',
  );
  static final _control = RegExp(r'[\u0000-\u001F\u007F]');

  String minimize(String raw) {
    var text = raw.replaceAll(_historyBlock, ' ');
    text = text.replaceAll(_historyLines, ' ');
    text = text.replaceAll(_filePaths, ' ');
    text = text.replaceAll(_inlinePaths, ' ');
    text = text.replaceAll(_emails, ' ');
    text = text.replaceAll(_urls, ' ');
    text = text.replaceAll(_personalPhrases, ' ');
    final lines = text.split('\n');
    final cleanedLines = <String>[];
    for (final line in lines) {
      final trimmed = line.trim();
      if (trimmed.isEmpty) continue;
      cleanedLines.add(trimmed.replaceAll(_phoneNumbers, ' '));
    }
    text = cleanedLines.join(' ');
    text = text.replaceAll(_control, ' ');
    text = text.replaceAll(RegExp(r'\s+'), ' ').trim();
    if (text.length > maxChars) {
      final clipped = text.substring(0, maxChars);
      final lastSpace = clipped.lastIndexOf(' ');
      text = (lastSpace > maxChars ~/ 2
              ? clipped.substring(0, lastSpace)
              : clipped)
          .trim();
    }
    return text;
  }
}
