import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';
import 'package:infinit/src/features/assistant/reader/core_reader.dart';
import 'package:infinit/src/features/assistant/verification/verification_engine.dart';

void main() {
  final libraryPath = NativeEngine.instance.libraryPath;

  group('VerificationEngine expressions', () {
    late CoreBridge bridge;
    late VerificationEngine engine;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
      engine = VerificationEngine(bridge: bridge);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test(
      'verifies equivalent forms through structural/symbolic/numerical levels',
      () async {
        final expansion = await engine.verifyExpression(
          input: '(x+1)^2',
          candidate: 'x^2+2*x+1',
        );
        expect(expansion.status, VerificationStatus.verified);
        expect(expansion.isVerified, isTrue);
        expect(
          expansion.levels.keys,
          containsAll(['structural', 'symbolic', 'numerical']),
        );

        final trig = await engine.verifyExpression(
          input: 'sin(x)^2 + cos(x)^2',
          candidate: '1',
        );
        expect(trig.status, VerificationStatus.verified);
        expect(trig.symbolicOk, isTrue);
      },
    );

    test('rejects intentional sign and constant LLM errors', () async {
      final sign = await engine.verifyExpression(
        input: 'x+1',
        candidate: 'x-1',
      );
      expect(sign.status, VerificationStatus.mismatch);
      expect(sign.isVerified, isFalse);

      final constant = await engine.verifyExpression(
        input: '2*(x+1)',
        candidate: '2*x+1',
      );
      expect(constant.status, VerificationStatus.mismatch);
    });

    test(
      'respects domain restrictions and singularities in sampling',
      () async {
        final badDomain = await engine.verifyExpression(
          input: 'ln(x^2)',
          candidate: '2*ln(x)',
          domain: [-2, 2],
        );
        expect(badDomain.status, VerificationStatus.mismatch);

        final goodDomain = await engine.verifyExpression(
          input: 'ln(x^2)',
          candidate: '2*ln(abs(x))',
          domain: [-2, -1],
        );
        expect(goodDomain.status, VerificationStatus.verified);
        expect(goodDomain.numericalOk, isTrue);
      },
    );

    test(
      'returns INVALID_INPUT for malformed inputs and incomplete requests',
      () async {
        final missing = await engine.verifyExpression(
          input: '',
          candidate: 'x',
        );
        expect(missing.status, VerificationStatus.invalidInput);

        final badCandidate = await engine.verifyExpression(
          input: 'x',
          candidate: '(',
        );
        expect(badCandidate.status, VerificationStatus.invalidInput);

        final badDomain = await engine.verifyExpression(
          input: 'x',
          candidate: 'x',
          domain: [2, 1],
        );
        expect(badDomain.status, VerificationStatus.invalidInput);
      },
    );

    test('surfaces core errors without turning them into mismatches', () async {
      final result = await engine.verifyExpression(
        input: 'x',
        candidate: 'x',
        expected: '1+',
      );
      expect(result.status, VerificationStatus.coreError);
      expect(result.errorCode, isNotEmpty);
    });

    test('maps cancellation to CORE_ERROR/cancelled, never MISMATCH', () async {
      final token = bridge.createCancelToken();
      token.cancel();
      final result = await engine.verifyExpression(
        input: 'x+x',
        candidate: '2*x',
        cancelToken: token,
      );
      expect(result.status, VerificationStatus.coreError);
      expect(result.errorCode, 'cancelled');
      expect(result.status, isNot(VerificationStatus.mismatch));
      token.dispose();
    });
  });

  group('VerificationEngine ODE checks', () {
    late CoreBridge bridge;
    late VerificationEngine engine;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
      engine = VerificationEngine(bridge: bridge);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test(
      'verifies an ODE solution with and without initial conditions',
      () async {
        final family = await engine.verifyOde(
          equation: "y' = y",
          candidate: 'y = 3*exp(x)',
        );
        expect(family.status, VerificationStatus.verified);
        expect(family.level('ode')?.ok, isTrue);

        final withInitial = await engine.verifyOde(
          equation: "y' = y",
          candidate: 'y = C*exp(x)',
          initialConditions: [
            {'x': 0, 'y': 3},
          ],
        );
        expect(withInitial.status, VerificationStatus.verified);

        final wrongInitial = await engine.verifyOde(
          equation: "y' = y",
          candidate: 'y = 3*exp(x)',
          initialConditions: [
            {'x': 0, 'y': 5},
          ],
        );
        expect(wrongInitial.status, VerificationStatus.mismatch);
      },
    );

    test('checks boundary conditions and domain restrictions', () async {
      final boundary = await engine.verifyOde(
        equation: "y'' + y = 0",
        candidate: 'y = sin(x)',
        initialConditions: [
          {'x': 0, 'y': 0},
        ],
        boundaryConditions: [
          {'x': 'pi/2', 'y': 1},
        ],
      );
      expect(boundary.status, VerificationStatus.verified);

      final wrongBoundary = await engine.verifyOde(
        equation: "y' = y",
        candidate: 'y = 3*exp(x)',
        boundaryConditions: [
          {'x': 0, 'y': 3},
          {'x': 1, 'y': 3},
        ],
      );
      expect(wrongBoundary.status, VerificationStatus.mismatch);

      final singularDomain = await engine.verifyOde(
        equation: "y' = 1/x",
        candidate: 'y = ln(abs(x)) + C',
        domain: [0, 2],
      );
      expect(singularDomain.status, VerificationStatus.mismatch);

      final safeDomain = await engine.verifyOde(
        equation: "y' = 1/x",
        candidate: 'y = ln(abs(x)) + C',
        domain: [1, 2],
      );
      expect(safeDomain.status, VerificationStatus.verified);
    });

    test(
      'accepts equivalent arbitrary-constant forms and rejects wrong ones',
      () async {
        for (final candidate in [
          'y = C_1*exp(x)',
          'y = -C*exp(x)',
          'y = 2*C*exp(x)',
        ]) {
          final result = await engine.verifyOde(
            equation: "y' = y",
            candidate: candidate,
            expected: 'y = C*exp(x)',
          );
          expect(
            result.status,
            VerificationStatus.verified,
            reason: 'candidate $candidate should be equivalent',
          );
        }

        final wrong = await engine.verifyOde(
          equation: "y' = y",
          candidate: 'y = C*exp(x)',
          expected: 'y = C*x*exp(x)',
        );
        expect(wrong.status, VerificationStatus.mismatch);
      },
    );

    test('rejects a sign error in the ODE equation', () async {
      final wrong = await engine.verifyOde(
        equation: "y' = -y",
        candidate: 'y = exp(x)',
      );
      expect(wrong.status, VerificationStatus.mismatch);
    });

    test('verifies a candidate against an existing core read', () async {
      final reader = CoreReader(bridge: bridge);
      final read = await reader.readExpression('x+x');
      final result = await engine.verifyReadResult(read, candidate: '2*x');
      expect(result.status, VerificationStatus.verified);

      final odeRead = await reader.readOde("y' = y");
      final odeResult = await engine.verifyReadResult(
        odeRead,
        candidate: 'y = 4*exp(x)',
      );
      expect(odeResult.status, VerificationStatus.verified);
    });
  });
}
