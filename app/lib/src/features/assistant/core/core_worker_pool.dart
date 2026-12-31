import 'dart:async';
import 'dart:collection';
import 'dart:convert';
import 'dart:isolate';

import 'core_cancel_token.dart';
import 'core_exceptions.dart';
import 'core_job.dart';
import 'core_native_api.dart';
import 'core_worker.dart';

typedef CoreWorkerEntry = Future<void> Function(Map<String, dynamic> args);

/// Persistent, capped pool of worker isolates serving core bridge calls.
class CoreWorkerPool {
  CoreWorkerPool({
    required this.libraryPath,
    required this.maxConcurrentWorkers,
    required this.defaultTimeout,
    required this.native,
    required this.createToken,
    CoreWorkerEntry? workerEntry,
    this.shutdownTimeout = const Duration(seconds: 2),
  }) : workerEntry = workerEntry ?? coreWorkerEntry {
    if (maxConcurrentWorkers < 1) {
      throw ArgumentError.value(
        maxConcurrentWorkers,
        'maxConcurrentWorkers',
        'must be at least 1',
      );
    }
    if (defaultTimeout <= Duration.zero) {
      throw ArgumentError.value(
        defaultTimeout,
        'defaultTimeout',
        'must be positive',
      );
    }
    if (shutdownTimeout <= Duration.zero) {
      throw ArgumentError.value(
        shutdownTimeout,
        'shutdownTimeout',
        'must be positive',
      );
    }
  }

  final String libraryPath;
  final int maxConcurrentWorkers;
  final Duration defaultTimeout;
  final Duration shutdownTimeout;
  final CoreNativeTokenApi native;
  final CoreCancelToken Function() createToken;
  final CoreWorkerEntry workerEntry;
  final Queue<CoreJob> _queue = Queue<CoreJob>();
  final List<CoreWorker> _workers = [];
  final List<CoreWorker> _idle = [];
  final Map<int, CoreJob> _jobs = {};
  int _nextJobId = 1;
  int _spawnedWorkerCount = 0;
  int _maxObservedConcurrency = 0;
  bool _disposed = false;
  Future<void>? _disposeFuture;

  int get spawnedWorkerCount => _spawnedWorkerCount;
  int get activeWorkerCount => _workers.where((worker) => worker.alive).length;
  int get maxObservedConcurrency => _maxObservedConcurrency;
  bool get isDisposed => _disposed;

  Future<Map<String, dynamic>> submit(
    String symbol,
    Map<String, dynamic> request, {
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) {
    if (_disposed) {
      return Future.error(
        const CoreBridgeUnavailable('CoreBridge has been disposed'),
      );
    }
    final limit = timeout ?? defaultTimeout;
    if (limit <= Duration.zero) {
      return Future.error(
        ArgumentError.value(limit, 'timeout', 'must be positive'),
      );
    }
    final token = cancelToken ?? createToken();
    final ownsToken = cancelToken == null;
    if (token.isCancelled) {
      if (ownsToken) token.dispose();
      return Future.error(const CoreCancelledException());
    }
    final String requestJson;
    try {
      requestJson = jsonEncode(request);
    } catch (error) {
      if (ownsToken) token.dispose();
      return Future.error(
        ArgumentError('request is not JSON encodable: $error'),
      );
    }

    // Retain a native reference for the lifetime of this job. Even if the
    // caller's Dart token is collected or disposed, the worker's pointer stays
    // valid until the native call has finished.
    native.retain(token.nativePointer);
    final job = CoreJob(
      id: _nextJobId++,
      symbol: symbol,
      requestJson: requestJson,
      token: token,
      ownsToken: ownsToken,
      completer: Completer<Map<String, dynamic>>(),
    );
    _jobs[job.id] = job;
    job.timer = Timer(limit, () => _onTimeout(job));
    job.cancelListener = () => _onCancelled(job);
    _queue.add(job);
    token.addCancelListener(job.cancelListener!);
    if (!job.finished) _pump();
    return job.completer.future;
  }

  void _pump() {
    if (_disposed) return;
    while (_idle.isNotEmpty && _queue.isNotEmpty) {
      final worker = _idle.removeLast();
      if (!worker.alive || !worker.ready) continue;
      final job = _popNextQueuedJob();
      if (job == null) {
        _idle.add(worker);
        return;
      }
      _dispatch(worker, job);
    }
    int booting = _workers.where((w) => w.alive && !w.ready).length;
    final desired = _queue.length;
    while (booting < desired && _workers.length < maxConcurrentWorkers) {
      _spawnWorker();
      booting++;
    }
  }

  CoreJob? _popNextQueuedJob() {
    while (_queue.isNotEmpty) {
      final job = _queue.removeFirst();
      if (!job.finished) return job;
    }
    return null;
  }

  void _spawnWorker() {
    final receive = ReceivePort();
    final worker = CoreWorker(receive);
    _workers.add(worker);
    final workerId = ++_spawnedWorkerCount;
    receive.listen((message) => _onWorkerMessage(worker, message));
    Isolate.spawn<Map<String, dynamic>>(
          workerEntry,
          {
            'libraryPath': libraryPath,
            'mainPort': receive.sendPort,
            'workerId': workerId,
          },
          onError: receive.sendPort,
          onExit: receive.sendPort,
          errorsAreFatal: true,
        )
        .then((isolate) {
          if (!worker.alive || (_disposed && !worker.ready)) {
            try {
              isolate.kill(priority: Isolate.immediate);
            } catch (_) {}
            return;
          }
          worker.isolate = isolate;
        })
        .catchError((Object error) {
          _failWorker(worker, 'failed to start core worker isolate: $error');
        });
  }

  void _sendShutdown(CoreWorker worker) {
    worker.stopping = true;
    final port = worker.sendPort;
    if (port == null || worker.shutdownSent) return;
    worker.shutdownSent = true;
    try {
      port.send({'type': 'shutdown'});
    } catch (_) {}
  }

  void _dispatch(CoreWorker worker, CoreJob job) {
    final sendPort = worker.sendPort;
    if (sendPort == null) {
      _completeJobError(
        job,
        const CoreBridgeException('CORE_ERROR', 'worker not ready'),
      );
      worker.current = null;
      return;
    }
    worker.current = job;
    job.worker = worker;
    job.dispatched = true;
    final busy = _workers.where((w) => w.current != null).length;
    if (busy > _maxObservedConcurrency) _maxObservedConcurrency = busy;
    try {
      sendPort.send({
        'id': job.id,
        'symbol': job.symbol,
        'request': job.requestJson,
        'token': job.token.nativePointer.address,
      });
    } catch (error) {
      worker.current = null;
      _completeJobError(
        job,
        CoreBridgeException('CORE_ERROR', 'could not send to worker: $error'),
      );
      _pump();
    }
  }

  void _onWorkerMessage(CoreWorker worker, Object? message) {
    if (message == null) {
      _onWorkerExit(worker);
      return;
    }
    if (message is List) {
      _failWorker(
        worker,
        message.isEmpty ? 'worker isolate error' : '${message.first}',
      );
      return;
    }
    if (message is! Map) return;
    final data = Map<String, dynamic>.from(message);
    final type = data['type'];
    if (type == 'ready') {
      final port = data['port'];
      if (port is! SendPort) {
        _failWorker(worker, 'worker did not provide a send port');
        return;
      }
      worker.sendPort = port;
      worker.ready = true;
      if (_disposed) {
        _sendShutdown(worker);
      } else {
        _idle.add(worker);
        _pump();
      }
      return;
    }
    if (type == 'spawn_error') {
      _failWorker(worker, '${data['error'] ?? 'worker failed to start'}');
      return;
    }
    if (type == 'result') _onWorkerResult(worker, data);
  }

  void _onWorkerResult(CoreWorker worker, Map<String, dynamic> message) {
    final job = worker.current;
    final resultId = message['id'];
    if (job == null) {
      // A result arrived when the worker owns no request; discard it instead
      // of completing another request with stale data.
      _releaseWorker(worker);
      return;
    }
    if (resultId is! int || resultId != job.id) {
      // Late result for an earlier (timed-out or cancelled) request.  Discard
      // it by request id and keep waiting for the active request's result.
      return;
    }
    worker.current = null;
    if (!job.finished) {
      final ok = message['ok'] == true;
      final payload = message['payload'];
      if (!ok || payload is! String) {
        _completeJobError(
          job,
          CoreBridgeException(
            'CORE_ERROR',
            '${message['error'] ?? 'native core bridge failed'}',
          ),
        );
      } else {
        try {
          final decoded = jsonDecode(payload);
          if (decoded is! Map) {
            throw const FormatException('core bridge returned non-object JSON');
          }
          final map = Map<String, dynamic>.from(decoded);
          job.finished = true;
          _finishJob(job);
          if (map['error_code'] == 'cancelled' ||
              map['status'] == 'CANCELLED' ||
              (map['status'] == 'CORE_ERROR' &&
                  map['error_code'] == 'cancelled')) {
            job.completer.completeError(const CoreCancelledException());
          } else {
            job.completer.complete(map);
          }
        } catch (error) {
          _completeJobError(
            job,
            CoreBridgeException('CORE_ERROR', 'invalid core response: $error'),
          );
        }
      }
    } else {
      _finishJob(job);
    }
    _releaseWorker(worker);
  }

  void _releaseWorker(CoreWorker worker) {
    if (!worker.alive) return;
    if (_disposed || worker.stopping) {
      _sendShutdown(worker);
    } else {
      _idle.add(worker);
      _pump();
    }
  }

  void _onTimeout(CoreJob job) {
    if (job.finished) return;
    job.timer = null;
    _detachJob(job);
    native.cancel(job.token.nativePointer);
    job.finished = true;
    if (!job.dispatched) {
      _queue.remove(job);
      _finishJob(job);
    }
    if (!job.completer.isCompleted) {
      job.completer.completeError(const CoreTimeoutException());
    }
  }

  void _onCancelled(CoreJob job) {
    if (job.finished) return;
    job.timer?.cancel();
    job.timer = null;
    _detachJob(job);
    job.finished = true;
    if (!job.dispatched) {
      _queue.remove(job);
      _finishJob(job);
    }
    if (!job.completer.isCompleted) {
      job.completer.completeError(const CoreCancelledException());
    }
  }

  void _completeJobError(CoreJob job, CoreBridgeException error) {
    if (job.finished && job.resourcesReleased) return;
    job.finished = true;
    _finishJob(job);
    if (!job.completer.isCompleted) job.completer.completeError(error);
  }

  void _detachJob(CoreJob job) {
    job.timer?.cancel();
    job.timer = null;
    final listener = job.cancelListener;
    if (listener != null) {
      job.token.removeCancelListener(listener);
      job.cancelListener = null;
    }
  }

  void _finishJob(CoreJob job) {
    if (job.resourcesReleased) return;
    job.resourcesReleased = true;
    _detachJob(job);
    _jobs.remove(job.id);
    if (!job.tokenJobRefReleased) {
      job.tokenJobRefReleased = true;
      native.release(job.token.nativePointer);
    }
    if (job.ownsToken && !job.tokenWrapperDisposed) {
      job.tokenWrapperDisposed = true;
      job.token.dispose();
    }
  }

  void _failWorker(CoreWorker worker, String error) {
    if (!worker.alive) return;
    final wasReady = worker.ready;
    worker.alive = false;
    _workers.remove(worker);
    _idle.remove(worker);
    final job = worker.current;
    worker.current = null;
    if (job != null) {
      if (!job.finished) {
        _completeJobError(
          job,
          CoreBridgeException(
            wasReady ? 'CORE_ERROR' : 'CORE_UNAVAILABLE',
            error,
          ),
        );
      } else {
        _finishJob(job);
      }
    }
    try {
      worker.isolate?.kill(priority: Isolate.immediate);
    } catch (_) {
      // The isolate may already have exited.
    }
    try {
      worker.receivePort.close();
    } catch (_) {
      // Port may already be closed.
    }
    worker.markExited();
    if (!_disposed) {
      if (!wasReady && _workers.isEmpty) {
        _failAllQueued(CoreBridgeUnavailable(error));
      } else {
        _pump();
      }
    }
  }

  void _onWorkerExit(CoreWorker worker) {
    if (!worker.alive) {
      worker.markExited();
      try {
        worker.receivePort.close();
      } catch (_) {
        // Port may already be closed.
      }
      return;
    }
    worker.alive = false;
    _workers.remove(worker);
    _idle.remove(worker);
    final job = worker.current;
    worker.current = null;
    if (job != null) {
      if (!job.finished) {
        _completeJobError(
          job,
          const CoreBridgeException(
            'CORE_ERROR',
            'core worker exited unexpectedly',
          ),
        );
      } else {
        _finishJob(job);
      }
    }
    try {
      worker.receivePort.close();
    } catch (_) {
      // Port may already be closed.
    }
    worker.markExited();
    if (!_disposed) _pump();
  }

  void _failAllQueued(CoreBridgeException error) {
    while (_queue.isNotEmpty) {
      final job = _queue.removeFirst();
      if (job.finished) continue;
      job.finished = true;
      _finishJob(job);
      if (!job.completer.isCompleted) job.completer.completeError(error);
    }
  }

  Future<void> dispose() {
    if (_disposeFuture != null) return _disposeFuture!;
    _disposed = true;
    return _disposeFuture = _disposeInternal();
  }

  Future<void> _disposeInternal() async {
    const disposed = CoreBridgeUnavailable('CoreBridge has been disposed');
    _failAllQueued(disposed);
    for (final job in _jobs.values.toList()) {
      if (!job.finished) {
        _detachJob(job);
        native.cancel(job.token.nativePointer);
        job.finished = true;
        if (!job.dispatched) _finishJob(job);
        if (!job.completer.isCompleted) {
          job.completer.completeError(disposed);
        }
      }
    }
    final workers = _workers.toList();
    final waiting = <CoreWorker>[];
    for (final worker in workers) {
      worker.stopping = true;
      if (!worker.ready) {
        // No request can be executing before the handshake completes.
        _forceStopWorker(worker);
        continue;
      }
      _sendShutdown(worker);
      if (worker.current == null) {
        _forceStopWorker(worker);
      } else {
        waiting.add(worker);
      }
    }
    if (waiting.isEmpty) return;
    try {
      await Future.wait(
        waiting.map((worker) => worker.exited.future),
      ).timeout(shutdownTimeout);
    } on TimeoutException {
      // A stuck worker gets a bounded grace period.  Dispatched jobs keep
      // their native token reference until a worker response or confirmed
      // isolate exit; forcibly releasing it could race the native call.
      for (final worker in waiting) {
        if (worker.alive) _forceStopWorker(worker);
      }
    }
  }

  void _forceStopWorker(CoreWorker worker) {
    if (!worker.alive) {
      worker.markExited();
      return;
    }
    worker.alive = false;
    _workers.remove(worker);
    _idle.remove(worker);
    try {
      worker.isolate?.kill(priority: Isolate.immediate);
    } catch (_) {}
    try {
      worker.receivePort.close();
    } catch (_) {}
    worker.markExited();
  }
}
