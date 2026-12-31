import 'edit_tree.dart';

/// Turns scanner or example LaTeX into an editable [MathSlot].
///
/// The parser is a recursive descent over the small LaTeX subset the scanner
/// and the built-in examples emit: fractions, roots with and without an index,
/// powers, integrals, sums, limits, function names, Greek symbols and
/// `\left`/`\right` delimiters.  Anything it does not recognise is kept as
/// literal glyphs instead of being dropped, so loading never loses input.
MathSlot parseLatexToSlot(String latex) {
  final parser = _LatexTreeParser(latex);
  return parser.parseRoot();
}

/// Turns canonical kernel text or LaTeX into an editable [MathSlot].
///
/// Canonical text has no braces, so it is first rewritten into the small LaTeX
/// subset the tree parser understands: fractions, integrals, sums and limits.
MathSlot parseCanonicalToSlot(String text) {
  final trimmed = text.trim();
  if (trimmed.isEmpty) return MathSlot();
  if (trimmed.contains(r'\')) return parseLatexToSlot(trimmed);
  final converted = _canonicalToLatexSubset(trimmed);
  return parseLatexToSlot(converted);
}

List<String> _splitCallArgs(String body) {
  final out = <String>[];
  var paren = 0, bracket = 0, brace = 0;
  var start = 0;
  for (var i = 0; i < body.length; i++) {
    final c = body[i];
    if (c == '(') {
      paren++;
    } else if (c == ')') {
      paren--;
    } else if (c == '[') {
      bracket++;
    } else if (c == ']') {
      bracket--;
    } else if (c == '{') {
      brace++;
    } else if (c == '}') {
      brace--;
    } else if (c == ',' && paren == 0 && bracket == 0 && brace == 0) {
      out.add(body.substring(start, i).trim());
      start = i + 1;
    }
  }
  out.add(body.substring(start).trim());
  return out;
}

String _canonicalToLatexSubset(String input) {
  var s = input.trim();
  final callMatch = RegExp(r'^(integral|integrate|int|sum|lim|limit)\(')
      .firstMatch(s);
  if (callMatch != null) {
    final name = callMatch.group(1)!;
    final open = callMatch.end - 1;
    var depth = 0;
    var close = -1;
    for (var i = open; i < s.length; i++) {
      if (s[i] == '(') {
        depth++;
      } else if (s[i] == ')') {
        depth--;
        if (depth == 0) {
          close = i;
          break;
        }
      }
    }
    // Only a call whose matching `)` is the very end of the expression is a
    // big-operator call.  A compound expression such as
    // `integral(x^2, x, 0, 1) + (2)` must not be swallowed into its bounds.
    if (close == s.length - 1) {
      final args = _splitCallArgs(s.substring(open + 1, close));
      if ((name == 'integral' || name == 'integrate' || name == 'int') &&
          args.length >= 2) {
        final body = _canonicalToLatexSubset(args[0]);
        final v = args[1];
        if (args.length >= 4) {
          return '\\int_{${_canonicalToLatexSubset(args[2])}}^{${_canonicalToLatexSubset(args[3])}} $body \\,d$v';
        }
        return '\\int $body \\,d$v';
      }
      if (name == 'sum' && args.length >= 4) {
        return '\\sum_{${args[1]}=${_canonicalToLatexSubset(args[2])}}^{${_canonicalToLatexSubset(args[3])}} ${_canonicalToLatexSubset(args[0])}';
      }
      if ((name == 'lim' || name == 'limit') && args.length >= 2) {
        final target = args[1].replaceAll('->', r'\to ');
        return '\\lim_{$target} ${_canonicalToLatexSubset(args[0])}';
      }
    }
  }

  while (true) {
    final idx = s.indexOf('sqrt(');
    if (idx < 0) break;
    var depth = 0;
    var end = -1;
    for (var i = idx + 4; i < s.length; i++) {
      if (s[i] == '(') {
        depth++;
      } else if (s[i] == ')') {
        depth--;
        if (depth == 0) {
          end = i;
          break;
        }
      }
    }
    if (end < 0) break;
    final inner = _canonicalToLatexSubset(s.substring(idx + 5, end));
    s = '${s.substring(0, idx)}\\sqrt{$inner}${s.substring(end + 1)}';
  }

  s = s.replaceAllMapped(
    RegExp(
      r'\b(sinh|cosh|tanh|asin|acos|atan|sin|cos|tan|cot|sec|csc|ln|log|exp)\b',
    ),
    (m) => '\\${m[1]}',
  );
  s = s.replaceAll(RegExp(r'\bpi\b'), r'\pi ');
  s = s.replaceAll(RegExp(r'\binf\b'), r'\infty ');
  s = s.replaceAll('<=', r'\le ');
  s = s.replaceAll('>=', r'\ge ');
  s = s.replaceAll('->', r'\to ');

  final slash = _findTopLevelSlash(s);
  if (slash > 0 && slash < s.length - 1) {
    final left = _stripOuterParens(s.substring(0, slash).trim());
    final rightRaw = s.substring(slash + 1).trim();
    final rightStripped = _stripOuterParens(rightRaw);
    // A fully parenthesised denominator is one atomic group: canonical
    // fractions print as `(1)/(2*x)`, and the `*` inside the denominator does
    // not split off a factor.  Unparenthesised canonical `*` and `/` share
    // precedence from the left, so `1/2*x` is (1/2)*x, not 1/(2*x).
    final rightGrouped = rightStripped != rightRaw;
    var right = rightStripped;
    String? tail;
    if (!rightGrouped) {
      final star = _findTopLevelStar(right);
      if (star >= 0) {
        tail = right.substring(star + 1).trim();
        right = right.substring(0, star).trim();
      }
    }
    if (!left.contains('=') &&
        !right.contains('=') &&
        left.isNotEmpty &&
        right.isNotEmpty) {
      final fraction =
          '\\frac{${_canonicalToLatexSubset(left)}}{${_canonicalToLatexSubset(right)}}';
      if (tail == null || tail.isEmpty) return fraction;
      return '$fraction*${_canonicalToLatexSubset(tail)}';
    }
  }
  return s;
}

int _findTopLevelStar(String s) {
  var paren = 0, brace = 0, bracket = 0;
  for (var i = 0; i < s.length; i++) {
    final c = s[i];
    if (c == '(') {
      paren++;
    } else if (c == ')') {
      paren--;
    } else if (c == '{') {
      brace++;
    } else if (c == '}') {
      brace--;
    } else if (c == '[') {
      bracket++;
    } else if (c == ']') {
      bracket--;
    } else if (paren == 0 && brace == 0 && bracket == 0 && c == '*') {
      return i;
    }
  }
  return -1;
}

int _findTopLevelSlash(String s) {
  var paren = 0, brace = 0, bracket = 0;
  var slash = -1;
  for (var i = 0; i < s.length; i++) {
    final c = s[i];
    if (c == '(') {
      paren++;
    } else if (c == ')') {
      paren--;
    } else if (c == '{') {
      brace++;
    } else if (c == '}') {
      brace--;
    } else if (c == '[') {
      bracket++;
    } else if (c == ']') {
      bracket--;
    } else if (paren == 0 && brace == 0 && bracket == 0) {
      // A top-level sum, difference or relation takes precedence over the
      // division: `x/2 + 1` is not a single fraction.
      if (c == '+' || c == '-' || c == '=' || c == '<' || c == '>') return -1;
      if (c == '/') slash = i;
    }
  }
  return slash;
}

String _stripOuterParens(String s) {
  if (s.length < 2 || !s.startsWith('(') || !s.endsWith(')')) return s;
  var depth = 0;
  for (var i = 0; i < s.length; i++) {
    if (s[i] == '(') {
      depth++;
    } else if (s[i] == ')') {
      depth--;
      if (depth == 0 && i != s.length - 1) return s;
    }
  }
  return depth == 0 ? s.substring(1, s.length - 1).trim() : s;
}

class _LatexTreeParser {
  _LatexTreeParser(this.src);

  final String src;
  int _pos = 0;

  static const _operators = <String>{
    'sin',
    'cos',
    'tan',
    'cot',
    'sec',
    'csc',
    'asin',
    'acos',
    'atan',
    'sinh',
    'cosh',
    'tanh',
    'ln',
    'log',
    'exp',
  };

  static const _symbolMap = <String, String>{
    'pi': 'π',
    'infty': '∞',
    'cdot': '×',
    'times': '×',
    'div': '÷',
    'le': '≤',
    'leq': '≤',
    'ge': '≥',
    'geq': '≥',
    'to': '→',
    'rightarrow': '→',
    'neq': '≠',
    'ne': '≠',
    'pm': '±',
  };

  bool get _eof => _pos >= src.length;
  String get _peek => _eof ? '' : src[_pos];

  void _skipWs() {
    while (!_eof && RegExp(r'\s').hasMatch(_peek)) {
      _pos++;
    }
  }

  MathSlot parseRoot() {
    final slot = MathSlot();
    _parseSequence(slot, stopChars: const <String>{});
    return slot;
  }

  void _parseSequence(MathSlot target, {required Set<String> stopChars}) {
    var parenDepth = 0;
    while (!_eof) {
      _skipWs();
      if (_eof) break;
      final ch = _peek;
      // A closing parenthesis only ends a sequence at depth zero.  Inside a
      // balanced group it is part of the sequence: `\sum (k+1)^2` keeps the
      // whole `(k+1)^2` in the sum body instead of cutting at the first `)`.
      if (stopChars.contains(ch) && parenDepth == 0) break;

      if (ch == r'\') {
        _parseCommand(target);
      } else if (ch == '^') {
        _pos++;
        final expSlot = _parseGroupOrSingle();
        target.children.add(PowerNode(exponent: expSlot));
      } else if (ch == '{') {
        // A plain group has no operator of its own; flatten it into the slot.
        _pos++;
        _parseSequence(target, stopChars: const <String>{'}'});
        if (!_eof && _peek == '}') _pos++;
      } else if (ch == '-') {
        _pos++;
        target.children.add(GlyphNode('−'));
      } else if (ch == '(') {
        _pos++;
        parenDepth++;
        target.children.add(GlyphNode('('));
      } else if (ch == ')') {
        _pos++;
        if (parenDepth > 0) parenDepth--;
        target.children.add(GlyphNode(')'));
      } else {
        _pos++;
        target.children.add(GlyphNode(ch));
      }
    }
  }

  void _parseCommand(MathSlot target) {
    _pos++; // Skip the backslash.
    if (_eof) return;

    // Spacing commands such as `\,`, `\;`, `\!` and `\:`.
    if (RegExp(r'[,;:! ]').hasMatch(_peek)) {
      _pos++;
      return;
    }

    final start = _pos;
    while (!_eof && RegExp(r'[a-zA-Z]').hasMatch(_peek)) {
      _pos++;
    }
    final cmd = src.substring(start, _pos);
    if (cmd.isEmpty) {
      if (!_eof) _pos++;
      return;
    }

    // `\left` and `\right` only select a delimiter; the delimiter itself is
    // read by the next loop iteration, and `\right.` hides it.
    if (cmd == 'left' || cmd == 'right') {
      _skipWs();
      if (!_eof && _peek == '.') _pos++;
      return;
    }

    if (cmd == 'frac' || cmd == 'dfrac' || cmd == 'tfrac') {
      final numSlot = _parseGroupOrSingle();
      final denSlot = _parseGroupOrSingle();
      target.children.add(FracNode(numerator: numSlot, denominator: denSlot));
      return;
    }

    if (cmd == 'sqrt') {
      _skipWs();
      MathSlot? indexSlot;
      if (!_eof && _peek == '[') {
        _pos++;
        indexSlot = MathSlot();
        _parseSequence(indexSlot, stopChars: const <String>{']'});
        if (!_eof && _peek == ']') _pos++;
      }
      final radSlot = _parseGroupOrSingle();
      target.children.add(RootNode(radicand: radSlot, index: indexSlot));
      return;
    }

    if (cmd == 'int' || cmd == 'sum' || cmd == 'lim') {
      _parseBigOp(cmd, target);
      return;
    }

    if (_operators.contains(cmd)) {
      // The scanner often writes `\sin x` without parentheses.  Attach the
      // next atom as the argument so the canonical text is `sin(x)`.
      target.children.add(OperatorNode(cmd));
      final argument = _parseFunctionArgument();
      target.children.add(GlyphNode('('));
      target.children.addAll(argument.children.map((node) => node));
      target.children.add(GlyphNode(')'));
      return;
    }

    final mapped = _symbolMap[cmd];
    if (mapped != null) {
      target.children.add(GlyphNode(mapped));
      return;
    }

    // Unknown commands stay visible as their literal name.
    for (var i = 0; i < cmd.length; i++) {
      target.children.add(GlyphNode(cmd[i]));
    }
  }

  void _parseBigOp(String cmd, MathSlot target) {
    MathSlot? lower;
    MathSlot? upper;

    // Read `_{...}` and `^{...}` in either order.
    for (var k = 0; k < 2; k++) {
      _skipWs();
      if (!_eof && _peek == '_') {
        _pos++;
        lower = _parseGroupOrSingle();
      } else if (!_eof && _peek == '^') {
        _pos++;
        upper = _parseGroupOrSingle();
      } else {
        break;
      }
    }

    final body = MathSlot();
    MathSlot? diffVar;

    if (cmd == 'int') {
      _parseIntegralBody(body, (v) => diffVar = MathSlot([GlyphNode(v)]));
      diffVar ??= MathSlot([GlyphNode('x')]);
      target.children.add(
        BigOpNode(
          'integral',
          body: body,
          lower: lower,
          upper: upper,
          diffVar: diffVar,
        ),
      );
    } else if (cmd == 'sum') {
      _parseSequence(body, stopChars: const <String>{'}', ')', '='});
      target.children.add(
        BigOpNode('sum', body: body, lower: lower, upper: upper),
      );
    } else {
      _parseSequence(body, stopChars: const <String>{'}', ')', '='});
      target.children.add(BigOpNode('limit', body: body, lower: lower));
    }
  }

  void _parseIntegralBody(MathSlot body, void Function(String v) onVar) {
    final dxPattern = RegExp(r'^\\?[,;\s]*d\s*([a-zA-Z])\b');
    while (!_eof) {
      _skipWs();
      if (_eof || _peek == '}' || _peek == '=') break;
      final rest = src.substring(_pos);
      final match = dxPattern.firstMatch(rest);
      if (match != null) {
        onVar(match.group(1)!);
        _pos += match.end;
        break;
      }
      if (_peek == r'\') {
        _parseCommand(body);
      } else if (_peek == '^') {
        _pos++;
        body.children.add(PowerNode(exponent: _parseGroupOrSingle()));
      } else {
        final ch = src[_pos++];
        body.children.add(GlyphNode(ch == '-' ? '−' : ch));
      }
    }
  }

  /// Reads the argument that follows a function name.
  ///
  /// `\sin(x)`, `\sin{x}` and `\sin x` all produce the slot for `x`; the
  /// caller adds the canonical parentheses around it.
  MathSlot _parseFunctionArgument() {
    _skipWs();
    final slot = MathSlot();
    if (_eof) return slot;
    if (_peek == '{') {
      _pos++;
      _parseSequence(slot, stopChars: const <String>{'}'});
      if (!_eof && _peek == '}') _pos++;
      return slot;
    }
    if (_peek == '(') {
      _pos++;
      _parseSequence(slot, stopChars: const <String>{')'});
      if (!_eof && _peek == ')') _pos++;
      return slot;
    }
    if (_peek == r'\') {
      _parseCommand(slot);
      return slot;
    }
    // Consume a run of digits or a single letter as one atom.
    if (RegExp(r'[0-9]').hasMatch(_peek)) {
      final start = _pos;
      while (!_eof && RegExp(r'[0-9.]').hasMatch(_peek)) {
        _pos++;
      }
      slot.children.add(GlyphNode(src.substring(start, _pos)));
      return slot;
    }
    final ch = src[_pos++];
    slot.children.add(GlyphNode(ch == '-' ? '−' : ch));
    return slot;
  }

  MathSlot _parseGroupOrSingle() {
    _skipWs();
    final slot = MathSlot();
    if (_eof) return slot;
    if (_peek == '{') {
      _pos++;
      _parseSequence(slot, stopChars: const <String>{'}'});
      if (!_eof && _peek == '}') _pos++;
      return slot;
    }
    // Canonical kernel text writes powers as `x^(2)`; a parenthesised group
    // after `^` is the exponent, not three literal glyphs.
    if (_peek == '(') {
      _pos++;
      _parseSequence(slot, stopChars: const <String>{')'});
      if (!_eof && _peek == ')') _pos++;
      return slot;
    }
    if (_peek == r'\') {
      _parseCommand(slot);
      return slot;
    }
    final ch = src[_pos++];
    slot.children.add(GlyphNode(ch == '-' ? '−' : ch));
    return slot;
  }
}
