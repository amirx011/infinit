import 'sqlite_fts_store.dart';

/// Optional semantic search / reranker hook for the knowledge index.
///
/// v1 keeps this disabled by default so mobile RAM is not spent loading an
/// embedding model. Implementations may only reorder the candidate chunks
/// returned by FTS5; [KnowledgeRetriever] ignores unknown ids so a ranker can
/// never introduce a fabricated source.
abstract interface class KnowledgeSemanticRanker {
  String get id;

  /// Whether this ranker is available and safe to call.
  bool get enabled;

  /// Returns chunk ids in preferred order, or an empty list to keep BM25 order.
  Future<List<String>> rerank({
    required String query,
    required List<StoredChunk> candidates,
  });
}

/// The default no-op semantic ranker. It never allocates model resources.
class DisabledKnowledgeSemanticRanker implements KnowledgeSemanticRanker {
  const DisabledKnowledgeSemanticRanker();

  @override
  String get id => 'disabled';

  @override
  bool get enabled => false;

  @override
  Future<List<String>> rerank({
    required String query,
    required List<StoredChunk> candidates,
  }) async => const [];
}
