import 'dart:async';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/model/mock_model_provider.dart';
import 'package:infinit/src/features/assistant/model/model_provider.dart';

void main() {
  group('MockModelProvider', () {
    test('requires initialize before generation', () async {
      final provider = MockModelProvider(startInitialized: false);
      expect(provider.initialized, isFalse);
      await expectLater(
        provider.generate('hello'),
        throwsA(
          isA<ModelProviderException>().having(
            (e) => e.code,
            'code',
            'MODEL_UNAVAILABLE',
          ),
        ),
      );
      await provider.initialize();
      expect(provider.initialized, isTrue);
      expect(await provider.generate('hello'), 'mock response');
    });

    test('generate records prompt options and uses responder', () async {
      final provider = MockModelProvider(
        responder: (prompt) => 'echo: $prompt',
      );
      expect(
        await provider.generate(
          'solve x+1=2',
          systemPrompt: 'be exact',
          grammarGbnf: 'root ::= "ok"',
          stopSequences: const ['END'],
          maxTokens: 128,
          temperature: 0.2,
        ),
        'echo: solve x+1=2',
      );
      expect(provider.generateCalls, ['solve x+1=2']);
      expect(provider.systemPrompts, ['be exact']);
      expect(provider.grammars, ['root ::= "ok"']);
      expect(provider.stopSequences, [
        ['END'],
      ]);
      expect(provider.maxTokens, [128]);
      expect(provider.temperatures, [0.2]);
    });

    test('streams deterministic chunks', () async {
      final provider = MockModelProvider(chunks: const ['a', 'b', 'c']);
      final pieces = await provider.stream('p').toList();
      expect(pieces, ['a', 'b', 'c']);
      expect(provider.streamCalls, ['p']);
    });

    test('cancel stops an active stream', () async {
      final provider = MockModelProvider(
        chunks: const ['one', 'two', 'three'],
        stepDelay: const Duration(milliseconds: 20),
      );
      final pieces = <String>[];
      final done = Completer<void>();
      final subscription = provider
          .stream('p')
          .listen(pieces.add, onDone: done.complete);
      await Future<void>.delayed(const Duration(milliseconds: 5));
      await provider.cancel();
      await done.future.timeout(const Duration(seconds: 2));
      await subscription.cancel();
      expect(provider.cancelCount, 1);
      expect(pieces.length, lessThan(3));
    });

    test('healthCheck and capabilities do not infer', () async {
      final provider = MockModelProvider();
      final health = await provider.healthCheck();
      expect(health.healthy, isTrue);
      expect(health.message, 'mock provider ready');
      expect(provider.generateCalls, isEmpty);
      final capabilities = await provider.getCapabilities();
      expect(capabilities.providerId, 'mock');
      expect(capabilities.modelId, 'deterministic-mock');
      expect(capabilities.streaming, isTrue);
      expect(provider.healthCheckCount, 1);
      expect(provider.capabilitiesCount, 1);
      final unhealthy = MockModelProvider(healthy: false);
      expect((await unhealthy.healthCheck()).healthy, isFalse);
    });

    test('dispose is idempotent and model capabilities serialize', () async {
      final provider = MockModelProvider();
      await provider.dispose();
      await provider.dispose();
      expect(provider.disposeCount, 2);
      expect(provider.initialized, isFalse);
      final capabilities = ModelCapabilities.fromJson(
        const ModelCapabilities(
          providerId: 'local',
          modelId: 'small',
          maxContextTokens: 2048,
          modalities: ['text', 'image'],
        ).toJson(),
      );
      expect(capabilities.providerId, 'local');
      expect(capabilities.modelId, 'small');
      expect(capabilities.maxContextTokens, 2048);
      expect(capabilities.modalities, ['text', 'image']);
    });
  });
}
