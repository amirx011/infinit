import 'dart:async';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/data/assistant_engine_controller.dart';
import 'package:infinit/src/features/assistant/data/ffi_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';

String? _nativeLibrary() {
  final candidates = [
    '../assistant/build/libinfinit_llm.so',
    'assistant/build/libinfinit_llm.so',
  ];
  for (final candidate in candidates) {
    if (File(candidate).existsSync()) return File(candidate).absolute.path;
  }
  return null;
}

class _DelayedLoadEngine extends MockLlmEngine {
  final Completer<void> gate = Completer<void>();
  int loads = 0;

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    loads++;
    await gate.future;
    await super.loadModel(modelPath, params);
  }
}

void main() {
  group('MockLlmEngine', () {
    test('loads, sets a prefix, resets and records generate calls', () async {
      final unloaded = MockLlmEngine(startLoaded: false);
      await expectLater(
        unloaded.generate(promptDelta: 'hi').toList(),
        throwsA(
          isA<LlmException>().having(
            (e) => e.code,
            'code',
            LlmException.notLoaded,
          ),
        ),
      );

      final engine = MockLlmEngine(
        responder: (prompt, grammar, stops) => const ['ok'],
      );
      await engine.loadModel('/models/test.gguf', const LlmParams());
      await engine.setSystemPrefix('system');
      await engine.resetSession();
      final tokens = await engine
          .generate(
            promptDelta: 'hello',
            grammarGbnf: 'root ::= "x"',
            stopSequences: const ['</tool_call>'],
          )
          .toList();
      expect(tokens, ['ok']);
      expect(engine.loadCount, 1);
      expect(engine.systemPrefix, 'system');
      expect(engine.resetCount, 1);
      expect(engine.generateCalls.single['prompt'], 'hello');
      expect(engine.generateCalls.single['stops'], ['</tool_call>']);

      await engine.unloadModel();
      expect(engine.isLoaded, isFalse);
      expect(engine.unloadCount, 1);
      await engine.dispose();
      expect(engine.disposeCount, 1);
    });

    test('streams chunks in order with async gaps', () async {
      final engine = MockLlmEngine(
        responder: (_, _, _) => const ['<tool_', 'call>', 'done'],
      );
      final seen = <String>[];
      final sub = engine.generate(promptDelta: 'x').listen(seen.add);
      await sub.asFuture<void>();
      expect(seen, ['<tool_', 'call>', 'done']);
    });

    test('cancel stops an in-flight stream', () async {
      final engine = MockLlmEngine(
        stepDelay: const Duration(milliseconds: 5),
        responder: (_, _, _) => const ['a', 'b', 'c', 'd'],
      );
      final seen = <String>[];
      final done = Completer<void>();
      final sub = engine.generate(promptDelta: 'x').listen((token) {
        seen.add(token);
        if (seen.length == 1) engine.cancel();
      }, onDone: done.complete);
      await done.future;
      await sub.cancel();
      expect(seen, ['a']);
      expect(engine.cancelRequested, isTrue);
      expect(engine.cancelCount, 1);
    });
  });

  group('AssistantEngineController', () {
    Future<(Directory, ModelStorage, String)> makeModel() async {
      final temp = await Directory.systemTemp.createTemp(
        'infinit-engine-controller-',
      );
      final storage = ModelStorage(Directory('${temp.path}/models'));
      storage.root.createSync(recursive: true);
      final file = storage.modelFile('fixture');
      file.writeAsBytesSync(const [1, 2, 3, 4]);
      return (temp, storage, file.path);
    }

    test('reloading a missing model frees the resident context', () async {
      final (temp, storage, key) = await makeModel();
      addTearDown(() => temp.delete(recursive: true));
      final engine = MockLlmEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        idleTimeout: null,
      );
      controller.configure(activeModelId: 'fixture');
      await controller.loadActiveModel();
      expect(controller.isLoaded, isTrue);
      expect(controller.loadedPath, key);

      await File(key).delete();
      await controller.loadActiveModel();

      expect(controller.state, AssistantEngineState.error);
      expect(controller.loaded, isNull);
      expect(engine.isLoaded, isFalse);
      expect(engine.unloadCount, 1);
      controller.dispose();
    });

    test('concurrent loadActiveModel calls share one engine load', () async {
      final (temp, storage, _) = await makeModel();
      addTearDown(() => temp.delete(recursive: true));
      final engine = _DelayedLoadEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        idleTimeout: null,
      );
      controller.configure(activeModelId: 'fixture');
      final first = controller.loadActiveModel();
      final second = controller.loadActiveModel();
      engine.gate.complete();
      await Future.wait([first, second]);
      expect(engine.loads, 1);
      expect(controller.isLoaded, isTrue);
      controller.dispose();
    });

    test('clearing the active model unloads the resident context', () async {
      final (temp, storage, _) = await makeModel();
      addTearDown(() => temp.delete(recursive: true));
      final engine = MockLlmEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        idleTimeout: null,
      );
      controller.configure(activeModelId: 'fixture');
      await controller.loadActiveModel();
      expect(controller.isLoaded, isTrue);

      controller.configure(activeModelId: null);
      await controller.loadActiveModel();

      expect(controller.state, AssistantEngineState.unloaded);
      expect(controller.loaded, isNull);
      expect(engine.isLoaded, isFalse);
      expect(engine.unloadCount, 1);
      controller.dispose();
    });
  });

  group('FfiLlmEngine', () {
    test('reports a library error when the shared library is absent', () async {
      final engine = FfiLlmEngine(libraryPath: '/no/such/libinfinit_llm.so');
      await expectLater(
        engine.getDeviceCaps(),
        throwsA(
          isA<LlmException>().having(
            (e) => e.code,
            'code',
            LlmException.library,
          ),
        ),
      );
      await engine.dispose();
    });

    test(
      'spawns the worker isolate, reports device caps, and rejects a missing model',
      () async {
        final path = _nativeLibrary()!;
        final engine = FfiLlmEngine(libraryPath: path);
        final caps = await engine.getDeviceCaps();
        expect(caps.cpuCores, greaterThanOrEqualTo(1));
        expect(caps.totalRamMb, greaterThan(0));

        await expectLater(
          engine.loadModel('/no/such/model.gguf', const LlmParams()),
          throwsA(
            isA<LlmException>().having(
              (e) => e.code,
              'code',
              LlmException.modelLoad,
            ),
          ),
        );
        expect(engine.isLoaded, isFalse);
        await expectLater(
          engine.setSystemPrefix('system'),
          throwsA(
            isA<LlmException>().having(
              (e) => e.code,
              'code',
              LlmException.notLoaded,
            ),
          ),
        );
        await engine.dispose();
      },
      skip: _nativeLibrary() == null
          ? 'native libinfinit_llm.so has not been built'
          : false,
    );
  });
}
