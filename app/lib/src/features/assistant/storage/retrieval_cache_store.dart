import 'package:sqlite3/sqlite3.dart';

import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

class RetrievalCacheEntry {
  const RetrievalCacheEntry({
    required this.cacheKey,
    required this.query,
    required this.source,
    required this.payload,
    required this.createdAt,
    required this.expiresAt,
    this.hitCount = 0,
  });

  final String cacheKey;
  final String query;
  final String source;
  final String payload;
  final DateTime createdAt;
  final DateTime expiresAt;
  final int hitCount;

  bool isExpiredAt(DateTime now) => !expiresAt.isAfter(now.toUtc());

  factory RetrievalCacheEntry.fromRow(Row row) => RetrievalCacheEntry(
    cacheKey: row['cache_key'] as String,
    query: row['query'] as String,
    source: row['source'] as String,
    payload: row['payload'] as String,
    createdAt: parseUtc(row['created_at'] as String),
    expiresAt: parseUtc(row['expires_at'] as String),
    hitCount: (row['hit_count'] as num).toInt(),
  );
}

/// TTL cache for retrieval results. Expired entries are removed on read and
/// by explicit [purgeExpired] cleanup.
class RetrievalCacheStore {
  RetrievalCacheStore(this._database, {DateTime Function()? clock})
    : _clock = clock ?? DateTime.now;

  final AssistantDatabase _database;
  final DateTime Function() _clock;

  RetrievalCacheEntry put({
    required String cacheKey,
    required String query,
    required String source,
    required String payload,
    required Duration ttl,
    DateTime? now,
  }) {
    if (cacheKey.trim().isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'cache key must not be empty',
      );
    }
    if (ttl <= Duration.zero) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'cache ttl must be positive',
      );
    }
    final created = (now ?? _clock()).toUtc();
    final entry = RetrievalCacheEntry(
      cacheKey: cacheKey.trim(),
      query: query,
      source: source,
      payload: payload,
      createdAt: created,
      expiresAt: created.add(ttl),
      hitCount: 0,
    );
    try {
      _database.connection.execute(
        'INSERT INTO retrieval_cache(cache_key, query, source, payload, '
        'created_at, expires_at, hit_count) VALUES (?, ?, ?, ?, ?, ?, 0) '
        'ON CONFLICT(cache_key) DO UPDATE SET '
        'query = excluded.query, source = excluded.source, '
        'payload = excluded.payload, created_at = excluded.created_at, '
        'expires_at = excluded.expires_at, hit_count = 0',
        [
          entry.cacheKey,
          entry.query,
          entry.source,
          entry.payload,
          formatUtc(entry.createdAt),
          formatUtc(entry.expiresAt),
        ],
      );
    } on SqliteException catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot write retrieval cache: $error',
      );
    }
    return entry;
  }

  RetrievalCacheEntry? get(String cacheKey, {DateTime? now}) {
    final rows = _database.connection.select(
      'SELECT * FROM retrieval_cache WHERE cache_key = ?',
      [cacheKey],
    );
    if (rows.isEmpty) return null;
    final entry = RetrievalCacheEntry.fromRow(rows.first);
    final effectiveNow = (now ?? _clock()).toUtc();
    if (entry.isExpiredAt(effectiveNow)) {
      _database.connection.execute(
        'DELETE FROM retrieval_cache WHERE cache_key = ?',
        [cacheKey],
      );
      return null;
    }
    final nextHits = entry.hitCount + 1;
    _database.connection.execute(
      'UPDATE retrieval_cache SET hit_count = ? WHERE cache_key = ?',
      [nextHits, cacheKey],
    );
    return RetrievalCacheEntry(
      cacheKey: entry.cacheKey,
      query: entry.query,
      source: entry.source,
      payload: entry.payload,
      createdAt: entry.createdAt,
      expiresAt: entry.expiresAt,
      hitCount: nextHits,
    );
  }

  int purgeExpired({DateTime? now}) {
    final effectiveNow = (now ?? _clock()).toUtc();
    final stamp = formatUtc(effectiveNow);
    final rows = _database.connection.select(
      'SELECT COUNT(*) AS c FROM retrieval_cache WHERE expires_at <= ?',
      [stamp],
    );
    final expired = (rows.first['c'] as num).toInt();
    if (expired > 0) {
      _database.connection.execute(
        'DELETE FROM retrieval_cache WHERE expires_at <= ?',
        [stamp],
      );
    }
    return expired;
  }

  /// Removes expired rows and, if [maxEntries] is set, the oldest remaining
  /// rows beyond that bound. Returns the number of deleted rows.
  int cleanup({DateTime? now, int? maxEntries}) {
    var removed = purgeExpired(now: now);
    if (maxEntries != null && maxEntries >= 0) {
      final rows = _database.connection.select(
        'SELECT COUNT(*) AS c FROM retrieval_cache',
      );
      var total = (rows.first['c'] as num).toInt();
      while (total > maxEntries) {
        final oldest = _database.connection.select(
          'SELECT cache_key FROM retrieval_cache '
          'ORDER BY created_at ASC, rowid ASC LIMIT 1',
        );
        if (oldest.isEmpty) break;
        _database.connection.execute(
          'DELETE FROM retrieval_cache WHERE cache_key = ?',
          [oldest.first['cache_key']],
        );
        removed++;
        total--;
      }
    }
    return removed;
  }

  int count() {
    final rows = _database.connection.select(
      'SELECT COUNT(*) AS c FROM retrieval_cache',
    );
    return (rows.first['c'] as num).toInt();
  }

  void clear() => _database.connection.execute('DELETE FROM retrieval_cache');
}
