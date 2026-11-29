// The recognizer returns whole expressions, but the scan screens were built
// around the older per-symbol reading model. These tests pin the adapter that
// bridges the two: the best candidate becomes the reading, the rest become
// alternatives, and an empty response stays a failed scan instead of a crash.
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/recognizer/adapt.dart';
import 'package:infinit/src/recognizer_engine.dart';

void main() {
  RecognizerCandidate candidate({
    String latex = '',
    String expression = '',
    double score = 0.9,
    bool parses = true,
  }) => RecognizerCandidate(
    latex: latex,
    expression: expression,
    score: score,
    parses: parses,
  );

  test('the best candidate becomes the reading', () {
    final result = scanResultFromRecognizer(
      RecognizerResult(
        candidates: [
          candidate(latex: r'\frac{x}{2}', expression: '(x)/(2)'),
          candidate(latex: r'x^{2}', expression: 'x^2', score: 0.7),
        ],
        timing: const {'encode_ms': 120, 'decode_ms': 280},
      ),
      width: 640,
      height: 320,
    );

    expect(result.expression, '(x)/(2)');
    expect(result.latex, r'\frac{x}{2}');
    expect(result.status, 'ok');
    expect(result.parseValid, isTrue);
    expect(result.confidence, 0.9);
    expect(result.width, 640);
    expect(result.timing['decode_ms'], 280);
    expect(result.alternatives, hasLength(1));
    expect(result.alternatives.single.expression, 'x^2');
    expect(result.alternatives.single.latex, r'x^{2}');
  });

  test('a reading the core cannot parse is kept as partial', () {
    final result = scanResultFromRecognizer(
      RecognizerResult(
        candidates: [
          candidate(latex: r'\frac{x}{', expression: 'x/', parses: false),
        ],
        timing: const {},
      ),
      width: 10,
      height: 10,
    );

    expect(result.status, 'partial');
    expect(result.parseValid, isFalse);
    // The text is not dropped: the review screen offers it for editing.
    expect(result.expression, 'x/');
  });

  test('raw LaTeX is shown when conversion failed', () {
    final result = scanResultFromRecognizer(
      RecognizerResult(
        candidates: [candidate(latex: r'\aleph', expression: '')],
        timing: const {},
      ),
      width: 10,
      height: 10,
    );

    expect(result.expression, r'\aleph');
  });

  test('an empty response is a failed scan, not an exception', () {
    final result = scanResultFromRecognizer(
      const RecognizerResult(candidates: [], timing: {}),
      width: 10,
      height: 10,
    );

    expect(result.status, 'failed');
    expect(result.expression, isEmpty);
    expect(result.alternatives, isEmpty);
    expect(result.parseValid, isFalse);
  });
}
