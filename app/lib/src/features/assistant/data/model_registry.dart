import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';

/// Where an installed GGUF file came from.
class ModelSource {
  const ModelSource._();

  static const catalog = 'catalog';
  static const huggingFace = 'huggingface';
  static const local = 'local';
}

const kChatTemplateModes = <String>[
  'auto_from_gguf',
  'chatml',
  'llama3',
  'gemma',
];

/// Per-model safety profile.  Imported or unknown models default to the
/// auto chat template, tool calling on and a conservative 4K context.
class ModelOverrides {
  const ModelOverrides({
    this.chatTemplateMode = 'auto_from_gguf',
    this.enableToolCalling = true,
    this.enableThinking = false,
    this.nCtx = 4096,
  });

  final String chatTemplateMode;
  final bool enableToolCalling;
  final bool enableThinking;
  final int nCtx;

  factory ModelOverrides.fromJson(Object? raw) {
    if (raw is! Map) return const ModelOverrides();
    final map = Map<String, dynamic>.from(raw);
    final mode = '${map['chat_template_mode'] ?? 'auto_from_gguf'}';
    final ctx = _asInt(map['n_ctx'], fallback: 4096).clamp(256, 32768);
    return ModelOverrides(
      chatTemplateMode: kChatTemplateModes.contains(mode)
          ? mode
          : 'auto_from_gguf',
      enableToolCalling: map['enable_tool_calling'] != false,
      enableThinking: map['enable_thinking'] == true,
      nCtx: ctx,
    );
  }

  Map<String, dynamic> toJson() => {
    'chat_template_mode': chatTemplateMode,
    'enable_tool_calling': enableToolCalling,
    'enable_thinking': enableThinking,
    'n_ctx': nCtx,
  };

  ModelOverrides copyWith({
    String? chatTemplateMode,
    bool? enableToolCalling,
    bool? enableThinking,
    int? nCtx,
  }) => ModelOverrides(
    chatTemplateMode: chatTemplateMode ?? this.chatTemplateMode,
    enableToolCalling: enableToolCalling ?? this.enableToolCalling,
    enableThinking: enableThinking ?? this.enableThinking,
    nCtx: nCtx ?? this.nCtx,
  );

  static int _asInt(Object? value, {int fallback = 0}) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? fallback;
  }
}

class ModelRegistryEntry {
  const ModelRegistryEntry({
    required this.id,
    required this.name,
    required this.localPath,
    this.source = ModelSource.local,
    this.specId,
    this.repo = '',
    this.filename = '',
    this.quantization = '',
    this.license = '',
    this.sha256 = '',
    this.sizeBytes = 0,
    this.minRamMb = 0,
    this.overrides = const ModelOverrides(),
    this.addedAt = 0,
  });

  final String id;
  final String name;
  final String localPath;
  final String source;
  final String? specId;
  final String repo;
  final String filename;
  final String quantization;
  final String license;
  final String sha256;
  final int sizeBytes;
  final int minRamMb;
  final ModelOverrides overrides;
  final int addedAt;

  bool get exists => File(localPath).existsSync();

  ModelRegistryEntry copyWith({
    String? id,
    String? name,
    String? localPath,
    String? source,
    String? specId,
    String? repo,
    String? filename,
    String? quantization,
    String? license,
    String? sha256,
    int? sizeBytes,
    int? minRamMb,
    ModelOverrides? overrides,
    int? addedAt,
  }) => ModelRegistryEntry(
    id: id ?? this.id,
    name: name ?? this.name,
    localPath: localPath ?? this.localPath,
    source: source ?? this.source,
    specId: specId ?? this.specId,
    repo: repo ?? this.repo,
    filename: filename ?? this.filename,
    quantization: quantization ?? this.quantization,
    license: license ?? this.license,
    sha256: sha256 ?? this.sha256,
    sizeBytes: sizeBytes ?? this.sizeBytes,
    minRamMb: minRamMb ?? this.minRamMb,
    overrides: overrides ?? this.overrides,
    addedAt: addedAt ?? this.addedAt,
  );

  factory ModelRegistryEntry.fromJson(Map<String, dynamic> json) {
    final id = '${json['id'] ?? ''}';
    if (id.isEmpty) {
      throw const FormatException('registry entry is missing an id');
    }
    return ModelRegistryEntry(
      id: id,
      name: '${json['name'] ?? id}',
      localPath: '${json['local_path'] ?? ''}',
      source: '${json['source'] ?? ModelSource.local}',
      specId: json['spec_id'] == null ? null : '${json['spec_id']}',
      repo: '${json['repo'] ?? ''}',
      filename: '${json['filename'] ?? ''}',
      quantization: '${json['quantization'] ?? ''}',
      license: '${json['license'] ?? ''}',
      sha256: '${json['sha256'] ?? ''}',
      sizeBytes: _asInt(json['size_bytes']),
      minRamMb: _asInt(json['min_ram_mb']),
      overrides: ModelOverrides.fromJson(json['overrides']),
      addedAt: _asInt(json['added_at']),
    );
  }

  Map<String, dynamic> toJson() => {
    'id': id,
    'name': name,
    'local_path': localPath,
    'source': source,
    if (specId != null) 'spec_id': specId,
    'repo': repo,
    'filename': filename,
    'quantization': quantization,
    'license': license,
    'sha256': sha256,
    'size_bytes': sizeBytes,
    'min_ram_mb': minRamMb,
    'overrides': overrides.toJson(),
    'added_at': addedAt,
  };

  static int _asInt(Object? value) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? 0;
  }
}

class ModelRegistryData {
  const ModelRegistryData({
    this.schemaVersion = 1,
    this.activeModelId,
    this.entries = const [],
  });

  final int schemaVersion;
  final String? activeModelId;
  final List<ModelRegistryEntry> entries;

  factory ModelRegistryData.fromJson(Object? raw) {
    if (raw is! Map) return const ModelRegistryData();
    final map = Map<String, dynamic>.from(raw);
    final entries = <ModelRegistryEntry>[];
    final seen = <String>{};
    final rawEntries = map['entries'];
    if (rawEntries is List) {
      for (final item in rawEntries) {
        if (item is! Map) continue;
        try {
          final entry = ModelRegistryEntry.fromJson(
            Map<String, dynamic>.from(item),
          );
          if (seen.add(entry.id)) entries.add(entry);
        } catch (_) {
          // Ignore a corrupt record instead of losing the whole registry.
        }
      }
    }
    final activeRaw = map['active_model_id'];
    final active = activeRaw == null ? null : '$activeRaw';
    return ModelRegistryData(
      schemaVersion: map['schema_version'] is num
          ? (map['schema_version'] as num).toInt()
          : 1,
      activeModelId: active == null || active.isEmpty ? null : active,
      entries: entries,
    );
  }

  Map<String, dynamic> toJson() => {
    'schema_version': schemaVersion,
    'active_model_id': activeModelId,
    'entries': [for (final entry in entries) entry.toJson()],
  };
}

/// Persistence behind [ModelRegistryStore].  Tests inject an in-memory
/// implementation so they never write to the reader's disk.
abstract class ModelRegistryPersistence {
  Future<Object?> load();
  Future<void> save(Object? data);
}

class FileModelRegistryPersistence implements ModelRegistryPersistence {
  FileModelRegistryPersistence(this.file);

  final File file;
  static int _tmpCounter = 0;

  @override
  Future<Object?> load() async {
    try {
      // The registry is a tiny JSON file; reading it synchronously avoids
      // stalling widget bootstraps behind an async IO event.
      if (!file.existsSync()) return null;
      return jsonDecode(file.readAsStringSync());
    } catch (_) {
      return null;
    }
  }

  @override
  Future<void> save(Object? data) async {
    await file.parent.create(recursive: true);
    final suffix =
        '${DateTime.now().microsecondsSinceEpoch}.${_tmpCounter++}';
    final temporary = File('${file.path}.$suffix.tmp');
    try {
      await temporary.writeAsString(jsonEncode(data), flush: true);
      try {
        await temporary.rename(file.path);
      } on FileSystemException {
        // Windows cannot rename over an existing file. Move the old registry
        // aside only long enough to install the new one, and restore it if
        // the replacement still fails.
        final backup = File('${file.path}.$suffix.bak');
        final hadExisting = await file.exists();
        if (hadExisting) await file.rename(backup.path);
        try {
          await temporary.rename(file.path);
        } catch (_) {
          if (hadExisting && await backup.exists()) {
            try {
              await backup.rename(file.path);
            } catch (_) {}
          }
          rethrow;
        }
        if (hadExisting) {
          try {
            if (await backup.exists()) await backup.delete();
          } catch (_) {}
        }
      }
    } catch (_) {
      try {
        if (await temporary.exists()) await temporary.delete();
      } catch (_) {}
      rethrow;
    }
  }
}

class MemoryModelRegistryPersistence implements ModelRegistryPersistence {
  MemoryModelRegistryPersistence([Object? initial]) : _data = initial;

  Object? _data;

  @override
  Future<Object?> load() async {
    if (_data == null) return null;
    return jsonDecode(jsonEncode(_data));
  }

  @override
  Future<void> save(Object? data) async {
    _data = jsonDecode(jsonEncode(data));
  }
}

/// Tracks installed GGUF models, their local paths, active selection and
/// per-model overrides in `models/registry.json`.
class ModelRegistryStore extends ChangeNotifier {
  ModelRegistryStore(this.persistence);

  factory ModelRegistryStore.file(File file) =>
      ModelRegistryStore(FileModelRegistryPersistence(file));

  factory ModelRegistryStore.memory([Object? initial]) =>
      ModelRegistryStore(MemoryModelRegistryPersistence(initial));

  final ModelRegistryPersistence persistence;
  final Map<String, ModelRegistryEntry> _entries = {};
  String? _activeModelId;
  bool _loaded = false;
  Future<void>? _saveChain;

  bool get loaded => _loaded;
  String? get activeModelId => _activeModelId;
  List<ModelRegistryEntry> get entries =>
      List.unmodifiable(_entries.values.map((entry) => entry));

  ModelRegistryEntry? entry(String id) => _entries[id];

  bool get hasEntries => _entries.isNotEmpty;

  List<ModelRegistryEntry> get missingEntries =>
      entries.where((entry) => !entry.exists).toList(growable: false);

  Future<void> load() async {
    final raw = await persistence.load();
    final data = ModelRegistryData.fromJson(raw);
    _entries
      ..clear()
      ..addEntries(data.entries.map((entry) => MapEntry(entry.id, entry)));
    _activeModelId = data.activeModelId;
    if (_activeModelId != null && !_entries.containsKey(_activeModelId)) {
      _activeModelId = null;
    }
    _loaded = true;
    notifyListeners();
  }

  Future<void> _persist() {
    final snapshot = ModelRegistryData(
      activeModelId: _activeModelId,
      entries: entries,
    ).toJson();
    final previous = _saveChain;
    final next = previous == null
        ? persistence.save(snapshot)
        : previous.then((_) => persistence.save(snapshot));
    final tail = next.then<void>((_) {}, onError: (_) {});
    _saveChain = tail;
    tail.whenComplete(() {
      if (identical(_saveChain, tail)) _saveChain = null;
    }).ignore();
    return next;
  }

  Future<void> register(
    ModelRegistryEntry entry, {
    bool makeActive = false,
  }) async {
    final now = DateTime.now().millisecondsSinceEpoch;
    final stored = entry.addedAt > 0 ? entry : entry.copyWith(addedAt: now);
    _entries[stored.id] = stored;
    if (makeActive) _activeModelId = stored.id;
    notifyListeners();
    await _persist();
  }

  Future<void> remove(String id) async {
    if (_entries.remove(id) == null) return;
    if (_activeModelId == id) _activeModelId = null;
    notifyListeners();
    await _persist();
  }

  Future<void> setActive(String? id) async {
    if (id != null && !_entries.containsKey(id)) return;
    if (_activeModelId == id) return;
    _activeModelId = id;
    notifyListeners();
    await _persist();
  }

  Future<void> updateOverrides(String id, ModelOverrides overrides) async {
    final current = _entries[id];
    if (current == null) return;
    _entries[id] = current.copyWith(overrides: overrides);
    notifyListeners();
    await _persist();
  }

  Future<void> updatePath(
    String id,
    String localPath, {
    int? sizeBytes,
    int? minRamMb,
  }) async {
    final current = _entries[id];
    if (current == null) return;
    _entries[id] = current.copyWith(
      localPath: localPath,
      sizeBytes: sizeBytes,
      minRamMb: minRamMb,
    );
    notifyListeners();
    await _persist();
  }
}
