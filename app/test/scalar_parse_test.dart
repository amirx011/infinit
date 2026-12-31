// Scalar fields accept the same spellings as the mathematics: decimals,
// fractions, pi/e and small products. A couple of pages read a point or a rate
// from these fields, so a value that parses here must be the value the form
// then sends to the engine.
import 'dart:math' as math;

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/widgets/calc_widgets.dart';

void main() {
  group('parseScalar', () {
    test('reads decimals and signed numbers', () {
      expect(parseScalar('2.5'), 2.5);
      expect(parseScalar('−3'), -3);
      expect(parseScalar(' 4 '), 4);
    });

    test('reads simple fractions', () {
      expect(parseScalar('3/4'), closeTo(0.75, 1e-12));
      expect(parseScalar('1/2'), closeTo(0.5, 1e-12));
      expect(parseScalar('-2/3'), closeTo(-2 / 3, 1e-12));
    });

    test('reads the constants pi and e', () {
      expect(parseScalar('pi'), closeTo(3.141592653589793, 1e-12));
      expect(parseScalar('π/4'), closeTo(0.7853981633974483, 1e-12));
      expect(parseScalar('e'), closeTo(2.718281828459045, 1e-12));
    });

    test('reads products, quotients and powers', () {
      expect(parseScalar('2*pi/3'), closeTo(2.0943951023931953, 1e-12));
      expect(parseScalar('(1+2)*3'), closeTo(9, 1e-12));
      expect(parseScalar('2^3'), closeTo(8, 1e-12));
    });

    test('applies unary minus outside powers', () {
      expect(parseScalar('-2^2'), closeTo(-4, 1e-12));
      expect(parseScalar('(-2)^2'), closeTo(4, 1e-12));
      expect(parseScalar('-e^(1/2)'), closeTo(-1.6487212707, 1e-12));
      expect(parseScalar('2^-2'), closeTo(0.25, 1e-12));
      expect(parseScalar('2^3^2'), closeTo(512, 1e-12));
      expect(parseScalar('2*-3'), closeTo(-6, 1e-12));
    });

    test('reads square roots inside the scalar grammar', () {
      expect(parseScalar('sqrt(2)'), closeTo(1.4142135623730951, 1e-12));
      expect(parseScalar('2*sqrt(5)'), closeTo(4.47213595499958, 1e-12));
      expect(parseScalar('sqrt(2) + 1'), closeTo(2.414213562373095, 1e-12));
      expect(parseScalar('sqrt(9/4)'), closeTo(1.5, 1e-12));
      expect(parseScalar('sqrt(-1)'), isNull);
    });

    test('reads elementary functions that the engine accepts at a point', () {
      expect(parseScalar('sin(1)'), closeTo(0.8414709848078965, 1e-12));
      expect(parseScalar('cos(pi/2)'), closeTo(0.0, 1e-12));
      expect(parseScalar('ln(e)'), closeTo(1.0, 1e-12));
      expect(parseScalar('log(e^2)'), closeTo(2.0, 1e-12));
      expect(parseScalar('abs(-3)'), 3.0);
      expect(parseScalar('exp(0)'), 1.0);
      expect(parseScalar('sin(1)+cos(1)'), closeTo(
        math.sin(1) + math.cos(1),
        1e-12,
      ));
      expect(parseScalar('ln(-1)'), isNull);
    });

    test('rejects symbolic or malformed input', () {
      expect(parseScalar('x'), isNull);
      expect(parseScalar('sqrt'), isNull);
      expect(parseScalar('sqrt 2'), isNull);
      expect(parseScalar('1/0'), isNull);
      expect(parseScalar('2+'), isNull);
      expect(parseScalar(''), isNull);
    });
  });
}
