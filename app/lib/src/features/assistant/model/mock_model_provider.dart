import 'dart:async';

import 'model_provider.dart';

const ModelCapabilities _defaultMockCapabilities = ModelCapabilities(
  providerId: 'mock',
  modelId: 'deterministic-mock',
  streaming: true,
  local: true,
  maxContextTokens: 4096,
  modalities: ['text'],
);

/// Deterministic [ModelProvider] for tests and offline development.
class MockModelProvider implements ModelProvider {
  MockModelProvider({
    this.capabilities = _defaultMockCapabilities,
    this.response = 'mock response',
    this.chunks,
    this.responder,
    this.chunkResponder,
    this.stepDelay = Duration.zero,
    this.healthy = true,
    bool startInitialized = true,
  }) : _initialized = startInitialized;

  final ModelCapabilities capabilities;
  final String response;

  /// Fixed chunks used by [stream] when [chunkResponder] is not provided.
  final List<String>? chunks;
  final String Function(String prompt)? responder;
  final List<String> Function(String prompt)? chunkResponder;
  final Duration stepDelay;
  final bool healthy;
  bool _initialized;
  bool _cancelled = false;

  int initializeCount = 0;
  int cancelCount = 0;
  int disposeCount = 0;
  int healthCheckCount = 0;
  int capabilitiesCount = 0;
  final List<String> generateCalls = [];
  final List<String> streamCalls = [];
  final List<String> systemPrompts = [];
  final List<String> grammars = [];
  final List<List<String>> stopSequences = [];
  final List<int?> maxTokens = [];
  final List<double?> temperatures = [];
  final List<bool?> enableThinking = [];
  final List<int?> maxThinkTokens = [];

  bool get initialized => _initialized;
  bool get cancelled => _cancelled;

  @override
  String get id => 'mock';

  @override
  Future<void> initialize() async {
    initializeCount++;
    _initialized = true;
  }

  @override
  Future<String> generate(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) async {
    _ensureInitialized();
    _record(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
      enableThinking: enableThinking,
      maxThinkTokens: maxThinkTokens,
    );
    generateCalls.add(prompt);
    if (responder != null) return responder!(prompt);
    if (chunks != null && chunks!.isNotEmpty) return chunks!.join();
    return response;
  }

  @override
  Stream<String> stream(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) {
    _ensureInitialized();
    _cancelled = false;
    _record(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
      enableThinking: enableThinking,
      maxThinkTokens: maxThinkTokens,
    );
    streamCalls.add(prompt);
    final parts = chunkResponder?.call(prompt) ?? chunks ?? [response];
    return _streamParts(parts);
  }

  Stream<String> _streamParts(List<String> parts) async* {
    for (final part in parts) {
      if (_cancelled) return;
      if (stepDelay > Duration.zero) {
        await Future<void>.delayed(stepDelay);
      } else {
        await Future<void>.value();
      }
      if (_cancelled) return;
      yield part;
    }
  }

  @override
  Future<void> cancel() async {
    cancelCount++;
    _cancelled = true;
  }

  @override
  Future<ProviderHealth> healthCheck() async {
    healthCheckCount++;
    return ProviderHealth(
      healthy: healthy && _initialized,
      message: healthy && _initialized
          ? 'mock provider ready'
          : (_initialized
                ? 'mock provider marked unhealthy'
                : 'not initialized'),
      checkedAt: DateTime.now().toUtc(),
    );
  }

  @override
  Future<ModelCapabilities> getCapabilities() async {
    capabilitiesCount++;
    return capabilities;
  }

  @override
  Future<void> dispose() async {
    disposeCount++;
    _initialized = false;
    _cancelled = false;
  }

  void _ensureInitialized() {
    if (!_initialized) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'provider has not been initialized',
      );
    }
  }

  void _record(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) {
    if (systemPrompt != null) systemPrompts.add(systemPrompt);
    if (grammarGbnf != null) grammars.add(grammarGbnf);
    this.stopSequences.add(List<String>.of(stopSequences));
    this.maxTokens.add(maxTokens);
    temperatures.add(temperature);
    this.enableThinking.add(enableThinking);
    this.maxThinkTokens.add(maxThinkTokens);
  }
}
