import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/editor/edit_tree.dart';
import 'package:infinit/src/shared/editor/latex_to_edit_tree.dart';
import 'package:infinit/src/shared/editor/math_editor_controller.dart';

void main() {
  group('MathEditorController', () {
    test('typing "/" wraps the preceding term into a fraction', () {
      final c = MathEditorController();
      for (final ch in ['x', '+', '1', '/', '2']) {
        c.insertText(ch);
      }
      expect(c.canonicalText, 'x+(1)/(2)');
      expect(c.latexText, r'x+\frac{1}{2}');
    });

    test('auto-commands convert sqrt, sin and pi', () {
      final c = MathEditorController();
      for (final ch in 'sqrt'.split('')) {
        c.insertText(ch);
      }
      c.insertText('x');
      expect(c.canonicalText, 'sqrt(x)');
      expect(c.latexText, r'\sqrt{x}');

      c.clear();
      for (final ch in 'sin'.split('')) {
        c.insertText(ch);
      }
      expect(c.root.children.single, isA<OperatorNode>());

      c.clear();
      for (final ch in 'pi'.split('')) {
        c.insertText(ch);
      }
      expect(c.root.children.single, isA<GlyphNode>());
      expect(c.canonicalText, 'pi');
    });

    test('power and big-operator shortcuts create structured nodes', () {
      final c = MathEditorController();
      c.insertText('x');
      c.insertText('^');
      c.insertText('2');
      expect(c.canonicalText, 'x^(2)');

      c.clear();
      c.insertBigOp('sum');
      c.insertText('k');
      expect(c.root.children.single, isA<BigOpNode>());
      expect(c.canonicalText, contains('sum(k, k, 1, n)'));
    });

    test('backspace at the start of a denominator unwraps the fraction', () {
      final c = MathEditorController();
      c.insertText('x');
      c.insertText('/');
      c.backspace();
      expect(c.root.children.length, 1);
      expect(c.canonicalText, 'x');
    });

    test('loadFromLatex replaces the tree and parks the caret at the end', () {
      final c = MathEditorController();
      c.loadFromLatex(r'\frac{1}{2}');
      expect(c.canonicalText, '(1)/(2)');
      expect(c.cursor.slot, same(c.root));
      expect(c.cursor.index, c.root.children.length);
    });
  });

  group('LaTeX -> EditTree round-trip', () {
    test('parses nested fractions and roots from scanner LaTeX', () {
      final slot = parseLatexToSlot(r'\frac{\sqrt{x^2+1}}{2\pi}');
      expect(slot.toCanonical(), '(sqrt(x^(2)+1))/(2pi)');
    });

    test('parses a definite integral with bounds and differential', () {
      final slot = parseLatexToSlot(r'\int_{0}^{1} x^2 \,dx');
      expect(slot.toCanonical(), 'integral(x^(2), x, 0, 1)');
    });

    test('parses a sum with its index and bounds', () {
      final slot = parseLatexToSlot(r'\sum_{k=1}^{n} k');
      expect(slot.toCanonical(), 'sum(k, k, 1, n)');
    });

    test('parses limit and trig operators cleanly', () {
      final slot = parseLatexToSlot(r'\lim_{x\to 0} \frac{\sin x}{x}');
      expect(slot.children.first, isA<BigOpNode>());
      expect(slot.toCanonical(), contains('lim('));
      expect(slot.toCanonical(), contains('sin(x)'));
    });

    test('keeps an indexed root and its LaTeX form', () {
      final slot = parseLatexToSlot(r'\sqrt[3]{x+1}');
      expect(slot.toCanonical(), '(x+1)^(1/(3))');
      expect(slot.toLatex(), contains(r'\sqrt[3]'));
    });

    test('reads canonical powers back into an exponent slot', () {
      final slot = parseLatexToSlot('x^(2)');
      expect(slot.toCanonical(), 'x^(2)');
      expect(slot.toLatex(), r'x^{2}');
    });
  });

  test('operator followed by variable wraps argument cleanly', () {
    final c = MathEditorController();
    for (final ch in 'sinx'.split('')) {
      c.insertText(ch);
    }
    expect(c.canonicalText, 'sin(x)');
  });

  test('typing h after sin upgrades to sinh', () {
    final c = MathEditorController();
    for (final ch in 'sinh'.split('')) {
      c.insertText(ch);
    }
    expect(c.root.children.single, isA<OperatorNode>());
    expect((c.root.children.single as OperatorNode).name, 'sinh');
  });

  test('canonical fraction and integral convert to 2D nodes', () {
    final fracSlot = parseCanonicalToSlot('1/2');
    expect(fracSlot.children.single, isA<FracNode>());

    final intSlot = parseCanonicalToSlot('integral(x^2, x, 0, 1)');
    expect(intSlot.children.single, isA<BigOpNode>());
  });

  test('canonical division keeps left-to-right precedence', () {
    // `1/2*x` is (1/2)*x; loading it must not turn it into 1/(2*x).
    expect(parseCanonicalToSlot('1/2*x').toCanonical(), '(1)/(2)*x');
    // A top-level sum is not a single fraction.
    expect(parseCanonicalToSlot('x/2 + 1').toCanonical(), 'x/2+1');
  });

  test('canonical fractions keep a parenthesised denominator together', () {
    // Canonical fractions print `(num)/(den)`.  Stripping the denominator's
    // outer parentheses must not expose the `*` inside it as a top-level
    // factor: `1/(2*x)` is a single fraction, not (1/2)*x.
    expect(parseCanonicalToSlot('1/(2*x)').toCanonical(), '(1)/(2*x)');
    expect(parseCanonicalToSlot('1/(2*x+1)').toCanonical(), '(1)/(2*x+1)');
  });

  test('compound big-operator expressions do not swallow trailing terms', () {
    final slot = parseCanonicalToSlot('integral(x^2, x, 0, 1) + (2)');
    expect(slot.children.whereType<BigOpNode>(), isEmpty);
    expect(slot.toCanonical(), endsWith('+(2)'));
  });

  test('sum and limit bodies keep parenthesised groups together', () {
    final sum = parseLatexToSlot(r'\sum_{k=1}^{n} (k+1)^2');
    expect(sum.children.single, isA<BigOpNode>());
    expect(sum.toCanonical(), 'sum((k+1)^(2), k, 1, n)');

    final lim = parseLatexToSlot(r'\lim_{x\to 0} (1+x)^{1/x}');
    expect(lim.children.single, isA<BigOpNode>());
    expect(lim.toCanonical(), 'lim((1+x)^(1/x), x->0)');
  });

  test('one-sided integral bounds survive canonical round-trips', () {
    final upper = parseLatexToSlot(r'\int^{1} x \,dx');
    expect(upper.toCanonical(), 'integral(x, x, , 1)');
    final upperRound = parseCanonicalToSlot('integral(x, x, , 1)');
    expect(upperRound.children.single, isA<BigOpNode>());
    expect(upperRound.toCanonical(), 'integral(x, x, , 1)');

    final lower = parseLatexToSlot(r'\int_{0} x \,dx');
    expect(lower.toCanonical(), 'integral(x, x, 0, )');
    final lowerRound = parseCanonicalToSlot('integral(x, x, 0, )');
    expect(lowerRound.children.single, isA<BigOpNode>());
    expect(lowerRound.toCanonical(), 'integral(x, x, 0, )');
  });
}
