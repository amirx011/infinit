import 'package:sqlite3/sqlite3.dart';

import '../contracts/verification_result.dart';
import '../guards/confidence_policy.dart';
import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

class VerificationRecord {
  const VerificationRecord({
    required this.id,
    required this.requestId,
    this.sessionId,
    this.messageId,
    required this.status,
    required this.evidenceComplete,
    required this.confidenceLabel,
    this.payload = const {},
    required this.createdAt,
  });

  final String id;
  final String requestId;
  final String? sessionId;
  final String? messageId;
  final VerificationStatus status;
  final bool evidenceComplete;
  final ConfidenceLabel confidenceLabel;

  /// Score remains unset until calibration.
  double? get score => null;
  final Map<String, dynamic> payload;
  final DateTime createdAt;

  factory VerificationRecord.fromRow(Row row) => VerificationRecord(
    id: row['id'] as String,
    requestId: row['request_id'] as String,
    sessionId: row['session_id'] as String?,
    messageId: row['message_id'] as String?,
    status: VerificationStatus.parse(row['status']),
    evidenceComplete: (row['evidence_complete'] as num).toInt() == 1,
    confidenceLabel: _parseLabel(row['confidence_label'] as String),
    payload: decodeMetadata(row['payload']),
    createdAt: parseUtc(row['created_at'] as String),
  );

  static ConfidenceLabel _parseLabel(String raw) {
    for (final label in ConfidenceLabel.values) {
      if (label.wireName == raw) return label;
    }
    throw FormatException('unknown confidence label: $raw');
  }
}

class VerificationRecordStore {
  VerificationRecordStore(this._database);

  final AssistantDatabase _database;

  void save(VerificationRecord record) {
    if (record.id.trim().isEmpty || record.requestId.trim().isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'verification record id and request id are required',
      );
    }
    try {
      _database.connection.execute(
        'INSERT INTO verification_records(id, request_id, session_id, '
        'message_id, status, evidence_complete, confidence_label, score, '
        'payload, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, NULL, ?, ?) '
        'ON CONFLICT(id) DO UPDATE SET '
        'request_id = excluded.request_id, session_id = excluded.session_id, '
        'message_id = excluded.message_id, status = excluded.status, '
        'evidence_complete = excluded.evidence_complete, '
        'confidence_label = excluded.confidence_label, '
        'score = NULL, payload = excluded.payload, '
        'created_at = excluded.created_at',
        [
          record.id.trim(),
          record.requestId.trim(),
          record.sessionId,
          record.messageId,
          record.status.wireName,
          record.evidenceComplete ? 1 : 0,
          record.confidenceLabel.wireName,
          encodeMetadata(record.payload),
          formatUtc(record.createdAt),
        ],
      );
    } on SqliteException catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot save verification record: $error',
      );
    }
  }

  VerificationRecord? get(String id) {
    final rows = _database.connection.select(
      'SELECT * FROM verification_records WHERE id = ?',
      [id],
    );
    if (rows.isEmpty) return null;
    return VerificationRecord.fromRow(rows.first);
  }

  List<VerificationRecord> listByRequest(String requestId) => [
    for (final row in _database.connection.select(
      'SELECT * FROM verification_records WHERE request_id = ? '
      'ORDER BY created_at ASC, rowid ASC',
      [requestId],
    ))
      VerificationRecord.fromRow(row),
  ];

  List<VerificationRecord> listBySession(String sessionId) => [
    for (final row in _database.connection.select(
      'SELECT * FROM verification_records WHERE session_id = ? '
      'ORDER BY created_at ASC, rowid ASC',
      [sessionId],
    ))
      VerificationRecord.fromRow(row),
  ];

  bool delete(String id) {
    final existing = get(id);
    if (existing == null) return false;
    _database.connection.execute(
      'DELETE FROM verification_records WHERE id = ?',
      [id],
    );
    return true;
  }
}
