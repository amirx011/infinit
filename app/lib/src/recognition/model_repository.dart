import 'dart:async';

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
/// The real backend does not exist yet, so [FakeModelRepository] stands in
/// behind the `INFINIT_MODEL_MANAGER` build flag. The screen is written against
/// this interface so the real repository can replace the fake without touching
/// the UI.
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

/// The preview is compiled out unless the build opts in, and it only makes
/// sense where the desktop app can manage files.
const bool kModelManagerBuild = bool.fromEnvironment('INFINIT_MODEL_MANAGER');
