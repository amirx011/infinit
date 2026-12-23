import 'dart:convert';
import 'dart:io';
import 'dart:isolate';

import 'package:crypto/crypto.dart';
import 'package:flutter/services.dart';
import 'package:sqlite3/sqlite3.dart';

import 'knowledge_manifest.dart';

/// Runs on a worker isolate: verifies the bundled index checksum and atomically
/// stages the read-only SQLite file without blocking the UI isolate.
Future<void> _stageKnowledgeFiles(Map<String, dynamic> payload) async {
  final bytes = payload['bytes'] as Uint8List;
  final expected = payload['sha256'] as String;
  final digest = sha256.convert(bytes).toString();
  if (digest != expected) {
    throw StateError('sha256_mismatch: bundled knowledge index checksum '
        'mismatch');
  }
  final dbFile = File(payload['db_path'] as String);
  await dbFile.parent.create(recursive: true);
  final temp = File('${dbFile.path}.tmp');
  try {
    await temp.writeAsBytes(bytes, flush: true);
    if (await dbFile.exists()) await dbFile.delete();
    await temp.rename(dbFile.path);
    await File(payload['stamp_path'] as String)
        .writeAsString(payload['stamp'] as String, flush: true);
  } finally {
    if (await temp.exists()) {
      try {
        await temp.delete();
      } catch (_) {}
    }
  }
}

/// One preserved row of the bundled offline documentation index.
class StoredChunk {
  const StoredChunk({
    required this.chunkId,
    required this.documentId,
    required this.title,
    required this.section,
    required this.sourceUri,
    required this.ordinal,
    required this.text,
  });

  final String chunkId;
  final String documentId;
  final String title;
  final String section;
  final String sourceUri;
  final int ordinal;
  final String text;

  factory StoredChunk.fromRow(Row row) => StoredChunk(
    chunkId: row['chunk_id'] as String,
    documentId: row['document_id'] as String,
    title: row['title'] as String,
    section: row['section'] as String,
    sourceUri: row['source_uri'] as String,
    ordinal: (row['ordinal'] as num).toInt(),
    text: row['text'] as String,
  );
}

/// A BM25-scored FTS5 search result. Higher [score] means a better match.
class KnowledgeSearchHit {
  const KnowledgeSearchHit({required this.chunk, required this.score});

  final StoredChunk chunk;
  final double score;
}

/// Opens the bundled SQLite FTS5 index after copying it out of the assets.
///
/// Android assets cannot be opened by SQLite C directly, so the database is
/// staged into a writable local directory once and then opened read-only. The
/// copy is replaced only when the local file is missing/empty or the manifest
/// schema version or SHA-256 changes.
class SqliteFtsStore {
  SqliteFtsStore._(
    this._database, {
    required this.manifest,
    required this.databasePath,
    required this.localDirectory,
  });

  final Database _database;
  final KnowledgeManifest manifest;
  final String databasePath;
  final Directory localDirectory;
  bool _closed = false;

  static const String stampFileName = '.knowledge_stamp';

  /// Raw read-only connection, exposed so tests can prove writes are refused.
  Database get connection => _database;

  bool get isClosed => _closed;

  static Future<SqliteFtsStore> open({
    AssetBundle? bundle,
    Directory? directory,
    MethodChannel? channel,
    bool forceCopy = false,
  }) async {
    final assets = bundle ?? rootBundle;
    final localDir = directory ?? await _defaultKnowledgeDirectory(channel: channel);
    await localDir.create(recursive: true);

    final manifest = await _loadManifest(assets);
    final dbFile = File(
      '${localDir.path}${Platform.pathSeparator}assistant_docs.sqlite',
    );
    final stampFile = File(
      '${localDir.path}${Platform.pathSeparator}$stampFileName',
    );

    var needsCopy = forceCopy || !await dbFile.exists();
    if (!needsCopy) {
      final length = await dbFile.length();
      if (length == 0 ||
          (manifest.sqliteBytes != null && length != manifest.sqliteBytes)) {
        needsCopy = true;
      }
    }
    if (!needsCopy) {
      String stamp = '';
      try {
        stamp = (await stampFile.readAsString()).trim();
      } catch (_) {
        stamp = '';
      }
      if (stamp != manifest.stamp) needsCopy = true;
    }

    if (needsCopy) {
      final bytes = await _loadSqliteBytes(assets, manifest);
      try {
        await Isolate.run(
          () => _stageKnowledgeFiles({
            'bytes': bytes,
            'sha256': manifest.sha256,
            'stamp': manifest.stamp,
            'db_path': dbFile.path,
            'stamp_path': stampFile.path,
          }),
        );
      } catch (error) {
        if ('$error'.contains('sha256_mismatch')) {
          throw const KnowledgeIndexException(
            'sha256_mismatch',
            'bundled knowledge index checksum mismatch',
          );
        }
        rethrow;
      }
      try {
        assets.evict(KnowledgeManifest.sqliteAssetPath);
      } catch (_) {}
    }

    Database database;
    try {
      database = sqlite3.open(dbFile.path, mode: OpenMode.readOnly);
    } catch (error) {
      throw KnowledgeIndexException(
        'open_failed',
        'cannot open knowledge index read-only: $error',
      );
    }
    try {
      final rows = database.select(
        "SELECT value FROM metadata WHERE key = 'schema_version'",
      );
      if (rows.isEmpty || rows.first['value'].toString() !=
          '${KnowledgeManifest.supportedSchemaVersion}') {
        throw const KnowledgeIndexException(
          'schema_mismatch',
          'knowledge index schema version does not match the manifest',
        );
      }
    } catch (error) {
      database.close();
      if (error is KnowledgeIndexException) rethrow;
      throw KnowledgeIndexException(
        'schema_mismatch',
        'cannot validate knowledge index schema: $error',
      );
    }
    return SqliteFtsStore._(
      database,
      manifest: manifest,
      databasePath: dbFile.path,
      localDirectory: localDir,
    );
  }

  static Future<KnowledgeManifest> _loadManifest(AssetBundle assets) async {
    try {
      final raw = await assets.loadString(KnowledgeManifest.manifestAssetPath);
      final decoded = jsonDecode(raw);
      if (decoded is! Map) {
        throw const FormatException('manifest root must be an object');
      }
      return KnowledgeManifest.fromJson(Map<String, dynamic>.from(decoded));
    } on KnowledgeIndexException {
      rethrow;
    } catch (error) {
      throw KnowledgeIndexException(
        'manifest_invalid',
        'cannot read knowledge manifest: $error',
      );
    }
  }

  static Future<Uint8List> _loadSqliteBytes(
    AssetBundle assets,
    KnowledgeManifest manifest,
  ) async {
    final ByteData data;
    try {
      data = await assets.load(manifest.asset);
    } catch (error) {
      throw KnowledgeIndexException(
        'asset_missing',
        'cannot load knowledge index asset: $error',
      );
    }
    final bytes = data.buffer.asUint8List(
      data.offsetInBytes,
      data.lengthInBytes,
    );
    return bytes;
  }

  static Future<Directory> _defaultKnowledgeDirectory({
    MethodChannel? channel,
  }) async {
    if (Platform.isAndroid) {
      try {
        final filesDir = await (channel ??
                const MethodChannel('ir.infinit/settings'))
            .invokeMethod<String>('files_dir');
        if (filesDir != null && filesDir.isNotEmpty) {
          return Directory(
            '$filesDir${Platform.pathSeparator}assistant'
            '${Platform.pathSeparator}knowledge',
          );
        }
      } catch (_) {}
    }
    final env = Platform.environment;
    if (Platform.isLinux || Platform.isMacOS) {
      final xdg = env['XDG_DATA_HOME'];
      final home = env['HOME'];
      final base = (xdg != null && xdg.isNotEmpty)
          ? xdg
          : (home != null && home.isNotEmpty
                ? '$home${Platform.pathSeparator}.local'
                      '${Platform.pathSeparator}share'
                : null);
      if (base != null) {
        return Directory(
          '$base${Platform.pathSeparator}infinit${Platform.pathSeparator}assistant'
          '${Platform.pathSeparator}knowledge',
        );
      }
    }
    if (Platform.isWindows) {
      final local = env['LOCALAPPDATA'];
      final base = (local != null && local.isNotEmpty) ? local : env['TEMP'];
      if (base != null && base.isNotEmpty) {
        return Directory(
          '$base${Platform.pathSeparator}Infinit'
          '${Platform.pathSeparator}assistant'
          '${Platform.pathSeparator}knowledge',
        );
      }
    }
    return Directory(
      '${Directory.systemTemp.path}${Platform.pathSeparator}infinit'
      '${Platform.pathSeparator}assistant'
      '${Platform.pathSeparator}knowledge',
    );
  }

  /// Executes a sanitized FTS5 expression with bound parameters only.
  List<KnowledgeSearchHit> searchMatch(
    String matchExpression, {
    int limit = 8,
    double titleWeight = 5.0,
    double sectionWeight = 2.0,
    double bodyWeight = 1.0,
  }) {
    _ensureOpen();
    final expression = matchExpression.trim();
    if (expression.isEmpty) return const [];
    final safeLimit = limit.clamp(1, 50);
    final rows = _database.select(
      '''
      SELECT c.chunk_id, c.document_id, c.title, c.section, c.source_uri,
             c.ordinal, c.text,
             -bm25(chunks_fts, ?, ?, ?) AS score
      FROM chunks_fts
      JOIN chunks c ON c.id = chunks_fts.rowid
      WHERE chunks_fts MATCH ?
      ORDER BY score DESC, c.ordinal ASC, c.id ASC
      LIMIT ?
      ''',
      [titleWeight, sectionWeight, bodyWeight, expression, safeLimit],
    );
    return [
      for (final row in rows)
        KnowledgeSearchHit(
          chunk: StoredChunk.fromRow(row),
          score: (row['score'] as num).toDouble(),
        ),
    ];
  }

  StoredChunk? findChunk(String chunkId) {
    _ensureOpen();
    final rows = _database.select(
      '''
      SELECT chunk_id, document_id, title, section, source_uri, ordinal, text
      FROM chunks WHERE chunk_id = ? LIMIT 1
      ''',
      [chunkId],
    );
    if (rows.isEmpty) return null;
    return StoredChunk.fromRow(rows.first);
  }

  Map<String, String> metadata() {
    _ensureOpen();
    return {
      for (final row in _database.select('SELECT key, value FROM metadata'))
        row['key'] as String: row['value'] as String,
    };
  }

  void _ensureOpen() {
    if (_closed) {
      throw StateError('SqliteFtsStore is closed');
    }
  }

  void close() {
    if (_closed) return;
    _closed = true;
    _database.close();
  }
}
