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
    while (!_eof) {
      _skipWs();
      if (_eof) break;
      final ch = _peek;
      if (stopChars.contains(ch)) break;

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
      target.children.add(
        FracNode(numerator: numSlot, denominator: denSlot),
      );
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
