import 'dart:async';
import 'dart:io';
import 'dart:isolate';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/data/assistant_engine_controller.dart';
import 'package:infinit/src/features/assistant/data/ffi_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/data/model_registry.dart';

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

class _GatedModelsEngine extends MockLlmEngine {
  final gates = <String, Completer<void>>{};
  final paths = <String>[];

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    paths.add(modelPath);
    final gate = gates[modelPath];
    if (gate != null) await gate.future;
    await super.loadModel(modelPath, params);
  }
}

void _fakeFfiWorker(List<Object?> args) {
  final main = args[0] as SendPort;
  final mode = args[1] as String;
  final sessionId = args[2] as int;
  if (mode == 'init-error') {
    main.send({
      'type': 'init_error',
      'code': LlmException.library,
      'message': 'bad library',
    });
    return;
  }
  if (mode == 'exit-handshake') return;
  if (mode == 'hang-handshake' ||
      (mode == 'timeout-then-ready' && sessionId == 1)) {
    final hold = ReceivePort();
    hold.listen((_) {});
    return;
  }
  final commands = ReceivePort();
  main.send({'type': 'ready', 'port': commands.sendPort});
  commands.listen((message) {
    if (message is! Map) return;
    final map = Map<String, dynamic>.from(message);
    final id = map['id'];
    if (map['type'] == 'shutdown') {
      main.send({'type': 'shutdown_done'});
      commands.close();
      return;
    }
    if (map['type'] == 'caps') {
      main.send({
        'type': 'result',
        'id': id,
        'result': {
          'total_ram_mb': 8192,
          'avail_ram_mb': 4096,
          'cpu_cores': 4,
          'vulkan': false,
        },
      });
    } else {
      main.send({'type': 'result', 'id': id, 'result': null});
    }
  });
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

    test(
      'switching model while loading cancels the stale load identity',
      () async {
        final temp = await Directory.systemTemp.createTemp(
          'infinit-engine-switch-',
        );
        addTearDown(() => temp.delete(recursive: true));
        final storage = ModelStorage(Directory('${temp.path}/models'));
        storage.root.createSync(recursive: true);
        final pathA = storage.modelFile('a-model').path;
        final pathB = storage.modelFile('b-model').path;
        File(pathA).writeAsBytesSync(const [1]);
        File(pathB).writeAsBytesSync(const [2]);
        const first = ModelSpec(
          id: 'a-model',
          name: 'Alpha',
          url: 'http://example.invalid/a.gguf',
          sha256: 'a',
          sizeBytes: 1,
          minRamMb: 512,
          contextLength: 4096,
          quantization: 'Q4_K_M',
        );
        const second = ModelSpec(
          id: 'b-model',
          name: 'Beta',
          url: 'http://example.invalid/b.gguf',
          sha256: 'b',
          sizeBytes: 1,
          minRamMb: 512,
          contextLength: 4096,
          quantization: 'Q8_0',
        );
        final engine = _GatedModelsEngine();
        final gateA = Completer<void>();
        final gateB = Completer<void>();
        engine.gates[pathA] = gateA;
        engine.gates[pathB] = gateB;
        final controller = AssistantEngineController(
          engine: engine,
          storage: storage,
          catalog: const [first, second],
          idleTimeout: null,
        );
        addTearDown(controller.dispose);
        controller.configure(activeModelId: first.id);

        final loadA = controller.loadActiveModel();
        for (var i = 0; i < 100 && !engine.paths.contains(pathA); i++) {
          await Future<void>.delayed(const Duration(milliseconds: 5));
        }
        expect(engine.paths, contains(pathA));
        expect(controller.isLoading, isTrue);

        await controller.selectModel(second.id);
        expect(controller.state, AssistantEngineState.unloaded);
        expect(controller.isLoading, isFalse);

        final loadB = controller.loadActiveModel();
        for (var i = 0; i < 100 && !engine.paths.contains(pathB); i++) {
          await Future<void>.delayed(const Duration(milliseconds: 5));
        }
        expect(engine.paths, contains(pathB));
        expect(controller.isLoading, isTrue);

        // The first load completes after the selection changed. It must not
        // publish its weights under the new model's metadata or clobber the
        // in-flight load for the new selection.
        gateA.complete();
        await loadA;
        expect(controller.state, AssistantEngineState.loading);
        expect(controller.loaded, isNull);

        gateB.complete();
        await loadB;
        expect(controller.isLoaded, isTrue);
        expect(controller.loadedModelId, second.id);
        expect(controller.loadedSpec?.id, second.id);
        expect(controller.loadedPath, pathB);
      },
    );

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

    test('lists installed choices and switches selection without loading', () async {
      final temp = await Directory.systemTemp.createTemp(
        'infinit-engine-choices-',
      );
      addTearDown(() => temp.delete(recursive: true));
      final storage = ModelStorage(Directory('${temp.path}/models'));
      storage.root.createSync(recursive: true);
      storage.modelFile('b-model').writeAsBytesSync(const [1]);
      storage.modelFile('a-model').writeAsBytesSync(const [1]);
      final registry = ModelRegistryStore.file(storage.registryFile());
      await registry.load();
      await registry.register(
        ModelRegistryEntry(
          id: 'entry-a',
          name: 'Alpha model',
          localPath: storage.modelFile('a-model').path,
          specId: 'a-model',
          quantization: 'Q4_K_M',
          minRamMb: 1024,
        ),
        makeActive: true,
      );
      await registry.register(
        ModelRegistryEntry(
          id: 'entry-b',
          name: 'Beta model',
          localPath: storage.modelFile('b-model').path,
          specId: 'b-model',
          quantization: 'Q8_0',
          minRamMb: 2048,
        ),
      );
      const first = ModelSpec(
        id: 'a-model',
        name: 'Alpha model',
        url: 'http://example.invalid/a.gguf',
        sha256: 'a',
        sizeBytes: 1,
        minRamMb: 1024,
        contextLength: 4096,
        quantization: 'Q4_K_M',
      );
      const second = ModelSpec(
        id: 'b-model',
        name: 'Beta model',
        url: 'http://example.invalid/b.gguf',
        sha256: 'b',
        sizeBytes: 1,
        minRamMb: 2048,
        contextLength: 4096,
        quantization: 'Q8_0',
      );
      final engine = MockLlmEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        catalog: const [first, second],
        idleTimeout: null,
      );
      addTearDown(controller.dispose);
      controller.configure(activeModelId: 'a-model');
      await controller.resolveSelection();

      expect(
        controller.modelChoices.map((choice) => choice.id),
        ['a-model', 'b-model'],
      );
      expect(controller.modelChoices.first.name, 'Alpha model');
      expect(controller.modelChoices.first.quantization, 'Q4_K_M');
      expect(controller.modelChoices.last.minRamMb, 2048);
      expect(controller.selectedModelId, 'a-model');
      expect(controller.selectedName, 'Alpha model');

      await controller.selectModel('b-model');
      expect(controller.selectedModelId, 'b-model');
      expect(controller.selectedName, 'Beta model');
      expect(controller.selectedAvailable, isTrue);
      expect(engine.loadCount, 0);

      final persisted = ModelRegistryStore.file(storage.registryFile());
      await persisted.load();
      expect(persisted.activeModelId, 'entry-b');

      await controller.selectModel(null);
      expect(controller.selectedModelId, isNull);
      expect(controller.modelChoices, hasLength(2));
      final cleared = ModelRegistryStore.file(storage.registryFile());
      await cleared.load();
      expect(cleared.activeModelId, isNull);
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

    test(
      'recovers from handshake failures and disposes pending startup',
      () async {
        final initError = FfiLlmEngine(
          libraryPath: 'init-error',
          workerEntry: _fakeFfiWorker,
          handshakeTimeout: const Duration(milliseconds: 300),
        );
        await expectLater(
          initError.getDeviceCaps(),
          throwsA(
            isA<LlmException>()
                .having((e) => e.code, 'code', LlmException.library)
                .having((e) => e.message, 'message', contains('bad library')),
          ),
        );
        await initError.dispose();

        final exited = FfiLlmEngine(
          libraryPath: 'exit-handshake',
          workerEntry: _fakeFfiWorker,
          handshakeTimeout: const Duration(seconds: 5),
        );
        final exitWatch = Stopwatch()..start();
        await expectLater(
          exited.getDeviceCaps(),
          throwsA(
            isA<LlmException>().having(
              (e) => e.code,
              'code',
              LlmException.unavailable,
            ),
          ),
        );
        exitWatch.stop();
        expect(exitWatch.elapsed, lessThan(const Duration(seconds: 2)));
        await exited.dispose();

        final retrying = FfiLlmEngine(
          libraryPath: 'timeout-then-ready',
          workerEntry: _fakeFfiWorker,
          handshakeTimeout: const Duration(milliseconds: 100),
        );
        await expectLater(
          retrying.getDeviceCaps(),
          throwsA(
            isA<LlmException>().having(
              (e) => e.code,
              'code',
              LlmException.timeout,
            ),
          ),
        );
        final caps = await retrying.getDeviceCaps();
        expect(caps.cpuCores, 4);
        expect(caps.totalRamMb, 8192);
        await retrying.dispose();

        final disposing = FfiLlmEngine(
          libraryPath: 'hang-handshake',
          workerEntry: _fakeFfiWorker,
          handshakeTimeout: const Duration(seconds: 5),
        );
        final pendingExpect = expectLater(
          disposing.getDeviceCaps(),
          throwsA(
            isA<LlmException>().having(
              (e) => e.code,
              'code',
              LlmException.unavailable,
            ),
          ),
        );
        await Future<void>.delayed(const Duration(milliseconds: 50));
        await disposing.dispose().timeout(const Duration(seconds: 2));
        await pendingExpect;
      },
    );
  });
}
