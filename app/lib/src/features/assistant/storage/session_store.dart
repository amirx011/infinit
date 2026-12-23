import 'package:sqlite3/sqlite3.dart';

import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

class SessionRecord {
  const SessionRecord({
    required this.id,
    this.title = '',
    required this.createdAt,
    required this.updatedAt,
    this.metadata = const {},
  });

  final String id;
  final String title;
  final DateTime createdAt;
  final DateTime updatedAt;
  final Map<String, dynamic> metadata;

  factory SessionRecord.fromRow(Row row) => SessionRecord(
    id: row['id'] as String,
    title: row['title'] as String,
    createdAt: parseUtc(row['created_at'] as String),
    updatedAt: parseUtc(row['updated_at'] as String),
    metadata: decodeMetadata(row['metadata']),
  );
}

class SessionStore {
  SessionStore(this._database);

  final AssistantDatabase _database;

  SessionRecord create({
    required String id,
    String title = '',
    DateTime? now,
    Map<String, dynamic> metadata = const {},
  }) {
    final trimmed = id.trim();
    if (trimmed.isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'session id must not be empty',
      );
    }
    final timestamp = (now ?? DateTime.now()).toUtc();
    final record = SessionRecord(
      id: trimmed,
      title: title,
      createdAt: timestamp,
      updatedAt: timestamp,
      metadata: Map<String, dynamic>.from(metadata),
    );
    try {
      _database.connection.execute(
        'INSERT INTO sessions(id, title, created_at, updated_at, metadata) '
        'VALUES (?, ?, ?, ?, ?)',
        [
          record.id,
          record.title,
          formatUtc(record.createdAt),
          formatUtc(record.updatedAt),
          encodeMetadata(record.metadata),
        ],
      );
    } on SqliteException catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot create session: $error',
      );
    }
    return record;
  }

  SessionRecord? get(String id) {
    final rows = _database.connection.select(
      'SELECT * FROM sessions WHERE id = ?',
      [id],
    );
    if (rows.isEmpty) return null;
    return SessionRecord.fromRow(rows.first);
  }

  List<SessionRecord> list({int limit = 100}) => [
    for (final row in _database.connection.select(
      'SELECT * FROM sessions ORDER BY updated_at DESC, rowid DESC LIMIT ?',
      [limit < 0 ? 0 : limit],
    ))
      SessionRecord.fromRow(row),
  ];

  SessionRecord update({
    required String id,
    String? title,
    Map<String, dynamic>? metadata,
    DateTime? now,
  }) {
    final existing = get(id);
    if (existing == null) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'session not found: $id',
      );
    }
    final updated = SessionRecord(
      id: existing.id,
      title: title ?? existing.title,
      createdAt: existing.createdAt,
      updatedAt: (now ?? DateTime.now()).toUtc(),
      metadata: metadata == null
          ? existing.metadata
          : Map<String, dynamic>.from(metadata),
    );
    _database.connection.execute(
      'UPDATE sessions SET title = ?, updated_at = ?, metadata = ? WHERE id = ?',
      [
        updated.title,
        formatUtc(updated.updatedAt),
        encodeMetadata(updated.metadata),
        updated.id,
      ],
    );
    return updated;
  }

  bool delete(String id) {
    final before = count();
    _database.connection.execute('DELETE FROM sessions WHERE id = ?', [id]);
    return count() < before;
  }

  int count() {
    final rows = _database.connection.select(
      'SELECT COUNT(*) AS c FROM sessions',
    );
    return (rows.first['c'] as num).toInt();
  }
}
