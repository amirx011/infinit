// On-disk model packages and the small catalogue the app can install from.
//
// One model travels with the installer (the int8 pix2text package). Anything
// else is downloaded on request, checked against a pinned SHA-256 and unpacked
// into the user's data directory. The catalogue only lists models that this
// runtime can actually run: ONNX encoder/decoder pairs with a BPE vocabulary.
import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:crypto/crypto.dart';

import 'model_provisioner.dart';

/// The built-in template scanner. It has no files and cannot be removed.
const String kBuiltinModelId = 'builtin';

/// The package that ships inside the app.
const String kBundledModelId = 'pix2text-mfr-int8';

class ModelFile {
  const ModelFile({
    required this.name,
    required this.sha256,
    this.url,
    this.tokenizer = false,
  });

  /// File name inside the model directory.
  final String name;

  /// Lower-case hex digest. Empty for files that are generated locally.
  final String sha256;

  /// Null for the files that travel inside the app.
  final String? url;

  /// Downloaded as tokenizer.json and converted to the vocab.txt the native
  /// reader expects.
  final bool tokenizer;
}

class ModelPackage {
  const ModelPackage({
    required this.id,
    required this.name,
    required this.family,
    required this.sizeMb,
    required this.ramMb,
    required this.license,
    required this.accuracy,
    required this.speedMs,
    required this.descriptionKey,
    required this.files,
    this.bundled = false,
    this.incompatibleKey,
  });

  final String id;
  final String name;
  final String family;
  final int sizeMb;
  final int ramMb;
  final String license;

  /// Measured value with its metric and sample size, never an estimate.
  final String accuracy;
  final int speedMs;
  final String descriptionKey;

  /// True when the files are inside the app bundle.
  final bool bundled;

  /// Set for a package this runtime cannot run; the key explains why.
  final String? incompatibleKey;

  final List<ModelFile> files;
}

const String _huggingFace =
    'https://huggingface.co/breezedeus/pix2text-mfr/resolve/main';

/// Curated packages. `mathrecog_research/reports/` is the source of every
/// number here; a model that was not measured is not listed as an option.
const List<ModelPackage> kModelCatalog = <ModelPackage>[
  ModelPackage(
    id: kBundledModelId,
    name: 'pix2text-mfr (int8)',
    family: 'TrOCR · ONNX',
    sizeMb: 31,
    ramMb: 210,
    license: 'MIT',
    accuracy: '15.3% exact (19/124) · 20.2% at oracle@3',
    speedMs: 250,
    descriptionKey: 'ui.model_pix2text_desc',
    bundled: true,
    files: <ModelFile>[
      ModelFile(
        name: 'encoder_model.onnx',
        sha256: 'bc981519ead2f17d9fac2b001cf525928f58fe86ba423dc607cfa068df9540d5',
      ),
      ModelFile(
        name: 'decoder_model.onnx',
        sha256: '5dabf5feb176279b68839ab21988cd9919aa3ea9281e2764765f494d2e8e1868',
      ),
      ModelFile(
        name: 'vocab.txt',
        sha256: 'aa4f0f8d239b239f2f4119ac71c0d5974a569e44d412ac97fad247a1e08358e4',
      ),
    ],
  ),
  ModelPackage(
    id: 'pix2text-mfr-fp32',
    name: 'pix2text-mfr (fp32)',
    family: 'TrOCR · ONNX',
    sizeMb: 118,
    ramMb: 640,
    license: 'MIT',
    accuracy: '18% exact (18/100) · same as int8, 2.7× slower',
    speedMs: 675,
    descriptionKey: 'ui.model_pix2text_fp32_desc',
    files: <ModelFile>[
      ModelFile(
        name: 'encoder_model.onnx',
        sha256: 'bd8d5c322792e9ec45793af5569e9748f82a3d728a9e00213dbfc56c1486f37d',
        url: '$_huggingFace/encoder_model.onnx',
      ),
      ModelFile(
        name: 'decoder_model.onnx',
        sha256: 'fd0f92d7a012f3dae41e1ac79421aea0ea888b5a66cb3f9a004e424f82f3daed',
        url: '$_huggingFace/decoder_model.onnx',
      ),
      ModelFile(
        name: 'tokenizer.json',
        sha256: '3e2ab757277d22639bec28c9d7972e352d3d1dba223051fa674002dc5ab64df3',
        url: '$_huggingFace/tokenizer.json',
        tokenizer: true,
      ),
    ],
  ),
  ModelPackage(
    id: 'posformer-crohme',
    name: 'PosFormer (CROHME)',
    family: 'Handwriting transformer',
    sizeMb: 42,
    ramMb: 350,
    license: 'MIT',
    accuracy: '7% exact (7/100) on this handwriting set',
    speedMs: 220,
    descriptionKey: 'ui.model_posformer_desc',
    incompatibleKey: 'ui.model_posformer_incompatible',
    files: <ModelFile>[],
  ),
];

/// One entry in `state.json`.
class InstalledModel {
  const InstalledModel({
    required this.id,
    required this.name,
    required this.sizeMb,
    required this.custom,
    this.license = 'Check the package licence',
    this.accuracy = 'Not measured yet',
  });

  final String id;
  final String name;
  final int sizeMb;
  final bool custom;
  final String license;
  final String accuracy;

  Map<String, dynamic> toJson() => <String, dynamic>{
    'name': name,
    'sizeMb': sizeMb,
    'custom': custom,
    'license': license,
    'accuracy': accuracy,
    'installedAt': DateTime.now().toUtc().toIso8601String(),
  };

  factory InstalledModel.fromJson(String id, Map<String, dynamic> json) =>
      InstalledModel(
        id: id,
        name: json['name'] as String? ?? id,
        sizeMb: json['sizeMb'] as int? ?? 0,
        custom: json['custom'] as bool? ?? false,
        license: json['license'] as String? ?? 'Check the package licence',
        accuracy: json['accuracy'] as String? ?? 'Not measured yet',
      );
}

/// Failure with a localized message key; the UI resolves it.
class ModelStoreException implements Exception {
  ModelStoreException(this.messageKey);
  final String messageKey;
}

/// Files, downloads and the tiny state file. One instance per process.
class ModelStore {
  ModelStore._({Directory? root}) : _rootOverride = root;

  static final ModelStore instance = ModelStore._();

  /// A store rooted in a temporary directory, for tests.
  factory ModelStore.at(Directory root) => ModelStore._(root: root);

  final Directory? _rootOverride;

  static const String _stateName = 'models.json';
  static const List<String> _required = <String>[
    'encoder_model.onnx',
    'decoder_model.onnx',
    'vocab.txt',
  ];

  Directory get root => _rootOverride ?? ModelProvisioner.defaultBase();
  Directory get installedRoot => Directory('${root.path}/installed');
  File get _stateFile => File('${root.path}/$_stateName');

  String? _cachedActive;

  ModelPackage? package(String id) {
    for (final entry in kModelCatalog) {
      if (entry.id == id) return entry;
    }
    return null;
  }

  /// Active package id. Missing or stale state falls back to the bundled one.
  Future<String> activeId() async {
    final cached = _cachedActive;
    if (cached != null) return cached;
    final state = await _readState();
    final active = state['active'] as String? ?? kBundledModelId;
    final resolved = await _isRunnable(active) ? active : kBundledModelId;
    _cachedActive = resolved;
    return resolved;
  }

  Future<Directory?> activeDirectory() async {
    final id = await activeId();
    if (id == kBuiltinModelId) return null;
    if (id == kBundledModelId) return ModelProvisioner.ensure();
    final dir = Directory('${installedRoot.path}/$id');
    if (await _isModelDir(dir)) return dir;
    return ModelProvisioner.ensure();
  }

  Future<void> setActive(String id) async {
    if (!await _isRunnable(id)) {
      throw ModelStoreException('ui.model_not_installed');
    }
    final state = await _readState();
    state['active'] = id;
    await _writeState(state);
    _cachedActive = id;
  }

  Future<List<InstalledModel>> installed() async {
    final state = await _readState();
    final raw = state['installed'];
    if (raw is! Map) return const <InstalledModel>[];
    final out = <InstalledModel>[];
    for (final entry in raw.entries) {
      final id = '${entry.key}';
      if (entry.value is! Map) continue;
      final dir = Directory('${installedRoot.path}/$id');
      if (!await _isModelDir(dir)) continue;
      out.add(
        InstalledModel.fromJson(id, Map<String, dynamic>.from(entry.value)),
      );
    }
    return out;
  }

  /// Downloads and verifies a package. The bundled one is simply extracted.
  Future<void> install(ModelPackage entry) async {
    if (entry.incompatibleKey != null) {
      throw ModelStoreException(entry.incompatibleKey!);
    }
    if (entry.bundled) {
      final dir = await ModelProvisioner.ensure();
      if (dir == null) throw ModelStoreException('ui.model_install_failed');
      await _remember(entry.id, entry.name, entry.sizeMb, custom: false,
          license: entry.license, accuracy: entry.accuracy);
      return;
    }

    final target = Directory('${installedRoot.path}/${entry.id}');
    if (await _isModelDir(target)) {
      await _remember(entry.id, entry.name, entry.sizeMb, custom: false,
          license: entry.license, accuracy: entry.accuracy);
      return;
    }

    await installedRoot.create(recursive: true);
    final stamp = DateTime.now().microsecondsSinceEpoch;
    final temp = Directory('${installedRoot.path}/.install-$stamp');
    await temp.create(recursive: true);
    try {
      for (final file in entry.files) {
        final destination = File('${temp.path}/${file.name}');
        final url = file.url;
        if (url == null) {
          throw ModelStoreException('ui.model_download_failed');
        }
        await _download(url, destination);
        final actual = await _digest(destination);
        if (file.sha256.isNotEmpty && actual != file.sha256) {
          throw ModelStoreException('ui.model_checksum_failed');
        }
        if (file.tokenizer) {
          await _writeVocab(destination, File('${temp.path}/vocab.txt'));
        }
      }
      await _requireFiles(temp);
      if (await target.exists()) await target.delete(recursive: true);
      await temp.rename(target.path);
    } catch (_) {
      if (await temp.exists()) await temp.delete(recursive: true);
      rethrow;
    }
    await _remember(entry.id, entry.name, entry.sizeMb, custom: false,
        license: entry.license, accuracy: entry.accuracy);
  }

  Future<void> remove(String id) async {
    if (id == kBuiltinModelId || id == kBundledModelId) {
      throw ModelStoreException('ui.model_builtin_cannot_be_removed');
    }
    final dir = Directory('${installedRoot.path}/$id');
    if (await dir.exists()) await dir.delete(recursive: true);
    final state = await _readState();
    final installed = state['installed'];
    if (installed is Map) installed.remove(id);
    if (state['active'] == id) state['active'] = kBuiltinModelId;
    await _writeState(state);
    _cachedActive = null;
  }

  /// Imports a folder (or a file inside one) the reader picked. The three
  /// required files are copied, and a tokenizer.json is converted when the
  /// package has no vocab.txt.
  Future<InstalledModel> importPath(String path) async {
    var source = Directory(path);
    if (!await source.exists()) {
      final parent = Directory(File(path).parent.path);
      if (!await parent.exists()) {
        throw ModelStoreException('ui.model_import_failed');
      }
      source = parent;
    }
    final encoder = File('${source.path}/encoder_model.onnx');
    final decoder = File('${source.path}/decoder_model.onnx');
    final vocab = File('${source.path}/vocab.txt');
    final tokenizer = File('${source.path}/tokenizer.json');
    if (!await encoder.exists() || !await decoder.exists()) {
      throw ModelStoreException('ui.model_import_missing_files');
    }
    if (!await vocab.exists() && !await tokenizer.exists()) {
      throw ModelStoreException('ui.model_import_missing_files');
    }

    final base = source.path
        .split(RegExp(r'[/\\]'))
        .where((part) => part.isNotEmpty)
        .last;
    final id = 'custom-${base.replaceAll(RegExp(r'[^A-Za-z0-9._-]'), '-')}';
    final target = Directory('${installedRoot.path}/$id');
    await installedRoot.create(recursive: true);
    final temp = Directory(
      '${installedRoot.path}/.import-${DateTime.now().microsecondsSinceEpoch}',
    );
    await temp.create(recursive: true);
    try {
      await encoder.copy('${temp.path}/encoder_model.onnx');
      await decoder.copy('${temp.path}/decoder_model.onnx');
      if (await vocab.exists()) {
        await vocab.copy('${temp.path}/vocab.txt');
      } else {
        await _writeVocab(tokenizer, File('${temp.path}/vocab.txt'));
      }
      await _requireFiles(temp);
      if (await target.exists()) await target.delete(recursive: true);
      await temp.rename(target.path);
    } catch (_) {
      if (await temp.exists()) await temp.delete(recursive: true);
      rethrow;
    }

    final size = await _directorySize(target);
    final model = InstalledModel(
      id: id,
      name: base,
      sizeMb: size,
      custom: true,
    );
    await _remember(id, model.name, model.sizeMb, custom: true);
    return model;
  }

  Future<void> _download(String url, File destination) async {
    final client = HttpClient()
      ..connectionTimeout = const Duration(seconds: 30)
      ..idleTimeout = const Duration(seconds: 60);
    try {
      final request = await client.getUrl(Uri.parse(url));
      request.headers.set(HttpHeaders.userAgentHeader, 'InfinitLab');
      final response = await request.close();
      if (response.statusCode != HttpStatus.ok) {
        throw ModelStoreException('ui.model_download_failed');
      }
      final sink = destination.openWrite();
      try {
        await response.pipe(sink);
      } finally {
        await sink.close();
      }
    } on ModelStoreException {
      rethrow;
    } catch (_) {
      throw ModelStoreException('ui.model_download_failed');
    } finally {
      client.close(force: true);
    }
  }

  Future<String> _digest(File file) async {
    final digest = await sha256.bind(file.openRead()).first;
    return digest.toString();
  }

  /// tokenizer.json -> `id<TAB>token`, the format tokenizer.cpp reads.
  Future<void> _writeVocab(File tokenizer, File vocab) async {
    try {
      final data = jsonDecode(await tokenizer.readAsString());
      final model = (data as Map)['model'];
      final raw = (model as Map)['vocab'];
      final entries = <MapEntry<String, int>>[
        for (final entry in (raw as Map).entries)
          if (entry.value is int) MapEntry('${entry.key}', entry.value as int),
      ]..sort((a, b) => a.value.compareTo(b.value));
      final buffer = StringBuffer();
      for (final entry in entries) {
        buffer.writeln('${entry.value}\t${entry.key}');
      }
      await vocab.writeAsString(buffer.toString(), flush: true);
    } catch (_) {
      throw ModelStoreException('ui.model_import_missing_files');
    }
  }

  Future<void> _requireFiles(Directory dir) async {
    for (final name in _required) {
      final file = File('${dir.path}/$name');
      if (!await file.exists() || await file.length() == 0) {
        throw ModelStoreException('ui.model_import_missing_files');
      }
    }
  }

  Future<bool> _isModelDir(Directory dir) async {
    for (final name in _required) {
      final file = File('${dir.path}/$name');
      if (!await file.exists() || await file.length() == 0) return false;
    }
    return true;
  }

  Future<bool> _isRunnable(String id) async {
    if (id == kBuiltinModelId) return true;
    if (id == kBundledModelId) return true;
    return _isModelDir(Directory('${installedRoot.path}/$id'));
  }

  Future<int> _directorySize(Directory dir) async {
    var bytes = 0;
    await for (final entity in dir.list(recursive: true)) {
      if (entity is File) bytes += await entity.length();
    }
    return (bytes / (1024 * 1024)).round();
  }

  Future<void> _remember(
    String id,
    String name,
    int sizeMb, {
    required bool custom,
    String license = 'MIT',
    String accuracy = 'Not measured yet',
  }) async {
    final state = await _readState();
    final installed = state['installed'];
    final map = installed is Map
        ? Map<String, dynamic>.from(installed)
        : <String, dynamic>{};
    map[id] = InstalledModel(
      id: id,
      name: name,
      sizeMb: sizeMb,
      custom: custom,
      license: license,
      accuracy: accuracy,
    ).toJson();
    state['installed'] = map;
    await _writeState(state);
  }

  Future<Map<String, dynamic>> _readState() async {
    try {
      if (!await _stateFile.exists()) {
        return <String, dynamic>{
          'active': kBundledModelId,
          'installed': <String, dynamic>{},
        };
      }
      final decoded = jsonDecode(await _stateFile.readAsString());
      if (decoded is Map<String, dynamic>) {
        decoded['installed'] ??= <String, dynamic>{};
        return decoded;
      }
    } catch (_) {
      // A corrupt state file is replaced on the next write; the bundled model
      // still works.
    }
    return <String, dynamic>{
      'active': kBundledModelId,
      'installed': <String, dynamic>{},
    };
  }

  Future<void> _writeState(Map<String, dynamic> state) async {
    await root.create(recursive: true);
    final temp = File('${_stateFile.path}.tmp');
    await temp.writeAsString(jsonEncode(state), flush: true);
    await temp.rename(_stateFile.path);
  }
}
