import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:isolate';

import 'package:ffi/ffi.dart';

import 'llm_engine.dart';

/// Resolves the shared `libinfinit_llm` library from an explicit override,
/// `INFINIT_LLM_LIB`, a shipped bundle, the build tree, or the loader path.
String resolveInfinitLlmLibraryPath({String? explicit}) {
  if (explicit != null && explicit.isNotEmpty) return explicit;
  final env = Platform.environment['INFINIT_LLM_LIB'];
  if (env != null && env.isNotEmpty) return env;
  if (Platform.isWindows) {
    final exeDir = File(Platform.resolvedExecutable).parent.path;
    for (final candidate in [
      '$exeDir\\infinit_llm.dll',
      '$exeDir\\lib\\infinit_llm.dll',
    ]) {
      if (File(candidate).existsSync()) return candidate;
    }
    return 'infinit_llm.dll';
  }
  if (Platform.isLinux) {
    final exeDir = File(Platform.resolvedExecutable).parent.path;
    final bundled = '$exeDir/lib/libinfinit_llm.so';
    if (File(bundled).existsSync()) return bundled;
  }
  final candidates = <String>[
    'libinfinit_llm.so',
    'assistant/build/libinfinit_llm.so',
    '../assistant/build/libinfinit_llm.so',
  ];
  for (final candidate in candidates) {
    if (candidate.contains('/') && File(candidate).existsSync()) {
      return File(candidate).absolute.path;
    }
  }
  return candidates.first;
}

/// Layout of `infinit_llm_params_t` from `assistant/include/infinit_llm.h`.
final class _NativeParams extends Struct {
  @Int32()
  external int nCtx;
  @Int32()
  external int nThreads;
  @Int32()
  external int nGpuLayers;
  @Int32()
  external int nBatch;
  @Float()
  external double temperature;
  @Float()
  external double topP;
  @Int32()
  external int seed;
}

typedef _DeviceCapsNative = Pointer<Utf8> Function();
typedef _DeviceCapsDart = Pointer<Utf8> Function();
typedef _FreeStringNative = Void Function(Pointer<Utf8>);
typedef _FreeStringDart = void Function(Pointer<Utf8>);
typedef _CreateNative = Int32 Function(
  Pointer<Utf8> modelPath,
  Pointer<_NativeParams> params,
  Pointer<Pointer<Void>> outCtx,
);
typedef _CreateDart = int Function(
  Pointer<Utf8> modelPath,
  Pointer<_NativeParams> params,
  Pointer<Pointer<Void>> outCtx,
);
typedef _SetPrefixNative = Int32 Function(
  Pointer<Void> ctx,
  Pointer<Utf8> systemPrompt,
);
typedef _SetPrefixDart = int Function(
  Pointer<Void> ctx,
  Pointer<Utf8> systemPrompt,
);
typedef _ResetNative = Int32 Function(Pointer<Void> ctx);
typedef _ResetDart = int Function(Pointer<Void> ctx);
typedef _BeginNative = Int32 Function(
  Pointer<Void> ctx,
  Pointer<Utf8> promptDelta,
  Pointer<Utf8> grammarGbnf,
  Pointer<Utf8> stopSequencesJson,
);
typedef _BeginDart = int Function(
  Pointer<Void> ctx,
  Pointer<Utf8> promptDelta,
  Pointer<Utf8> grammarGbnf,
  Pointer<Utf8> stopSequencesJson,
);
typedef _StepNative = Int32 Function(
  Pointer<Void> ctx,
  Pointer<Utf8> outToken,
  Int32 outCap,
  Pointer<Int32> outWritten,
);
typedef _StepDart = int Function(
  Pointer<Void> ctx,
  Pointer<Utf8> outToken,
  int outCap,
  Pointer<Int32> outWritten,
);
typedef _CancelNative = Void Function(Pointer<Void> ctx);
typedef _CancelDart = void Function(Pointer<Void> ctx);
typedef _DestroyNative = Void Function(Pointer<Void> ctx);
typedef _DestroyDart = void Function(Pointer<Void> ctx);

class _Bindings {
  _Bindings(DynamicLibrary library)
    : deviceCaps = library.lookupFunction<_DeviceCapsNative, _DeviceCapsDart>(
        'infinit_llm_device_caps_json',
      ),
      freeString = library.lookupFunction<_FreeStringNative, _FreeStringDart>(
        'infinit_llm_free_string',
      ),
      create = library.lookupFunction<_CreateNative, _CreateDart>(
        'infinit_llm_create',
      ),
      setPrefix = library.lookupFunction<_SetPrefixNative, _SetPrefixDart>(
        'infinit_llm_set_system_prefix',
      ),
      reset = library.lookupFunction<_ResetNative, _ResetDart>(
        'infinit_llm_session_reset',
      ),
      begin = library.lookupFunction<_BeginNative, _BeginDart>(
        'infinit_llm_generate_begin',
      ),
      step = library.lookupFunction<_StepNative, _StepDart>(
        'infinit_llm_generate_step',
      ),
      cancel = library.lookupFunction<_CancelNative, _CancelDart>(
        'infinit_llm_cancel',
      ),
      destroy = library.lookupFunction<_DestroyNative, _DestroyDart>(
        'infinit_llm_destroy',
      );

  final _DeviceCapsDart deviceCaps;
  final _FreeStringDart freeString;
  final _CreateDart create;
  final _SetPrefixDart setPrefix;
  final _ResetDart reset;
  final _BeginDart begin;
  final _StepDart step;
  final _CancelDart cancel;
  final _DestroyDart destroy;
}

const _stepToken = 0;
const _stepEos = 1;
const _stepCancelled = 2;

void _workerMain(List<Object?> args) {
  final reply = args[0] as SendPort;
  final libraryPath = args[1] as String;
  final commands = ReceivePort();
  final state = _WorkerState();

  void send(Map<String, dynamic> message) => reply.send(message);

  try {
    state.bindings = _Bindings(DynamicLibrary.open(libraryPath));
  } catch (error) {
    send({
      'type': 'init_error',
      'code': LlmException.library,
      'message': '$error',
    });
    commands.close();
    return;
  }

  send({'type': 'ready', 'port': commands.sendPort});

  commands.listen((message) {
    if (message is! Map) return;
    final map = Map<String, dynamic>.from(message);
    final type = map['type'] as String?;
    final id = map['id'];
    if (type == 'shutdown') {
      state.dispose();
      send({'type': 'shutdown_done'});
      commands.close();
      return;
    }
    try {
      switch (type) {
        case 'caps':
          final json = state.readCapsJson();
          send({
            'type': 'result',
            'id': id,
            'result': jsonDecode(json) as Map<String, dynamic>,
          });
          break;
        case 'load':
          final created = state.load(
            map['path'] as String,
            _LlmParamsCodec.decode(map['params']),
          );
          send({
            'type': 'result',
            'id': id,
            'result': {'ctx': created.address},
          });
          break;
        case 'unload':
          state.unload();
          send({'type': 'result', 'id': id, 'result': null});
          break;
        case 'prefix':
          state.setPrefix(map['prompt'] as String);
          send({'type': 'result', 'id': id, 'result': null});
          break;
        case 'reset':
          state.reset();
          send({'type': 'result', 'id': id, 'result': null});
          break;
        case 'generate':
          state.generate(
            id: id,
            promptDelta: map['prompt'] as String,
            grammarGbnf: map['grammar'] as String?,
            stopSequences: (map['stops'] as List?)?.cast<String>() ?? const [],
            send: send,
          );
          break;
        default:
          send({
            'type': 'error',
            'id': id,
            'code': LlmException.invalidArgs,
            'message': 'unknown command $type',
          });
      }
    } on LlmException catch (error) {
      send({
        'type': 'error',
        'id': id,
        'code': error.code,
        'status': error.statusCode,
        'message': error.message,
      });
    } catch (error) {
      send({
        'type': 'error',
        'id': id,
        'code': LlmException.internal,
        'message': '$error',
      });
    }
  });
}

class _LlmParamsCodec {
  static Map<String, dynamic> encode(LlmParams params) => params.toJson();
  static LlmParams decode(Object? value) {
    if (value is LlmParams) return value;
    final map = Map<String, dynamic>.from(value as Map);
    return LlmParams(
      nCtx: (map['n_ctx'] as num?)?.toInt() ?? 4096,
      nThreads: (map['n_threads'] as num?)?.toInt() ?? 0,
      nGpuLayers: (map['n_gpu_layers'] as num?)?.toInt() ?? 0,
      nBatch: (map['n_batch'] as num?)?.toInt() ?? 512,
      temperature: (map['temperature'] as num?)?.toDouble() ?? 0.2,
      topP: (map['top_p'] as num?)?.toDouble() ?? 0.9,
      seed: (map['seed'] as num?)?.toInt() ?? -1,
    );
  }
}

class _WorkerState {
  _Bindings? bindings;
  Pointer<Void> ctx = nullptr;
  int nCtx = 0;

  _Bindings get _b {
    final value = bindings;
    if (value == null) throw const LlmException(LlmException.library);
    return value;
  }

  LlmException _statusError(int status, {String? detail}) {
    if (status == 6) {
      final window = nCtx > 0 ? ' (currently $nCtx tokens)' : '';
      final hint =
          'Increase n_ctx in model settings or start a new conversation.';
      final clean = detail?.trim() ?? '';
      final suffix = clean.isEmpty ? '' : ' [$clean]';
      return LlmException.fromStatus(
        status,
        message: 'The model context window is full$window. $hint$suffix',
      );
    }
    if (status == 3) {
      final clean = detail?.trim() ?? '';
      return LlmException.fromStatus(
        status,
        message: clean.isEmpty ? 'No model is loaded.' : clean,
      );
    }
    return LlmException.fromStatus(status, message: detail);
  }

  String readCapsJson() {
    final raw = _b.deviceCaps();
    if (raw == nullptr) {
      throw const LlmException(LlmException.unavailable);
    }
    try {
      return raw.toDartString();
    } finally {
      _b.freeString(raw);
    }
  }

  Pointer<Void> load(String path, LlmParams params) {
    unload();
    final pathPtr = path.toNativeUtf8();
    final paramsPtr = calloc<_NativeParams>();
    final outPtr = calloc<Pointer<Void>>();
    try {
      paramsPtr.ref
        ..nCtx = params.nCtx
        ..nThreads = params.nThreads
        ..nGpuLayers = params.nGpuLayers
        ..nBatch = params.nBatch
        ..temperature = params.temperature
        ..topP = params.topP
        ..seed = params.seed;
      final status = _b.create(pathPtr, paramsPtr, outPtr);
      if (status != 0) {
        throw _statusError(status);
      }
      ctx = outPtr.value;
      if (ctx == nullptr) throw const LlmException(LlmException.modelLoad);
      nCtx = params.nCtx;
      return ctx;
    } finally {
      calloc.free(pathPtr);
      calloc.free(paramsPtr);
      calloc.free(outPtr);
    }
  }

  void unload() {
    if (ctx != nullptr) {
      _b.destroy(ctx);
      ctx = nullptr;
    }
    nCtx = 0;
  }

  void setPrefix(String prompt) {
    if (ctx == nullptr) throw _statusError(3);
    final ptr = prompt.toNativeUtf8();
    try {
      final status = _b.setPrefix(ctx, ptr);
      if (status != 0) throw _statusError(status);
    } finally {
      calloc.free(ptr);
    }
  }

  void reset() {
    if (ctx == nullptr) throw _statusError(3);
    final status = _b.reset(ctx);
    if (status != 0) throw _statusError(status);
  }

  void generate({
    required Object? id,
    required String promptDelta,
    required String? grammarGbnf,
    required List<String> stopSequences,
    required void Function(Map<String, dynamic>) send,
  }) {
    if (ctx == nullptr) throw _statusError(3);
    final promptPtr = promptDelta.toNativeUtf8();
    final grammarPtr = grammarGbnf == null
        ? nullptr
        : grammarGbnf.toNativeUtf8();
    final stopsPtr = stopSequences.isEmpty
        ? nullptr
        : jsonEncode(stopSequences).toNativeUtf8();
    try {
      final status = _b.begin(ctx, promptPtr, grammarPtr, stopsPtr);
      if (status != 0) {
        throw _statusError(
          status,
          detail: 'generate_begin failed (status $status, promptBytes=${promptDelta.length})',
        );
      }
    } finally {
      calloc.free(promptPtr);
      if (grammarPtr != nullptr) calloc.free(grammarPtr);
      if (stopsPtr != nullptr) calloc.free(stopsPtr);
    }

    final buffer = calloc<Uint8>(257);
    final written = calloc<Int32>();
    try {
      while (true) {
        written.value = 0;
        final step = _b.step(ctx, buffer.cast<Utf8>(), 257, written);
        final count = written.value;
        if (step == _stepToken && count > 0) {
          final bytes = buffer.asTypedList(count);
          final text = utf8.decode(bytes, allowMalformed: true);
          send({'type': 'token', 'id': id, 'text': text});
          continue;
        }
        if (step == _stepEos) {
          send({'type': 'done', 'id': id});
          return;
        }
        if (step == _stepCancelled) {
          send({'type': 'cancelled', 'id': id});
          return;
        }
        send({
          'type': 'error',
          'id': id,
          'code': LlmException.internal,
          'message': 'generation step failed ($step)',
        });
        return;
      }
    } finally {
      calloc.free(buffer);
      calloc.free(written);
    }
  }

  void dispose() {
    try {
      unload();
    } catch (_) {}
  }
}

/// Production engine backed by a single long-lived worker isolate.  The isolate
/// owns the native `infinit_llm_ctx_t*` from load until unload; tokens stream
/// back through ports, and cancellation calls the thread-safe C entry point
/// directly from the main isolate.
class FfiLlmEngine implements LlmEngine {
  FfiLlmEngine({this.libraryPath});

  final String? libraryPath;

  Isolate? _isolate;
  ReceivePort? _fromWorker;
  SendPort? _toWorker;
  Future<void>? _handshake;
  int _nextId = 0;
  final Map<int, Completer<dynamic>> _pending = {};
  _ActiveGeneration? _active;
  bool _loaded = false;
  int _ctxAddress = 0;
  int _loadGeneration = 0;
  _CancelDart? _cancelNative;
  Completer<void>? _shutdownAck;
  bool _disposed = false;
  final Completer<void> _disposedSignal = Completer<void>();

  bool get isLoaded => _loaded;

  String _resolveLibraryPath() =>
      resolveInfinitLlmLibraryPath(explicit: libraryPath);

  Future<void> _ensureWorker() async {
    if (_disposed) throw const LlmException(LlmException.unavailable);
    if (_toWorker != null) return;
    final handshake = _handshake;
    if (handshake != null) return handshake;

    final port = ReceivePort();
    _fromWorker = port;
    final ready = Completer<void>();
    _handshake = ready.future;

    port.listen((message) {
      if (message is! Map) {
        final detail = message is List && message.isNotEmpty
            ? '${message.first}'
            : 'exit';
        _handleWorkerExit(
          LlmException(
            LlmException.unavailable,
            message: 'assistant worker stopped: $detail',
          ),
        );
        return;
      }
      final map = Map<String, dynamic>.from(message);
      final type = map['type'];
      if (type == 'shutdown_done') {
        final ack = _shutdownAck;
        _shutdownAck = null;
        if (ack != null && !ack.isCompleted) ack.complete();
        return;
      }
      if (type == 'ready') {
        _toWorker = map['port'] as SendPort;
        if (!ready.isCompleted) ready.complete();
        return;
      }
      if (type == 'init_error') {
        if (!ready.isCompleted) {
          ready.completeError(
            LlmException(
              (map['code'] as String?) ?? LlmException.library,
              message: map['message'] as String?,
            ),
          );
        }
        _failAll(
          LlmException(
            (map['code'] as String?) ?? LlmException.library,
            message: map['message'] as String?,
          ),
        );
        return;
      }
      final id = map['id'] as int?;
      if (type == 'token') {
        final active = _active;
        if (active != null && active.id == id) {
          active.controller.add((map['text'] as String?) ?? '');
        }
        return;
      }
      if (type == 'done' || type == 'cancelled' || type == 'error') {
        final active = _active;
        if (active != null && active.id == id) {
          _active = null;
          if (type == 'error') {
            active.controller.addError(
              LlmException(
                (map['code'] as String?) ?? LlmException.internal,
                statusCode: (map['status'] as num?)?.toInt(),
                message: map['message'] as String?,
              ),
            );
          }
          active.controller.close();
          return;
        }
      }
      if (id != null) {
        final completer = _pending.remove(id);
        if (completer == null) return;
        if (type == 'error') {
          completer.completeError(
            LlmException(
              (map['code'] as String?) ?? LlmException.internal,
              statusCode: (map['status'] as num?)?.toInt(),
              message: map['message'] as String?,
            ),
          );
        } else {
          completer.complete(map['result']);
        }
      }
    });

    try {
      _isolate = await Isolate.spawn<List<Object?>>(
        _workerMain,
        [port.sendPort, _resolveLibraryPath()],
        onError: port.sendPort,
        onExit: port.sendPort,
        debugName: 'infinit_llm_worker',
      );
    } catch (error) {
      _handshake = null;
      port.close();
      _fromWorker = null;
      throw LlmException(LlmException.library, message: '$error');
    }

    if (_disposed) {
      _handshake = null;
      _discardWorker(port);
      throw const LlmException(LlmException.unavailable);
    }
    try {
      await Future.any([
        ready.future.then((_) => true),
        _disposedSignal.future.then((_) => false),
      ]).timeout(const Duration(seconds: 30));
      if (_disposed) {
        _handshake = null;
        _discardWorker(port);
        throw const LlmException(LlmException.unavailable);
      }
      _ensureCancelBinding();
    } on TimeoutException {
      _handshake = null;
      await dispose();
      throw const LlmException(LlmException.timeout);
    } on LlmException {
      _handshake = null;
      _discardWorker(port);
      rethrow;
    } catch (_) {
      _handshake = null;
      _discardWorker(port);
      throw LlmException(LlmException.library);
    }
  }

  void _discardWorker(ReceivePort port) {
    _isolate?.kill(priority: Isolate.immediate);
    _isolate = null;
    _toWorker = null;
    _loaded = false;
    _ctxAddress = 0;
    if (identical(_fromWorker, port)) {
      _fromWorker = null;
      port.close();
    }
  }

  void _handleWorkerExit(LlmException error) {
    final isolate = _isolate;
    final port = _fromWorker;
    final shutdown = _shutdownAck;
    _isolate = null;
    _fromWorker = null;
    _toWorker = null;
    _handshake = null;
    _shutdownAck = null;
    _loaded = false;
    _ctxAddress = 0;
    if (shutdown != null && !shutdown.isCompleted) shutdown.complete();
    _failAll(error);
    isolate?.kill(priority: Isolate.immediate);
    if (port != null) {
      try {
        port.close();
      } catch (_) {}
    }
  }

  void _ensureCancelBinding() {
    if (_cancelNative != null) return;
    try {
      final library = DynamicLibrary.open(_resolveLibraryPath());
      _cancelNative = library.lookupFunction<_CancelNative, _CancelDart>(
        'infinit_llm_cancel',
      );
    } catch (_) {
      _cancelNative = null;
    }
  }

  Future<dynamic> _request(String type, [Map<String, dynamic>? args]) async {
    await _ensureWorker();
    final port = _toWorker;
    if (port == null) throw const LlmException(LlmException.library);
    final id = ++_nextId;
    final completer = Completer<dynamic>();
    _pending[id] = completer;
    port.send({'type': type, 'id': id, ...?args});
    try {
      return await completer.future.timeout(const Duration(seconds: 180));
    } on TimeoutException {
      _pending.remove(id);
      throw const LlmException(LlmException.timeout);
    }
  }

  void _failAll(Object error) {
    for (final completer in _pending.values) {
      if (!completer.isCompleted) completer.completeError(error);
    }
    _pending.clear();
    final active = _active;
    if (active != null) {
      _active = null;
      active.controller.addError(error);
      active.controller.close();
    }
  }

  @override
  Future<DeviceCaps> getDeviceCaps() async {
    try {
      final result = await _request('caps');
      if (result is Map) {
        return DeviceCaps.fromJson(Map<String, dynamic>.from(result));
      }
      return DeviceCaps.unknown;
    } on LlmException {
      rethrow;
    } catch (error) {
      throw LlmException(LlmException.unavailable, message: '$error');
    }
  }

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    if (modelPath.isEmpty) {
      throw const LlmException(LlmException.invalidArgs);
    }
    // The worker unloads any previous context before loading the new file, so
    // a failed load must not leave stale loaded/context state behind.  A
    // generation token keeps an older overlapping load from publishing its
    // context after a newer load has already replaced it.
    final generation = ++_loadGeneration;
    _loaded = false;
    _ctxAddress = 0;
    late final dynamic result;
    try {
      result = await _request('load', {
        'path': modelPath,
        'params': _LlmParamsCodec.encode(params),
      });
    } catch (_) {
      if (generation == _loadGeneration) {
        _loaded = false;
        _ctxAddress = 0;
      }
      rethrow;
    }
    if (generation != _loadGeneration) return;
    _loaded = true;
    if (result is Map && result['ctx'] is num) {
      _ctxAddress = (result['ctx'] as num).toInt();
    }
  }

  @override
  Future<void> unloadModel() async {
    ++_loadGeneration;
    // Clear the context address before asking the worker to free it so a
    // concurrent cancel() cannot dereference memory being destroyed.
    _loaded = false;
    _ctxAddress = 0;
    if (_toWorker == null) return;
    await _request('unload');
  }

  @override
  Future<void> setSystemPrefix(String systemPrompt) async {
    if (!_loaded) throw const LlmException(LlmException.notLoaded);
    await _request('prefix', {'prompt': systemPrompt});
  }

  @override
  Future<void> resetSession() async {
    if (!_loaded) throw const LlmException(LlmException.notLoaded);
    await _request('reset');
  }

  @override
  Stream<String> generate({
    required String promptDelta,
    String? grammarGbnf,
    List<String> stopSequences = const [],
  }) {
    late final StreamController<String> controller;
    controller = StreamController<String>(
      onListen: () async {
        try {
          if (!_loaded) throw const LlmException(LlmException.notLoaded);
          if (_active != null) {
            throw LlmException(
              LlmException.invalidArgs,
              message: 'generation already active (before worker)',
            );
          }
          await _ensureWorker();
          if (_active != null) {
            throw LlmException(
              LlmException.invalidArgs,
              message: 'generation already active (before worker)',
            );
          }
          final port = _toWorker;
          if (port == null) throw const LlmException(LlmException.library);
          final id = ++_nextId;
          final active = _ActiveGeneration(id, controller);
          _active = active;
          active.id = id;
          port.send({
            'type': 'generate',
            'id': id,
            'prompt': promptDelta,
            'grammar': grammarGbnf,
            'stops': stopSequences,
          });
        } catch (error) {
          if (!controller.isClosed) {
            controller.addError(
              error is LlmException
                  ? error
                  : LlmException(LlmException.internal, message: '$error'),
            );
            await controller.close();
          }
        }
      },
      onCancel: () async {
        final active = _active;
        if (active != null) await cancel();
      },
    );
    return controller.stream;
  }

  @override
  Future<void> cancel() async {
    if (_ctxAddress == 0) return;
    try {
      _cancelNative?.call(Pointer<Void>.fromAddress(_ctxAddress));
    } catch (_) {
      // The worker may already have destroyed the context.
    }
  }

  @override
  Future<void> dispose() async {
    final first = !_disposed;
    _disposed = true;
    ++_loadGeneration;
    if (!_disposedSignal.isCompleted) _disposedSignal.complete();
    if (first) {
      try {
        await cancel();
      } catch (_) {}
      final port = _toWorker;
      if (port != null) {
        final ack = Completer<void>();
        _shutdownAck = ack;
        try {
          port.send({'type': 'shutdown'});
        } catch (_) {
          if (!ack.isCompleted) ack.complete();
        }
        try {
          await ack.future.timeout(const Duration(seconds: 2));
        } catch (_) {
          // A stuck worker is killed below; native memory is freed by shutdown
          // whenever the worker is responsive.
        }
      }
    }
    _isolate?.kill(priority: Isolate.immediate);
    _isolate = null;
    _toWorker = null;
    _loaded = false;
    _ctxAddress = 0;
    final port = _fromWorker;
    _fromWorker = null;
    if (port != null) {
      try {
        port.close();
      } catch (_) {}
    }
    _handshake = null;
    _shutdownAck = null;
    _failAll(const LlmException(LlmException.unavailable));
  }
}

class _ActiveGeneration {
  _ActiveGeneration(this.id, this.controller);

  int id;
  final StreamController<String> controller;
}
