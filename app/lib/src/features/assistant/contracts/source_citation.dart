import 'contract_version.dart';

/// A citation that points at one preserved chunk of bundled documentation.
/// Titles, URIs and chunk ids come verbatim from the index; nothing is
/// synthesized by the model.
class SourceCitation {
  const SourceCitation({
    this.version = kAssistantContractVersion,
    required this.documentId,
    required this.title,
    this.section = '',
    required this.sourceUri,
    required this.chunkId,
    this.excerpt = '',
    this.score,
  });

  final int version;
  final String documentId;
  final String title;
  final String section;
  final String sourceUri;
  final String chunkId;
  final String excerpt;
  final double? score;

  factory SourceCitation.fromJson(Map<String, dynamic> json) {
    final version = readAssistantContractVersion(json);
    if (version < 1 || version > kAssistantContractVersion) {
      throw FormatException('unsupported assistant contract version: $version');
    }
    final scoreRaw = json['score'];
    return SourceCitation(
      version: version,
      documentId: requireJsonString(json['document_id'], 'document_id'),
      title: requireJsonString(json['title'], 'title'),
      section: readJsonString(json['section']),
      sourceUri: requireJsonString(json['source_uri'], 'source_uri'),
      chunkId: requireJsonString(json['chunk_id'], 'chunk_id'),
      excerpt: readJsonString(json['excerpt']),
      score: scoreRaw is num ? scoreRaw.toDouble() : null,
    );
  }

  Map<String, dynamic> toJson() => {
    'version': version,
    'document_id': documentId,
    'title': title,
    'section': section,
    'source_uri': sourceUri,
    'chunk_id': chunkId,
    'excerpt': excerpt,
    if (score != null) 'score': score,
  };

  @override
  bool operator ==(Object other) =>
      other is SourceCitation &&
      other.version == version &&
      other.documentId == documentId &&
      other.title == title &&
      other.section == section &&
      other.sourceUri == sourceUri &&
      other.chunkId == chunkId &&
      other.excerpt == excerpt &&
      other.score == score;

  @override
  int get hashCode => Object.hash(
    version,
    documentId,
    title,
    section,
    sourceUri,
    chunkId,
    excerpt,
    score,
  );

  @override
  String toString() => 'SourceCitation($documentId/$chunkId)';
}
