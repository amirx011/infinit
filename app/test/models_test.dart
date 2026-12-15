// The engine reports `exp(x)` but the UI reads `e^x`.  Rewriting the spelling
// must not change the expression: `exp(x)^2` is (e^x)^2, not e^(x^2).
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/models/models.dart';

void main() {
  group('withoutExp', () {
    test('rewrites a plain call', () {
      expect(withoutExp('exp(x)'), 'e^x');
      expect(withoutExp('2*exp(-1/2*t)'), '2*e^(-1/2*t)');
    });

    test('parenthesises a rewritten term that is raised to a power', () {
      expect(withoutExp('exp(x)^2'), '(e^x)^2');
      expect(withoutExp('exp(x) ^ 2'), '(e^x) ^ 2');
    });

    test('leaves a following multiplication alone', () {
      expect(withoutExp('exp(x)*x'), 'e^x*x');
    });

    test('does not rewrite the tail of a longer identifier', () {
      expect(withoutExp('myexp(x)'), 'myexp(x)');
    });
  });

  test('ExView keeps the disambiguated plain spelling', () {
    final view = ExView.fromJson({
      'plain': 'exp(x)^2',
      'pretty': 'exp(x)^2',
      'latex': 'e^{2x}',
    });
    expect(view?.plain, '(e^x)^2');
    expect(view?.pretty, '(e^x)^2');
  });

  test('an all-empty ExView is no math at all', () {
    expect(
      ExView.fromJson({'plain': '', 'pretty': '', 'latex': ''}),
      isNull,
    );
    expect(ExView.fromJson(''), isNull);
  });
}
