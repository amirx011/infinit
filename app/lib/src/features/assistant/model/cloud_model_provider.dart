// ignore_for_file: prefer_initializing_formals
import 'dart:async';

import 'http_transport.dart';
import 'model_provider.dart';
import 'openai_compatible_provider.dart';

/// Opt-in cloud model adapter.  Disabled by default; every operation fails
/// with `MODEL_UNAVAILABLE` until the caller explicitly enables it with
/// `enabled: true` (and normally supplies a key from [SecureApiKeyStore]).
class CloudModelProvider implements ModelProvider, RemoteModelProvider {
  CloudModelProvider({
    required this.baseUrl,
    required this.modelId,
    this.enabled = false,
    HttpTransport? transport,
    String? apiKey,
    Future<String?> Function()? apiKeyProvider,
    this.timeout = const Duration(seconds: 45),
    this.defaultMaxTokens = 768,
    this.temperature = 0.2,
  }) : _transport = transport,
       _apiKey = apiKey,
       _apiKeyProvider = apiKeyProvider;

  final String baseUrl;
  final String modelId;
  final bool enabled;
  final Duration timeout;
  final int defaultMaxTokens;
  final double temperature;
  final HttpTransport? _transport;
  final String? _apiKey;
  final Future<String?> Function()? _apiKeyProvider;
  OpenAICompatibleProvider? _delegate;
  bool _disposed = false;
  int blockedCalls = 0;

  OpenAICompatibleProvider _requireDelegate() {
    if (!enabled) {
      blockedCalls++;
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'cloud model provider is disabled by default; explicit opt-in is '
        'required before any remote request is made',
      );
    }
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'cloud provider has been disposed',
      );
    }
    return _delegate ??= OpenAICompatibleProvider(
      baseUrl: baseUrl,
      modelId: modelId,
      transport: _transport,
      apiKey: _apiKey,
      apiKeyProvider: _apiKeyProvider,
      allowRemote: true,
      timeout: timeout,
      defaultMaxTokens: defaultMaxTokens,
      temperature: temperature,
      providerId: 'cloud',
    );
  }

  @override
  String get id => 'cloud';

  @override
  bool get requiresCloud => true;

  @override
  Future<void> initialize() async {
    final delegate = _requireDelegate();
    await delegate.initialize();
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
    final delegate = _requireDelegate();
    return delegate.generate(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
      enableThinking: enableThinking,
      maxThinkTokens: maxThinkTokens,
    );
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
    if (!enabled) {
      blockedCalls++;
      return Stream<String>.error(
        const ModelProviderException(
          'MODEL_UNAVAILABLE',
          'cloud model provider is disabled by default; explicit opt-in is '
          'required before any remote request is made',
        ),
      );
    }
    if (_disposed) {
      return Stream<String>.error(
        const ModelProviderException(
          'MODEL_UNAVAILABLE',
          'cloud provider has been disposed',
        ),
      );
    }
    final delegate = _requireDelegate();
    return delegate.stream(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
      enableThinking: enableThinking,
      maxThinkTokens: maxThinkTokens,
    );
  }

  @override
  Future<void> cancel() async {
    await _delegate?.cancel();
  }

  @override
  Future<ProviderHealth> healthCheck() async {
    if (!enabled) {
      blockedCalls++;
      return ProviderHealth(
        healthy: false,
        message: 'cloud model provider is disabled by default',
        checkedAt: DateTime.now().toUtc(),
      );
    }
    if (_disposed) {
      return const ProviderHealth(healthy: false, message: 'disposed');
    }
    final delegate = _requireDelegate();
    return delegate.healthCheck();
  }

  @override
  Future<ModelCapabilities> getCapabilities() async {
    if (!enabled) {
      blockedCalls++;
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'cloud model provider is disabled by default',
      );
    }
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'cloud provider has been disposed',
      );
    }
    return ModelCapabilities(
      providerId: 'cloud',
      modelId: modelId,
      streaming: true,
      local: false,
      maxContextTokens: 8192,
      modalities: const ['text'],
      metadata: const {'opt_in': true},
    );
  }

  @override
  Future<void> dispose() async {
    if (_disposed) return;
    _disposed = true;
    await _delegate?.dispose();
  }
}
