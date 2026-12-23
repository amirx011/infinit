import 'package:sqlite3/sqlite3.dart';

import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

class MessageRecord {
  const MessageRecord({
    required this.id,
    required this.sessionId,
    required this.role,
    required this.content,
    required this.createdAt,
    this.metadata = const {},
  });

  final String id;
  final String sessionId;
  final String role;
  final String content;
  final DateTime createdAt;
  final Map<String, dynamic> metadata;

  factory MessageRecord.fromRow(Row row) => MessageRecord(
    id: row['id'] as String,
    sessionId: row['session_id'] as String,
    role: row['role'] as String,
    content: row['content'] as String,
    createdAt: parseUtc(row['created_at'] as String),
    metadata: decodeMetadata(row['metadata']),
  );
}

class MessageStore {
  MessageStore(this._database);

  static const Set<String> validRoles = {'user', 'assistant', 'system'};

  final AssistantDatabase _database;

  MessageRecord add({
    required String id,
    required String sessionId,
    required String role,
    required String content,
    DateTime? now,
    Map<String, dynamic> metadata = const {},
  }) {
    if (id.trim().isEmpty || sessionId.trim().isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'message id and session id must not be empty',
      );
    }
    if (!validRoles.contains(role)) {
      throw StorageValidationException(
        'INVALID_ARGUMENT',
        'unsupported message role: $role',
      );
    }
    final timestamp = (now ?? DateTime.now()).toUtc();
    final record = MessageRecord(
      id: id.trim(),
      sessionId: sessionId.trim(),
      role: role,
      content: content,
      createdAt: timestamp,
      metadata: Map<String, dynamic>.from(metadata),
    );
    try {
      _database.connection.execute(
        'INSERT INTO messages(id, session_id, role, content, created_at, '
        'metadata) VALUES (?, ?, ?, ?, ?, ?)',
        [
          record.id,
          record.sessionId,
          record.role,
          record.content,
          formatUtc(record.createdAt),
          encodeMetadata(record.metadata),
        ],
      );
    } on SqliteException catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot add message: $error',
      );
    }
    return record;
  }

  MessageRecord? get(String id) {
    final rows = _database.connection.select(
      'SELECT * FROM messages WHERE id = ?',
      [id],
    );
    if (rows.isEmpty) return null;
    return MessageRecord.fromRow(rows.first);
  }

  List<MessageRecord> listBySession(String sessionId, {int limit = 500}) => [
    for (final row in _database.connection.select(
      'SELECT * FROM messages WHERE session_id = ? '
      'ORDER BY created_at ASC, rowid ASC LIMIT ?',
      [sessionId, limit < 0 ? 0 : limit],
    ))
      MessageRecord.fromRow(row),
  ];

  bool delete(String id) {
    final existing = get(id);
    if (existing == null) return false;
    _database.connection.execute('DELETE FROM messages WHERE id = ?', [id]);
    return true;
  }

  int deleteBySession(String sessionId) {
    final before = countForSession(sessionId);
    _database.connection.execute(
      'DELETE FROM messages WHERE session_id = ?',
      [sessionId],
    );
    return before - countForSession(sessionId);
  }

  int countForSession(String sessionId) {
    final rows = _database.connection.select(
      'SELECT COUNT(*) AS c FROM messages WHERE session_id = ?',
      [sessionId],
    );
    return (rows.first['c'] as num).toInt();
  }
}
