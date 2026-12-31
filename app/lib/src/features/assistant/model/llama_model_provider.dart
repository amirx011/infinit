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
  double? _loadedTemperature;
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
      _loadedTemperature = params.temperature;
      initializeCount++;
    } on LlmException catch (error) {
      throw _mapRuntimeError(error);
    } catch (error) {
      throw ModelProviderException('MODEL_UNAVAILABLE', '$error');
    }
  }

  Future<void> _applyRequestTemperature(double? requested) async {
    final target = requested ?? params.temperature;
    final current = _loadedTemperature ?? params.temperature;
    if ((target - current).abs() < 1e-9) return;
    if (reuseLoadedEngine) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'per-request temperature cannot be applied to a shared loaded engine',
      );
    }
    final adjusted = LlmParams(
      nCtx: params.nCtx,
      nThreads: params.nThreads,
      nGpuLayers: params.nGpuLayers,
      nBatch: params.nBatch,
      temperature: target,
      topP: params.topP,
      seed: params.seed,
    );
    try {
      await _engine.loadModel(modelPath, adjusted);
      _loadedTemperature = target;
      _initialized = true;
    } on LlmException catch (error) {
      _initialized = false;
      _loadedTemperature = null;
      throw _mapRuntimeError(error);
    } catch (error) {
      _initialized = false;
      _loadedTemperature = null;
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
    bool? enableThinking,
    int? maxThinkTokens,
  }) async {
    final chunks = await stream(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
      enableThinking: enableThinking,
      maxThinkTokens: maxThinkTokens,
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
    bool? enableThinking,
    int? maxThinkTokens,
  }) async* {
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'llama provider has been disposed',
      );
    }
    if (!_initialized) await initialize();
    await _applyRequestTemperature(temperature);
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
    final useThinking =
        (enableThinking ?? this.enableThinking) &&
        thinkingMode != kThinkingModeNone;
    final thinkLimit = maxThinkTokens ?? 512;
    final directive = AssistantPrompt.thinkingDirective(
      enableThinking: useThinking,
      thinkingMode: thinkingMode,
    );
    final prefill = AssistantPrompt.thinkingPrefill(
      enableThinking: useThinking,
      thinkingMode: thinkingMode,
    );
    final userPrompt =
        (wrapChatTemplate
            ? AssistantPrompt.formatUserTurn(
                userMessage: prompt,
                templateMode: templateMode,
                thinkingDirective: directive,
              )
            : prompt) +
        prefill;
    final stops = <String>[
      ...stopSequences,
      if (wrapChatTemplate)
        ...AssistantPrompt.stopSequencesFor(templateMode)
            .where((stop) => !stopSequences.contains(stop)),
    ];
    final budget = ThinkingBudget(
      enabled: useThinking,
      maxThinkTokens: thinkLimit,
      implicitThinking: implicitThinking,
    );
    final initialControl = _PhaseControl();
    await for (final chunk in _runPhase(
      promptDelta: userPrompt,
      grammarGbnf: grammarGbnf,
      stops: stops,
      budget: budget,
      maxOutputTokens: maxTokens,
      control: initialControl,
    )) {
      yield chunk;
    }
    if (initialControl.cancelled || !initialControl.cutoffHit) return;

    final answerControl = _PhaseControl();
    final answerBudget = ThinkingBudget(
      enabled: true,
      maxThinkTokens: 1 << 30,
      stripReopenedThink: true,
    );
    await for (final chunk in _runPhase(
      promptDelta: ThinkingBudgetFilter.closePromptDelta,
      grammarGbnf: null,
      stops: stops,
      budget: answerBudget,
      maxOutputTokens: maxTokens,
      control: answerControl,
    )) {
      yield chunk;
    }
  }

  Stream<String> _runPhase({
    required String promptDelta,
    required String? grammarGbnf,
    required List<String> stops,
    required ThinkingBudget budget,
    required int? maxOutputTokens,
    required _PhaseControl control,
  }) async* {
    final filter = budget.createFilter();
    var generated = 0;
    var completed = false;
    try {
      await for (final token in _engine.generate(
        promptDelta: promptDelta,
        grammarGbnf: grammarGbnf,
        stopSequences: stops,
      )) {
        if (control.cutoffHit || control.limitHit) continue;
        generated += 1;
        final visible = filter.add(token);
        if (visible.isNotEmpty) yield visible;
        if (filter.cutOff) {
          control.cutoffHit = true;
          await _engine.cancel();
        } else if (maxOutputTokens != null &&
            maxOutputTokens > 0 &&
            generated >= maxOutputTokens) {
          control.limitHit = true;
          await _engine.cancel();
        }
      }
      completed = true;
      if (!control.cutoffHit && !control.limitHit) {
        final tail = filter.finish();
        if (tail.isNotEmpty) yield tail;
      }
    } on LlmException catch (error) {
      if (error.isCancelled) {
        completed = true;
        if (!control.cutoffHit && !control.limitHit) {
          control.cancelled = true;
        }
        return;
      }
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
    _loadedTemperature = null;
  }
}

class _PhaseControl {
  bool cutoffHit = false;
  bool limitHit = false;
  bool cancelled = false;
}
