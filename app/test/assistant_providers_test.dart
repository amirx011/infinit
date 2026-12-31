import 'dart:async';
import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/harness/thinking_budget.dart';
import 'package:infinit/src/features/assistant/model/cloud_model_provider.dart';
import 'package:infinit/src/features/assistant/model/http_transport.dart';
import 'package:infinit/src/features/assistant/model/llama_model_provider.dart';
import 'package:infinit/src/features/assistant/model/model_provider.dart';
import 'package:infinit/src/features/assistant/model/openai_compatible_provider.dart';
import 'package:infinit/src/features/assistant/orchestrator/assistant_prompt.dart';

class FakeTransport implements HttpTransport {
  FakeTransport(this.handler);

  Future<HttpTransportResponse> Function(
    HttpTransportRequest request,
    HttpAbortSignal? signal,
  )
  handler;
  final List<HttpTransportRequest> requests = [];
  final List<HttpAbortSignal?> signals = [];
  int closeCount = 0;

  @override
  Future<HttpTransportResponse> send(
    HttpTransportRequest request, {
    HttpAbortSignal? signal,
  }) {
    requests.add(request);
    signals.add(signal);
    return handler(request, signal);
  }

  void close() => closeCount++;
}

HttpTransportResponse sseResponse(List<String> lines) => HttpTransportResponse(
  statusCode: 200,
  headers: const {'content-type': 'text/event-stream'},
  body: Stream.fromIterable([utf8.encode('${lines.join('\n')}\n')]),
);

void main() {
  group('OpenAICompatibleProvider endpoint policy', () {
    test('allows only localhost and 127.0.0.1 by default', () {
      expect(
        OpenAICompatibleProvider.validateEndpoint(
          'http://localhost:11434',
          allowRemote: false,
        ).host,
        'localhost',
      );
      expect(
        OpenAICompatibleProvider.validateEndpoint(
          'http://127.0.0.1:8080/v1',
          allowRemote: false,
        ).host,
        '127.0.0.1',
      );
      for (final url in [
        'http://192.168.1.5:11434',
        'http://example.com',
        'http://0.0.0.0:11434',
        'http://[::1]:11434',
        'http://user:pass@localhost:11434',
        'ftp://localhost:11434',
        'not a url',
      ]) {
        expect(
          () => OpenAICompatibleProvider.validateEndpoint(
            url,
            allowRemote: false,
          ),
          throwsA(
            isA<ModelProviderException>().having(
              (e) => e.code,
              'code',
              'MODEL_UNAVAILABLE',
            ),
          ),
          reason: url,
        );
      }
      expect(
        OpenAICompatibleProvider.validateEndpoint(
          'https://example.com/v1',
          allowRemote: true,
        ).host,
        'example.com',
      );
    });

    test('constructor rejects a remote endpoint before any network call', () {
      expect(
        () => OpenAICompatibleProvider(
          baseUrl: 'http://192.168.1.5:11434',
          modelId: 'qwen',
        ),
        throwsA(isA<ModelProviderException>()),
      );
    });
  });

  group('OpenAICompatibleProvider HTTP behavior', () {
    test('streams SSE deltas and sends the configured model request', () async {
      final transport = FakeTransport((request, signal) async {
        return sseResponse([
          'data: {"choices":[{"delta":{"content":"x = "}}]}',
          'data: {"choices":[{"delta":{"content":"3"}}]}',
          'data: [DONE]',
        ]);
      });
      final provider = OpenAICompatibleProvider(
        baseUrl: 'http://127.0.0.1:11434/v1',
        modelId: 'qwen2.5',
        transport: transport,
        apiKeyProvider: () async => 'local-secret',
        additionalHeaders: const {'x-test': '1'},
      );
      addTearDown(provider.dispose);

      final chunks = await provider
          .stream('solve 2*x+3=9', systemPrompt: 'be exact')
          .toList();
      expect(chunks, ['x = ', '3']);
      expect(transport.requests, hasLength(1));
      final request = transport.requests.single;
      expect(request.method, 'POST');
      expect(request.uri.toString(), 'http://127.0.0.1:11434/v1/chat/completions');
      expect(request.headers['authorization'], 'Bearer local-secret');
      expect(request.headers['x-test'], '1');
      final body = jsonDecode(utf8.decode(request.body!)) as Map;
      expect(body['model'], 'qwen2.5');
      expect(body['stream'], isTrue);
      expect((body['messages'] as List).first['role'], 'system');
      expect((body['messages'] as List).last['content'], 'solve 2*x+3=9');

      final healthTransport = FakeTransport((request, signal) async {
        return const HttpTransportResponse(
          statusCode: 200,
          headers: {},
          body: Stream.empty(),
        );
      });
      final healthProvider = OpenAICompatibleProvider(
        baseUrl: 'http://localhost:11434',
        modelId: 'qwen2.5',
        transport: healthTransport,
      );
      expect((await healthProvider.healthCheck()).healthy, isTrue);
      expect(healthProvider.id, 'openai_compatible');
      await provider.dispose();
      await provider.dispose();
      expect(transport.closeCount, 0);
    });

    test('maps HTTP errors and transport failures to MODEL_UNAVAILABLE', () async {
      final badStatus = OpenAICompatibleProvider(
        baseUrl: 'http://localhost:11434',
        modelId: 'm',
        transport: FakeTransport(
          (request, signal) async => HttpTransportResponse(
            statusCode: 503,
            headers: const {},
            body: Stream.fromIterable([utf8.encode('offline')]),
          ),
        ),
      );
      await expectLater(
        badStatus.stream('hi').toList(),
        throwsA(
          isA<ModelProviderException>().having(
            (e) => e.code,
            'code',
            'MODEL_UNAVAILABLE',
          ),
        ),
      );

      final network = OpenAICompatibleProvider(
        baseUrl: 'http://localhost:11434',
        modelId: 'm',
        transport: FakeTransport(
          (request, signal) async => throw const HttpTransportException(
            'NETWORK_ERROR',
            'socket closed',
          ),
        ),
      );
      await expectLater(
        network.generate('hi'),
        throwsA(
          isA<ModelProviderException>().having(
            (e) => e.message,
            'message',
            contains('socket closed'),
          ),
        ),
      );
    });

    test('cancel aborts the active transport request signal', () async {
      final controller = StreamController<List<int>>();
      final transport = FakeTransport((request, signal) async {
        return HttpTransportResponse(
          statusCode: 200,
          headers: const {'content-type': 'text/event-stream'},
          body: controller.stream,
        );
      });
      final provider = OpenAICompatibleProvider(
        baseUrl: 'http://localhost:11434',
        modelId: 'm',
        transport: transport,
      );
      addTearDown(() async {
        if (!controller.isClosed) await controller.close();
        await provider.dispose();
      });
      final stream = provider.stream('hi');
      final sub = stream.listen((_) {}, onError: (_) {});
      await Future<void>.delayed(const Duration(milliseconds: 10));
      await provider.cancel();
      await Future<void>.delayed(const Duration(milliseconds: 10));
      expect(provider.cancelCount, 1);
      expect(transport.signals.single?.aborted, isTrue);
      await sub.cancel();
    });

    test('handles non-streaming JSON responses as well as SSE', () async {
      final provider = OpenAICompatibleProvider(
        baseUrl: 'http://localhost:11434',
        modelId: 'm',
        transport: FakeTransport(
          (request, signal) async => HttpTransportResponse(
            statusCode: 200,
            headers: const {'content-type': 'application/json'},
            body: Stream.fromIterable([
              utf8.encode(
                '{"choices":[{"message":{"content":"final answer"}}]}',
              ),
            ]),
          ),
        ),
      );
      expect(await provider.generate('hi'), 'final answer');
    });

    test(
      'processes trailing SSE and error events without a final newline',
      () async {
        final contentProvider = OpenAICompatibleProvider(
          baseUrl: 'http://localhost:11434',
          modelId: 'm',
          transport: FakeTransport(
            (request, signal) async => HttpTransportResponse(
              statusCode: 200,
              headers: const {'content-type': 'text/event-stream'},
              body: Stream.fromIterable([
                utf8.encode(
                  'data: {"choices":[{"delta":{"content":"a"}}]}\n'
                  'data: {"choices":[{"delta":{"content":"b"}}]}',
                ),
              ]),
            ),
          ),
        );
        addTearDown(contentProvider.dispose);
        expect(await contentProvider.stream('hi').toList(), ['a', 'b']);

        final errorProvider = OpenAICompatibleProvider(
          baseUrl: 'http://localhost:11434',
          modelId: 'm',
          transport: FakeTransport(
            (request, signal) async => HttpTransportResponse(
              statusCode: 200,
              headers: const {'content-type': 'text/event-stream'},
              body: Stream.fromIterable([
                utf8.encode('data: {"error":{"message":"cut off"}}'),
              ]),
            ),
          ),
        );
        addTearDown(errorProvider.dispose);
        await expectLater(
          errorProvider.stream('hi').toList(),
          throwsA(
            isA<ModelProviderException>()
                .having((e) => e.code, 'code', 'MODEL_UNAVAILABLE')
                .having((e) => e.message, 'message', contains('cut off')),
          ),
        );
      },
    );

    test('cancel during a non-2xx body read ends silently', () async {
      final body = StreamController<List<int>>();
      final sent = Completer<void>();
      final provider = OpenAICompatibleProvider(
        baseUrl: 'http://localhost:11434',
        modelId: 'm',
        transport: FakeTransport((request, signal) async {
          if (!sent.isCompleted) sent.complete();
          return HttpTransportResponse(
            statusCode: 500,
            headers: const {'content-type': 'text/plain'},
            body: body.stream,
          );
        }),
      );
      addTearDown(() async {
        if (!body.isClosed) await body.close();
        await provider.dispose();
      });
      final events = <String>[];
      final errors = <Object>[];
      final done = Completer<void>();
      final sub = provider.stream('hi').listen(
        events.add,
        onError: errors.add,
        onDone: done.complete,
      );
      await sent.future.timeout(const Duration(seconds: 1));
      await Future<void>.delayed(Duration.zero);
      await provider.cancel();
      await done.future.timeout(const Duration(seconds: 1));
      expect(events, isEmpty);
      expect(errors, isEmpty);
      await sub.cancel();
    });
  });

  group('CloudModelProvider', () {
    test('is disabled by default and never calls the transport', () async {
      final transport = FakeTransport((request, signal) async {
        throw StateError('cloud transport must not be reached');
      });
      final provider = CloudModelProvider(
        baseUrl: 'https://api.example.com/v1',
        modelId: 'cloud-model',
        transport: transport,
      );
      addTearDown(provider.dispose);

      await expectLater(
        provider.initialize(),
        throwsA(
          isA<ModelProviderException>().having(
            (e) => e.code,
            'code',
            'MODEL_UNAVAILABLE',
          ),
        ),
      );
      await expectLater(
        provider.generate('hi'),
        throwsA(isA<ModelProviderException>()),
      );
      await expectLater(
        provider.stream('hi').toList(),
        throwsA(isA<ModelProviderException>()),
      );
      final health = await provider.healthCheck();
      expect(health.healthy, isFalse);
      expect(health.message, contains('disabled by default'));
      await expectLater(
        provider.getCapabilities(),
        throwsA(isA<ModelProviderException>()),
      );
      expect(transport.requests, isEmpty);
      expect(provider.blockedCalls, 5);
    });

    test('works only after explicit opt-in and reports non-local capabilities', () async {
      final transport = FakeTransport((request, signal) async {
        return sseResponse([
          'data: {"choices":[{"delta":{"content":"ok"}}]}',
          'data: [DONE]',
        ]);
      });
      final provider = CloudModelProvider(
        baseUrl: 'https://api.example.com/v1',
        modelId: 'cloud-model',
        enabled: true,
        transport: transport,
        apiKey: 'secret-key',
      );
      addTearDown(provider.dispose);
      await provider.initialize();
      expect(await provider.generate('hi'), 'ok');
      expect(transport.requests.single.headers['authorization'], 'Bearer secret-key');
      final caps = await provider.getCapabilities();
      expect(caps.local, isFalse);
      expect(caps.metadata['opt_in'], isTrue);
    });

    test(
      'rejects disposed enabled calls while disabled calls remain blocked',
      () async {
        final transport = FakeTransport((request, signal) async {
          throw StateError('transport must not be reached');
        });
        final enabledProvider = CloudModelProvider(
          baseUrl: 'https://api.example.com/v1',
          modelId: 'cloud-model',
          enabled: true,
          transport: transport,
        );
        await enabledProvider.dispose();
        await expectLater(
          enabledProvider.stream('hi').toList(),
          throwsA(
            isA<ModelProviderException>()
                .having((e) => e.code, 'code', 'MODEL_UNAVAILABLE')
                .having((e) => e.message, 'message', contains('disposed')),
          ),
        );
        await expectLater(
          enabledProvider.getCapabilities(),
          throwsA(
            isA<ModelProviderException>().having(
              (e) => e.message,
              'message',
              contains('disposed'),
            ),
          ),
        );
        expect(enabledProvider.blockedCalls, 0);
        expect(transport.requests, isEmpty);

        final disabledProvider = CloudModelProvider(
          baseUrl: 'https://api.example.com/v1',
          modelId: 'cloud-model',
          transport: transport,
        );
        await disabledProvider.dispose();
        await expectLater(
          disabledProvider.stream('hi').toList(),
          throwsA(
            isA<ModelProviderException>().having(
              (e) => e.message,
              'message',
              contains('disabled by default'),
            ),
          ),
        );
        await expectLater(
          disabledProvider.getCapabilities(),
          throwsA(
            isA<ModelProviderException>().having(
              (e) => e.message,
              'message',
              contains('disabled by default'),
            ),
          ),
        );
        expect(disabledProvider.blockedCalls, 2);
      },
    );
  });

  group('LlamaModelProvider', () {
    test('uses the worker engine, chat template and thinking filter', () async {
      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) => const [
          '<think>hidden reasoning',
          '</think>2*x',
        ],
      );
      final provider = LlamaModelProvider(
        modelPath: '/models/qwen.gguf',
        engine: engine,
      );
      addTearDown(provider.dispose);

      final chunks = await provider.stream('differentiate x^2').toList();
      expect(chunks.join(), '2*x');
      expect(engine.loadCount, 1);
      expect(engine.resetCount, 1);
      expect(engine.systemPrefix, contains('<|im_start|>system'));
      final call = engine.generateCalls.single;
      expect(call['prompt'], contains('differentiate x^2'));
      expect(call['stops'], contains('<|im_end|>'));

      final caps = await provider.getCapabilities();
      expect(caps.providerId, 'llama');
      expect(caps.modelId, 'qwen.gguf');
      expect(caps.local, isTrue);
      expect(caps.metadata['worker_isolate'], isTrue);
      expect(caps.metadata['thinking_filtered'], isTrue);
      expect((await provider.healthCheck()).healthy, isTrue);
    });

    test('maps cancelled generation to a clean end and forwards cancel', () async {
      final engine = MockLlmEngine(
        stepDelay: const Duration(milliseconds: 20),
        responder: (prompt, grammar, stops) =>
            List<String>.filled(10, 'token '),
      );
      final provider = LlamaModelProvider(
        modelPath: '/models/qwen.gguf',
        engine: engine,
      );
      addTearDown(provider.dispose);
      final pieces = <String>[];
      final done = Completer<void>();
      final sub = provider
          .stream('differentiate x^2')
          .listen(pieces.add, onDone: done.complete);
      await Future<void>.delayed(const Duration(milliseconds: 5));
      await provider.cancel();
      await done.future.timeout(const Duration(seconds: 2));
      await sub.cancel();
      expect(provider.cancelCount, 1);
      expect(engine.cancelCount, greaterThanOrEqualTo(1));
      expect(pieces.length, lessThan(10));
    });

    test(
      'honors route thinking, output limits and per-request temperature',
      () async {
        final thinkingEngine = MockLlmEngine(
          responder: (prompt, grammar, stops) {
            if (prompt == ThinkingBudgetFilter.closePromptDelta) {
              return const ['final ', 'answer'];
            }
            return const [
              '\u003cthink\u003e',
              'a',
              'b',
              'c',
              '\u003c/think\u003e',
              'hack',
            ];
          },
        );
        final thinkingProvider = LlamaModelProvider(
          modelPath: '/models/qwen.gguf',
          engine: thinkingEngine,
          thinkingMode: kThinkingModeHybridQwen,
        );
        addTearDown(thinkingProvider.dispose);
        final thought = await thinkingProvider
            .stream(
              'why?',
              enableThinking: true,
              maxThinkTokens: 2,
              maxTokens: 8,
            )
            .toList();
        expect(thought.join(), 'final answer');
        expect(thinkingEngine.generateCalls, hasLength(2));
        expect(
          thinkingEngine.generateCalls.first['prompt'],
          contains('/think'),
        );
        expect(
          thinkingEngine.generateCalls.last['prompt'],
          ThinkingBudgetFilter.closePromptDelta,
        );
        expect(thinkingEngine.cancelCount, greaterThanOrEqualTo(1));

        final disabledEngine = MockLlmEngine(
          responder: (_, _, _) => const ['ok'],
        );
        final disabledProvider = LlamaModelProvider(
          modelPath: '/models/qwen.gguf',
          engine: disabledEngine,
          thinkingMode: kThinkingModeHybridQwen,
        );
        addTearDown(disabledProvider.dispose);
        expect(
          await disabledProvider.generate(
            'hello',
            enableThinking: false,
            maxThinkTokens: 0,
          ),
          'ok',
        );
        expect(
          disabledEngine.generateCalls.single['prompt'],
          endsWith(
            AssistantPrompt.thinkingPrefill(
              enableThinking: false,
              thinkingMode: kThinkingModeHybridQwen,
            ),
          ),
        );
        expect(
          disabledEngine.generateCalls.single['prompt'],
          isNot(contains('\n/think\n')),
        );

        final limitEngine = MockLlmEngine(
          responder: (_, _, _) => List.generate(8, (i) => 't$i'),
        );
        final limitProvider = LlamaModelProvider(
          modelPath: '/models/qwen.gguf',
          engine: limitEngine,
        );
        addTearDown(limitProvider.dispose);
        expect(
          await limitProvider.stream('cap', maxTokens: 3).toList(),
          ['t0', 't1', 't2'],
        );
        expect(limitEngine.cancelCount, 1);

        final tempEngine = _RecordingLoadEngine(
          responder: (_, _, _) => const ['ok'],
        );
        final tempProvider = LlamaModelProvider(
          modelPath: '/models/qwen.gguf',
          engine: tempEngine,
          params: const LlmParams(temperature: 0.2),
        );
        addTearDown(tempProvider.dispose);
        expect(await tempProvider.generate('one', temperature: 0.7), 'ok');
        expect(await tempProvider.generate('two', temperature: 0.7), 'ok');
        expect(
          tempEngine.paramsHistory.map((params) => params.temperature).toList(),
          [0.2, 0.7],
        );
        expect(await tempProvider.generate('three'), 'ok');
        expect(
          tempEngine.paramsHistory.map((params) => params.temperature).toList(),
          [0.2, 0.7, 0.2],
        );

        final sharedEngine = _RecordingLoadEngine(
          responder: (_, _, _) => const ['shared'],
        );
        final sharedProvider = LlamaModelProvider(
          modelPath: '/models/qwen.gguf',
          engine: sharedEngine,
          reuseLoadedEngine: true,
        );
        addTearDown(sharedProvider.dispose);
        await expectLater(
          sharedProvider.stream('hi', temperature: 0.7).toList(),
          throwsA(
            isA<ModelProviderException>().having(
              (e) => e.code,
              'code',
              'MODEL_UNAVAILABLE',
            ),
          ),
        );
        expect(sharedEngine.loadCount, 0);
        expect(await sharedProvider.generate('hi'), 'shared');
      },
    );

    test('maps load failures to MODEL_UNAVAILABLE', () async {
      final provider = LlamaModelProvider(
        modelPath: '/missing.gguf',
        engine: _FailingLoadEngine(),
      );
      await expectLater(
        provider.initialize(),
        throwsA(
          isA<ModelProviderException>().having(
            (e) => e.code,
            'code',
            'MODEL_UNAVAILABLE',
          ),
        ),
      );
      expect((await provider.healthCheck()).healthy, isFalse);
    });

    test('keeps context overflow distinct from a not-loaded model', () async {
      expect(LlmException.fromStatus(6).code, LlmException.contextFull);
      expect(LlmException.fromStatus(3).code, LlmException.notLoaded);

      final overflow = LlamaModelProvider(
        modelPath: '/models/qwen.gguf',
        engine: _ThrowingRuntimeEngine(
          const LlmException(
            LlmException.contextFull,
            statusCode: 6,
            message:
                'The model context window is full. Increase n_ctx in model settings.',
          ),
        ),
      );
      addTearDown(overflow.dispose);
      await expectLater(
        overflow.stream('solve 2*x+3=9').toList(),
        throwsA(
          isA<ModelProviderException>()
              .having((e) => e.code, 'code', 'CONTEXT_FULL')
              .having((e) => e.message, 'message', contains('n_ctx'))
              .having(
                (e) => e.message,
                'message',
                isNot(contains('No model is loaded')),
              ),
        ),
      );

      final notLoaded = LlamaModelProvider(
        modelPath: '/models/qwen.gguf',
        engine: _ThrowingRuntimeEngine(
          const LlmException(
            LlmException.notLoaded,
            statusCode: 3,
            message: 'No model is loaded.',
          ),
        ),
      );
      addTearDown(notLoaded.dispose);
      await expectLater(
        notLoaded.stream('solve 2*x+3=9').toList(),
        throwsA(
          isA<ModelProviderException>()
              .having((e) => e.code, 'code', 'MODEL_UNAVAILABLE')
              .having((e) => e.message, 'message', 'No model is loaded.'),
        ),
      );
    });
  });
}

class _RecordingLoadEngine extends MockLlmEngine {
  _RecordingLoadEngine({super.responder});

  final List<LlmParams> paramsHistory = [];

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    paramsHistory.add(params);
    await super.loadModel(modelPath, params);
  }
}

class _FailingLoadEngine extends MockLlmEngine {
  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    throw const LlmException(LlmException.modelLoad, message: 'missing file');
  }
}

class _ThrowingRuntimeEngine extends MockLlmEngine {
  _ThrowingRuntimeEngine(this.error);

  final LlmException error;

  @override
  Future<void> setSystemPrefix(String systemPrompt) async {
    throw error;
  }
}
