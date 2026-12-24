import 'dart:async';
import '../catalog/model_catalog.dart';
import '../data/ffi_llm_engine.dart';
import '../data/llm_engine.dart';
import '../harness/thinking_budget.dart';
import '../orchestrator/assistant_prompt.dart';
import '../orchestrator/chat_template.dart';
import 'model_provider.dart';

/// [ModelProvider] adapter over the existing worker-isolate [LlmEngine].
/// Inference always runs through [FfiLlmEngine] in production, never on the
/// UI isolate, and streamed reasoning blocks are filtered before reaching the
/// orchestrator.
class LlamaModelProvider implements ModelProvider {
  LlamaModelProvider({
    required this.modelPath,
    LlmEngine? engine,
    this.params = const LlmParams(),
    this.templateMode = kChatTemplateChatml,
    this.wrapChatTemplate = true,
    this.implicitThinking = false,
    this.enableThinking = false,
    this.thinkingMode = kThinkingModeNone,
    this.reuseLoadedEngine = false,
    String? systemPrompt,
  }) : _engine = engine ?? FfiLlmEngine(),
       _systemPrompt = systemPrompt;

  final String modelPath;
  final LlmParams params;
  final String templateMode;
  final bool wrapChatTemplate;
  final bool implicitThinking;
  final bool enableThinking;
  final String thinkingMode;

  /// When true the shared [LlmEngine] is already resident in its worker
  /// isolate (loaded by [AssistantEngineController]); initialization only
  /// marks the provider ready and never reloads the GGUF.
  final bool reuseLoadedEngine;
  final LlmEngine _engine;
  String? _systemPrompt;
  bool _initialized = false;
  bool _disposed = false;
  int initializeCount = 0;
  int cancelCount = 0;

  LlmEngine get engine => _engine;

  @override
  String get id => 'llama';

  @override
  Future<void> initialize() async {
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'llama provider has been disposed',
      );
    }
    if (_initialized) return;
    if (reuseLoadedEngine) {
      _initialized = true;
      initializeCount++;
      return;
    }
    try {
      await _engine.loadModel(modelPath, params);
      _initialized = true;
      initializeCount++;
    } on LlmException catch (error) {
      throw _mapRuntimeError(error);
    } catch (error) {
      throw ModelProviderException('MODEL_UNAVAILABLE', '$error');
    }
  }

  static ModelProviderException _mapRuntimeError(LlmException error) {
    if (error.code == LlmException.contextFull || error.statusCode == 6) {
      return ModelProviderException(
        'CONTEXT_FULL',
        error.message ?? 'The model context window is full; increase n_ctx.',
      );
    }
    return ModelProviderException('MODEL_UNAVAILABLE', error.message ?? error.code);
  }

  @override
  Future<String> generate(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
  }) async {
    final chunks = await stream(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
    ).toList();
    return chunks.join();
  }

  @override
  Stream<String> stream(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
  }) async* {
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'llama provider has been disposed',
      );
    }
    if (!_initialized) await initialize();
    final basePrompt = systemPrompt ?? _systemPrompt ?? AssistantPrompt.explainerSystemPrompt;
    try {
      final prefixed = wrapChatTemplate
          ? AssistantPrompt.wrapSystemPrompt(
              base: basePrompt,
              templateMode: templateMode,
            )
          : basePrompt;
      await _engine.setSystemPrefix(prefixed);
      await _engine.resetSession();
    } on LlmException catch (error) {
      throw _mapRuntimeError(error);
    }
    final directive = AssistantPrompt.thinkingDirective(
      enableThinking: enableThinking,
      thinkingMode: thinkingMode,
    );
    final userPrompt = wrapChatTemplate
        ? AssistantPrompt.formatUserTurn(
            userMessage: prompt,
            templateMode: templateMode,
            thinkingDirective: directive,
          )
        : prompt;
    final stops = <String>[
      ...stopSequences,
      if (wrapChatTemplate)
        ...AssistantPrompt.stopSequencesFor(templateMode)
            .where((stop) => !stopSequences.contains(stop)),
    ];
    final filter = ThinkingBudget(
      enabled: false,
      maxThinkTokens: 0,
      implicitThinking: implicitThinking,
      stripReopenedThink: true,
    ).createFilter();
    var completed = false;
    try {
      await for (final token in _engine.generate(
        promptDelta: userPrompt,
        grammarGbnf: grammarGbnf,
        stopSequences: stops,
      )) {
        final visible = filter.add(token);
        if (visible.isNotEmpty) yield visible;
      }
      completed = true;
      final tail = filter.finish();
      if (tail.isNotEmpty) yield tail;
    } on LlmException catch (error) {
      if (error.isCancelled) return;
      throw _mapRuntimeError(error);
    } finally {
      if (!completed) {
        try {
          await _engine.cancel();
        } catch (_) {}
      }
    }
  }

  @override
  Future<void> cancel() async {
    cancelCount++;
    try {
      await _engine.cancel();
    } catch (_) {}
  }

  @override
  Future<ProviderHealth> healthCheck() async {
    final healthy = _initialized && !_disposed;
    return ProviderHealth(
      healthy: healthy,
      message: healthy ? 'llama model loaded' : 'llama model is not loaded',
      checkedAt: DateTime.now().toUtc(),
    );
  }

  @override
  Future<ModelCapabilities> getCapabilities() async => ModelCapabilities(
    providerId: id,
    modelId: _modelFileLabel(modelPath),
    streaming: true,
    local: true,
    maxContextTokens: params.nCtx,
    modalities: const ['text'],
    metadata: {
      'template_mode': templateMode,
      'worker_isolate': true,
      'thinking_filtered': true,
    },
  );

  static String _modelFileLabel(String path) {
    final normalized = path.replaceAll('\\', '/');
    final index = normalized.lastIndexOf('/');
    return index < 0 ? path : normalized.substring(index + 1);
  }

  @override
  Future<void> dispose() async {
    if (_disposed) return;
    _disposed = true;
    await cancel();
    try {
      await _engine.dispose();
    } catch (_) {}
    _initialized = false;
  }
}
