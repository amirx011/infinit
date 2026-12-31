/// Marker for providers that perform remote/cloud requests and therefore must
/// be blocked when cloud access is disabled in privacy settings.
abstract interface class RemoteModelProvider {
  bool get requiresCloud;
}

/// Abstract boundary between the deterministic orchestrator and any model
/// backend (local llama.cpp, OpenAI-compatible, cloud or a deterministic mock).
abstract class ModelProvider {
  /// Stable provider identifier, e.g. `mock`, `llama`, `ollama`.
  String get id;

  /// Loads/prepares the provider.  Safe to call more than once.
  Future<void> initialize();

  /// Generates one complete completion.  No tool calls are executed here.
  Future<String> generate(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  });

  /// Pull-based streaming generation.  The caller owns the subscription and
  /// can stop it early by cancelling or cancelling the subscription.
  Stream<String> stream(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  });

  /// Cooperatively cancels the active generation, if any.
  Future<void> cancel();

  /// Verifies the provider is usable.  Must not perform inference.
  Future<ProviderHealth> healthCheck();

  /// Capabilities advertised by the provider.
  Future<ModelCapabilities> getCapabilities();

  /// Releases native/session resources.  Safe to call more than once.
  Future<void> dispose();
}

class ModelCapabilities {
  const ModelCapabilities({
    required this.providerId,
    required this.modelId,
    this.streaming = true,
    this.local = true,
    this.maxContextTokens = 4096,
    this.modalities = const ['text'],
    this.metadata = const {},
  });

  final String providerId;
  final String modelId;
  final bool streaming;
  final bool local;
  final int maxContextTokens;
  final List<String> modalities;
  final Map<String, dynamic> metadata;

  factory ModelCapabilities.fromJson(Map<String, dynamic> json) =>
      ModelCapabilities(
        providerId: '${json['provider_id'] ?? ''}',
        modelId: '${json['model_id'] ?? ''}',
        streaming: json['streaming'] != false,
        local: json['local'] != false,
        maxContextTokens: switch (json['max_context_tokens']) {
          final int value => value,
          final num value => value.toInt(),
          final String value => int.tryParse(value) ?? 4096,
          _ => 4096,
        },
        modalities: [
          if (json['modalities'] is List)
            for (final item in json['modalities'] as List)
              if (item is String) item,
        ],
        metadata: json['metadata'] is Map
            ? Map<String, dynamic>.from(json['metadata'] as Map)
            : const {},
      );

  Map<String, dynamic> toJson() => {
    'provider_id': providerId,
    'model_id': modelId,
    'streaming': streaming,
    'local': local,
    'max_context_tokens': maxContextTokens,
    'modalities': modalities,
    'metadata': metadata,
  };
}

class ProviderHealth {
  const ProviderHealth({
    required this.healthy,
    this.message = '',
    this.checkedAt,
  });

  final bool healthy;
  final String message;
  final DateTime? checkedAt;

  Map<String, dynamic> toJson() => {
    'healthy': healthy,
    'message': message,
    if (checkedAt != null) 'checked_at': checkedAt!.toUtc().toIso8601String(),
  };
}

class ModelProviderException implements Exception {
  const ModelProviderException(this.code, [this.message = '']);

  final String code;
  final String message;

  @override
  String toString() =>
      'ModelProviderException($code${message.isEmpty ? '' : ': $message'})';
}
