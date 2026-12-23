import 'dart:math' as math;

import '../contracts/source_citation.dart';
import 'citation_integrity.dart';
import 'knowledge_query_sanitizer.dart';
import 'semantic_ranker.dart';
import 'sqlite_fts_store.dart';

/// One retained BM25 hit with its immutable index row.
class RetrievedChunk {
  const RetrievedChunk({required this.chunk, required this.score});

  final StoredChunk chunk;
  final double score;

  SourceCitation toCitation({int maxExcerptChars = 600}) =>
      CitationIntegrity.citationFor(
        chunk,
        excerpt: _excerpt(maxExcerptChars),
        score: score,
      );

  String _excerpt(int maxChars) {
    final text = chunk.text.trim();
    if (text.length <= maxChars) return text;
    final clipped = text.substring(0, maxChars);
    final lastSpace = clipped.lastIndexOf(' ');
    return '${(lastSpace > maxChars ~/ 2 ? clipped.substring(0, lastSpace) : clipped).trimRight()}...';
  }
}

class KnowledgeRetrievalResult {
  const KnowledgeRetrievalResult({
    required this.query,
    required this.sanitized,
    required this.hits,
    required this.semanticApplied,
  });

  final String query;
  final SanitizedKnowledgeQuery sanitized;
  final List<RetrievedChunk> hits;
  final bool semanticApplied;

  bool get isEmpty => hits.isEmpty;

  List<SourceCitation> get citations => [
    for (final hit in hits) hit.toCitation(),
  ];
}

/// Offline documentation retriever over the bundled SQLite FTS5 index.
///
/// Retrieval is FTS5/BM25 only by default. An optional semantic ranker can be
/// supplied, but it only runs when [enableSemantic] is explicitly true and the
/// ranker reports itself enabled; it may only reorder existing FTS candidates.
class KnowledgeRetriever {
  KnowledgeRetriever({
    required this.store,
    this.sanitizer = const KnowledgeQuerySanitizer(),
    this.semanticRanker = const DisabledKnowledgeSemanticRanker(),
    this.enableSemantic = false,
    this.defaultLimit = 5,
  }) : assert(defaultLimit > 0);

  final SqliteFtsStore store;
  final KnowledgeQuerySanitizer sanitizer;
  final KnowledgeSemanticRanker semanticRanker;
  final bool enableSemantic;
  final int defaultLimit;

  bool get usesSemanticRanker => enableSemantic && semanticRanker.enabled;

  Future<KnowledgeRetrievalResult> retrieve(
    String query, {
    int? limit,
    bool? enableSemanticOverride,
  }) async {
    final requestedLimit = math.max(1, math.min(50, limit ?? defaultLimit));
    final sanitized = sanitizer.sanitize(query);
    if (sanitized.isEmpty || sanitized.matchExpression == null) {
      return KnowledgeRetrievalResult(
        query: query,
        sanitized: sanitized,
        hits: const [],
        semanticApplied: false,
      );
    }

    final useSemantic =
        (enableSemanticOverride ?? enableSemantic) && semanticRanker.enabled;
    final candidateLimit = useSemantic
        ? math.min(50, math.max(requestedLimit * 3, 12))
        : requestedLimit;
    final rawHits = store.searchMatch(
      sanitized.matchExpression!,
      limit: candidateLimit,
    );
    var hits = [
      for (final hit in rawHits)
        RetrievedChunk(chunk: hit.chunk, score: hit.score),
    ];
    var semanticApplied = false;
    if (useSemantic && hits.length > 1) {
      final order = await semanticRanker.rerank(
        query: query,
        candidates: [for (final hit in hits) hit.chunk],
      );
      semanticApplied = true;
      if (order.isNotEmpty) {
        final byId = {for (final hit in hits) hit.chunk.chunkId: hit};
        final reordered = <RetrievedChunk>[];
        final seen = <String>{};
        for (final id in order) {
          final hit = byId[id];
          if (hit != null && seen.add(id)) reordered.add(hit);
        }
        for (final hit in hits) {
          if (seen.add(hit.chunk.chunkId)) reordered.add(hit);
        }
        hits = reordered;
      }
    }
    if (hits.length > requestedLimit) {
      hits = hits.sublist(0, requestedLimit);
    }
    return KnowledgeRetrievalResult(
      query: query,
      sanitized: sanitized,
      hits: List.unmodifiable(hits),
      semanticApplied: semanticApplied,
    );
  }

  bool verifyCitation(SourceCitation citation) =>
      CitationIntegrity.verify(citation, store: store);

  List<SourceCitation> verifiedCitations(Iterable<SourceCitation> citations) =>
      CitationIntegrity.verified(citations, store: store);
}
