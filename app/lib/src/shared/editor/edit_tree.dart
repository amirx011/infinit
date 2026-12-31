/// The editable two-dimensional math tree behind the native editor.
///
/// Every node knows how to render itself as canonical kernel syntax and as
/// LaTeX.  The tree is deliberately small: it only stores the structures a
/// reader draws (fractions, roots, powers and the big operators), and every
/// slot is itself a [MathSlot], so an empty numerator, denominator or
/// exponent is still a place the caret can enter.
library;

int _nextNodeId = 1;

String _genId(String prefix) => '${prefix}_${_nextNodeId++}';

sealed class EditNode {
  EditNode(String? id) : id = id ?? _genId('n');

  final String id;

  List<MathSlot> get slots => const [];

  String toCanonical();

  String toLatex();
}

class MathSlot {
  MathSlot([List<EditNode>? children, String? id])
    : id = id ?? _genId('s'),
      children = children ?? <EditNode>[];

  final String id;
  final List<EditNode> children;

  bool get isEmpty => children.isEmpty;

  String toCanonical() {
    final buf = StringBuffer();
    var i = 0;
    while (i < children.length) {
      final node = children[i];
      // A named operator followed by an atom is a function application:
      // `sin` + `x` must render as `sin(x)`, not as the identifier `sinx`.
      if (node is OperatorNode && i + 1 < children.length) {
        final next = children[i + 1];
        final alreadyParenthesised = next is GlyphNode && next.text == '(';
        if (!alreadyParenthesised) {
          var end = i + 1;
          while (end < children.length) {
            final cur = children[end];
            if (cur is OperatorNode) break;
            if (cur is GlyphNode &&
                const {
                  '+',
                  '-',
                  '−',
                  '*',
                  '×',
                  '/',
                  '÷',
                  '=',
                  '<',
                  '>',
                  '≤',
                  '≥',
                  ',',
                  ';',
                  ')',
                }.contains(cur.text)) {
              break;
            }
            end++;
          }
          final arg = children
              .sublist(i + 1, end)
              .map((n) => n.toCanonical())
              .join();
          buf.write('${node.name}($arg)');
          i = end;
          continue;
        }
      }
      buf.write(node.toCanonical());
      i++;
    }
    return buf.toString();
  }

  String toLatex() =>
      children.isEmpty ? r'\square' : children.map((n) => n.toLatex()).join();
}

class GlyphNode extends EditNode {
  GlyphNode(this.text, {String? id}) : super(id);

  final String text;

  @override
  String toCanonical() => switch (text) {
    'π' => 'pi',
    '∞' => 'inf',
    '−' => '-',
    '×' => '*',
    '÷' => '/',
    '≤' => '<=',
    '≥' => '>=',
    '→' => '->',
    _ => text,
  };

  @override
  String toLatex() => switch (text) {
    'π' => r'\pi ',
    '∞' => r'\infty ',
    '×' => r'\cdot ',
    '÷' => r'\div ',
    '≤' => r'\le ',
    '≥' => r'\ge ',
    '→' => r'\to ',
    '±' => r'\pm ',
    _ => text,
  };
}

class OperatorNode extends EditNode {
  OperatorNode(this.name, {String? id}) : super(id);

  /// Kernel function name such as `sin`, `cos`, `ln` or `log`.
  final String name;

  @override
  String toCanonical() => name;

  @override
  String toLatex() => '\\$name ';
}

class FracNode extends EditNode {
  FracNode({MathSlot? numerator, MathSlot? denominator, String? id})
    : numerator = numerator ?? MathSlot(),
      denominator = denominator ?? MathSlot(),
      super(id);

  final MathSlot numerator;
  final MathSlot denominator;

  @override
  List<MathSlot> get slots => [numerator, denominator];

  @override
  String toCanonical() =>
      '(${numerator.toCanonical()})/(${denominator.toCanonical()})';

  @override
  String toLatex() =>
      '\\frac{${numerator.toLatex()}}{${denominator.toLatex()}}';
}

class PowerNode extends EditNode {
  PowerNode({MathSlot? exponent, String? id})
    : exponent = exponent ?? MathSlot(),
      super(id);

  final MathSlot exponent;

  @override
  List<MathSlot> get slots => [exponent];

  @override
  String toCanonical() => '^(${exponent.toCanonical()})';

  @override
  String toLatex() => '^{${exponent.toLatex()}}';
}

class RootNode extends EditNode {
  RootNode({MathSlot? radicand, this.index, String? id})
    : radicand = radicand ?? MathSlot(),
      super(id);

  final MathSlot? index;
  final MathSlot radicand;

  @override
  List<MathSlot> get slots => [?index, radicand];

  @override
  String toCanonical() {
    if (index == null) return 'sqrt(${radicand.toCanonical()})';
    return '(${radicand.toCanonical()})^(1/(${index!.toCanonical()}))';
  }

  @override
  String toLatex() {
    if (index == null) return '\\sqrt{${radicand.toLatex()}}';
    return '\\sqrt[${index!.toLatex()}]{${radicand.toLatex()}}';
  }
}

class BigOpNode extends EditNode {
  BigOpNode(
    this.op, {
    MathSlot? body,
    this.lower,
    this.upper,
    this.diffVar,
    String? id,
  }) : body = body ?? MathSlot(),
       super(id);

  /// `integral`, `sum` or `limit`.
  final String op;
  final MathSlot? lower;
  final MathSlot? upper;
  final MathSlot body;
  final MathSlot? diffVar;

  @override
  List<MathSlot> get slots => [?lower, ?upper, body, ?diffVar];

  @override
  String toCanonical() {
    if (op == 'sum') {
      // `_{k=1}` carries both the index and its first value.  The canonical
      // call needs them apart: sum(body, k, 1, n).
      final lowerText = lower?.toCanonical().trim() ?? '';
      final equals = lowerText.indexOf('=');
      final index = equals > 0 ? lowerText.substring(0, equals).trim() : 'k';
      final start = equals >= 0
          ? lowerText.substring(equals + 1).trim()
          : (lowerText.isEmpty ? '1' : lowerText);
      final end = upper?.toCanonical().trim();
      return 'sum(${body.toCanonical()}, $index, $start, '
          '${end == null || end.isEmpty ? 'n' : end})';
    }

    final v = (diffVar?.toCanonical().trim().isNotEmpty ?? false)
        ? diffVar!.toCanonical().trim()
        : 'x';
    if (op == 'integral') {
      final hasLower = lower != null && !lower!.isEmpty;
      final hasUpper = upper != null && !upper!.isEmpty;
      if (hasLower || hasUpper) {
        // A one-sided bound keeps its slot empty rather than being dropped:
        // `integral(x, x, , 1)` and `integral(x, x, 0, )` round-trip through
        // the canonical reader and still reach the engine with the bound.
        final lo = hasLower ? lower!.toCanonical() : '';
        final hi = hasUpper ? upper!.toCanonical() : '';
        return 'integral(${body.toCanonical()}, $v, $lo, $hi)';
      }
      return 'integral(${body.toCanonical()}, $v)';
    }
    final where = lower?.toCanonical().trim();
    return 'lim(${body.toCanonical()}, '
        '${where == null || where.isEmpty ? 'x->0' : where})';
  }

  @override
  String toLatex() {
    if (op == 'integral') {
      final hasBounds =
          (lower != null && !lower!.isEmpty) ||
          (upper != null && !upper!.isEmpty);
      final bounds = hasBounds
          ? '_{${lower?.toLatex() ?? ''}}^{${upper?.toLatex() ?? ''}}'
          : '';
      return '\\int$bounds ${body.toLatex()}\\,d${diffVar?.toLatex() ?? 'x'}';
    }
    if (op == 'sum') {
      return '\\sum_{${lower?.toLatex() ?? 'k=1'}}^{${upper?.toLatex() ?? 'n'}} '
          '${body.toLatex()}';
    }
    return '\\lim_{${lower?.toLatex() ?? r'x\to 0'}} ${body.toLatex()}';
  }
}
