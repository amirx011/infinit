import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';
import 'package:infinit/src/features/assistant/reader/core_reader.dart';

void main() {
  final libraryPath = NativeEngine.instance.libraryPath;

  group('CoreReader and normalizer', () {
    late CoreBridge bridge;
    late CoreReader reader;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
      reader = CoreReader(bridge: bridge);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test(
      'keeps ODE raw, canonical, simplified and equivalent forms apart',
      () async {
        final result = await reader.readOde("y' = y");
        expect(result.ok, isTrue);
        expect(result.kind, CoreResultKind.expression);
        expect(result.status, 'OK');
        expect(result.verified, isTrue);
        expect(result.rawText, contains('y'));
        expect(result.canonical, contains('exp(x)'));
        expect(result.simplified, contains('ln'));
        expect(result.rawText, isNot(result.canonical));
        expect(result.equivalentForms, contains(result.canonical));
        expect(result.equivalentForms, contains(result.simplified));
        expect(result.numerical.hasNumeric, isFalse);
        expect(result.method, isNotEmpty);
        expect(result.steps, isNotEmpty);
        expect(result.ast, isNotNull);
        expect(result.ast!['root'], isA<Map>());
      },
    );

    test(
      'normalizes solution sets without treating them as expressions',
      () async {
        final result = await reader.readExpression(
          'x^2-5x+6=0',
          action: 'auto',
        );
        expect(result.ok, isTrue);
        expect(result.kind, CoreResultKind.solutionSet);
        expect(result.isExpressionLike, isFalse);
        expect(result.solutionSet.plain, ['2', '3']);
        expect(result.solutionSet.canonical, '{2, 3}');
        expect(result.canonical, '{2, 3}');
        expect(result.rawText, contains(r'\{2,\ 3\}'));
        expect(result.rawText, isNot(result.canonical));
        expect(result.numerical.values, [2, 3]);
        expect(result.equivalentForms, contains('2'));
        expect(result.equivalentForms, contains('3'));
      },
    );

    test('supports intervals, numerical forms and invalid input', () async {
      final interval = await reader.readExpression('x^2 < 4');
      expect(interval.ok, isTrue);
      expect(interval.kind, CoreResultKind.intervalSet);
      expect(interval.canonical, '(-2,2)');
      expect(interval.solutionSet.isEmpty, isTrue);

      final fraction = await reader.readExpression('1/3');
      expect(fraction.kind, CoreResultKind.expression);
      expect(fraction.canonical, '1/3');
      expect(fraction.numerical.hasNumeric, isTrue);
      expect(fraction.numerical.value, closeTo(1 / 3, 1e-12));

      final invalid = await reader.readExpression('1+');
      expect(invalid.ok, isFalse);
      expect(invalid.kind, CoreResultKind.error);
      expect(invalid.status, 'INVALID_INPUT');
      expect(invalid.errorCode, isNotEmpty);
      expect(invalid.diagnostics, isNotEmpty);
    });

    test('recognizes parametric answers from the core', () async {
      final result = await reader.readOde("y = 2*x*y' + (y')^2");
      expect(result.ok, isTrue);
      expect(result.typeId, 'lagrange');
      expect(result.kind, CoreResultKind.parametric);
      expect(result.parametric.x, contains('p'));
      expect(result.parametric.y, contains('p'));
      expect(result.canonical, contains('x(p) ='));
      expect(result.canonical, contains('y(p) ='));
    });

    test('preserves synthetic piecewise branches and domain assumptions', () {
      final result = CoreResultNormalizer.normalize({
        'version': 1,
        'ok': true,
        'status': 'OK',
        'backend': 'ode',
        'input': "y' = f(x)",
        'verified': true,
        'canonical_result': 'x^2',
        'simplified_result': 'x^2',
        'equivalent_forms': ['x^2'],
        'numerical': {'has_numeric': false, 'value': null, 'values': []},
        'raw_result': {
          'piecewise': [
            {'expr': 'x^2', 'condition': 'x >= 0'},
            {'expr': '-x^2', 'condition': 'x < 0'},
          ],
          'assumptions': ['x real'],
        },
        'assumptions': ['x real'],
        'domain': {
          'assumptions': ['x real'],
          'warnings': ['piecewise boundary at 0'],
        },
      });
      expect(result.kind, CoreResultKind.piecewise);
      expect(result.piecewiseBranches, ['x^2 if x >= 0', '-x^2 if x < 0']);
      expect(result.domain.assumptions, contains('x real'));
      expect(result.domain.warnings, contains('piecewise boundary at 0'));
    });

    test('surfaces raw core warnings and assumptions', () {
      final result = CoreResultNormalizer.normalize({
        'version': 1,
        'ok': true,
        'status': 'OK',
        'backend': 'ode',
        'input': "y' = y",
        'canonical_result': 'C*exp(x)',
        'simplified_result': 'ln(abs(y)) - x',
        'raw_result': {
          'assumptions': ['y != 0'],
          'warnings': ['lost solution y = 0'],
        },
        'assumptions': ['y != 0'],
        'warnings': ['lost solution y = 0'],
      });
      expect(result.domain.assumptions, ['y != 0']);
      expect(result.domain.warnings, ['lost solution y = 0']);
    });
  });
}
