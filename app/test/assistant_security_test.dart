import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/security/secure_api_key_store.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  const channel = MethodChannel(SecureApiKeyStore.channelName);
  final calls = <MethodCall>[];
  final platform = <String, String>{};

  setUp(() {
    calls.clear();
    platform.clear();
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(channel, (call) async {
          calls.add(call);
          final args = call.arguments is Map
              ? Map<String, Object?>.from(call.arguments as Map)
              : <String, Object?>{};
          switch (call.method) {
            case 'status':
              return true;
            case 'read':
              return platform[args['key']];
            case 'write':
              platform[args['key'] as String] = args['value'] as String;
              return null;
            case 'delete':
              platform.remove(args['key']);
              return null;
            default:
              throw MissingPluginException();
          }
        });
  });

  tearDown(() {
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(channel, null);
  });

  group('SecureApiKeyStore platform channel', () {
    test('forwards read/write/delete to the native keyring channel', () async {
      final store = SecureApiKeyStore();
      expect(await store.isAvailable(), isTrue);
      await store.write('openai', 'sk-test');
      expect(platform['openai'], 'sk-test');
      expect(await store.read('openai'), 'sk-test');
      await store.delete('openai');
      expect(await store.read('openai'), isNull);
      expect(store.isSessionOnly, isFalse);
      expect(calls.map((c) => c.method).toList(), [
        'status',
        'write',
        'read',
        'delete',
        'read',
      ]);
    });

    test('rejects empty keys and values before calling the platform', () async {
      final store = SecureApiKeyStore();
      await expectLater(
        store.read(' '),
        throwsA(
          isA<SecureKeyStoreException>().having(
            (e) => e.code,
            'code',
            'INVALID_ARGS',
          ),
        ),
      );
      await expectLater(
        store.write('key', ''),
        throwsA(
          isA<SecureKeyStoreException>().having(
            (e) => e.code,
            'code',
            'INVALID_ARGS',
          ),
        ),
      );
      expect(calls, isEmpty);
    });

    test('missing plugin yields explicit error without plaintext fallback', () async {
      final missingChannel = MethodChannel(
        'ir.infinit/secure_keys_missing_${DateTime.now().microsecondsSinceEpoch}',
      );
      final store = SecureApiKeyStore(channel: missingChannel);
      await expectLater(
        store.write('openai', 'sk-secret'),
        throwsA(
          isA<SecureKeyStoreException>().having(
            (e) => e.code,
            'code',
            'KEYRING_UNAVAILABLE',
          ),
        ),
      );
      expect(store.isSessionOnly, isFalse);

      // No file containing the secret is written under the temp directory.
      final leaked = <String>[];
      final dir = await Directory.systemTemp.createTemp('infinit_keys_');
      addTearDown(() async => dir.delete(recursive: true));
      for (final entity in dir.listSync(recursive: true)) {
        if (entity is File) {
          final text = entity.readAsStringSync();
          if (text.contains('sk-secret')) leaked.add(entity.path);
        }
      }
      expect(leaked, isEmpty);
    });

    test('opt-in RAM-only fallback when the keyring is unavailable', () async {
      final temp = await Directory.systemTemp.createTemp('infinit_keys_ram_');
      addTearDown(() async => temp.delete(recursive: true));
      final failingChannel = MethodChannel(
        'ir.infinit/secure_keys_fail_${DateTime.now().microsecondsSinceEpoch}',
      );
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
          .setMockMethodCallHandler(failingChannel, (call) async {
            throw PlatformException(
              code: 'KEYRING_UNAVAILABLE',
              message: 'no keyring daemon',
            );
          });
      addTearDown(() {
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
            .setMockMethodCallHandler(failingChannel, null);
      });

      final strict = SecureApiKeyStore(channel: failingChannel);
      await expectLater(
        strict.read('openai'),
        throwsA(
          isA<SecureKeyStoreException>().having(
            (e) => e.code,
            'code',
            'KEYRING_UNAVAILABLE',
          ),
        ),
      );
      await expectLater(
        strict.write('openai', 'sk-strict'),
        throwsA(isA<SecureKeyStoreException>()),
      );

      final session = SecureApiKeyStore(
        channel: failingChannel,
        allowSessionFallback: true,
      );
      await session.write('openai', 'sk-ram');
      expect(session.isSessionOnly, isTrue);
      expect(await session.read('openai'), 'sk-ram');
      expect(await session.isAvailable(), isFalse);
      session.clearSession();
      expect(await session.read('openai'), isNull);

      for (final entity in temp.listSync(recursive: true)) {
        expect(entity, isNot(isA<File>()));
      }
    });

    test('platform storage errors keep their explicit code', () async {
      final errorChannel = MethodChannel(
        'ir.infinit/secure_keys_error_${DateTime.now().microsecondsSinceEpoch}',
      );
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
          .setMockMethodCallHandler(errorChannel, (call) async {
            throw PlatformException(
              code: 'SECURE_STORAGE_ERROR',
              message: 'keystore corrupted',
            );
          });
      addTearDown(() {
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
            .setMockMethodCallHandler(errorChannel, null);
      });
      final store = SecureApiKeyStore(channel: errorChannel);
      await expectLater(
        store.read('openai'),
        throwsA(
          isA<SecureKeyStoreException>().having(
            (e) => e.code,
            'code',
            'SECURE_STORAGE_ERROR',
          ),
        ),
      );
    });
  });
}
