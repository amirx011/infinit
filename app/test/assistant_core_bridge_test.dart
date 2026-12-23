import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';

void main() {
  final libraryPath = NativeEngine.instance.libraryPath;

  group('CoreBridge', () {
    late CoreBridge bridge;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test('reads an ODE trace on a worker isolate', () async {
      final result = await bridge.read({
        'version': 1,
        'backend': 'ode',
        'input': "y' = y",
      });
      expect(result['version'], 1);
      expect(result['ok'], isTrue);
      expect(result['status'], 'OK');
      expect(result['backend'], 'ode');
      expect(result['verified'], isTrue);
      expect(result['parsed_expression'], isNotEmpty);
      final ast = result['ast'] as Map<String, dynamic>;
      expect(ast['root'], isA<Map>());
      expect(ast['truncated'], isFalse);
      expect(result['raw_result'], isA<Map>());
      expect((result['steps'] as List), isNotEmpty);
      expect(bridge.spawnedWorkerCount, greaterThanOrEqualTo(1));
      expect(bridge.activeWorkerCount, greaterThanOrEqualTo(1));
    });

    test('reads a calc-kernel trace on a worker isolate', () async {
      final result = await bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': 'x^2-5x+6=0',
        'action': 'auto',
      });
      expect(result['ok'], isTrue);
      expect(result['backend'], 'calc');
      expect((result['raw_result'] as Map)['ok'], isTrue);
      expect(result['ast'], isA<Map>());
      expect(result['ast_truncated'], isFalse);
      final forms = result['equivalent_forms'] as List;
      expect(forms, contains('2'));
      expect(forms, contains('3'));
    });

    test('returns structured INVALID_INPUT for malformed requests', () async {
      final result = await bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': '1+',
      });
      expect(result['ok'], isFalse);
      expect(result['status'], 'INVALID_INPUT');
      expect(result['error_code'], isNotEmpty);
      expect(result['diagnostics'], isA<List>());
    });

    test('returns INVALID_INPUT for malformed JSON requests', () async {
      final result = await bridge.read({'version': 1, 'backend': 'nope'});
      expect(result['status'], 'INVALID_INPUT');
      expect(result['error_code'], 'bad_backend');
    });

    test('validates expressions and ODE solutions through the core', () async {
      final ok = await bridge.validate({
        'version': 1,
        'kind': 'expression',
        'input': 'sin(x)^2 + cos(x)^2',
        'candidate': '1',
      });
      expect(ok['status'], 'VERIFIED');
      expect(ok['ok'], isTrue);

      final mismatch = await bridge.validate({
        'version': 1,
        'kind': 'expression',
        'input': 'x^2',
        'candidate': 'x^3',
      });
      expect(mismatch['status'], 'MISMATCH');
      expect(mismatch['ok'], isFalse);

      final ode = await bridge.validate({
        'version': 1,
        'kind': 'ode',
        'input': "y' = y",
        'candidate': 'y = 3*exp(x)',
      });
      expect(ode['status'], 'VERIFIED');
      final levels = ode['levels'] as Map<String, dynamic>;
      expect((levels['ode'] as Map)['ok'], isTrue);
    });

    test('rejects a pre-cancelled token', () async {
      final token = bridge.createCancelToken();
      token.cancel();
      await expectLater(
        bridge.read({
          'version': 1,
          'backend': 'calc',
          'expression': '1+1',
        }, cancelToken: token),
        throwsA(isA<CoreCancelledException>()),
      );
      expect(token.isCancelled, isTrue);
      token.dispose();
      expect(token.isDisposed, isTrue);
    });

    test('cancels a queued request through the cancel token', () async {
      final token = bridge.createCancelToken();
      final future = bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': '1+1',
      }, cancelToken: token);
      token.cancel();
      await expectLater(future, throwsA(isA<CoreCancelledException>()));
      token.dispose();
    });

    test(
      'disposing the Dart token early keeps the job reference alive',
      () async {
        final token = bridge.createCancelToken();
        final future = bridge.read({
          'version': 1,
          'backend': 'ode',
          'input': "y' = y",
        }, cancelToken: token);
        token.dispose();
        final result = await future;
        expect(result['ok'], isTrue);
        expect(result['verified'], isTrue);
      },
    );

    test('times out one request without blocking the next one', () async {
      await expectLater(
        bridge.read({
          'version': 1,
          'backend': 'calc',
          'expression': '1+1',
        }, timeout: const Duration(microseconds: 1)),
        throwsA(isA<CoreTimeoutException>()),
      );
      final next = await bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': '2+2',
      });
      expect(next['ok'], isTrue);
    });

    test('discards a late timed-out result by request id', () async {
      // Warm a worker so the next call is dispatched before its timeout fires.
      final warm = await bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': '1+1',
      });
      expect(warm['ok'], isTrue);
      await expectLater(
        bridge.read({
          'version': 1,
          'backend': 'ode',
          'input': "y' = y",
        }, timeout: const Duration(microseconds: 1)),
        throwsA(isA<CoreTimeoutException>()),
      );
      final next = await bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': '7*6',
      });
      expect(next['ok'], isTrue);
      expect((next['raw_result'] as Map)['result_expr'], '42');
      final after = await bridge.read({
        'version': 1,
        'backend': 'calc',
        'expression': '2+2',
      });
      expect((after['raw_result'] as Map)['result_expr'], '4');
    });

    test(
      'cancelled validation rejects instead of becoming a mismatch',
      () async {
        final token = bridge.createCancelToken();
        token.cancel();
        await expectLater(
          bridge.validate({
            'version': 1,
            'kind': 'expression',
            'input': 'x+x',
            'candidate': '2*x',
          }, cancelToken: token),
          throwsA(isA<CoreCancelledException>()),
        );
        token.dispose();
      },
    );

    test('releases native results across repeated calls', () async {
      for (var i = 0; i < 8; i++) {
        final result = await bridge.read({
          'version': 1,
          'backend': 'calc',
          'expression': '${i + 1}+1',
        });
        expect(result['ok'], isTrue);
      }
      final validated = await bridge.validate({
        'version': 1,
        'kind': 'expression',
        'input': 'x+x',
        'candidate': '2*x',
      });
      expect(validated['status'], 'VERIFIED');
    });

    test('rejects calls after dispose', () async {
      await bridge.dispose();
      await expectLater(
        bridge.read({'version': 1, 'backend': 'calc', 'expression': '1+1'}),
        throwsA(isA<CoreBridgeUnavailable>()),
      );
      expect(
        () => bridge.createCancelToken(),
        throwsA(isA<CoreBridgeUnavailable>()),
      );
    });
  });

  group('CoreBridge concurrency', () {
    test('caps worker isolates at maxConcurrentWorkers', () async {
      final bridge = CoreBridge(
        libraryPath: libraryPath,
        maxConcurrentWorkers: 1,
      );
      try {
        final futures = [
          for (var i = 0; i < 4; i++)
            bridge.read({
              'version': 1,
              'backend': 'calc',
              'expression': '${i + 1}+1',
            }),
        ];
        final results = await Future.wait(futures);
        for (final result in results) {
          expect(result['ok'], isTrue);
        }
        expect(bridge.spawnedWorkerCount, 1);
        expect(bridge.maxObservedConcurrency, lessThanOrEqualTo(1));
        expect(bridge.activeWorkerCount, 1);
      } finally {
        await bridge.dispose();
      }
    });

    test('can use the configured number of workers in parallel', () async {
      final bridge = CoreBridge(
        libraryPath: libraryPath,
        maxConcurrentWorkers: 2,
      );
      try {
        final results = await Future.wait([
          bridge.read({'version': 1, 'backend': 'ode', 'input': "y' = y"}),
          bridge.read({
            'version': 1,
            'backend': 'calc',
            'expression': 'x^2-5x+6=0',
          }),
          bridge.validate({
            'version': 1,
            'kind': 'expression',
            'input': 'x+x',
            'candidate': '2*x',
          }),
        ]);
        expect(results.every((r) => r['ok'] == true), isTrue);
        expect(bridge.spawnedWorkerCount, lessThanOrEqualTo(2));
        expect(bridge.maxObservedConcurrency, lessThanOrEqualTo(2));
      } finally {
        await bridge.dispose();
      }
    });
  });
}
