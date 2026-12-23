import 'dart:io';

import 'package:sqlite3/sqlite3.dart';

import 'storage_exceptions.dart';

/// Writable local persistence for assistant sessions, settings and caches.
///
/// It is a separate SQLite file from the read-only bundled documentation
/// index (`assistant_docs.sqlite`). Foreign keys are enabled on every
/// connection and schema changes are run as versioned transactions tracked by
/// `PRAGMA user_version`.
class AssistantDatabase {
  AssistantDatabase._(this._database, {required this.path});

  static const int currentSchemaVersion = 1;
  static const String fileName = 'assistant_state.sqlite';
  static const String readOnlyDocsFileName = 'assistant_docs.sqlite';

  final Database _database;
  final String path;
  bool _closed = false;

  Database get connection => _database;
  bool get isClosed => _closed;
  int get userVersion => _readUserVersion(_database);
  int get schemaVersion => userVersion;

  bool get foreignKeysEnabled {
    final rows = _database.select('PRAGMA foreign_keys');
    if (rows.isEmpty) return false;
    final value = rows.first.values.first;
    return value == 1 || value == true;
  }

  List<String> tableNames() => [
    for (final row in _database.select(
      "SELECT name FROM sqlite_master WHERE type = 'table' "
      "AND name NOT LIKE 'sqlite_%' ORDER BY name",
    ))
      row['name'] as String,
  ];

  static AssistantDatabase open({Directory? directory, String? path}) {
    final String dbPath;
    if (path != null && path.trim().isNotEmpty) {
      dbPath = path;
    } else {
      if (directory == null) {
        throw const AssistantStorageException(
          AssistantStorageException.storageError,
          'a directory or database path is required',
        );
      }
      directory.createSync(recursive: true);
      dbPath = '${directory.path}${Platform.pathSeparator}$fileName';
    }
    if (dbPath.endsWith(Platform.pathSeparator + readOnlyDocsFileName) ||
        dbPath == readOnlyDocsFileName) {
      throw const AssistantStorageException(
        AssistantStorageException.storageError,
        'assistant_docs.sqlite is read-only and cannot be used for state',
      );
    }
    Database database;
    try {
      database = sqlite3.open(dbPath);
    } catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot open assistant state database: $error',
      );
    }
    try {
      database.execute('PRAGMA foreign_keys = ON');
      final fkRows = database.select('PRAGMA foreign_keys');
      if (fkRows.isEmpty ||
          (fkRows.first.values.first != 1 && fkRows.first.values.first != true)) {
        throw const AssistantStorageException(
          AssistantStorageException.storageError,
          'cannot enable foreign key enforcement',
        );
      }
      runMigrations(database);
    } catch (error) {
      database.close();
      if (error is AssistantStorageException) rethrow;
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot initialise assistant state database: $error',
      );
    }
    return AssistantDatabase._(database, path: dbPath);
  }

  /// Runs pending migrations one version at a time, each inside a transaction.
  /// Exposed so tests can prove that a failing statement rolls back both the
  /// DDL and the `PRAGMA user_version` bump.
  static void runMigrations(
    Database database, {
    Map<int, List<String>>? migrations,
    int targetVersion = currentSchemaVersion,
  }) {
    final available = migrations ?? _migrations;
    final current = _readUserVersion(database);
    if (current > targetVersion) {
      throw AssistantStorageException(
        AssistantStorageException.schemaTooNew,
        'database schema version $current is newer than supported '
        '$targetVersion',
      );
    }
    for (var next = current + 1; next <= targetVersion; next++) {
      final statements = available[next];
      if (statements == null) {
        throw AssistantStorageException(
          AssistantStorageException.migrationFailed,
          'missing migration for schema version $next',
        );
      }
      database.execute('BEGIN IMMEDIATE');
      try {
        for (final statement in statements) {
          database.execute(statement);
        }
        database.execute('PRAGMA user_version = $next');
        database.execute('COMMIT');
      } catch (error) {
        try {
          database.execute('ROLLBACK');
        } catch (_) {}
        throw AssistantStorageException(
          AssistantStorageException.migrationFailed,
          'migration to schema version $next failed: $error',
        );
      }
    }
  }

  T transaction<T>(T Function() action) {
    _database.execute('BEGIN IMMEDIATE');
    try {
      final result = action();
      _database.execute('COMMIT');
      return result;
    } catch (_) {
      try {
        _database.execute('ROLLBACK');
      } catch (_) {}
      rethrow;
    }
  }

  void close() {
    if (_closed) return;
    _closed = true;
    _database.close();
  }

  static int _readUserVersion(Database database) {
    final rows = database.select('PRAGMA user_version');
    if (rows.isEmpty) return 0;
    final value = rows.first.values.first;
    return value is int ? value : (value is num ? value.toInt() : 0);
  }

  static const Map<int, List<String>> _migrations = {
    1: [
      '''
CREATE TABLE sessions (
  id TEXT PRIMARY KEY,
  title TEXT NOT NULL DEFAULT '',
  created_at TEXT NOT NULL,
  updated_at TEXT NOT NULL,
  metadata TEXT NOT NULL DEFAULT '{}'
)''',
      '''
CREATE TABLE messages (
  id TEXT PRIMARY KEY,
  session_id TEXT NOT NULL REFERENCES sessions(id) ON DELETE CASCADE,
  role TEXT NOT NULL CHECK (role IN ('user', 'assistant', 'system')),
  content TEXT NOT NULL,
  created_at TEXT NOT NULL,
  metadata TEXT NOT NULL DEFAULT '{}'
)''',
      '''
CREATE INDEX idx_messages_session_created
ON messages(session_id, created_at)''',
      '''
CREATE TABLE assistant_settings (
  key TEXT PRIMARY KEY,
  value TEXT NOT NULL,
  updated_at TEXT NOT NULL
)''',
      '''
INSERT INTO assistant_settings(key, value, updated_at) VALUES
  ('cloud_enabled', 'false', '1970-01-01T00:00:00.000Z'),
  ('web_search_enabled', 'false', '1970-01-01T00:00:00.000Z'),
  ('telemetry_enabled', 'false', '1970-01-01T00:00:00.000Z'),
  ('store_history_enabled', 'true', '1970-01-01T00:00:00.000Z')''',
      '''
CREATE TABLE document_metadata (
  document_id TEXT PRIMARY KEY,
  title TEXT NOT NULL,
  source_uri TEXT NOT NULL,
  section TEXT NOT NULL DEFAULT '',
  chunk_count INTEGER NOT NULL DEFAULT 0 CHECK (chunk_count >= 0),
  language TEXT NOT NULL DEFAULT 'en',
  checksum TEXT NOT NULL DEFAULT '',
  indexed_at TEXT NOT NULL,
  metadata TEXT NOT NULL DEFAULT '{}'
)''',
      '''
CREATE TABLE retrieval_cache (
  cache_key TEXT PRIMARY KEY,
  query TEXT NOT NULL,
  source TEXT NOT NULL,
  payload TEXT NOT NULL,
  created_at TEXT NOT NULL,
  expires_at TEXT NOT NULL,
  hit_count INTEGER NOT NULL DEFAULT 0 CHECK (hit_count >= 0)
)''',
      '''
CREATE INDEX idx_retrieval_cache_expires
ON retrieval_cache(expires_at)''',
      '''
CREATE TABLE provider_configuration (
  provider_id TEXT PRIMARY KEY,
  provider_type TEXT NOT NULL,
  endpoint TEXT NOT NULL DEFAULT '',
  model_name TEXT NOT NULL DEFAULT '',
  opt_in INTEGER NOT NULL DEFAULT 0 CHECK (opt_in IN (0, 1)),
  enabled INTEGER NOT NULL DEFAULT 0 CHECK (enabled IN (0, 1)),
  timeout_ms INTEGER NOT NULL DEFAULT 30000 CHECK (timeout_ms > 0),
  updated_at TEXT NOT NULL
)''',
      '''
CREATE TABLE verification_records (
  id TEXT PRIMARY KEY,
  request_id TEXT NOT NULL,
  session_id TEXT REFERENCES sessions(id) ON DELETE SET NULL,
  message_id TEXT REFERENCES messages(id) ON DELETE SET NULL,
  status TEXT NOT NULL CHECK (
    status IN ('VERIFIED', 'MISMATCH', 'UNVERIFIED', 'INVALID_INPUT',
               'CORE_ERROR')
  ),
  evidence_complete INTEGER NOT NULL DEFAULT 0
    CHECK (evidence_complete IN (0, 1)),
  confidence_label TEXT NOT NULL
    CHECK (confidence_label IN ('HIGH', 'MEDIUM', 'LOW')),
  score REAL CHECK (score IS NULL),
  payload TEXT NOT NULL DEFAULT '{}',
  created_at TEXT NOT NULL
)''',
      '''
CREATE INDEX idx_verification_records_request
ON verification_records(request_id)''',
    ],
  };
}
