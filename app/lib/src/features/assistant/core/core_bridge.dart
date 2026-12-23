import 'dart:ffi';
import 'dart:io';

import '../../../engine/native_engine.dart';
import 'core_cancel_token.dart';
import 'core_exceptions.dart';
import 'core_native_api.dart';
import 'core_worker_pool.dart';

export 'core_cancel_token.dart';
export 'core_exceptions.dart';

/// Isolate-safe FFI bridge to the Infinit C++ core.
///
/// Every `infinit_core_*` call runs on a dedicated worker isolate; the UI
/// isolate only performs lightweight atomic token operations. Worker count is
/// capped by [maxConcurrentWorkers] so timed-out calls cannot spawn unbounded
/// isolates. Responses are decoded and released inside the worker isolate.
class CoreBridge {
  CoreBridge({
    String? libraryPath,
    this.maxConcurrentWorkers = 2,
    this.defaultTimeout = const Duration(seconds: 30),
  }) {
    _libraryPath = libraryPath ?? _resolveLibraryPath();
    try {
      _native = CoreNativeTokenApi(DynamicLibrary.open(_libraryPath));
    } catch (error) {
      if (error is CoreBridgeException) rethrow;
      throw CoreBridgeUnavailable('could not open $_libraryPath: $error');
    }
    _pool = CoreWorkerPool(
      libraryPath: _libraryPath,
      maxConcurrentWorkers: maxConcurrentWorkers,
      defaultTimeout: defaultTimeout,
      native: _native,
      createToken: createCancelToken,
    );
  }

  final int maxConcurrentWorkers;
  final Duration defaultTimeout;
  late final String _libraryPath;
  late final CoreNativeTokenApi _native;
  late final CoreWorkerPool _pool;

  int get spawnedWorkerCount => _pool.spawnedWorkerCount;
  int get activeWorkerCount => _pool.activeWorkerCount;
  int get maxObservedConcurrency => _pool.maxObservedConcurrency;
  bool get isDisposed => _pool.isDisposed;

  static String _resolveLibraryPath() {
    final override = Platform.environment['INFINIT_LIB'];
    if (override != null && override.isNotEmpty) return override;
    try {
      return NativeEngine.instance.libraryPath;
    } catch (error) {
      throw CoreBridgeUnavailable(
        'the native computation engine could not be located: $error',
      );
    }
  }

  CoreCancelToken createCancelToken() {
    if (_pool.isDisposed) {
      throw const CoreBridgeUnavailable('CoreBridge has been disposed');
    }
    final pointer = _native.create();
    if (pointer == nullptr) {
      throw const CoreBridgeException(
        'CORE_ERROR',
        'could not create a native cancellation token',
      );
    }
    return createCoreCancelToken(
      pointer: pointer,
      retainNative: _native.retain,
      releaseNative: _native.release,
      cancelNative: _native.cancel,
      isCancelledNative: _native.isCancelled,
      finalizer: _native.finalizer,
    );
  }

  Future<Map<String, dynamic>> read(
    Map<String, dynamic> request, {
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) =>
      _pool.submit('read', request, timeout: timeout, cancelToken: cancelToken);

  Future<Map<String, dynamic>> validate(
    Map<String, dynamic> request, {
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) => _pool.submit(
    'validate',
    request,
    timeout: timeout,
    cancelToken: cancelToken,
  );

  /// Generic entry point for callers that already use the C ABI names.
  Future<Map<String, dynamic>> invoke(
    String symbol,
    Map<String, dynamic> request, {
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) {
    final normalized = switch (symbol) {
      'read' || 'infinit_core_read_json' => 'read',
      'validate' || 'infinit_core_validate_json' => 'validate',
      _ => symbol,
    };
    if (normalized != 'read' && normalized != 'validate') {
      return Future.error(
        CoreBridgeException(
          'CORE_ERROR',
          'unknown core bridge symbol: $symbol',
        ),
      );
    }
    return _pool.submit(
      normalized,
      request,
      timeout: timeout,
      cancelToken: cancelToken,
    );
  }

  Future<void> dispose() => _pool.dispose();
}
