// Notebook persistence.
//
// The document model already serializes itself; this file decides where the
// bytes live.  Desktop and Android keep a JSON file in their app data
// directory (Android migrates the old SharedPreferences blob once), and tests
// use an in-memory storage.  The store never parses math and never touches
// the kernel.
import 'dart:convert';
import 'dart:io';

import 'package:flutter/services.dart';

import '../model/notebook_document.dart';

class NotebookFormatException implements Exception {
  const NotebookFormatException(this.message);

  final String message;

  @override
  String toString() => 'NotebookFormatException: $message';
}

abstract class NotebookStorage {
  Future<String?> read();
  Future<void> write(String data);
}

class MemoryNotebookStorage implements NotebookStorage {
  MemoryNotebookStorage([this.data]);

  String? data;

  @override
  Future<String?> read() async => data;

  @override
  Future<void> write(String data) async {
    this.data = data;
  }
}

class FileNotebookStorage implements NotebookStorage {
  FileNotebookStorage({File? file}) : _override = file;

  final File? _override;
  static int _tmpCounter = 0;

  @override
  Future<String?> read() async {
    try {
      final file = _file();
      if (!await file.exists()) return null;
      return await file.readAsString();
    } catch (_) {
      return null;
    }
  }

  @override
  Future<void> write(String data) async {
    final file = _file();
    await file.parent.create(recursive: true);
    final temporary = File(
      '${file.path}.${DateTime.now().microsecondsSinceEpoch}.${_tmpCounter++}.tmp',
    );
    try {
      await temporary.writeAsString(data, flush: true);
      try {
        await temporary.rename(file.path);
      } catch (_) {
        // Windows can refuse to rename over an existing locked file; replace
        // the target explicitly as a fallback.
        try {
          if (await file.exists()) await file.delete();
        } catch (_) {}
        await temporary.rename(file.path);
      }
    } catch (_) {
      try {
        if (await temporary.exists()) await temporary.delete();
      } catch (_) {}
      rethrow;
    }
  }

  File _file() {
    if (_override != null) return _override;
    if (Platform.isWindows) {
      final appData = Platform.environment['APPDATA'];
      final base = (appData != null && appData.isNotEmpty) ? appData : '.';
      return File('$base\\infinit\\notebooks.json');
    }
    final xdg = Platform.environment['XDG_CONFIG_HOME'];
    final home = Platform.environment['HOME'];
    final base = (xdg != null && xdg.isNotEmpty)
        ? xdg
        : (home != null && home.isNotEmpty ? '$home/.config' : '.config');
    return File('$base/infinit/notebooks.json');
  }
}

/// Android stores the document in `filesDir/notebooks.json`, never in
/// SharedPreferences: a large notebook blob over the settings channel can
/// exceed the Binder transaction limit.  The old `notebook_store` preference
/// is migrated once, with the preference removed only after the atomic file
/// write succeeds.
class AndroidNotebookStorage implements NotebookStorage {
  AndroidNotebookStorage({
    MethodChannel? channel,
    this.file,
    this.readLegacy,
    this.clearLegacy,
  }) : _channel = channel ?? const MethodChannel('ir.infinit/settings');

  final MethodChannel _channel;
  final File? file;
  final Future<String?> Function()? readLegacy;
  final Future<void> Function()? clearLegacy;

  Future<FileNotebookStorage>? _targetFuture;
  Future<void>? _legacyCheck;
  String? _legacyFallback;

  Future<FileNotebookStorage> _target() {
    return _targetFuture ??= () async {
      var target = file;
      if (target == null) {
        final directory = await _channel.invokeMethod<String>('files_dir');
        if (directory == null || directory.isEmpty) {
          throw StateError('files_dir is unavailable');
        }
        target = File('$directory/notebooks.json');
      }
      return FileNotebookStorage(file: target);
    }();
  }

  Future<String?> _loadLegacy() async {
    final read = readLegacy;
    if (read != null) return read();
    try {
      return await _channel.invokeMethod<String>('load_legacy_notebook');
    } catch (_) {
      return null;
    }
  }

  Future<void> _clearLegacyKey() async {
    try {
      final clear = clearLegacy;
      if (clear != null) {
        await clear();
        return;
      }
      await _channel.invokeMethod<void>('clear_legacy_notebook');
    } catch (_) {
      // The old key is filtered from the settings load; a failed cleanup
      // must not break an otherwise successful notebook read.
    }
  }

  Future<void> _ensureLegacyChecked(FileNotebookStorage target) {
    return _legacyCheck ??= () async {
      final existing = await target.read();
      if (existing != null && existing.trim().isNotEmpty) {
        await _clearLegacyKey();
        return;
      }
      final legacy = await _loadLegacy();
      if (legacy == null || legacy.trim().isEmpty) return;
      try {
        await target.write(legacy);
      } catch (_) {
        // Keep the preference intact for a later retry and serve its bytes so
        // this launch still sees the user's notebooks.
        _legacyFallback = legacy;
        return;
      }
      await _clearLegacyKey();
    }();
  }

  @override
  Future<String?> read() async {
    final target = await _target();
    await _ensureLegacyChecked(target);
    final data = await target.read();
    if ((data == null || data.trim().isEmpty) &&
        _legacyFallback != null &&
        _legacyFallback!.trim().isNotEmpty) {
      return _legacyFallback;
    }
    return data;
  }

  @override
  Future<void> write(String data) async {
    final target = await _target();
    await _ensureLegacyChecked(target);
    await target.write(data);
  }
}

/// A saved record. An empty [name] is the language-neutral untitled default;
/// the UI renders it through `L10n.localizedPlaceholder`.
class SavedNotebook {
  const SavedNotebook({
    required this.id,
    required this.name,
    required this.updatedAt,
    required this.document,
  });

  final String id;
  final String name;
  final DateTime updatedAt;
  final NotebookDocument document;
}

/// The saved list plus the one autosaved working document.
class NotebookStore {
  NotebookStore(this._storage);

  factory NotebookStore.memory([String? initial]) =>
      NotebookStore(MemoryNotebookStorage(initial));

  factory NotebookStore.platform() => NotebookStore(
    Platform.isAndroid ? AndroidNotebookStorage() : FileNotebookStorage(),
  );

  static const storageSchema = 'infinit.notebook-store/1';

  final NotebookStorage _storage;
  final List<SavedNotebook> _saved = [];
  NotebookDocument? _autosave;
  String? _autosaveId;
  String? _autosaveName;
  bool _loaded = false;
  Future<void> _writeChain = Future<void>.value();

  bool get loaded => _loaded;
  NotebookDocument? get autosaveDocument => _autosave;

  /// The saved record the working document belongs to, when it has one.  The
  /// page uses this to restore the title and to update the same record after a
  /// relaunch instead of creating a duplicate.
  String? get autosaveId => _autosaveId;
  String? get autosaveName => _autosaveName;
  List<SavedNotebook> get saved => List.unmodifiable(_saved);

  Future<void> load() async {
    if (_loaded) return;
    _loaded = true;
    final raw = await _storage.read();
    if (raw == null || raw.trim().isEmpty) return;
    try {
      final decoded = jsonDecode(raw);
      if (decoded is! Map) return;
      final schema = (decoded['schema'] ?? '').toString();
      if (schema != storageSchema) return;
      final saved = decoded['saved'];
      if (saved is List) {
        for (final item in saved) {
          if (item is! Map) continue;
          final document = item['document'];
          if (document is! Map) continue;
          final id = (item['id'] ?? '').toString();
          final rawName = item['name'];
          if (id.isEmpty || rawName is! String) continue;
          final name = rawName.trim();
          try {
            _saved.add(
              SavedNotebook(
                id: id,
                name: name,
                updatedAt:
                    DateTime.tryParse((item['updated_at'] ?? '').toString()) ??
                    DateTime.fromMillisecondsSinceEpoch(0),
                document: NotebookDocument.fromJson({
                  for (final entry in document.entries)
                    entry.key.toString(): entry.value,
                }),
              ),
            );
          } catch (_) {
            // One unreadable notebook must not hide the rest of the list.
          }
        }
      }
      _autosaveId = decoded['autosave_id']?.toString();
      _autosaveName = decoded['autosave_name']?.toString();
      final autosave = decoded['autosave'];
      if (autosave is Map) {
        try {
          _autosave = NotebookDocument.fromJson({
            for (final entry in autosave.entries)
              entry.key.toString(): entry.value,
          });
        } catch (_) {
          _autosave = null;
          _autosaveId = null;
          _autosaveName = null;
        }
      }
    } catch (_) {
      // A corrupt file starts an empty store instead of blocking the page.
    }
  }

  Future<SavedNotebook> save({
    String? id,
    required String name,
    required NotebookDocument document,
  }) async {
    final trimmed = name.trim();
    final now = DateTime.now();
    final existing = id == null
        ? null
        : _saved.cast<SavedNotebook?>().firstWhere(
            (entry) => entry?.id == id,
            orElse: () => null,
          );
    final saved = SavedNotebook(
      id: existing?.id ?? _newId(),
      name: trimmed,
      updatedAt: now,
      document: NotebookDocument.fromJson(document.toJson()),
    );
    if (existing != null) {
      final index = _saved.indexOf(existing);
      _saved[index] = saved;
    } else {
      _saved.insert(0, saved);
    }
    _autosave = saved.document;
    _autosaveId = saved.id;
    _autosaveName = saved.name;
    await _persist();
    return saved;
  }

  /// Keeps the working document for the next launch.  When it belongs to a
  /// saved notebook, that record is updated in place so Open shows the latest
  /// state rather than the last explicit save.
  Future<void> autosave(
    NotebookDocument document, {
    String? savedId,
    String? name,
  }) async {
    _autosave = NotebookDocument.fromJson(document.toJson());
    _autosaveId = savedId;
    _autosaveName = name;
    if (savedId != null) {
      for (var i = 0; i < _saved.length; i++) {
        if (_saved[i].id != savedId) continue;
        _saved[i] = SavedNotebook(
          id: savedId,
          name: (name ?? _saved[i].name).trim(),
          updatedAt: DateTime.now(),
          document: NotebookDocument.fromJson(document.toJson()),
        );
        break;
      }
    }
    await _persist();
  }

  Future<void> delete(String id) async {
    _saved.removeWhere((entry) => entry.id == id);
    if (_autosaveId == id) {
      _autosaveId = null;
      _autosaveName = null;
    }
    await _persist();
  }

  String export(NotebookDocument document) =>
      const JsonEncoder.withIndent(' ').convert(document.toJson());

  NotebookDocument import(String raw) {
    final dynamic decoded;
    try {
      decoded = jsonDecode(raw);
    } on FormatException catch (error) {
      throw NotebookFormatException('invalid JSON: ${error.message}');
    }
    if (decoded is! Map) {
      throw const NotebookFormatException('notebook is not an object');
    }
    final schema = (decoded['schema'] ?? '').toString();
    if (schema != NotebookDocument.schemaVersion) {
      throw NotebookFormatException('unknown schema: $schema');
    }
    final cells = decoded['cells'];
    if (cells is! List || cells.isEmpty) {
      throw const NotebookFormatException('notebook has no cells');
    }
    final revision = decoded['revision'];
    if (revision != null && revision is! num) {
      throw const NotebookFormatException('invalid document revision');
    }
    final ids = <String>{};
    for (var i = 0; i < cells.length; i++) {
      final cell = cells[i];
      if (cell is! Map) {
        throw NotebookFormatException('cell $i is not an object');
      }
      final id = cell['id'];
      if (id is! String || id.trim().isEmpty) {
        throw NotebookFormatException('cell $i has no id');
      }
      if (!ids.add(id)) {
        throw NotebookFormatException('duplicate cell id: $id');
      }
      final sourceRevision = cell['source_revision'];
      if (sourceRevision != null && sourceRevision is! num) {
        throw NotebookFormatException('cell $id has invalid source_revision');
      }
      final executionCount = cell['execution_count'];
      if (executionCount != null && executionCount is! num) {
        throw NotebookFormatException('cell $id has invalid execution_count');
      }
      final stamp = cell['stamp'];
      if (stamp != null) {
        if (stamp is! Map) {
          throw NotebookFormatException('cell $id has invalid stamp');
        }
        final version = stamp['version'];
        if (version != null && version is! num) {
          throw NotebookFormatException('cell $id has invalid stamp version');
        }
      }
      final outputs = cell['outputs'];
      if (outputs != null) {
        if (outputs is! List) {
          throw NotebookFormatException('cell $id has invalid outputs');
        }
        for (final output in outputs) {
          if (output is! Map) {
            throw NotebookFormatException('cell $id has invalid output');
          }
          final outputStamp = output['stamp'];
          if (outputStamp != null) {
            if (outputStamp is! Map) {
              throw NotebookFormatException('cell $id has invalid stamp');
            }
            final version = outputStamp['version'];
            if (version != null && version is! num) {
              throw NotebookFormatException('cell $id has invalid stamp version');
            }
          }
        }
      }
    }
    return NotebookDocument.fromJson({
      for (final entry in decoded.entries) entry.key.toString(): entry.value,
    });
  }

  String _newId() {
    var id = 'n${DateTime.now().microsecondsSinceEpoch}';
    while (_saved.any((entry) => entry.id == id)) {
      id = '$id-1';
    }
    return id;
  }

  Future<void> _persist() {
    final data = <String, Object?>{
      'schema': storageSchema,
      if (_autosave != null) 'autosave': _autosave!.toJson(),
      if (_autosaveId != null) 'autosave_id': _autosaveId,
      if (_autosaveName != null) 'autosave_name': _autosaveName,
      'saved': [
        for (final entry in _saved)
          {
            'id': entry.id,
            'name': entry.name,
            'updated_at': entry.updatedAt.toIso8601String(),
            'document': entry.document.toJson(),
          },
      ],
    };
    final encoded = jsonEncode(data);
    final next = _writeChain.then((_) => _storage.write(encoded));
    _writeChain = next.catchError((Object _) {});
    return next;
  }
}
