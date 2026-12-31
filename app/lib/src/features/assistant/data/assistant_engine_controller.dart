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

/// One installed model offered by the assistant's inline composer picker.
class AssistantModelChoice {
  const AssistantModelChoice({
    required this.id,
    required this.name,
    required this.available,
    this.quantization = '',
    this.minRamMb = 0,
    this.spec,
    this.entry,
  });

  final String id;
  final String name;
  final bool available;
  final String quantization;
  final int minRamMb;
  final ModelSpec? spec;
  final ModelRegistryEntry? entry;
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
  List<AssistantModelChoice> _modelChoices = const [];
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

  /// Installed models found on disk during the last selection resolution.
  List<AssistantModelChoice> get modelChoices =>
      List.unmodifiable(_modelChoices);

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
      final choices = _buildChoices(storage, registry);
      if (selectedId == null || selectedId.isEmpty) {
        _applySelection(
          modelId: null,
          spec: null,
          entry: null,
          path: null,
          available: false,
          overrides: const ModelOverrides(),
          choices: choices,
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
        choices: choices,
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
        choices: _modelChoices,
        error: error,
      );
    }
  }

  List<AssistantModelChoice> _buildChoices(
    ModelStorage storage,
    ModelRegistryStore registry,
  ) {
    ModelSpec? specForEntry(ModelRegistryEntry entry) {
      for (final spec in _catalog) {
        if (spec.id == entry.id || spec.id == entry.specId) {
          return spec;
        }
      }
      return null;
    }

    final choices = <String, AssistantModelChoice>{};
    for (final spec in _catalog) {
      final path = storage.modelFile(spec.id).path;
      if (!File(path).existsSync()) continue;
      ModelRegistryEntry? entry = registry.entry(spec.id);
      entry ??= _entryWithSpec(registry, spec.id);
      choices[spec.id] = AssistantModelChoice(
        id: spec.id,
        name: spec.name,
        available: true,
        quantization: entry != null && entry.quantization.isNotEmpty
            ? entry.quantization
            : spec.quantization,
        minRamMb: spec.minRamMb,
        spec: spec,
        entry: entry,
      );
    }
    for (final entry in registry.entries) {
      if (!entry.exists) continue;
      final spec = specForEntry(entry);
      final id = spec?.id ?? entry.id;
      if (choices.containsKey(id)) continue;
      choices[id] = AssistantModelChoice(
        id: id,
        name: spec?.name ?? entry.name,
        available: true,
        quantization: entry.quantization.isNotEmpty
            ? entry.quantization
            : (spec?.quantization ?? ''),
        minRamMb: spec != null && spec.minRamMb > 0
            ? spec.minRamMb
            : entry.minRamMb,
        spec: spec,
        entry: entry,
      );
    }
    final list = choices.values.toList(growable: false)
      ..sort((a, b) => a.name.toLowerCase().compareTo(b.name.toLowerCase()));
    return list;
  }

  static ModelRegistryEntry? _entryWithSpec(
    ModelRegistryStore registry,
    String specId,
  ) {
    for (final entry in registry.entries) {
      if (entry.specId == specId) return entry;
    }
    return null;
  }

  bool _sameChoices(
    List<AssistantModelChoice> a,
    List<AssistantModelChoice> b,
  ) {
    if (a.length != b.length) return false;
    for (var i = 0; i < a.length; i++) {
      if (a[i].id != b[i].id ||
          a[i].name != b[i].name ||
          a[i].available != b[i].available ||
          a[i].quantization != b[i].quantization ||
          a[i].minRamMb != b[i].minRamMb) {
        return false;
      }
    }
    return true;
  }

  void _applySelection({
    required String? modelId,
    required ModelSpec? spec,
    required ModelRegistryEntry? entry,
    required String? path,
    required bool available,
    required ModelOverrides overrides,
    required List<AssistantModelChoice> choices,
    Object? error,
  }) {
    final previous = _selectedOverrides;
    final choicesChanged = !_sameChoices(_modelChoices, choices);
    final changed =
        _selectedModelId != modelId ||
        _selectedSpec?.id != spec?.id ||
        _selectedEntry?.id != entry?.id ||
        _selectedModelPath != path ||
        _selectedAvailable != available ||
        choicesChanged ||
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
    _modelChoices = choices;
    _selectionResolved = true;
    if (error != null) {
      _inspectionWarning = '$error';
      debugPrint('Infinit assistant: model selection failed: $error');
    }
    if (changed && !_disposed) notifyListeners();
  }

  /// Selects an installed model without loading it, persisting the choice in
  /// the registry when the model has an entry.  Loading stays explicit.
  Future<void> selectModel(String? modelId) async {
    if (_disposed) return;
    final id = modelId == null || modelId.trim().isEmpty
        ? null
        : modelId.trim();
    _activeModelId = id;
    final wasLoading = _state == AssistantEngineState.loading;
    if (wasLoading) {
      // The in-flight load belongs to the previous selection. Invalidate it so
      // its result cannot publish under the new selection or later overwrite
      // the model loaded for the new one.
      _loadGeneration++;
      _activeLoad = null;
      _loaded = null;
      _state = AssistantEngineState.unloaded;
      _errorCode = null;
      _inspectionWarning = null;
    }
    try {
      final storage = _storage ??= ModelStorage(
        await ModelStorage.defaultDirectory(),
      );
      final registry = ModelRegistryStore.file(storage.registryFile());
      try {
        await registry.load();
      } catch (_) {
        // A corrupt or missing registry must not block selection.
      }
      if (id == null) {
        await registry.setActive(null);
      } else {
        final entry = registry.entry(id) ?? _entryWithSpec(registry, id);
        if (entry != null) await registry.setActive(entry.id);
      }
    } catch (_) {
      // Selection still resolves from the configured id and storage below.
    }
    if (_disposed) return;
    await resolveSelection();
    if (wasLoading && !_disposed && _state == AssistantEngineState.unloaded) {
      notifyListeners();
    }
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
    final selectedSpec = _selectedSpec;
    final selectedEntry = _selectedEntry;
    final selectedPath = _selectedModelPath;
    final selectedAvailable = _selectedAvailable;
    final selectedOverrides = _selectedOverrides;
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
    if (selectedAvailable != true) {
      await _releaseEngine();
      if (_disposed) return;
      _loaded = null;
      _state = AssistantEngineState.error;
      _errorCode = LlmException.modelLoad;
      _inspectionWarning =
          'model file is missing: ${selectedPath ?? selectedId}';
      debugPrint('Infinit assistant: $_inspectionWarning');
      notifyListeners();
      return;
    }

    final current = _loaded;
    if (_state == AssistantEngineState.loaded &&
        current != null &&
        current.modelId == selectedId &&
        current.path == selectedPath) {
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

    final path = selectedPath!;
    final overrides = selectedOverrides;
    final entry = selectedEntry;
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
      spec: selectedSpec,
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
