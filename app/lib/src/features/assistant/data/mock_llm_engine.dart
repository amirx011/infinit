import 'dart:async';

import 'llm_engine.dart';

/// A deterministic engine for widget tests and CI.  It records every call so
/// tests can assert the orchestrator's protocol (prefix, reset, stops, tools)
/// without a GGUF model or the native library.
class MockLlmEngine implements LlmEngine {
  MockLlmEngine({
    this.caps = const DeviceCaps(
      totalRamMb: 8192,
      availRamMb: 4096,
      cpuCores: 4,
      vulkan: false,
    ),
    this.responder,
    this.stepDelay = Duration.zero,
    bool startLoaded = true,
  }) : _loaded = startLoaded;

  final DeviceCaps caps;
  final List<String> Function(
    String promptDelta,
    String? grammarGbnf,
    List<String> stopSequences,
  )?
  responder;

  /// A zero delay yields asynchronously between chunks so cancellation and
  /// stream listening behave like the real isolate.
  final Duration stepDelay;

  bool _loaded;
  bool _cancelRequested = false;
  String? systemPrefix;
  int resetCount = 0;
  int loadCount = 0;
  int unloadCount = 0;
  int cancelCount = 0;
  int disposeCount = 0;
  final List<Map<String, dynamic>> generateCalls = [];

  bool get isLoaded => _loaded;
  bool get cancelRequested => _cancelRequested;

  @override
  Future<DeviceCaps> getDeviceCaps() async => caps;

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    loadCount++;
    _loaded = true;
  }

  @override
  Future<void> unloadModel() async {
    unloadCount++;
    _loaded = false;
  }

  @override
  Future<void> setSystemPrefix(String systemPrompt) async {
    if (!_loaded) throw const LlmException(LlmException.notLoaded);
    systemPrefix = systemPrompt;
  }

  @override
  Future<void> resetSession() async {
    resetCount++;
  }

  @override
  Stream<String> generate({
    required String promptDelta,
    String? grammarGbnf,
    List<String> stopSequences = const [],
  }) {
    generateCalls.add({
      'prompt': promptDelta,
      'grammar': grammarGbnf,
      'stops': List<String>.of(stopSequences),
    });
    if (!_loaded) {
      return Stream<String>.error(const LlmException(LlmException.notLoaded));
    }
    _cancelRequested = false;
    final chunks =
        responder?.call(promptDelta, grammarGbnf, stopSequences) ?? const [];
    return _stream(chunks);
  }

  Stream<String> _stream(List<String> chunks) async* {
    for (final chunk in chunks) {
      if (_cancelRequested) return;
      if (stepDelay > Duration.zero) {
        await Future<void>.delayed(stepDelay);
      } else {
        await Future<void>.value();
      }
      if (_cancelRequested) return;
      yield chunk;
    }
  }

  @override
  Future<void> cancel() async {
    cancelCount++;
    _cancelRequested = true;
  }

  @override
  Future<void> dispose() async {
    disposeCount++;
    _loaded = false;
  }
}
