import 'package:sqlite3/sqlite3.dart';

import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

class DocumentMetadata {
  const DocumentMetadata({
    required this.documentId,
    required this.title,
    required this.sourceUri,
    this.section = '',
    this.chunkCount = 0,
    this.language = 'en',
    this.checksum = '',
    required this.indexedAt,
    this.metadata = const {},
  });

  final String documentId;
  final String title;
  final String sourceUri;
  final String section;
  final int chunkCount;
  final String language;
  final String checksum;
  final DateTime indexedAt;
  final Map<String, dynamic> metadata;

  factory DocumentMetadata.fromRow(Row row) => DocumentMetadata(
    documentId: row['document_id'] as String,
    title: row['title'] as String,
    sourceUri: row['source_uri'] as String,
    section: row['section'] as String,
    chunkCount: (row['chunk_count'] as num).toInt(),
    language: row['language'] as String,
    checksum: row['checksum'] as String,
    indexedAt: parseUtc(row['indexed_at'] as String),
    metadata: decodeMetadata(row['metadata']),
  );
}

class DocumentMetadataStore {
  DocumentMetadataStore(this._database);

  final AssistantDatabase _database;

  void upsert(DocumentMetadata document) {
    if (document.documentId.trim().isEmpty ||
        document.title.trim().isEmpty ||
        document.sourceUri.trim().isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'document id, title and source uri are required',
      );
    }
    if (document.chunkCount < 0) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'chunk count must not be negative',
      );
    }
    try {
      _database.connection.execute(
        'INSERT INTO document_metadata(document_id, title, source_uri, '
        'section, chunk_count, language, checksum, indexed_at, metadata) '
        'VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?) '
        'ON CONFLICT(document_id) DO UPDATE SET '
        'title = excluded.title, source_uri = excluded.source_uri, '
        'section = excluded.section, chunk_count = excluded.chunk_count, '
        'language = excluded.language, checksum = excluded.checksum, '
        'indexed_at = excluded.indexed_at, metadata = excluded.metadata',
        [
          document.documentId,
          document.title,
          document.sourceUri,
          document.section,
          document.chunkCount,
          document.language,
          document.checksum,
          formatUtc(document.indexedAt),
          encodeMetadata(document.metadata),
        ],
      );
    } on SqliteException catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot save document metadata: $error',
      );
    }
  }

  DocumentMetadata? get(String documentId) {
    final rows = _database.connection.select(
      'SELECT * FROM document_metadata WHERE document_id = ?',
      [documentId],
    );
    if (rows.isEmpty) return null;
    return DocumentMetadata.fromRow(rows.first);
  }

  List<DocumentMetadata> list() => [
    for (final row in _database.connection.select(
      'SELECT * FROM document_metadata ORDER BY document_id ASC',
    ))
      DocumentMetadata.fromRow(row),
  ];

  bool delete(String documentId) {
    final existing = get(documentId);
    if (existing == null) return false;
    _database.connection.execute(
      'DELETE FROM document_metadata WHERE document_id = ?',
      [documentId],
    );
    return true;
  }

  int count() {
    final rows = _database.connection.select(
      'SELECT COUNT(*) AS c FROM document_metadata',
    );
    return (rows.first['c'] as num).toInt();
  }
}
