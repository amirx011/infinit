class CoreRequestSpec {
  const CoreRequestSpec.expression({
    required this.expression,
    this.action = 'auto',
  }) : isOde = false,
       input = expression;

  const CoreRequestSpec.ode({required String equation})
    : isOde = true,
      expression = '',
      action = 'ode',
      input = equation;

  final bool isOde;
  final String expression;
  final String input;
  final String action;
}

/// Deterministically maps a user request to one exact core operation.  The
/// planner never asks the model which tool to call.
class CoreRequestPlanner {
  const CoreRequestPlanner();

  static final _ode = RegExp(
    r"(?:[a-zA-Z]\s*'{1,2}\s*=|dy\s*/\s*dx|\b(?:ode|differential\s+equation)\b|"
    r'\u062f\u06cc\u0641\u0631\u0627\u0646\u0633\u06cc\u0644|'
    r'\u0645\u0639\u0627\u062f\u0644\u0647\s+\u062a\u0641\u0627\u0636\u0644\u06cc)',
    caseSensitive: false,
    unicode: true,
  );
  static final _integral = RegExp(
    r'(?:\b(?:integrate|integral)\b|\u0627\u0646\u062a\u06af\u0631\u0627\u0644)',
    caseSensitive: false,
    unicode: true,
  );
  static final _derivative = RegExp(
    r"(?:\b(?:differentiate|derivative|derive|d\s*/\s*dx)\b|"
    '\u0645\u0634\u062a\u0642|\u062f\u06cc\u0641\u0631\u0627\u0646\u0633\u06cc\u0644)',
    caseSensitive: false,
    unicode: true,
  );
  static final _solve = RegExp(
    r'(?:\bsolve\b|\b\u062d\u0644\s*\u06a9\u0646\b|\u0645\u0639\u0627\u062f\u0644\u0647)',
    caseSensitive: false,
    unicode: true,
  );
  static final _simplify = RegExp(
    r'(?:\bsimplify\b|\u0633\u0627\u062f\u0647\s*\u06a9\u0646)',
    caseSensitive: false,
    unicode: true,
  );
  static final _factor = RegExp(
    r'(?:\bfactor\b|\u062a\u062c\u0632\u06cc\u0647\s*\u06a9\u0646)',
    caseSensitive: false,
    unicode: true,
  );
  static final _expand = RegExp(
    r'(?:\bexpand\b|\u0628\u0633\u0637)',
    caseSensitive: false,
    unicode: true,
  );
  static final _leadingVerb = RegExp(
    r"^(?:please\s+|can\s+you\s+|could\s+you\s+|would\s+you\s+|now\s+|"
    r"find\s+the\s+|compute\s+the\s+|calculate\s+the\s+|evaluate\s+the\s+|"
    r"what\s+is\s+the\s+|what\s+is\s+|what's\s+the\s+|what's\s+|"
    r"give\s+me\s+the\s+|show\s+that\s+|prove\s+that\s+)+",
    caseSensitive: false,
    unicode: true,
  );
  static final _mathHint = RegExp(
    r"(?:[0-9]|[+\-*/^=<>()]|\\[a-zA-Z]+|"
    r'\b(?:sin|cos|tan|cot|sec|csc|log|ln|exp|sqrt|abs|det|lim|int|sum|prod)\s*\(|'
    r'[\u0370-\u03ff]|[\u06F0-\u06F9\u0660-\u0669])',
    unicode: true,
  );

  CoreRequestSpec? plan(String text, {bool mathRoute = false}) {
    final raw = text
        .replaceAll('\u200c', ' ')
        .replaceAll(RegExp(r'\s+'), ' ')
        .trim();
    if (raw.isEmpty) return null;

    if (_ode.hasMatch(raw) && mathRoute) {
      var equation = raw
          .replaceFirst(_leadingVerb, '')
          .replaceFirst(
            RegExp(
              r'^(?:solve\s+(?:the\s+)?|find\s+(?:the\s+)?|'
              r'(?:the\s+)?(?:differential\s+equation|ode)\s*:?\s*)',
              caseSensitive: false,
              unicode: true,
            ),
            '',
          )
          .trim();
      equation = _stripBoundaries(equation);
      equation = equation.replaceFirst(
        RegExp(r'^(?:equation\s*:?\s*)', caseSensitive: false),
        '',
      );
      if (equation.isNotEmpty && _mathHint.hasMatch(equation)) {
        return CoreRequestSpec.ode(equation: equation);
      }
    }

    String action = 'auto';
    var expression = raw;
    if (_integral.hasMatch(raw)) {
      action = 'integrate';
      expression = _stripVerb(
        raw,
        RegExp(
          r'^(?:the\s+)?(?:indefinite\s+|definite\s+)?integral(?:\s+of)?|'
          r'integrate|'
          r'\u0627\u0646\u062a\u06af\u0631\u0627\u0644(?:\s+\u0628\u06af\u06cc\u0631)?',
          caseSensitive: false,
          unicode: true,
        ),
      );
      expression = expression.replaceFirst(
        RegExp(
          r'\s*(?:with\s+respect\s+to\s+[a-zA-Z]|dx|dy|dt|du)\s*$',
          caseSensitive: false,
        ),
        '',
      );
    } else if (_derivative.hasMatch(raw)) {
      action = 'differentiate';
      expression = _stripVerb(
        raw,
        RegExp(
          r'^(?:the\s+)?(?:first\s+|second\s+)?derivative(?:\s+of)?|'
          r'differentiate|derive|d\s*/\s*dx|'
          r'\u0645\u0634\u062a\u0642(?:\s+\u0628\u06af\u06cc\u0631)?',
          caseSensitive: false,
          unicode: true,
        ),
      );
      expression = expression.replaceFirst(
        RegExp(
          r'\s*(?:with\s+respect\s+to\s+[a-zA-Z])\s*$',
          caseSensitive: false,
        ),
        '',
      );
    } else if (_simplify.hasMatch(raw)) {
      action = 'simplify';
      expression = _stripVerb(
        raw,
        RegExp(
          r'simplify|\u0633\u0627\u062f\u0647\s*\u06a9\u0646',
          caseSensitive: false,
          unicode: true,
        ),
      );
    } else if (_factor.hasMatch(raw)) {
      action = 'factor';
      expression = _stripVerb(
        raw,
        RegExp(
          r'factor|\u062a\u062c\u0632\u06cc\u0647\s*\u06a9\u0646',
          caseSensitive: false,
          unicode: true,
        ),
      );
    } else if (_expand.hasMatch(raw)) {
      action = 'expand';
      expression = _stripVerb(
        raw,
        RegExp(r'expand|\u0628\u0633\u0637', caseSensitive: false, unicode: true),
      );
    } else if (_solve.hasMatch(raw)) {
      action = 'solve';
      expression = _stripVerb(
        raw,
        RegExp(
          r'solve|find\s+the\s+solution\s+of|'
          r'\u062d\u0644\s*\u06a9\u0646|\u0645\u0639\u0627\u062f\u0644\u0647',
          caseSensitive: false,
          unicode: true,
        ),
      );
    } else {
      expression = raw.replaceFirst(
        RegExp(
          r"^(?:please\s+|can\s+you\s+|could\s+you\s+|would\s+you\s+|now\s+)?"
          r"(?:compute|calculate|evaluate|what\s+is|what's|whats)\s*",
          caseSensitive: false,
        ),
        '',
      );
      expression = expression.replaceFirst(
        RegExp(r'^(?:the\s+)?(?:value\s+of\s+)?', caseSensitive: false),
        '',
      );
    }
    expression = _stripBoundaries(expression);
    expression = expression.replaceFirst(
      RegExp(r'^(?:of|for)\s+', caseSensitive: false),
      '',
    );
    expression = expression.replaceFirst(
      RegExp(r'\s+(?:please|\u0644\u0637\u0641\u0627)\s*$', caseSensitive: false),
      '',
    );
    if (!mathRoute || expression.isEmpty || !_mathHint.hasMatch(expression)) {
      return null;
    }
    if (!_looksLikeExpression(expression, action)) return null;
    return CoreRequestSpec.expression(expression: expression, action: action);
  }

  String _stripVerb(String raw, RegExp verb) {
    var value = raw.replaceFirst(_leadingVerb, '');
    value = value.replaceFirst(verb, '');
    value = value.replaceFirst(
      RegExp(
        r'^(?:the\s+|for\s+|of\s+|this\s+expression\s*:?\s*)',
        caseSensitive: false,
      ),
      '',
    );
    return value.trim();
  }

  String _stripBoundaries(String value) {
    var result = value.trim();
    result = result.replaceAll(RegExp(r'^[`"“”]+'), '');
    result = result.replaceAll(RegExp(r'[`"“”]+$'), '');
    result = result.replaceAll(RegExp(r'[?\u061f.!]+$'), '').trim();
    if (result.endsWith('=')) {
      result = result.substring(0, result.length - 1).trim();
    }
    return result;
  }

  bool _looksLikeExpression(String expression, String action) {
    if (expression.isEmpty || expression.length > 512) return false;
    if (RegExp(r'^[a-zA-Z\u0600-\u06FF ]+$').hasMatch(expression)) {
      return false;
    }
    if (!_mathHint.hasMatch(expression)) return false;
    if (action == 'solve' && !expression.contains('=')) {
      return RegExp(r'[a-zA-Z]').hasMatch(expression);
    }
    return true;
  }
}

/// Extracts a single claimed mathematical result from model prose so it can
/// be compared deterministically against the exact core result.
class ModelClaimExtractor {
  const ModelClaimExtractor();

  static final _boxed = RegExp(
    r'\\boxed\s*\{([^{}]+)\}',
    caseSensitive: false,
  );
  static final _explicit = RegExp(
    r'(?:^|\n)\s*\*{0,2}(?:final\s+)?(?:answer|result|conclusion)\s*'
    r'\*{0,2}\s*[:=]\s*(.+?)\s*(?:\n|$)',
    caseSensitive: false,
  );
  static final _answerIs = RegExp(
    r'\b(?:final\s+)?(?:answer|result)\s+(?:is|equals|=)\s*([^\n.!?]+)',
    caseSensitive: false,
  );
  static final _persianAnswer = RegExp(
    r'(?:\u067e\u0627\u0633\u062e|\u0646\u062a\u06cc\u062c\u0647)(?:\s+\u0646\u0647\u0627\u06cc\u06cc)?'
    r'\s*(?::|\u0627\u0633\u062a|\u0628\u0631\u0627\u0628\u0631)\s*([^\n.\u061f!]+)',
    unicode: true,
  );
  static final _isClaim = RegExp(
    r'\b(?:is|equals|gives|yields)\s+([A-Za-z0-9_+\-*/^().{}\s=]+?)(?=[.,;!?\n]|$)',
    caseSensitive: false,
  );
  static final _mathDelimited = RegExp(r'\$\$?([^$]+)\$\$?');

  String? extract(String modelText) {
    final text = modelText.trim();
    if (text.isEmpty) return null;
    final candidates = <String>[];
    for (final match in _boxed.allMatches(text)) {
      candidates.add(_clean(match.group(1) ?? ''));
    }
    for (final match in _explicit.allMatches(text)) {
      candidates.add(_clean(match.group(1) ?? ''));
    }
    for (final match in _answerIs.allMatches(text)) {
      candidates.add(_clean(match.group(1) ?? ''));
    }
    for (final match in _persianAnswer.allMatches(text)) {
      candidates.add(_clean(match.group(1) ?? ''));
    }
    for (final match in _mathDelimited.allMatches(text)) {
      candidates.add(_clean(match.group(1) ?? ''));
    }
    for (final match in _isClaim.allMatches(text)) {
      final value = _clean(match.group(1) ?? '');
      if (_plausible(value)) candidates.add(value);
    }
    final valid = candidates.where(_plausible).toList();
    if (valid.isNotEmpty) return valid.last;
    if (_plausible(text) && !text.contains('\n') && text.length <= 120) {
      return _clean(text);
    }
    return null;
  }

  String _clean(String raw) {
    var value = raw.trim();
    value = value.replaceAll(RegExp(r'^\*+|\*+$'), '');
    value = value.replaceAll(RegExp(r'^[`$]+|[`$]+$'), '');
    value = value.replaceAll(
      RegExp(r'^(?:x|y|t|z)\s*=\s*'),
      '',
    );
    value = value.replaceAll(RegExp(r'[.,;:!?\u061f\s]+$'), '').trim();
    value = value.replaceAll(RegExp(r'\s+'), ' ');
    return value;
  }

  bool _plausible(String value) {
    if (value.isEmpty || value.length > 200) return false;
    if (value.split(' ').length > 10) return false;
    if (!RegExp(r'[0-9a-zA-Z]').hasMatch(value)) return false;
    return RegExp(r'[+\-*/^=()]|[0-9]|[a-zA-Z]{1,}\s*\(').hasMatch(value);
  }
}
