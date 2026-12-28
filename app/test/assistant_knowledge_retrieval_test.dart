import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/contracts/source_citation.dart';
import 'package:infinit/src/features/assistant/knowledge/knowledge.dart';
import 'package:sqlite3/sqlite3.dart';

import 'assistant_knowledge_test_support.dart';

void main() {
  group('KnowledgeQuerySanitizer', () {
    const sanitizer = KnowledgeQuerySanitizer();

    test('strips math punctuation and quotes every token', () {
      final query = sanitizer.sanitize("y'' + 2y' = sin(x) ^ 2 : (u) * v");
      expect(query.isEmpty, isFalse);
      expect(query.terms, containsAll(<String>['y', 'sin', 'x', 'u', 'v']));
      expect(query.matchExpression, isNotNull);
      expect(query.matchExpression, isNot(contains('^')));
      expect(query.matchExpression, isNot(contains("'")));
      expect(query.matchExpression, contains('"y"'));
      expect(query.matchExpression, contains('"sin"'));
    });

    test('builds explicit operators and drops malformed ones', () {
      expect(
        sanitizer.sanitize('derivative AND tangent').matchExpression,
        '("derivative" AND "tangent")',
      );
      expect(
        sanitizer.sanitize('derivative OR tangent').matchExpression,
        '("derivative" OR "tangent")',
      );
      expect(
        sanitizer.sanitize('derivative NOT tangent').matchExpression,
        '("derivative" NOT "tangent")',
      );
      expect(
        sanitizer.sanitize('derivative NEAR tangent').matchExpression,
        '("derivative" AND "tangent")',
      );
      expect(
        sanitizer.sanitize('derivative tangent').matchExpression,
        '("derivative" OR "tangent")',
      );
      expect(sanitizer.sanitize('AND OR NOT NEAR').isEmpty, isTrue);
      expect(sanitizer.sanitize('AND derivative').matchExpression, '"derivative"');
      expect(sanitizer.sanitize('derivative AND').matchExpression, '"derivative"');
      expect(sanitizer.sanitize('" OR "').isEmpty, isTrue);
      expect(sanitizer.sanitize('... --- +++').isEmpty, isTrue);
    });

    test('keeps injection text inside quoted FTS terms', () {
      final query = sanitizer.sanitize(
        "x\" OR 1=1; DROP TABLE chunks; --",
      );
      expect(query.matchExpression, isNotNull);
      expect(query.matchExpression, isNot(contains(';')));
      expect(query.matchExpression, isNot(contains('--')));
      expect(query.matchExpression, isNot(contains('1=1')));
      expect(query.matchExpression, contains('"drop"'));
    });
  });

  group('bundled SQLite FTS5 index', () {
    late Directory dir;
    late FileAssetBundle bundle;
    late SqliteFtsStore store;

    setUp(() async {
      dir = await tempDir();
      bundle = FileAssetBundle();
      store = await SqliteFtsStore.open(bundle: bundle, directory: dir);
    });

    tearDown(() => store.close());

    test('copies the asset once and opens it read-only', () async {
      final manifest = store.manifest;
      expect(manifest.schemaVersion, 1);
      expect(manifest.documentCount, 1);
      expect(manifest.chunkCount, greaterThanOrEqualTo(4));
      expect(bundle.loads[sqliteKey], 1);
      expect(bundle.loads[manifestKey], 1);

      final metadata = store.metadata();
      expect(metadata['schema_version'], '1');
      expect(metadata.containsKey('study_article_count'), isFalse);
      expect(metadata.containsKey('study_source_sha256'), isFalse);
      expect(metadata['document_count'], '${manifest.documentCount}');
      expect(metadata['chunk_count'], '${manifest.chunkCount}');

      final dbFile = File(store.databasePath);
      expect(await dbFile.exists(), isTrue);
      expect(await dbFile.length(), manifest.sqliteBytes);
      expect(await File('${dir.path}/${SqliteFtsStore.stampFileName}').readAsString(),
          manifest.stamp);

      expect(
        () => store.connection.execute('CREATE TABLE should_fail (x TEXT)'),
        throwsA(isA<SqliteException>()),
      );
      expect(
        () => store.connection.execute(
          "INSERT INTO metadata VALUES ('tamper', 'x')",
        ),
        throwsA(isA<SqliteException>()),
      );
      expect(
        () => store.connection.execute(
          "DELETE FROM chunks WHERE chunk_id = 'INFINIT_USAGE#0'",
        ),
        throwsA(isA<SqliteException>()),
      );
      expect(store.findChunk('INFINIT_USAGE#0'), isNotNull);
    });

    test('reuses a valid staged copy without reloading the asset', () async {
      final manifest = store.manifest;
      store.close();
      final secondBundle = FileAssetBundle();
      final reopened = await SqliteFtsStore.open(
        bundle: secondBundle,
        directory: dir,
      );
      addTearDown(reopened.close);
      expect(secondBundle.loads[sqliteKey] ?? 0, 0);
      expect(secondBundle.loads[manifestKey], 1);
      expect(reopened.manifest.sha256, manifest.sha256);
    });

    test('recopies when the stamp or local database is missing or stale', () async {
      store.close();
      final stamp = File('${dir.path}/${SqliteFtsStore.stampFileName}');
      await stamp.writeAsString('v1:stale');
      final staleBundle = FileAssetBundle();
      final afterStale = await SqliteFtsStore.open(
        bundle: staleBundle,
        directory: dir,
      );
      expect(staleBundle.loads[sqliteKey], 1);
      expect(await stamp.readAsString(), afterStale.manifest.stamp);
      afterStale.close();

      await File(afterStale.databasePath).delete();
      final missingBundle = FileAssetBundle();
      final afterMissing = await SqliteFtsStore.open(
        bundle: missingBundle,
        directory: dir,
      );
      expect(missingBundle.loads[sqliteKey], 1);
      expect(await File(afterMissing.databasePath).exists(), isTrue);
      afterMissing.close();

      final forcedBundle = FileAssetBundle();
      final forced = await SqliteFtsStore.open(
        bundle: forcedBundle,
        directory: dir,
        forceCopy: true,
      );
      expect(forcedBundle.loads[sqliteKey], 1);
      forced.close();
    });

    test('recopies when the manifest hash changes', () async {
      final firstBytes = await File(store.databasePath).readAsBytes();
      store.close();
      final synthetic = await syntheticDatabase(dir);
      final manifest = manifestBytes({
        'sha256': sha256.convert(synthetic).toString(),
        'sqlite_bytes': synthetic.length,
      });
      final changeBundle = FileAssetBundle(
        overrides: {manifestKey: manifest, sqliteKey: synthetic},
      );
      final changed = await SqliteFtsStore.open(
        bundle: changeBundle,
        directory: dir,
      );
      addTearDown(changed.close);
      expect(changeBundle.loads[sqliteKey], 1);
      expect(changed.manifest.sha256, sha256.convert(synthetic).toString());
      final staged = await File(changed.databasePath).readAsBytes();
      expect(sha256.convert(staged).toString(), changed.manifest.sha256);
      expect(staged, isNot(firstBytes));
    });

    test('rejects a corrupted asset before staging it', () async {
      final corrupted = Uint8List.fromList(await File(sqliteKey).readAsBytes());
      corrupted[corrupted.length ~/ 2] ^= 0xff;
      final badBundle = FileAssetBundle(overrides: {sqliteKey: corrupted});
      final badDir = await tempDir();
      await expectLater(
        SqliteFtsStore.open(bundle: badBundle, directory: badDir),
        throwsA(
          isA<KnowledgeIndexException>().having(
            (error) => error.code,
            'code',
            'sha256_mismatch',
          ),
        ),
      );
      expect(await File('${badDir.path}/assistant_docs.sqlite').exists(), isFalse);
      expect(
        await File('${badDir.path}/${SqliteFtsStore.stampFileName}').exists(),
        isFalse,
      );
    });

    test('rejects an unsupported manifest schema version', () async {
      store.close();
      final futureBundle = FileAssetBundle(
        overrides: {manifestKey: manifestBytes({'schema_version': 2})},
      );
      await expectLater(
        SqliteFtsStore.open(bundle: futureBundle, directory: dir),
        throwsA(
          isA<KnowledgeIndexException>().having(
            (error) => error.code,
            'code',
            'manifest_invalid',
          ),
        ),
      );
    });

    test('contains only the usage guide and no bundled study articles', () {
      final study = store.connection.select(
        "SELECT count(*) AS n FROM documents WHERE document_id LIKE 'study:%'",
      );
      expect(study.first['n'], 0);
      final usage = store.connection.select(
        "SELECT document_id, title, section, source_uri FROM documents "
        "WHERE document_id = 'INFINIT_USAGE'",
      );
      expect(usage, hasLength(1));
      expect(usage.first['title'], 'INFINIT user guide');
      expect(usage.first['source_uri'], 'app://docs/INFINIT_USAGE');
      final sections = store.connection.select(
        "SELECT DISTINCT section FROM chunks WHERE document_id = 'INFINIT_USAGE'",
      );
      expect(
        [for (final row in sections) row['section'] as String],
        containsAll(<String>[
          'Infinit usage - Input syntax',
          'Infinit usage - 2D math editor',
          'Infinit usage - Local model settings',
          'Infinit usage - Assistant usage',
        ]),
      );
    });

    test('ranks usage sections with BM25', () async {
      final retriever = KnowledgeRetriever(store: store);

      final ranked = await retriever.retrieve(
        'math syntax editor model assistant local',
      );
      expect(ranked.isEmpty, isFalse);
      expect(
        ranked.hits.every(
          (hit) => hit.chunk.documentId == 'INFINIT_USAGE',
        ),
        isTrue,
      );
      for (var i = 1; i < ranked.hits.length; i++) {
        expect(
          ranked.hits[i - 1].score,
          greaterThanOrEqualTo(ranked.hits[i].score),
        );
      }

      final cases = <String, String>{
        'input syntax': 'Infinit usage - Input syntax',
        '2D math editor': 'Infinit usage - 2D math editor',
        'local model settings': 'Infinit usage - Local model settings',
        'assistant usage': 'Infinit usage - Assistant usage',
      };
      for (final entry in cases.entries) {
        final result = await retriever.retrieve(entry.key);
        expect(result.isEmpty, isFalse, reason: entry.key);
        expect(
          result.hits.first.chunk.documentId,
          'INFINIT_USAGE',
          reason: entry.key,
        );
        expect(result.hits.first.chunk.section, entry.value, reason: entry.key);
      }
    });

    test('math and hostile queries never raise FTS5 or SQL errors', () async {
      final retriever = KnowledgeRetriever(store: store);
      final chunkCountBefore =
          store.connection.select('SELECT count(*) AS n FROM chunks').first['n'];

      final math = await retriever.retrieve("y'' + 2y' = sin(x)");
      expect(math.isEmpty, isFalse);
      expect(math.sanitized.terms, containsAll(<String>['y', 'sin', 'x']));

      final queries = <String>[
        'AND OR NOT NEAR',
        'derivative AND',
        'AND derivative',
        'NOT',
        'derivative NOT',
        'derivative NEAR/3 tangent',
        'x" OR 1=1; DROP TABLE chunks; --',
        "'; DROP TABLE chunks; --",
        'foo:bar ^2 (a + b) * c / d < e > f',
        'NEAR("a" "b", 2)',
        '"quoted phrase" "',
        '\\u0000 \\uFFFD % _',
      ];
      for (final query in queries) {
        final result = await retriever.retrieve(query);
        expect(result.query, query);
        final expression = result.sanitized.matchExpression;
        if (expression != null) {
          expect(expression, isNot(contains(';')));
          expect(expression, isNot(contains('--')));
          expect(store.searchMatch(expression, limit: 5), isA<List<KnowledgeSearchHit>>());
        }
      }

      expect(
        store.connection.select('SELECT count(*) AS n FROM chunks').first['n'],
        chunkCountBefore,
      );
      expect(store.findChunk('INFINIT_USAGE#0'), isNotNull);
    });

    test('returns citations with exact stored identity', () async {
      final retriever = KnowledgeRetriever(store: store);
      final result = await retriever.retrieve('input syntax', limit: 4);
      expect(result.hits, isNotEmpty);
      for (final hit in result.hits) {
        final row = store.findChunk(hit.chunk.chunkId);
        expect(row, isNotNull);
        final citation = hit.toCitation();
        expect(citation.documentId, row!.documentId);
        expect(citation.title, row.title);
        expect(citation.section, row.section);
        expect(citation.sourceUri, row.sourceUri);
        expect(citation.chunkId, row.chunkId);
        expect(citation.version, 1);
        expect(citation.excerpt, isNotEmpty);
        expect(retriever.verifyCitation(citation), isTrue);
        expect(CitationIntegrity.resolve(citation, store: store)?.chunkId, row.chunkId);
        expect(CitationIntegrity.verify(citation, store: store), isTrue);
      }
    });

    test('citation integrity rejects altered or fabricated identity', () async {
      final retriever = KnowledgeRetriever(store: store);
      final result = await retriever.retrieve('input syntax', limit: 1);
      final good = result.hits.first.toCitation();
      final altered = <SourceCitation>[
        SourceCitation(
          documentId: 'study:other',
          title: good.title,
          section: good.section,
          sourceUri: good.sourceUri,
          chunkId: good.chunkId,
        ),
        SourceCitation(
          documentId: good.documentId,
          title: '${good.title} invented',
          section: good.section,
          sourceUri: good.sourceUri,
          chunkId: good.chunkId,
        ),
        SourceCitation(
          documentId: good.documentId,
          title: good.title,
          section: 'Invented section',
          sourceUri: good.sourceUri,
          chunkId: good.chunkId,
        ),
        SourceCitation(
          documentId: good.documentId,
          title: good.title,
          section: good.section,
          sourceUri: '${good.sourceUri}-fake',
          chunkId: good.chunkId,
        ),
        SourceCitation(
          documentId: good.documentId,
          title: good.title,
          section: good.section,
          sourceUri: good.sourceUri,
          chunkId: '${good.chunkId}-fake',
        ),
      ];
      for (final bad in altered) {
        expect(CitationIntegrity.verify(bad, store: store), isFalse);
        expect(CitationIntegrity.resolve(bad, store: store), isNull);
        expect(
          () => CitationIntegrity.enforce(bad, store: store),
          throwsA(isA<CitationIntegrityException>()),
        );
        expect(retriever.verifyCitation(bad), isFalse);
      }
      expect(
        CitationIntegrity.verified(
          [good, ...altered],
          store: store,
        ),
        [good],
      );
      expect(
        () => CitationIntegrity.enforceAll([good, ...altered], store: store),
        throwsA(isA<CitationIntegrityException>()),
      );
      expect(CitationIntegrity.enforceAll([good], store: store), [good]);
      final row = store.findChunk(good.chunkId)!;
      final synthesized = CitationIntegrity.citationFor(row, excerpt: 'x', score: 1);
      expect(synthesized.documentId, row.documentId);
      expect(synthesized.title, row.title);
      expect(synthesized.section, row.section);
      expect(synthesized.sourceUri, row.sourceUri);
      expect(synthesized.chunkId, row.chunkId);
      expect(synthesized.excerpt, 'x');
      expect(synthesized.score, 1);
      expect(CitationIntegrity.verify(synthesized, store: store), isTrue);
    });

    test('semantic reranking is disabled by default and reorders only real hits', () async {
      final recording = RecordingRanker();
      final defaultRetriever = KnowledgeRetriever(
        store: store,
        semanticRanker: recording,
      );
      expect(defaultRetriever.usesSemanticRanker, isFalse);
      final baseline = await defaultRetriever.retrieve(
        'math syntax editor model assistant local',
        limit: 12,
      );
      expect(recording.calls, 0);
      expect(baseline.semanticApplied, isFalse);
      expect(baseline.hits.length, greaterThan(1));

      final disabled = KnowledgeRetriever(
        store: store,
        enableSemantic: true,
      );
      expect(disabled.usesSemanticRanker, isFalse);
      expect(disabled.semanticRanker.enabled, isFalse);
      expect(disabled.semanticRanker.id, 'disabled');
      final disabledResult = await disabled.retrieve(
        'math syntax editor model assistant local',
        limit: 4,
      );
      expect(disabledResult.semanticApplied, isFalse);
      expect(
        disabledResult.hits.map((hit) => hit.chunk.chunkId),
        baseline.hits.take(4).map((hit) => hit.chunk.chunkId),
      );

      final semantic = KnowledgeRetriever(
        store: store,
        semanticRanker: recording,
        enableSemantic: true,
      );
      expect(semantic.usesSemanticRanker, isTrue);
      final reranked = await semantic.retrieve(
        'math syntax editor model assistant local',
        limit: 4,
      );
      expect(recording.calls, 1);
      expect(reranked.semanticApplied, isTrue);
      final candidateIds = baseline.hits
          .map((hit) => hit.chunk.chunkId)
          .toList();
      expect(recording.seen, candidateIds);
      expect(
        reranked.hits.map((hit) => hit.chunk.chunkId),
        candidateIds.reversed.take(4),
      );
      expect(
        reranked.hits.every((hit) => candidateIds.contains(hit.chunk.chunkId)),
        isTrue,
      );
      expect(
        reranked.citations.every((citation) => semantic.verifyCitation(citation)),
        isTrue,
      );
    });
  });
}

