import 'dart:async';
import 'dart:io';

import 'package:flutter/foundation.dart';

import '../catalog/model_catalog.dart';
import 'ffi_llm_engine.dart';
import 'gguf_inspector.dart';
import 'llm_engine.dart';
import 'model_downloader.dart';
import 'model_registry.dart';
import 'resource_profile.dart';

/// Explicit lifecycle of the shared local LLM runtime.
enum AssistantEngineState { unloaded, loading, loaded, error }

/// Metadata for the model currently occupying native memory.
class AssistantLoadedModel {
  const AssistantLoadedModel({
    required this.modelId,
    required this.path,
    required this.overrides,
    this.spec,
    this.entry,
    this.info,
  });

  final String modelId;
  final String path;
  final ModelOverrides overrides;
  final ModelSpec? spec;
  final ModelRegistryEntry? entry;
  final GgufInfo? info;
}

/// Owns the single [LlmEngine] shared by the standalone assistant page and the
/// global floating assistant host.
///
/// Loading is never automatic: the caller must explicitly invoke
/// [loadActiveModel].  The controller keeps the selected model metadata handy
/// so the UI can show its name and RAM requirement before that happens.
class AssistantEngineController extends ChangeNotifier {
  AssistantEngineController({
    LlmEngine? engine,
    ModelStorage? storage,
    List<ModelSpec> catalog = kModelCatalog,
    GgufInspector? ggufInspector,
    ResourceProfileDetector? profileDetector,
    this.idleTimeout = const Duration(minutes: 5),
  }) : _engine = engine,
       _ownsEngine = engine == null,
       _storage = storage,
       _catalog = catalog,
       _ggufInspector = ggufInspector,
       _profileDetector = profileDetector ?? const ResourceProfileDetector();

  final bool _ownsEngine;

  /// Idle delay after which a loaded model is freed. `null` disables the
  /// timer; production creates the app-level controller with the 5 minute
  /// default.
  final Duration? idleTimeout;

  LlmEngine? _engine;
  ModelStorage? _storage;
  List<ModelSpec> _catalog;
  GgufInspector? _ggufInspector;
  final ResourceProfileDetector _profileDetector;
  String? _activeModelId;
  int _llmThreads = 0;
  int _llmMaxCtx = 4096;
  ResourceProfile _resourceProfile = ResourceProfile.unknown;
  bool _profileDetected = false;
  ModelLoadDecision? _lastLoadDecision;
  bool _loadConfirmationRequired = false;

  AssistantEngineState _state = AssistantEngineState.unloaded;
  String? _errorCode;
  String? _inspectionWarning;
  AssistantLoadedModel? _loaded;
  Timer? _idleTimer;
  Future<void>? _activeLoad;
  int _loadGeneration = 0;
  int _selectionGeneration = 0;

  String? _selectedModelId;
  ModelSpec? _selectedSpec;
  ModelRegistryEntry? _selectedEntry;
  String? _selectedModelPath;
  bool _selectedAvailable = false;
  ModelOverrides _selectedOverrides = const ModelOverrides();
  bool _disposed = false;
  bool _selectionResolved = false;

  AssistantEngineState get state => _state;
  bool get selectionResolved => _selectionResolved;
  String? get errorCode => _errorCode;
  String? get inspectionWarning => _inspectionWarning;
  bool get isLoaded => _state == AssistantEngineState.loaded;
  bool get isLoading => _state == AssistantEngineState.loading;
  bool get isBusy => _state == AssistantEngineState.loading;

  AssistantLoadedModel? get loaded => _loaded;
  String? get loadedModelId => _loaded?.modelId;
  String? get loadedPath => _loaded?.path;
  ModelSpec? get loadedSpec => _loaded?.spec;
  ModelOverrides get loadedOverrides =>
      _loaded?.overrides ?? const ModelOverrides();
  GgufInfo? get loadedInfo => _loaded?.info;

  ResourceProfile get resourceProfile => _resourceProfile;
  bool get profileDetected => _profileDetected;
  ModelLoadDecision? get lastLoadDecision => _lastLoadDecision;
  bool get loadConfirmationRequired => _loadConfirmationRequired;

  int get effectiveThreads => _resourceProfile.resolveThreads(_llmThreads);
  int get effectiveContextWindow => _resourceProfile.clampContext(_llmMaxCtx);

  LlmEngine? get engineOrNull => _engine;
  LlmEngine get engine => _engine ??= FfiLlmEngine();

  ModelStorage? get resolvedStorage => _storage;
  List<ModelSpec> get catalog => List.unmodifiable(_catalog);

  String? get selectedModelId => _selectedModelId;
  ModelSpec? get selectedSpec => _selectedSpec;
  ModelRegistryEntry? get selectedEntry => _selectedEntry;
  String? get selectedModelPath => _selectedModelPath;
  bool get selectedAvailable => _selectedAvailable;
  ModelOverrides get selectedOverrides => _selectedOverrides;

  String get selectedName =>
      _selectedSpec?.name ?? _selectedEntry?.name ?? _selectedModelId ?? '';

  int get selectedMinRamMb {
    final spec = _selectedSpec;
    if (spec != null && spec.minRamMb > 0) return spec.minRamMb;
    return _selectedEntry?.minRamMb ?? 0;
  }

  int get selectedSizeBytes {
    final spec = _selectedSpec;
    if (spec != null && spec.sizeBytes > 0) return spec.sizeBytes;
    return _selectedEntry?.sizeBytes ?? 0;
  }

  /// Updates the runtime configuration used by the next explicit load.
  ///
  /// This never loads or reloads a model by itself.
  void configure({
    required String? activeModelId,
    ModelStorage? storage,
    List<ModelSpec>? catalog,
    GgufInspector? ggufInspector,
    int llmThreads = 0,
    int llmMaxCtx = 4096,
    ResourceProfile? resourceProfile,
  }) {
    _activeModelId = activeModelId == null || activeModelId.isEmpty
        ? null
        : activeModelId;
    if (storage != null) _storage = storage;
    if (catalog != null) _catalog = catalog;
    if (ggufInspector != null) _ggufInspector = ggufInspector;
    _llmThreads = llmThreads;
    _llmMaxCtx = llmMaxCtx;
    if (resourceProfile != null) {
      _resourceProfile = resourceProfile;
      _profileDetected = true;
    }
  }

  /// Clears a pending low-memory load confirmation after the user cancels it.
  void clearLoadConfirmation() {
    if (_disposed || !_loadConfirmationRequired) return;
    _loadConfirmationRequired = false;
    _inspectionWarning = null;
    notifyListeners();
  }

  /// Applies an already resolved resource profile (used by tests and after
  /// asynchronous detection).
  void setResourceProfile(ResourceProfile profile) {
    if (_disposed) return;
    _resourceProfile = profile;
    _profileDetected = true;
    _lastLoadDecision = profile.evaluateLoad(
      requiredRamMb: selectedMinRamMb,
      fileSizeBytes: selectedSizeBytes,
    );
    notifyListeners();
  }

  /// Detects the real device memory/CPU budget: `/proc/meminfo` on Linux,
  /// Android's native memory channel or device caps.  Runs asynchronously and
  /// never loads a model by itself.
  Future<ResourceProfile> detectResourceProfile({
    ResourceProfileDetector? detector,
    LlmEngine? engine,
  }) async {
    final activeDetector = detector ?? _profileDetector;
    try {
      final profile = await activeDetector.detect(engine: engine ?? _engine);
      if (_disposed) return profile;
      _resourceProfile = profile;
      _profileDetected = true;
      _lastLoadDecision = profile.evaluateLoad(
        requiredRamMb: selectedMinRamMb,
        fileSizeBytes: selectedSizeBytes,
      );
      notifyListeners();
      return profile;
    } catch (error) {
      debugPrint('Infinit assistant: resource profile detection failed: $error');
      return _resourceProfile;
    }
  }

  /// Resolves the explicitly selected model from settings/registry without
  /// touching the LLM engine.
  Future<void> resolveSelection() async {
    final generation = ++_selectionGeneration;
    try {
      final storage = _storage ??= ModelStorage(
        await ModelStorage.defaultDirectory(),
      );
      final registry = ModelRegistryStore.file(storage.registryFile());
      try {
        await registry.load();
      } catch (_) {
        // A corrupt or missing registry still allows direct storage lookups.
      }
      if (_disposed || generation != _selectionGeneration) return;

      final configured = _activeModelId;
      final selectedId = (configured != null && configured.isNotEmpty)
          ? configured
          : registry.activeModelId;
      if (selectedId == null || selectedId.isEmpty) {
        _applySelection(
          modelId: null,
          spec: null,
          entry: null,
          path: null,
          available: false,
          overrides: const ModelOverrides(),
        );
        return;
      }

      ModelRegistryEntry? entry = registry.entry(selectedId);
      if (entry == null) {
        for (final candidate in registry.entries) {
          if (candidate.specId == selectedId) {
            entry = candidate;
            break;
          }
        }
      }
      ModelSpec? spec;
      for (final candidate in _catalog) {
        if (candidate.id == selectedId ||
            (entry != null &&
                (candidate.id == entry.id ||
                    (entry.specId != null && candidate.id == entry.specId)))) {
          spec = candidate;
          break;
        }
      }
      final path = entry != null && entry.localPath.isNotEmpty
          ? entry.localPath
          : storage.modelFile(selectedId).path;
      final available = path.isNotEmpty && File(path).existsSync();
      _applySelection(
        modelId: selectedId,
        spec: spec,
        entry: entry,
        path: path,
        available: available,
        overrides: entry?.overrides ?? const ModelOverrides(),
      );
    } catch (error) {
      if (_disposed || generation != _selectionGeneration) return;
      _applySelection(
        modelId: _activeModelId,
        spec: null,
        entry: null,
        path: null,
        available: false,
        overrides: const ModelOverrides(),
        error: error,
      );
    }
  }

  void _applySelection({
    required String? modelId,
    required ModelSpec? spec,
    required ModelRegistryEntry? entry,
    required String? path,
    required bool available,
    required ModelOverrides overrides,
    Object? error,
  }) {
    final previous = _selectedOverrides;
    final changed =
        _selectedModelId != modelId ||
        _selectedSpec?.id != spec?.id ||
        _selectedEntry?.id != entry?.id ||
        _selectedModelPath != path ||
        _selectedAvailable != available ||
        previous.chatTemplateMode != overrides.chatTemplateMode ||
        previous.enableToolCalling != overrides.enableToolCalling ||
        previous.enableThinking != overrides.enableThinking ||
        previous.nCtx != overrides.nCtx;
    _selectedModelId = modelId;
    _selectedSpec = spec;
    _selectedEntry = entry;
    _selectedModelPath = path;
    _selectedAvailable = available;
    _selectedOverrides = overrides;
    _selectionResolved = true;
    if (error != null) {
      _inspectionWarning = '$error';
      debugPrint('Infinit assistant: model selection failed: $error');
    }
    if (changed && !_disposed) notifyListeners();
  }

  /// Explicitly loads the selected model.  Concurrent calls share one load.
  Future<void> loadActiveModel({bool confirm = false}) {
    final active = _activeLoad;
    if (active != null) return active;
    final future = _loadActiveModelInternal(confirm: confirm);
    _activeLoad = future;
    future.whenComplete(() {
      if (identical(_activeLoad, future)) _activeLoad = null;
    }).ignore();
    return future;
  }

  Future<void> _loadActiveModelInternal({bool confirm = false}) async {
    cancelIdleUnload();
    await resolveSelection();
    if (_disposed) return;

    final selectedId = _selectedModelId;
    if (selectedId == null || selectedId.isEmpty) {
      await _releaseEngine();
      if (_disposed) return;
      _loaded = null;
      _state = AssistantEngineState.unloaded;
      _errorCode = null;
      _inspectionWarning = null;
      notifyListeners();
      return;
    }
    if (_selectedAvailable != true) {
      await _releaseEngine();
      if (_disposed) return;
      _loaded = null;
      _state = AssistantEngineState.error;
      _errorCode = LlmException.modelLoad;
      _inspectionWarning =
          'model file is missing: ${_selectedModelPath ?? selectedId}';
      debugPrint('Infinit assistant: $_inspectionWarning');
      notifyListeners();
      return;
    }

    final current = _loaded;
    if (_state == AssistantEngineState.loaded &&
        current != null &&
        current.modelId == selectedId &&
        current.path == _selectedModelPath) {
      return;
    }

    final decision = _resourceProfile.evaluateLoad(
      requiredRamMb: selectedMinRamMb,
      fileSizeBytes: selectedSizeBytes,
    );
    _lastLoadDecision = decision;
    _loadConfirmationRequired = decision.confirmRequired;
    if (!decision.allowed) {
      await _releaseEngine();
      if (_disposed) return;
      _loaded = null;
      _state = AssistantEngineState.error;
      _loadConfirmationRequired = false;
      _errorCode = LlmException.outOfMemory;
      _inspectionWarning = decision.message.isEmpty
          ? 'resource profile rejected this model'
          : decision.message;
      notifyListeners();
      return;
    }
    if (decision.confirmRequired && !confirm) {
      await _releaseEngine();
      if (_disposed) return;
      _loaded = null;
      _loadConfirmationRequired = true;
      _state = AssistantEngineState.unloaded;
      _errorCode = null;
      _inspectionWarning = decision.message.isEmpty
          ? 'low memory confirmation required'
          : decision.message;
      notifyListeners();
      return;
    }
    _loadConfirmationRequired = false;

    final generation = ++_loadGeneration;
    _state = AssistantEngineState.loading;
    _errorCode = null;
    _loaded = null;
    notifyListeners();

    final path = _selectedModelPath!;
    final overrides = _selectedOverrides;
    final entry = _selectedEntry;
    final requestedCtx = entry != null ? overrides.nCtx : _llmMaxCtx;
    final nCtx = _resourceProfile.clampContext(requestedCtx);
    final nThreads = _resourceProfile.resolveThreads(_llmThreads);
    final engine = _engine ??= FfiLlmEngine();
    try {
      await engine.loadModel(
        path,
        LlmParams(nCtx: nCtx, nThreads: nThreads),
      );
    } catch (error) {
      if (_disposed || generation != _loadGeneration) return;
      final code = error is LlmException ? error.code : LlmException.modelLoad;
      _state = AssistantEngineState.error;
      _errorCode = code;
      _inspectionWarning = '$error';
      debugPrint('Infinit assistant: model load failed: $error');
      notifyListeners();
      return;
    }
    if (_disposed || generation != _loadGeneration) {
      // A newer load replaces the context or unload/dispose owns release;
      // unloading here would free the newer load's model.
      return;
    }

    GgufInfo? info;
    String? warning;
    try {
      info = await (_ggufInspector ?? inspectGguf)(path);
      if (!info.valid && info.error != null && info.error!.isNotEmpty) {
        warning = info.error;
        debugPrint(
          'Infinit assistant: GGUF inspection failed for $path: ${info.error}',
        );
      }
    } catch (error) {
      warning = '$error';
      debugPrint('Infinit assistant: GGUF inspection failed for $path: $error');
    }
    if (_disposed || generation != _loadGeneration) {
      return;
    }

    _loaded = AssistantLoadedModel(
      modelId: selectedId,
      path: path,
      overrides: overrides,
      spec: _selectedSpec,
      entry: entry,
      info: info,
    );
    _inspectionWarning = warning;
    _state = AssistantEngineState.loaded;
    _errorCode = null;
    notifyListeners();
  }

  /// Frees the model context while keeping the controller ready for a later
  /// explicit load.
  Future<void> unloadModel() async {
    _loadGeneration++;
    _activeLoad = null;
    cancelIdleUnload();
    await _releaseEngine();
    if (_disposed) return;
    final changed =
        _state != AssistantEngineState.unloaded ||
        _loaded != null ||
        _errorCode != null;
    _loaded = null;
    _state = AssistantEngineState.unloaded;
    _errorCode = null;
    _inspectionWarning = null;
    if (changed) notifyListeners();
  }

  Future<void> _releaseEngine() async {
    final engine = _engine;
    if (engine == null) return;
    try {
      await engine.cancel();
    } catch (_) {
      // Nothing in flight is a valid state.
    }
    try {
      await engine.unloadModel();
    } catch (_) {
      // Best effort: the worker may already have dropped its context.
    }
  }

  /// Arms the optional idle unload timer.  Call after the panel closes or a
  /// turn finishes.
  void scheduleIdleUnload() {
    _idleTimer?.cancel();
    _idleTimer = null;
    final timeout = idleTimeout;
    if (_disposed || timeout == null || _state != AssistantEngineState.loaded) {
      return;
    }
    _idleTimer = Timer(timeout, () {
      _idleTimer = null;
      if (!_disposed) unawaited(unloadModel());
    });
  }

  void cancelIdleUnload() {
    _idleTimer?.cancel();
    _idleTimer = null;
  }

  @override
  void dispose() {
    _disposed = true;
    cancelIdleUnload();
    _loadGeneration++;
    if (_ownsEngine) {
      final engine = _engine;
      _engine = null;
      if (engine != null) unawaited(engine.dispose().catchError((_) {}));
    }
    super.dispose();
  }
}
