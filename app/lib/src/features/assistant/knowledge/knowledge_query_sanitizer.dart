/// A normalized, safe FTS5 query derived from user input.
///
/// [matchExpression] is either null (no searchable terms) or an FTS5 expression
/// built exclusively from quoted tokens produced by this sanitizer. Raw user
/// text is never passed to `MATCH`.
class SanitizedKnowledgeQuery {
  const SanitizedKnowledgeQuery({
    required this.original,
    required this.terms,
    required this.matchExpression,
  });

  final String original;
  final List<String> terms;
  final String? matchExpression;

  bool get isEmpty => matchExpression == null || terms.isEmpty;
}

/// Tokenizes user queries into an explicitly constructed FTS5 expression.
///
/// Math punctuation (`+ - * ' " : ^ ( ) = / < >`), quotes, semicolons and SQL
/// fragments are discarded before `MATCH`. The reserved FTS5 words
/// `AND/OR/NOT/NEAR` are recognized only as complete uppercase tokens and are
/// emitted as operators by the sanitizer, never copied from raw input. All
/// terms are lowercased, filtered through an allowlist character class, and
/// double-quoted; if an operator is malformed it is dropped so no input can
/// create an FTS5 syntax error.
class KnowledgeQuerySanitizer {
  const KnowledgeQuerySanitizer();

  static const int _maxTokens = 32;

  static final RegExp _word = RegExp(r'[\p{L}_]+', unicode: true);
  static const Set<String> _operators = {'AND', 'OR', 'NOT', 'NEAR'};
  static const Set<String> _stopwords = {
    'a', 'an', 'the', 'is', 'are', 'was', 'were', 'be', 'been', 'being',
    'am', 'do', 'does', 'did', 'what', 'which', 'who', 'whom', 'whose',
    'when', 'where', 'why', 'how', 'explain', 'describe', 'define',
    'definition', 'meaning', 'mean', 'means', 'tell', 'about', 'can',
    'could', 'would', 'should', 'please', 'me', 'my', 'i', 'we', 'you',
    'your', 'it', 'its', 'this', 'that', 'these', 'those', 'of', 'to',
    'in', 'on', 'at', 'for', 'from', 'by', 'with', 'and', 'or', 'but',
    'as', 'if', 'then', 'than', 'so', 'not', 'no', 'yes', 'there', 'here',
    'some', 'any', 'all', 'more', 'most', 'give', 'show', 'use', 'using',
    'work', 'works', 'vs', 'versus', 'difference', 'between',
  };

  SanitizedKnowledgeQuery sanitize(String raw) {
    final parts = <Object>[];
    var scanned = 0;
    for (final match in _word.allMatches(raw)) {
      if (scanned >= _maxTokens) break;
      final value = match.group(0) ?? '';
      if (value.isEmpty) continue;
      if (_operators.contains(value)) {
        parts.add(_Operator.parse(value));
        continue;
      }
      final term = value.toLowerCase();
      if (term.length > 64) continue;
      if (_stopwords.contains(term)) continue;
      // Underscore-only tokens are not useful search terms.
      if (!RegExp(r'[\p{L}]', unicode: true).hasMatch(term)) continue;
      parts.add(term);
      scanned++;
    }

    final terms = <String>[];
    final sequence = <Object>[];
    Object? pendingOperator;
    for (final part in parts) {
      if (part is _Operator) {
        if (sequence.isNotEmpty && sequence.last is String) {
          pendingOperator = part;
        }
        continue;
      }
      final term = part as String;
      if (sequence.isNotEmpty) {
        sequence.add(pendingOperator ?? _Operator.implicitOr);
      }
      sequence.add(term);
      terms.add(term);
      pendingOperator = null;
    }
    if (terms.isEmpty || sequence.isEmpty) {
      return SanitizedKnowledgeQuery(
        original: raw,
        terms: const [],
        matchExpression: null,
      );
    }
    final expression = _render(sequence);
    return SanitizedKnowledgeQuery(
      original: raw,
      terms: List.unmodifiable(terms),
      matchExpression: expression,
    );
  }

  static String _render(List<Object> sequence) {
    var index = 0;

    String? parseAtom() {
      if (index >= sequence.length) return null;
      final token = sequence[index];
      if (token is! String) return null;
      index++;
      final escaped = token.replaceAll('"', '""');
      return '"$escaped"';
    }

    String? parseAnd() {
      var left = parseAtom();
      if (left == null) return null;
      while (index < sequence.length) {
        final token = sequence[index];
        if (token is! _Operator ||
            token == _Operator.or ||
            token == _Operator.implicitOr) {
          break;
        }
        index++;
        final right = parseAtom();
        if (right == null) break;
        // NEAR is deliberately reduced to a conjunction; FTS5's NEAR(...)
        // grammar only accepts phrases and would be fragile for mixed terms.
        final op = token == _Operator.not ? 'NOT' : 'AND';
        left = '($left $op $right)';
      }
      return left;
    }

    String? parseOr() {
      var left = parseAnd();
      if (left == null) return null;
      while (index < sequence.length &&
          (sequence[index] == _Operator.or ||
              sequence[index] == _Operator.implicitOr)) {
        index++;
        final right = parseAnd();
        if (right == null) break;
        left = '($left OR $right)';
      }
      return left;
    }

    return parseOr() ?? '';
  }

  String describe() => 'KnowledgeQuerySanitizer';
}

enum _Operator {
  and,
  or,
  not,
  near,
  implicitOr;

  static _Operator parse(String value) => switch (value) {
    'AND' => and,
    'OR' => or,
    'NOT' => not,
    'NEAR' => near,
    _ => implicitOr,
  };
}
