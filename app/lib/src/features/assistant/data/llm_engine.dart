import 'dart:async';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Capabilities reported by `infinit_llm_device_caps_json()`.
class DeviceCaps {
  const DeviceCaps({
    required this.totalRamMb,
    required this.availRamMb,
    required this.cpuCores,
    required this.vulkan,
  });

  static const unknown = DeviceCaps(
    totalRamMb: 0,
    availRamMb: 0,
    cpuCores: 1,
    vulkan: false,
  );

  final int totalRamMb;
  final int availRamMb;
  final int cpuCores;
  final bool vulkan;

  factory DeviceCaps.fromJson(Map<String, dynamic> json) => DeviceCaps(
    totalRamMb: _asInt(json['total_ram_mb']),
    availRamMb: _asInt(json['avail_ram_mb']),
    cpuCores: _asInt(json['cpu_cores'], fallback: 1),
    vulkan: json['vulkan'] == true,
  );

  static int _asInt(Object? value, {int fallback = 0}) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? fallback;
  }

  Map<String, dynamic> toJson() => {
    'total_ram_mb': totalRamMb,
    'avail_ram_mb': availRamMb,
    'cpu_cores': cpuCores,
    'vulkan': vulkan,
  };
}

/// Parameters for `infinit_llm_create()`.
class LlmParams {
  const LlmParams({
    this.nCtx = 4096,
    this.nThreads = 0,
    this.nGpuLayers = 0,
    this.nBatch = 512,
    this.temperature = 0.2,
    this.topP = 0.9,
    this.seed = -1,
  });

  final int nCtx;
  final int nThreads;
  final int nGpuLayers;
  final int nBatch;
  final double temperature;
  final double topP;
  final int seed;

  Map<String, dynamic> toJson() => {
    'n_ctx': nCtx,
    'n_threads': nThreads,
    'n_gpu_layers': nGpuLayers,
    'n_batch': nBatch,
    'temperature': temperature,
    'top_p': topP,
    'seed': seed,
  };
}

/// Symbolic error codes surfaced to the orchestrator and the UI.  The UI maps
/// them to localized `assistant.err.*` strings; no user-facing prose lives in
/// the engine layer.
class LlmException implements Exception {
  const LlmException(this.code, {this.statusCode, this.message});

  final String code;
  final int? statusCode;
  final String? message;

  static const invalidArgs = I18nKeys.assistant_err_invalid_args;
  static const modelLoad = I18nKeys.assistant_err_model_load;
  static const notLoaded = I18nKeys.assistant_err_not_loaded;
  static const outOfMemory = I18nKeys.assistant_err_out_of_memory;
  static const grammarInvalid = I18nKeys.assistant_err_grammar;
  static const contextFull = I18nKeys.assistant_err_context_full;
  static const cancelled = I18nKeys.assistant_err_cancelled;
  static const internal = I18nKeys.assistant_err_internal;
  static const library = I18nKeys.assistant_err_library;
  static const unavailable = I18nKeys.assistant_err_unavailable;
  static const timeout = I18nKeys.assistant_err_timeout;

  factory LlmException.fromStatus(int status, {String? message}) {
    final code = switch (status) {
      1 => invalidArgs,
      2 => modelLoad,
      3 => notLoaded,
      4 => outOfMemory,
      5 => grammarInvalid,
      6 => contextFull,
      7 => cancelled,
      _ => internal,
    };
    return LlmException(code, statusCode: status, message: message);
  }

  bool get isCancelled => code == cancelled;

  @override
  String toString() =>
      'LlmException($code${message == null ? '' : ': $message'})';
}

/// One pull-based streaming inference call from the UI side.
typedef TokenStream = Stream<String>;

/// Abstract runtime used by `MathOrchestrator`.  Production wraps the native
/// `libinfinit_llm` library; tests use `MockLlmEngine`.
abstract class LlmEngine {
  Future<DeviceCaps> getDeviceCaps();
  Future<void> loadModel(String modelPath, LlmParams params);
  Future<void> unloadModel();
  Future<void> setSystemPrefix(String systemPrompt);
  Future<void> resetSession();

  Stream<String> generate({
    required String promptDelta,
    String? grammarGbnf,
    List<String> stopSequences = const [],
  });

  Future<void> cancel();

  /// Releases the worker isolate and native context.  Optional for mocks.
  Future<void> dispose();
}
