/// Manifest describing the bundled SQLite documentation index.
class KnowledgeManifest {
  const KnowledgeManifest({
    required this.schemaVersion,
    required this.documentCount,
    required this.chunkCount,
    required this.sha256,
    required this.asset,
    required this.sourceSha256,
    required this.contentSha256,
    required this.guideVersion,
    this.sqliteBytes,
  });

  static const int supportedSchemaVersion = 1;
  static const String manifestAssetPath =
      'assets/assistant/knowledge/knowledge_manifest.json';
  static const String sqliteAssetPath =
      'assets/assistant/knowledge/assistant_docs.sqlite';
  static const String expectedAsset = sqliteAssetPath;
  static const int studyArticleCount = 65;

  final int schemaVersion;
  final int documentCount;
  final int chunkCount;
  final String sha256;
  final String asset;
  final String sourceSha256;
  final String contentSha256;
  final int guideVersion;
  final int? sqliteBytes;

  String get stamp => 'v$schemaVersion:$sha256';

  factory KnowledgeManifest.fromJson(Map<String, dynamic> json) {
    final schemaVersion = _requireInt(json['schema_version'], 'schema_version');
    if (schemaVersion != supportedSchemaVersion) {
      throw FormatException(
        'unsupported knowledge schema version: $schemaVersion',
      );
    }
    final documentCount = _requireInt(json['document_count'], 'document_count');
    final chunkCount = _requireInt(json['chunk_count'], 'chunk_count');
    if (documentCount < KnowledgeManifest.studyArticleCount + 1) {
      throw const FormatException('knowledge manifest document_count too small');
    }
    if (chunkCount < documentCount) {
      throw const FormatException('knowledge manifest chunk_count too small');
    }
    final sha256 = _requireSha256(json['sha256'], 'sha256');
    final asset = _requireString(json['asset'], 'asset');
    if (asset != expectedAsset) {
      throw FormatException('unexpected knowledge asset path: $asset');
    }
    final sourceSha256 = _requireSha256(json['source_sha256'], 'source_sha256');
    final contentSha256 = _requireSha256(
      json['content_sha256'],
      'content_sha256',
    );
    final guideVersion = _requireInt(json['guide_version'], 'guide_version');
    final bytesRaw = json['sqlite_bytes'];
    int? sqliteBytes;
    if (bytesRaw != null) {
      sqliteBytes = _requireInt(bytesRaw, 'sqlite_bytes');
      if (sqliteBytes <= 0) {
        throw const FormatException('sqlite_bytes must be positive');
      }
    }
    return KnowledgeManifest(
      schemaVersion: schemaVersion,
      documentCount: documentCount,
      chunkCount: chunkCount,
      sha256: sha256,
      asset: asset,
      sourceSha256: sourceSha256,
      contentSha256: contentSha256,
      guideVersion: guideVersion,
      sqliteBytes: sqliteBytes,
    );
  }

  static int _requireInt(Object? value, String field) {
    if (value is int && value >= 0) return value;
    if (value is num && value >= 0 && value == value.roundToDouble()) {
      return value.toInt();
    }
    throw FormatException('knowledge manifest $field is invalid');
  }

  static String _requireString(Object? value, String field) {
    if (value is String && value.trim().isNotEmpty) return value;
    throw FormatException('knowledge manifest $field is invalid');
  }

  static String _requireSha256(Object? value, String field) {
    final text = _requireString(value, field);
    if (!RegExp(r'^[0-9a-f]{64}$').hasMatch(text)) {
      throw FormatException('knowledge manifest $field is not sha256');
    }
    return text;
  }
}

class KnowledgeIndexException implements Exception {
  const KnowledgeIndexException(this.code, this.message);

  final String code;
  final String message;

  @override
  String toString() => 'KnowledgeIndexException($code): $message';
}
