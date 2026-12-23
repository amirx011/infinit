import '../contracts/source_citation.dart';
import 'sqlite_fts_store.dart';

class CitationIntegrityException implements Exception {
  const CitationIntegrityException(this.message, {this.chunkId});

  final String message;
  final String? chunkId;

  @override
  String toString() => 'CitationIntegrityException: $message';
}

/// Verifies citations against the exact rows stored in the offline index.
///
/// A citation is valid only when a row with the same `chunk_id` exists and its
/// `document_id`, `title`, `section`, and `source_uri` match verbatim. Titles,
/// sections, URIs and chunk ids are never repaired or synthesized.
class CitationIntegrity {
  const CitationIntegrity._();

  static StoredChunk? resolve(
    SourceCitation citation, {
    required SqliteFtsStore store,
  }) {
    final row = store.findChunk(citation.chunkId);
    if (row == null) return null;
    if (row.documentId != citation.documentId) return null;
    if (row.title != citation.title) return null;
    if (row.section != citation.section) return null;
    if (row.sourceUri != citation.sourceUri) return null;
    return row;
  }

  static bool verify(
    SourceCitation citation, {
    required SqliteFtsStore store,
  }) => resolve(citation, store: store) != null;

  static void enforce(
    SourceCitation citation, {
    required SqliteFtsStore store,
  }) {
    if (!verify(citation, store: store)) {
      throw CitationIntegrityException(
        'citation does not match a stored knowledge chunk',
        chunkId: citation.chunkId,
      );
    }
  }

  /// Keeps only exact stored rows, preserving the caller's order.
  static List<SourceCitation> verified(
    Iterable<SourceCitation> citations, {
    required SqliteFtsStore store,
  }) => [
    for (final citation in citations)
      if (verify(citation, store: store)) citation,
  ];

  /// Enforces every citation and returns them unchanged in order.
  static List<SourceCitation> enforceAll(
    Iterable<SourceCitation> citations, {
    required SqliteFtsStore store,
  }) {
    final list = citations.toList(growable: false);
    for (final citation in list) {
      enforce(citation, store: store);
    }
    return list;
  }

  static SourceCitation citationFor(
    StoredChunk chunk, {
    String excerpt = '',
    double? score,
  }) => SourceCitation(
    documentId: chunk.documentId,
    title: chunk.title,
    section: chunk.section,
    sourceUri: chunk.sourceUri,
    chunkId: chunk.chunkId,
    excerpt: excerpt,
    score: score,
  );
}
