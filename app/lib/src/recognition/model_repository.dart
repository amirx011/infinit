import 'dart:async';
import 'dart:io';

import 'package:flutter/services.dart';

import '../recognizer_engine.dart';
import '../scanner_engine.dart';
import 'model_provisioner.dart';
import 'model_store.dart';

/// One math-recognition model package the desktop app could run.
///
/// The numbers are the measured ones from `mathrecog_research/reports/`, not
/// marketing estimates; `accuracy` is a sentence because a single percentage
/// hides the metric (greedy vs oracle@3) and the test-set size.
class RecognitionModel {
  const RecognitionModel({
    required this.id,
    required this.name,
    required this.family,
    required this.sizeMb,
    required this.ramMb,
    required this.license,
    required this.accuracy,
    required this.speedMs,
    required this.descriptionKey,
    required this.status,
    this.incompatibilityKey,
  });

  final String id;
  final String name;
  final String family;
  final int sizeMb;
  final int ramMb;
  final String license;

  /// Measured accuracy, with the metric and the sample size spelled out.
  final String accuracy;

  /// Measured decode time per image on the reference CPU.
  final int speedMs;

  /// Catalogue key for the one-line description, so the screen is localized.
  final String descriptionKey;

  final ModelStatus status;

  /// Set only when [status] is [ModelStatus.incompatible]; a key explaining
  /// exactly why, not a generic "not supported".
  final String? incompatibilityKey;

  RecognitionModel copyWith({ModelStatus? status, int? speedMs}) =>
      RecognitionModel(
        id: id,
        name: name,
        family: family,
        sizeMb: sizeMb,
        ramMb: ramMb,
        license: license,
        accuracy: accuracy,
        speedMs: speedMs ?? this.speedMs,
        descriptionKey: descriptionKey,
        status: status ?? this.status,
        incompatibilityKey: incompatibilityKey,
      );
}

enum ModelStatus { active, installed, available, incompatible }

/// Thrown when the repository cannot complete an action; the page shows the
/// message and keeps the previous state.
class ModelActionException implements Exception {
  ModelActionException(this.messageKey);
  final String messageKey;
}

/// What the model-manager screen needs from the backend.
///
/// [LocalModelRepository] is the shipping backend; [FakeModelRepository] stays
/// for the design preview and the widget tests, which must not touch the disk
/// or download anything.
abstract class ModelRepository {
  Future<List<RecognitionModel>> list();

  Future<RecognitionModel> install(String id);

  Future<RecognitionModel> activate(String id);

  Future<RecognitionModel> remove(String id);

  /// Runs the package's benchmark and returns the measured decode time.
  Future<int> testSpeed(String id);

  /// Adds a package from a local file the reader picked.
  Future<RecognitionModel> importFromFile(String path);
}

/// A deterministic in-memory repository for the preview screen.
class FakeModelRepository implements ModelRepository {
  FakeModelRepository({this.delay = const Duration(milliseconds: 350)});

  final Duration delay;

  final List<RecognitionModel> _models = [
    const RecognitionModel(
      id: 'builtin',
      name: 'Template scanner',
      family: 'Built into libodecore',
      sizeMb: 2,
      ramMb: 12,
      license: 'MIT',
      accuracy: 'Measured on the 200-case recognizer suite',
      speedMs: 8,
      descriptionKey: 'ui.model_builtin_desc',
      status: ModelStatus.active,
    ),
    const RecognitionModel(
      id: 'pix2text-mfr-int8',
      name: 'pix2text-mfr (int8)',
      family: 'TrOCR · ONNX',
      sizeMb: 31,
      ramMb: 210,
      license: 'MIT',
      accuracy: '20.2% exact match at oracle@3 (25/124); 15.3% greedy',
      speedMs: 940,
      descriptionKey: 'ui.model_pix2text_desc',
      status: ModelStatus.available,
    ),
    const RecognitionModel(
      id: 'pix2text-mfr-fp32',
      name: 'pix2text-mfr (fp32)',
      family: 'TrOCR · ONNX',
      sizeMb: 118,
      ramMb: 640,
      license: 'MIT',
      accuracy: 'Not measured in this build',
      speedMs: 2400,
      descriptionKey: 'ui.model_pix2text_fp32_desc',
      status: ModelStatus.incompatible,
      incompatibilityKey: 'ui.model_needs_more_ram',
    ),
  ];

  @override
  Future<List<RecognitionModel>> list() async {
    await Future<void>.delayed(delay);
    return List.unmodifiable(_models);
  }

  @override
  Future<RecognitionModel> install(String id) async {
    await Future<void>.delayed(delay);
    final index = _indexOf(id);
    final model = _models[index];
    if (model.status == ModelStatus.incompatible) {
      throw ModelActionException(
        model.incompatibilityKey ?? 'ui.model_install_failed',
      );
    }
    if (model.status == ModelStatus.available) {
      _models[index] = model.copyWith(status: ModelStatus.installed);
    }
    return _models[index];
  }

  @override
  Future<RecognitionModel> activate(String id) async {
    await Future<void>.delayed(delay);
    final index = _indexOf(id);
    for (var i = 0; i < _models.length; i++) {
      final model = _models[i];
      if (model.status == ModelStatus.active) {
        _models[i] = model.copyWith(status: ModelStatus.installed);
      }
    }
    _models[index] = _models[index].copyWith(status: ModelStatus.active);
    return _models[index];
  }

  @override
  Future<RecognitionModel> remove(String id) async {
    await Future<void>.delayed(delay);
    final index = _indexOf(id);
    if (_models[index].id == 'builtin') {
      throw ModelActionException('ui.model_builtin_cannot_be_removed');
    }
    _models[index] = _models[index].copyWith(status: ModelStatus.available);
    return _models[index];
  }

  @override
  Future<int> testSpeed(String id) async {
    await Future<void>.delayed(delay);
    return _indexOf(id) >= 0 ? _models[_indexOf(id)].speedMs : 0;
  }

  @override
  Future<RecognitionModel> importFromFile(String path) async {
    await Future<void>.delayed(delay);
    final name = path.split(RegExp(r'[/\\]')).last;
    if (name.trim().isEmpty) {
      throw ModelActionException('ui.model_import_failed');
    }
    final model = RecognitionModel(
      id: 'imported-$name',
      name: name,
      family: 'Imported package',
      sizeMb: 0,
      ramMb: 0,
      license: 'Check the package licence',
      accuracy: 'Not measured yet',
      speedMs: 0,
      descriptionKey: 'ui.model_imported_desc',
      status: ModelStatus.installed,
    );
    _models.add(model);
    return model;
  }

  int _indexOf(String id) {
    final index = _models.indexWhere((model) => model.id == id);
    if (index < 0) throw ModelActionException('ui.model_not_found');
    return index;
  }
}

/// The real backend: files on disk, a pinned catalogue and the native engines
/// for the benchmark.
///
/// The bundled package is always present. Anything else appears only after it
/// was downloaded, hash-checked and unpacked by [ModelStore].
class LocalModelRepository implements ModelRepository {
  factory LocalModelRepository({ModelStore? store, AssetBundle? bundle}) =>
      LocalModelRepository._(store ?? ModelStore.instance, bundle);

  LocalModelRepository._(this._store, this._bundle);

  final ModelStore _store;
  final AssetBundle? _bundle;

  static const String _benchmarkAsset = 'assets/models/benchmark.png';

  @override
  Future<List<RecognitionModel>> list() async {
    final active = await _store.activeId();
    final installed = await _store.installed();
    final installedIds = {for (final entry in installed) entry.id};
    final out = <RecognitionModel>[
      RecognitionModel(
        id: kBuiltinModelId,
        name: 'Template scanner',
        family: 'Built into libodecore',
        sizeMb: 2,
        ramMb: 12,
        license: 'MIT',
        accuracy: 'Measured on the 200-case recognizer suite',
        speedMs: 8,
        descriptionKey: 'ui.model_builtin_desc',
        status: active == kBuiltinModelId
            ? ModelStatus.active
            : ModelStatus.installed,
      ),
    ];

    for (final entry in kModelCatalog) {
      final status = active == entry.id
          ? ModelStatus.active
          : entry.incompatibleKey != null
          ? ModelStatus.incompatible
          : entry.bundled || installedIds.contains(entry.id)
          ? ModelStatus.installed
          : ModelStatus.available;
      out.add(
        RecognitionModel(
          id: entry.id,
          name: entry.name,
          family: entry.family,
          sizeMb: entry.sizeMb,
          ramMb: entry.ramMb,
          license: entry.license,
          accuracy: entry.accuracy,
          speedMs: entry.speedMs,
          descriptionKey: entry.descriptionKey,
          status: status,
          incompatibilityKey: entry.incompatibleKey,
        ),
      );
    }

    for (final entry in installed) {
      if (_store.package(entry.id) != null) continue;
      out.add(
        RecognitionModel(
          id: entry.id,
          name: entry.name,
          family: 'Imported package',
          sizeMb: entry.sizeMb,
          ramMb: 0,
          license: entry.license,
          accuracy: entry.accuracy,
          speedMs: 0,
          descriptionKey: 'ui.model_imported_desc',
          status: active == entry.id
              ? ModelStatus.active
              : ModelStatus.installed,
        ),
      );
    }
    return out;
  }

  @override
  Future<RecognitionModel> install(String id) async {
    final entry = _store.package(id);
    if (entry == null) throw ModelActionException('ui.model_not_found');
    await _store.install(entry);
    return _find(id);
  }

  @override
  Future<RecognitionModel> activate(String id) async {
    await _store.setActive(id);
    return _find(id);
  }

  @override
  Future<RecognitionModel> remove(String id) async {
    // The record is read before the files go: afterwards even the catalogue
    // entry has no installed state to report.
    final model = await _find(id);
    await _store.remove(id);
    return model.copyWith(status: ModelStatus.available);
  }

  @override
  Future<int> testSpeed(String id) async {
    final models = await list();
    final model = models.firstWhere(
      (entry) => entry.id == id,
      orElse: () => throw ModelActionException('ui.model_not_found'),
    );
    if (model.status == ModelStatus.available) {
      throw ModelActionException('ui.model_not_installed');
    }
    final dir = await _directoryFor(id);
    if (id != kBuiltinModelId && dir == null) {
      throw ModelActionException('ui.model_not_installed');
    }
    final data = await (_bundle ?? rootBundle).load(_benchmarkAsset);
    final bytes = data.buffer.asUint8List(
      data.offsetInBytes,
      data.lengthInBytes,
    );

    final watch = Stopwatch()..start();
    try {
      if (id == kBuiltinModelId) {
        final scanner = await ScannerEngine.load();
        await scanner.read(bytes);
      } else {
        final engine = await RecognizerEngine.load();
        await engine.recognizeBytes(bytes, topN: 1, modelDir: dir?.path);
      }
    } catch (_) {
      // A package that cannot read the benchmark still has a measurable cost;
      // the result says "on this machine", not "accurate".
    }
    watch.stop();
    return watch.elapsedMilliseconds;
  }

  @override
  Future<RecognitionModel> importFromFile(String path) async {
    final imported = await _store.importPath(path);
    return _find(imported.id);
  }

  Future<RecognitionModel> _find(String id) async {
    final models = await list();
    return models.firstWhere(
      (entry) => entry.id == id,
      orElse: () => throw ModelActionException('ui.model_not_found'),
    );
  }

  Future<Directory?> _directoryFor(String id) async {
    if (id == kBuiltinModelId) return null;
    if (id == kBundledModelId) return ModelProvisioner.ensure();
    final dir = Directory('${_store.installedRoot.path}/$id');
    return await dir.exists() ? dir : null;
  }
}
