import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:isolate';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';
import 'package:infinit/src/features/assistant/core/core_native_api.dart';
import 'package:infinit/src/features/assistant/core/core_worker_pool.dart';

Future<void> _fakePoolWorker(Map<String, dynamic> args) async {
  final mainPort = args['mainPort'] as SendPort;
  final mode = args['libraryPath'] as String;
  final workerId = args['workerId'] as int;
  if (mode == 'fail-second' && workerId == 2) {
    await Future<void>.delayed(const Duration(milliseconds: 10));
    mainPort.send({'type': 'spawn_error', 'error': 'booting worker failed'});
    return;
  }
  final commands = ReceivePort();
  mainPort.send({'type': 'ready', 'port': commands.sendPort});
  var closed = false;
  var firstJob = true;
  commands.listen((message) {
    if (closed || message is! Map) return;
    if (message['type'] == 'shutdown') {
      if (mode == 'stuck-dispose') return;
      closed = true;
      commands.close();
      return;
    }
    if (mode == 'stuck-dispose') return;
    final id = message['id'];
    if (id is! int) return;
    final request = message['request'] as String? ?? '';
    void respond() {
      if (closed) return;
      mainPort.send({
        'type': 'result',
        'id': id,
        'ok': true,
        'payload': jsonEncode({'status': 'OK'}),
      });
    }

    if (mode == 'late-timeout') {
      if (request.contains('"warm":true')) {
        respond();
      } else {
        Timer(const Duration(milliseconds: 200), respond);
      }
    } else if (mode == 'fail-second' && workerId == 1 && firstJob) {
      firstJob = false;
      Timer(const Duration(milliseconds: 120), respond);
    } else {
      respond();
    }
  });
}

class _RecordingTokenApi extends CoreNativeTokenApi {
  _RecordingTokenApi(super.library);

  final List<Pointer<Void>> created = [];
  final List<Pointer<Void>> retained = [];
  final List<Pointer<Void>> released = [];
  final List<Pointer<Void>> cancelled = [];

  @override
  Pointer<Void> create() {
    final pointer = super.create();
    created.add(pointer);
    return pointer;
  }

  @override
  void retain(Pointer<Void> pointer) {
    retained.add(pointer);
    super.retain(pointer);
  }

  @override
  void release(Pointer<Void> pointer) {
    released.add(pointer);
    super.release(pointer);
  }

  @override
  void cancel(Pointer<Void> pointer) {
    cancelled.add(pointer);
    super.cancel(pointer);
  }
}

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

  group('CoreWorkerPool lifecycle', () {
    test(
      'bounds dispose, preserves queued jobs, and retains timed-out tokens',
      () async {
        final api = _RecordingTokenApi(DynamicLibrary.open(libraryPath));
        CoreCancelToken createToken() {
          final pointer = api.create();
          if (pointer == nullptr) {
            throw StateError('could not create cancellation token');
          }
          return createCoreCancelToken(
            pointer: pointer,
            retainNative: api.retain,
            releaseNative: api.release,
            cancelNative: api.cancel,
            isCancelledNative: api.isCancelled,
            finalizer: api.finalizer,
          );
        }

        final stuckPool = CoreWorkerPool(
          libraryPath: 'stuck-dispose',
          maxConcurrentWorkers: 1,
          defaultTimeout: const Duration(seconds: 5),
          shutdownTimeout: const Duration(milliseconds: 50),
          native: api,
          createToken: createToken,
          workerEntry: _fakePoolWorker,
        );
        final stuckFuture = stuckPool.submit('read', const {'x': 1});
        final stuckExpect = expectLater(
          stuckFuture,
          throwsA(isA<CoreBridgeUnavailable>()),
        );
        await Future<void>.delayed(const Duration(milliseconds: 100));
        expect(stuckPool.activeWorkerCount, 1);
        final watch = Stopwatch()..start();
        await stuckPool.dispose().timeout(const Duration(seconds: 2));
        watch.stop();
        expect(watch.elapsed, lessThan(const Duration(seconds: 1)));
        expect(stuckPool.isDisposed, isTrue);
        expect(stuckPool.activeWorkerCount, 0);
        await stuckExpect;

        final failPool = CoreWorkerPool(
          libraryPath: 'fail-second',
          maxConcurrentWorkers: 2,
          defaultTimeout: const Duration(seconds: 5),
          shutdownTimeout: const Duration(milliseconds: 100),
          native: api,
          createToken: createToken,
          workerEntry: _fakePoolWorker,
        );
        try {
          final results = await Future.wait([
            failPool.submit('read', const {'job': 1}),
            failPool.submit('read', const {'job': 2}),
            failPool.submit('read', const {'job': 3}),
          ]).timeout(const Duration(seconds: 2));
          for (final result in results) {
            expect(result['status'], 'OK');
          }
          expect(failPool.spawnedWorkerCount, greaterThanOrEqualTo(3));
        } finally {
          await failPool.dispose();
        }

        final timeoutPool = CoreWorkerPool(
          libraryPath: 'late-timeout',
          maxConcurrentWorkers: 1,
          defaultTimeout: const Duration(seconds: 5),
          shutdownTimeout: const Duration(milliseconds: 100),
          native: api,
          createToken: createToken,
          workerEntry: _fakePoolWorker,
        );
        try {
          final warm = await timeoutPool
              .submit('read', const {'warm': true})
              .timeout(const Duration(seconds: 2));
          expect(warm['status'], 'OK');
          api.retained.clear();
          api.released.clear();
          final createdBefore = api.created.length;
          final timedOut = timeoutPool.submit(
            'read',
            const {'job': 'late'},
            timeout: const Duration(milliseconds: 50),
          );
          await expectLater(
            timedOut,
            throwsA(isA<CoreTimeoutException>()),
          );
          final pointer = api.created[createdBefore];
          expect(
            api.retained.where((item) => item.address == pointer.address),
            hasLength(1),
          );
          expect(
            api.released.where((item) => item.address == pointer.address),
            isEmpty,
          );
          await Future<void>.delayed(const Duration(milliseconds: 300));
          expect(
            api.released.where((item) => item.address == pointer.address),
            hasLength(2),
          );
        } finally {
          await timeoutPool.dispose();
        }
      },
    );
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
