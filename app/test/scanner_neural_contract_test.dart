// The neural reader shares the output contract with the template reader, but
// adds a document kind and its fields to each alternative.  These tests pin the
// JSON -> object direction and the copy that picking an alternative performs,
// without touching FFI or the model.
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/scanner_engine.dart';

Map<String, dynamic> neuralJson() => {
  'ok': true,
  'status': 'ok',
  'expression': 'sum(1/(n^2), n=1, inf)',
  'latex': r'\sum _ { n = 1 } ^ { \infty } \frac { 1 } { n ^ { 2 } }',
  'kind': 'sum',
  'parts': {'term': '1/(n^2)', 'index': 'n', 'start': '1', 'end': 'inf'},
  'confidence': 0.97,
  'engine': 'onnx',
  'parse_valid': true,
  'lines': ['sum(1/(n^2), n=1, inf)'],
  'warnings': [],
  'alternatives': [
    {
      'expression': 'integral(x^2, x, 0, 1)',
      'latex': r'\int _ { 0 } ^ { 1 } x ^ { 2 } d x',
      'cost': 0.2,
      'valid': true,
      'kind': 'integral',
      'parts': {
        'integrand': 'x^2',
        'variable': 'x',
        'lower': '0',
        'upper': '1',
      },
    },
    {
      'expression': '',
      'latex': r'\bigoplus _ { x \to 0 } x',
      'cost': 0.3,
      'valid': false,
      'error': r'unsupported: \to',
    },
  ],
};

void main() {
  test('neural JSON keeps kind, parts and engine', () {
    final result = ScanResult.fromJson(neuralJson());
    expect(result.kind, 'sum');
    expect(result.parts['term'], '1/(n^2)');
    expect(result.engine, 'onnx');
    expect(result.status, 'ok');
    expect(result.alternatives, hasLength(2));

    final integral = result.alternatives.first;
    expect(integral.kind, 'integral');
    expect(integral.valid, isTrue);
    expect(integral.parts['integrand'], 'x^2');
    expect(integral.parts['upper'], '1');

    final invalid = result.alternatives.last;
    expect(invalid.expression, isEmpty);
    expect(invalid.valid, isFalse);
    expect(invalid.latex, isNotEmpty);
    expect(invalid.kind, isEmpty);
  });

  test('picking an alternative carries its kind and fields', () {
    final result = ScanResult.fromJson(neuralJson());
    final picked = result.alternatives.first;
    final updated = result.copyWith(
      expression: picked.expression,
      latex: picked.latex,
      kind: picked.kind,
      parts: picked.parts,
    );
    expect(updated.expression, 'integral(x^2, x, 0, 1)');
    expect(updated.kind, 'integral');
    expect(updated.parts['integrand'], 'x^2');
    // The image-side data the correction screen needs is unchanged.
    expect(updated.width, result.width);
    expect(updated.height, result.height);
    expect(updated.session, result.session);
    expect(updated.engine, 'onnx');
  });

  test('a legacy alternative without kind parses as before', () {
    final reading = ScanReading.fromJson({
      'infinit': 'x+1=2(x-3)',
      'latex': r'x + 1 = 2 (x - 3)',
      'cost': 0.1,
      'valid': true,
    });
    expect(reading.expression, 'x+1=2(x-3)');
    expect(reading.kind, isEmpty);
    expect(reading.parts, isEmpty);
  });
}
