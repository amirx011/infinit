import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/contracts/verification_result.dart';
import 'package:infinit/src/features/assistant/guards/confidence_policy.dart';
import 'package:infinit/src/features/assistant/storage/assistant_storage.dart';
import 'package:sqlite3/sqlite3.dart';

Future<Directory> _tempDir() async {
  final dir = await Directory.systemTemp.createTemp('infinit_storage_test_');
  addTearDown(() async {
    if (await dir.exists()) await dir.delete(recursive: true);
  });
  return dir;
}

void main() {
  group('AssistantDatabase schema and migrations', () {
    test('creates all seven tables, foreign keys and versioned schema',
        () async {
      final dir = await _tempDir();
      final db = AssistantDatabase.open(directory: dir);
      addTearDown(db.close);

      expect(db.path.endsWith('assistant_state.sqlite'), isTrue);
      expect(db.path.endsWith('assistant_docs.sqlite'), isFalse);
      expect(
        db.tableNames(),
        [
          'assistant_settings',
          'document_metadata',
          'messages',
          'provider_configuration',
          'retrieval_cache',
          'sessions',
          'verification_records',
        ],
      );
      expect(db.foreignKeysEnabled, isTrue);
      expect(db.userVersion, AssistantDatabase.currentSchemaVersion);
      expect(db.schemaVersion, 1);

      expect(
        () => AssistantDatabase.open(
          path:
              '${dir.path}${Platform.pathSeparator}'
              'assistant_docs.sqlite',
        ),
        throwsA(
          isA<AssistantStorageException>().having(
            (e) => e.code,
            'code',
            AssistantStorageException.storageError,
          ),
        ),
      );
    });

    test('failing migration rolls back DDL and user_version transactionally',
        () async {
      final dir = await _tempDir();
      final raw = sqlite3.open(
        '${dir.path}${Platform.pathSeparator}rollback.sqlite',
      );
      addTearDown(raw.close);

      expect(
        () => AssistantDatabase.runMigrations(
          raw,
          migrations: {
            1: ['CREATE TABLE should_vanish (x INTEGER)', 'NOT VALID SQL'],
          },
        ),
        throwsA(
          isA<AssistantStorageException>().having(
            (e) => e.code,
            'code',
            AssistantStorageException.migrationFailed,
          ),
        ),
      );
      final version = raw.select('PRAGMA user_version').first.values.first;
      expect(version, 0);
      expect(
        raw.select(
          "SELECT name FROM sqlite_master WHERE type = 'table' "
          "AND name = 'should_vanish'",
        ),
        isEmpty,
      );
    });

    test('runs multiple pending migrations one version at a time', () async {
      final dir = await _tempDir();
      final raw = sqlite3.open(
        '${dir.path}${Platform.pathSeparator}multi.sqlite',
      );
      addTearDown(raw.close);
      AssistantDatabase.runMigrations(
        raw,
        migrations: {
          1: ['CREATE TABLE staged (x INTEGER)'],
          2: ['ALTER TABLE staged ADD COLUMN y TEXT'],
        },
        targetVersion: 2,
      );
      expect(raw.select('PRAGMA user_version').first.values.first, 2);
      final columns = raw
          .select('PRAGMA table_info(staged)')
          .map((row) => row['name'])
          .toList();
      expect(columns, containsAll(['x', 'y']));
    });
  });

  group('assistant_settings privacy defaults and persistence', () {
    test('cloud, web and telemetry default off and persist across reopen',
        () async {
      final dir = await _tempDir();
      var db = AssistantDatabase.open(directory: dir);
      var settings = AssistantSettingsStore(db);
      final defaults = settings.readPrivacy();
      expect(defaults.cloudEnabled, isFalse);
      expect(defaults.webSearchEnabled, isFalse);
      expect(defaults.telemetryEnabled, isFalse);
      expect(defaults.storeHistoryEnabled, isTrue);
      expect(defaults, PrivacySettings.privateDefaults);
      expect(settings.getValue('cloud_enabled'), 'false');
      expect(settings.getValue('web_search_enabled'), 'false');
      expect(settings.getValue('telemetry_enabled'), 'false');

      settings.writePrivacy(
        const PrivacySettings(
          cloudEnabled: true,
          webSearchEnabled: true,
          telemetryEnabled: false,
          storeHistoryEnabled: false,
        ),
      );
      expect(settings.getBool(AssistantSettingsStore.cloudEnabledKey), isTrue);
      db.close();

      db = AssistantDatabase.open(directory: dir);
      addTearDown(db.close);
      settings = AssistantSettingsStore(db);
      final persisted = settings.readPrivacy();
      expect(persisted.cloudEnabled, isTrue);
      expect(persisted.webSearchEnabled, isTrue);
      expect(persisted.telemetryEnabled, isFalse);
      expect(persisted.storeHistoryEnabled, isFalse);
      expect(db.userVersion, AssistantDatabase.currentSchemaVersion);

      settings.resetPrivacyToDefaults();
      expect(settings.readPrivacy(), PrivacySettings.privateDefaults);
    });
  });

  group('modular stores', () {
    test('sessions, messages, document metadata and verification records',
        () async {
      final dir = await _tempDir();
      final db = AssistantDatabase.open(directory: dir);
      addTearDown(db.close);
      final sessions = SessionStore(db);
      final messages = MessageStore(db);
      final documents = DocumentMetadataStore(db);
      final verifications = VerificationRecordStore(db);
      final t0 = DateTime.utc(2026, 1, 2, 3, 4, 5);

      final session = sessions.create(
        id: 'sess-1',
        title: 'First session',
        now: t0,
        metadata: const {'locale': 'fa'},
      );
      expect(sessions.get('sess-1')?.title, 'First session');
      expect(sessions.list(), hasLength(1));
      final updated = sessions.update(
        id: 'sess-1',
        title: 'Renamed',
        now: t0.add(const Duration(minutes: 1)),
      );
      expect(updated.title, 'Renamed');

      final message = messages.add(
        id: 'msg-1',
        sessionId: 'sess-1',
        role: 'user',
        content: 'solve x+1=2',
        now: t0,
      );
      expect(messages.get('msg-1')?.content, 'solve x+1=2');
      expect(messages.listBySession('sess-1'), [isA<MessageRecord>()]);
      expect(
        () => messages.add(
          id: 'msg-bad',
          sessionId: 'missing-session',
          role: 'user',
          content: 'orphan',
        ),
        throwsA(isA<AssistantStorageException>()),
      );
      expect(
        () => messages.add(
          id: 'msg-role',
          sessionId: 'sess-1',
          role: 'tool',
          content: 'bad role',
        ),
        throwsA(isA<StorageValidationException>()),
      );

      documents.upsert(
        DocumentMetadata(
          documentId: 'doc:1',
          title: 'Derivative rules',
          sourceUri: 'asset://doc/1',
          section: 'Calculus',
          chunkCount: 12,
          language: 'en',
          checksum: 'abc123',
          indexedAt: t0,
          metadata: const {'source': 'bundled'},
        ),
      );
      documents.upsert(
        DocumentMetadata(
          documentId: 'doc:1',
          title: 'Derivative rules (updated)',
          sourceUri: 'asset://doc/1',
          chunkCount: 13,
          indexedAt: t0.add(const Duration(minutes: 2)),
        ),
      );
      expect(documents.get('doc:1')?.title, 'Derivative rules (updated)');
      expect(documents.get('doc:1')?.chunkCount, 13);
      expect(documents.list(), hasLength(1));
      expect(documents.count(), 1);
      expect(documents.delete('doc:1'), isTrue);
      expect(documents.delete('doc:1'), isFalse);

      verifications.save(
        VerificationRecord(
          id: 'ver-1',
          requestId: 'req-1',
          sessionId: session.id,
          messageId: message.id,
          status: VerificationStatus.verified,
          evidenceComplete: true,
          confidenceLabel: ConfidenceLabel.high,
          payload: const {'levels': 1},
          createdAt: t0,
        ),
      );
      final saved = verifications.get('ver-1');
      expect(saved?.requestId, 'req-1');
      expect(saved?.status, VerificationStatus.verified);
      expect(saved?.confidenceLabel, ConfidenceLabel.high);
      expect(saved?.score, isNull);
      expect(verifications.listByRequest('req-1'), hasLength(1));
      expect(verifications.listBySession('sess-1'), hasLength(1));
      final rawScore = db.connection.select(
        "SELECT score FROM verification_records WHERE id = 'ver-1'",
      );
      expect(rawScore.first['score'], isNull);
      expect(
        () => db.connection.execute(
          "UPDATE verification_records SET score = 0.9 WHERE id = 'ver-1'",
        ),
        throwsA(isA<SqliteException>()),
      );

      expect(sessions.delete('sess-1'), isTrue);
      expect(messages.get('msg-1'), isNull);
      expect(sessions.get('sess-1'), isNull);
    });

    test('retrieval cache enforces TTL and cleanup', () async {
      final dir = await _tempDir();
      final db = AssistantDatabase.open(directory: dir);
      addTearDown(db.close);
      final cache = RetrievalCacheStore(db);
      final t0 = DateTime.utc(2026, 1, 1, 12);

      final entry = cache.put(
        cacheKey: 'docs:derivative',
        query: 'derivative',
        source: 'docs',
        payload: '{"chunk":"doc:1#1"}',
        ttl: const Duration(minutes: 1),
        now: t0,
      );
      expect(entry.expiresAt, t0.add(const Duration(minutes: 1)));
      final firstHit = cache.get(
        'docs:derivative',
        now: t0.add(const Duration(seconds: 30)),
      );
      expect(firstHit?.hitCount, 1);
      final secondHit = cache.get(
        'docs:derivative',
        now: t0.add(const Duration(seconds: 30)),
      );
      expect(secondHit?.hitCount, 2);
      expect(
        cache.get('docs:derivative', now: t0.add(const Duration(minutes: 2))),
        isNull,
      );
      expect(cache.count(), 0);

      cache.put(
        cacheKey: 'k-expired',
        query: 'q1',
        source: 'docs',
        payload: '1',
        ttl: const Duration(seconds: 10),
        now: t0,
      );
      cache.put(
        cacheKey: 'k-valid',
        query: 'q2',
        source: 'docs',
        payload: '2',
        ttl: const Duration(hours: 1),
        now: t0.add(const Duration(seconds: 2)),
      );
      expect(cache.purgeExpired(now: t0.add(const Duration(seconds: 20))), 1);
      expect(cache.count(), 1);
      cache.put(
        cacheKey: 'k-newest',
        query: 'q3',
        source: 'web',
        payload: '3',
        ttl: const Duration(hours: 1),
        now: t0.add(const Duration(seconds: 30)),
      );
      expect(
        cache.cleanup(
          now: t0.add(const Duration(seconds: 30)),
          maxEntries: 1,
        ),
        1,
      );
      expect(cache.count(), 1);
      expect(
        () => cache.put(
          cacheKey: 'k-bad',
          query: 'q',
          source: 'docs',
          payload: 'x',
          ttl: Duration.zero,
        ),
        throwsA(isA<StorageValidationException>()),
      );
    });

    test('provider_configuration stores only non-secret metadata', () async {
      final dir = await _tempDir();
      final db = AssistantDatabase.open(directory: dir);
      addTearDown(db.close);
      final configs = ProviderConfigurationStore(db);
      final t0 = DateTime.utc(2026, 1, 3);

      final columns = db.connection
          .select('PRAGMA table_info(provider_configuration)')
          .map((row) => row['name'] as String)
          .toList();
      for (final column in columns) {
        expect(column.toLowerCase(), isNot(contains('key')));
        expect(column.toLowerCase(), isNot(contains('token')));
        expect(column.toLowerCase(), isNot(contains('secret')));
      }

      configs.save(
        ProviderConfiguration(
          providerId: 'local-ollama',
          providerType: 'openai_compatible_local',
          endpoint: 'http://localhost:11434/v1',
          modelName: 'qwen2.5',
          optIn: true,
          enabled: true,
          timeoutMs: 15000,
          updatedAt: t0,
        ),
      );
      final loaded = configs.get('local-ollama');
      expect(loaded?.providerType, 'openai_compatible_local');
      expect(loaded?.endpoint, 'http://localhost:11434/v1');
      expect(loaded?.modelName, 'qwen2.5');
      expect(loaded?.optIn, isTrue);
      expect(loaded?.enabled, isTrue);
      expect(loaded?.timeoutMs, 15000);
      expect(configs.list(), hasLength(1));

      const secret = 'sk-secret123456789';
      expect(
        () => configs.save(
          ProviderConfiguration(
            providerId: 'bad-endpoint',
            providerType: 'cloud',
            endpoint: 'https://user:pass@example.com/v1',
            updatedAt: t0,
          ),
        ),
        throwsA(
          isA<StorageValidationException>().having(
            (e) => e.code,
            'code',
            'SECRET_STORAGE_REJECTED',
          ),
        ),
      );
      expect(
        () => configs.save(
          ProviderConfiguration(
            providerId: 'bad-model',
            providerType: 'cloud',
            endpoint: 'https://example.com/v1',
            modelName: secret,
            updatedAt: t0,
          ),
        ),
        throwsA(
          isA<StorageValidationException>().having(
            (e) => e.code,
            'code',
            'SECRET_STORAGE_REJECTED',
          ),
        ),
      );
      expect(configs.get('bad-endpoint'), isNull);
      expect(configs.get('bad-model'), isNull);
      db.close();
      final bytes = await File(
        '${dir.path}${Platform.pathSeparator}assistant_state.sqlite',
      ).readAsBytes();
      final text = String.fromCharCodes(bytes);
      expect(text, isNot(contains(secret)));
      expect(text, isNot(contains('user:pass')));
    });
  });
}
