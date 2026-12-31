import 'dart:async';
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_response.dart';
import 'package:infinit/src/features/assistant/contracts/verification_result.dart';
import 'package:infinit/src/features/assistant/data/assistant_chat_controller.dart';
import 'package:infinit/src/features/assistant/data/assistant_chat_message.dart';
import 'package:infinit/src/features/assistant/data/assistant_engine_controller.dart';
import 'package:infinit/src/features/assistant/data/gguf_inspector.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/data/model_memory_lifecycle.dart';
import 'package:infinit/src/features/assistant/data/resource_profile.dart';
import 'package:infinit/src/features/assistant/knowledge/knowledge.dart';
import 'package:infinit/src/features/assistant/model/mock_model_provider.dart';
import 'package:infinit/src/features/assistant/model/model_provider.dart';
import 'package:infinit/src/features/assistant/storage/assistant_database.dart';
import 'package:infinit/src/features/assistant/storage/message_store.dart';
import 'package:infinit/src/features/assistant/storage/session_store.dart';
import 'package:infinit/src/features/assistant/storage/verification_record_store.dart';

import 'assistant_knowledge_test_support.dart';

class _ThrowingModelProvider extends MockModelProvider {
  _ThrowingModelProvider(this.error);

  final Object error;

  @override
  Stream<String> stream(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) => Stream<String>.error(error);
}

ModelSpec _spec(String id, {required int minRamMb}) => ModelSpec(
  id: id,
  name: 'Offline E2E model',
  url: 'http://example.invalid/$id.gguf',
  sha256: 'abc',
  sizeBytes: 4,
  minRamMb: minRamMb,
  contextLength: 8192,
  quantization: 'Q4',
);

AssistantEngineController _engineController({
  MockLlmEngine? engine,
  ModelStorage? storage,
  List<ModelSpec> catalog = const [],
  GgufInspector? inspector,
  Duration? idleTimeout,
}) {
  final controller = AssistantEngineController(
    engine: engine ?? MockLlmEngine(),
    storage: storage,
    catalog: catalog,
    ggufInspector: inspector ?? (_) async => const GgufInfo(valid: true),
    idleTimeout: idleTimeout ?? const Duration(minutes: 5),
  );
  addTearDown(controller.dispose);
  return controller;
}

AssistantChatController _chat({
  required AssistantEngineController engineController,
  Directory? stateDirectory,
  bool persistenceEnabled = false,
  Future<KnowledgeRetriever?> Function()? knowledgeRetrieverLoader,
  ModelProvider Function()? modelProviderFactory,
  bool registerDispose = true,
}) {
  final controller = AssistantChatController(
    engineController: engineController,
    stateDirectory: stateDirectory,
    persistenceEnabled: persistenceEnabled,
    knowledgeRetrieverLoader: knowledgeRetrieverLoader ?? () async => null,
    modelProviderFactory: modelProviderFactory,
  );
  if (registerDispose) addTearDown(controller.dispose);
  return controller;
}

Future<void> _waitFor(
  bool Function() condition, {
  Duration timeout = const Duration(seconds: 5),
}) async {
  final deadline = DateTime.now().add(timeout);
  while (!condition() && DateTime.now().isBefore(deadline)) {
    await Future<void>.delayed(const Duration(milliseconds: 5));
  }
  expect(condition(), isTrue, reason: 'condition was not reached in time');
}

AssistantChatMessage _lastAssistant(AssistantChatController controller) =>
    controller.messages.lastWhere((message) => !message.isUser);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('offline E2E: verified math streams core card and verified answer', () async {
    final engineController = _engineController();
    final controller = _chat(
      engineController: engineController,
      modelProviderFactory: () => MockModelProvider(
        chunks: const ['The answer is ', 'x = 3.'],
      ),
    );
    await controller.initialize();
    await controller.send('solve 2*x+3=9');

    expect(controller.messages, hasLength(2));
    expect(controller.messages.first.isUser, isTrue);
    final assistant = _lastAssistant(controller);
    expect(assistant.status, AssistantStatus.success);
    expect(assistant.coreCard?['verified'], isTrue);
    expect(assistant.verification?.status, VerificationStatus.verified);
    expect(assistant.text, contains('x = 3'));
    expect(assistant.confidence, isNotNull);
    expect(assistant.warnings, isNot(contains('MODEL_UNAVAILABLE')));
  });

  test('offline E2E: MISMATCH finalizes with corrected verified result', () async {
    final engineController = _engineController();
    final controller = _chat(
      engineController: engineController,
      modelProviderFactory: () => MockModelProvider(
        chunks: const ['The answer is ', 'x = 5.'],
      ),
    );
    await controller.initialize();
    await controller.send('solve 2*x+3=9');

    final assistant = _lastAssistant(controller);
    expect(assistant.status, AssistantStatus.partial);
    expect(assistant.verificationMismatch, isTrue);
    expect(assistant.verification?.status, VerificationStatus.mismatch);
    expect(assistant.correctionText, isNotNull);
    expect(assistant.text, contains('Exact result'));
    expect(assistant.text, contains('3'));
    expect(assistant.text, isNot(contains('x = 5')));
    expect(assistant.warnings, contains('VERIFICATION_MISMATCH'));
  });

  test('offline E2E: PARTIAL without a model returns verified core result', () async {
    final engineController = _engineController();
    final controller = _chat(engineController: engineController);
    await controller.initialize();
    await controller.send('solve 2*x+3=9');

    final assistant = _lastAssistant(controller);
    expect(assistant.status, AssistantStatus.partial);
    expect(assistant.errorCode, isNull);
    expect(assistant.warnings, contains('MODEL_UNAVAILABLE'));
    expect(assistant.coreCard?['verified'], isTrue);
    expect(assistant.verification?.isVerified, isTrue);
    expect(assistant.text, contains('3'));
  });

  test('offline E2E: context overflow reports CONTEXT_FULL with n_ctx hint', () async {
    final engineController = _engineController();
    final controller = _chat(
      engineController: engineController,
      modelProviderFactory: () => _ThrowingModelProvider(
        const ModelProviderException(
          'CONTEXT_FULL',
          'The model context window is full; increase n_ctx.',
        ),
      ),
    );
    await controller.initialize();
    await controller.send('solve 2*x+3=9');

    final assistant = _lastAssistant(controller);
    expect(assistant.status, AssistantStatus.partial);
    expect(assistant.errorCode, LlmException.contextFull);
    expect(assistant.warnings, contains('CONTEXT_FULL'));
    expect(assistant.warnings, isNot(contains('MODEL_UNAVAILABLE')));
    expect(assistant.coreCard?['verified'], isTrue);
    expect(assistant.verification?.isVerified, isTrue);
    expect(assistant.text, contains('3'));
  });

  test('offline E2E: documentation retrieval emits real citation chips', () async {
    final store = await SqliteFtsStore.open(
      bundle: FileAssetBundle(),
      directory: await tempDir(),
    );
    addTearDown(store.close);
    final retriever = KnowledgeRetriever(store: store);
    final provider = MockModelProvider(
      chunks: const ['The exact result is 2*x.'],
    );
    final engineController = _engineController();
    final controller = _chat(
      engineController: engineController,
      knowledgeRetrieverLoader: () async => retriever,
      modelProviderFactory: () => provider,
    );
    await controller.initialize();
    await controller.send('differentiate x^2');

    final assistant = _lastAssistant(controller);
    expect(assistant.status, AssistantStatus.success);
    expect(assistant.citations, isNotEmpty);
    for (final citation in assistant.citations) {
      expect(retriever.verifyCitation(citation), isTrue);
    }
    expect(assistant.verification?.status, VerificationStatus.verified);
    expect(assistant.coreCard?['verified'], isTrue);
    final prompt = provider.streamCalls.single;
    expect(prompt, contains('[local_docs]'));
    for (final citation in assistant.citations) {
      expect(prompt, contains(citation.chunkId));
    }
  });

  test('offline E2E: session, messages and verification persist in SQLite', () async {
    final dir = await tempDir();
    final stateDb = '${dir.path}/${AssistantDatabase.fileName}';
    final engineController = _engineController();
    final first = _chat(
      engineController: engineController,
      stateDirectory: dir,
      persistenceEnabled: true,
      modelProviderFactory: () => MockModelProvider(
        chunks: const ['The answer is ', 'x = 3.'],
      ),
      registerDispose: false,
    );
    await first.initialize();
    await first.send('solve 2*x+3=9');
    final sessionId = first.sessionId;
    expect(sessionId, isNotNull);
    expect(File(stateDb).existsSync(), isTrue);

    final db = AssistantDatabase.open(directory: dir);
    try {
      final sessions = SessionStore(db).list();
      expect(sessions, hasLength(1));
      expect(sessions.single.id, sessionId);
      expect(sessions.single.title, contains('solve 2*x+3=9'));
      final messages = MessageStore(db).listBySession(sessionId!);
      expect(messages, hasLength(2));
      expect(messages.first.role, 'user');
      final records = VerificationRecordStore(db).listBySession(sessionId);
      expect(records, hasLength(1));
      expect(records.single.status, VerificationStatus.verified);
    } finally {
      db.close();
    }
    first.dispose();

    final second = _chat(
      engineController: _engineController(),
      stateDirectory: dir,
      persistenceEnabled: true,
    );
    await second.initialize();
    expect(second.sessionId, sessionId);
    expect(second.messages, hasLength(2));
    expect(second.messages.first.role, AssistantRole.user);
    expect(second.messages.first.text, 'solve 2*x+3=9');
    final restored = second.messages.last;
    expect(restored.role, AssistantRole.assistant);
    expect(restored.status, AssistantStatus.success);
    expect(restored.text, contains('x = 3'));
    expect(restored.verification?.status, VerificationStatus.verified);
    expect(restored.coreCard?['verified'], isTrue);
  });

  test('offline E2E: new conversation requested during initialization wins', () async {
    final dir = await tempDir();
    final first = _chat(
      engineController: _engineController(),
      stateDirectory: dir,
      persistenceEnabled: true,
      modelProviderFactory: () => MockModelProvider(
        chunks: const ['The answer is ', 'x = 3.'],
      ),
      registerDispose: false,
    );
    await first.initialize();
    await first.send('solve 2*x+3=9');
    expect(first.messages, isNotEmpty);
    expect(first.sessionId, isNotNull);
    first.dispose();

    final second = _chat(
      engineController: _engineController(),
      stateDirectory: dir,
      persistenceEnabled: true,
    );
    // Ask for a new conversation before the stored session finishes loading.
    await second.startNewConversation();
    expect(second.sessionId, isNull);
    expect(second.messages, isEmpty);
    await second.initialize();
    expect(second.sessionId, isNull);
    expect(second.messages, isEmpty);
  });

  test('offline E2E: concurrent sends before initialize open only one turn', () async {
    final dir = await tempDir();
    final controller = _chat(
      engineController: _engineController(),
      stateDirectory: dir,
      persistenceEnabled: true,
      modelProviderFactory: () => MockModelProvider(chunks: const ['ok']),
    );
    final first = controller.send('first question');
    final second = controller.send('second question');
    await Future.wait([first, second]);

    final userMessages = controller.messages.where((message) => message.isUser);
    expect(userMessages, hasLength(1));
    expect(userMessages.single.text, 'first question');
    expect(controller.busy, isFalse);
  });

  test('offline E2E: cancel during knowledge lookup stops the turn', () async {
    final knowledge = Completer<KnowledgeRetriever?>();
    var providerBuilt = 0;
    final controller = _chat(
      engineController: _engineController(),
      knowledgeRetrieverLoader: () => knowledge.future,
      modelProviderFactory: () {
        providerBuilt++;
        return MockModelProvider(chunks: const ['should not run']);
      },
    );
    await controller.initialize();
    final turn = controller.send('solve 2*x+3=9');
    await _waitFor(() => controller.messages.length == 2);
    expect(controller.busy, isTrue);

    await controller.cancel();
    knowledge.complete(null);
    await turn;

    final assistant = _lastAssistant(controller);
    expect(assistant.errorCode, LlmException.cancelled);
    expect(assistant.warnings, contains('CANCELLED'));
    expect(providerBuilt, 0);
    expect(controller.busy, isFalse);
  });

  test('offline E2E: memory lifecycle unloads on trim, pressure and background', () async {
    final temp = await Directory.systemTemp.createTemp('infinit-mem-e2e-');
    addTearDown(() async {
      if (await temp.exists()) await temp.delete(recursive: true);
    });
    final storage = ModelStorage(Directory('${temp.path}/models'));
    storage.root.createSync(recursive: true);
    final spec = _spec('memory-model', minRamMb: 256);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = MockLlmEngine();
    final engineController = _engineController(
      engine: engine,
      storage: storage,
      catalog: [spec],
      idleTimeout: const Duration(milliseconds: 20),
    );
    final profile = ResourceProfile.fromStats(
      totalRamMb: 8192,
      availableRamMb: 4096,
      cpuCores: 4,
    );
    engineController.configure(
      activeModelId: spec.id,
      storage: storage,
      catalog: [spec],
      resourceProfile: profile,
      ggufInspector: (_) async => const GgufInfo(valid: true),
    );
    await engineController.resolveSelection();
    await engineController.loadActiveModel();
    expect(engineController.isLoaded, isTrue);

    final lifecycle = ModelMemoryLifecycle(
      controller: engineController,
      profile: profile,
      listenToChannel: false,
      attachObserver: false,
    );
    addTearDown(lifecycle.dispose);

    await lifecycle.handleTrimLevel(5);
    expect(engineController.isLoaded, isTrue);
    await lifecycle.handleTrimLevel(12);
    expect(engineController.isLoaded, isFalse);
    expect(engine.unloadCount, greaterThanOrEqualTo(1));

    await engineController.loadActiveModel();
    expect(engineController.isLoaded, isTrue);
    lifecycle.didHaveMemoryPressure();
    await _waitFor(() => !engineController.isLoaded);

    await engineController.loadActiveModel();
    expect(engineController.isLoaded, isTrue);
    lifecycle.didChangeAppLifecycleState(AppLifecycleState.resumed);
    expect(engineController.isLoaded, isTrue);
    lifecycle.didChangeAppLifecycleState(AppLifecycleState.paused);
    await _waitFor(() => !engineController.isLoaded);

    await engineController.loadActiveModel();
    expect(engineController.isLoaded, isTrue);
    engineController.scheduleIdleUnload();
    await _waitFor(() => !engineController.isLoaded);
  });

  test('offline E2E: Android trim channel callback dispatches to lifecycle', () async {
    final temp = await Directory.systemTemp.createTemp('infinit-mem-chan-');
    addTearDown(() async {
      if (await temp.exists()) await temp.delete(recursive: true);
    });
    final storage = ModelStorage(Directory('${temp.path}/models'));
    storage.root.createSync(recursive: true);
    final spec = _spec('channel-model', minRamMb: 256);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engineController = _engineController(
      engine: MockLlmEngine(),
      storage: storage,
      catalog: [spec],
    );
    final profile = ResourceProfile.fromStats(
      totalRamMb: 16384,
      availableRamMb: 8192,
      cpuCores: 8,
    );
    engineController.configure(
      activeModelId: spec.id,
      storage: storage,
      catalog: [spec],
      resourceProfile: profile,
      ggufInspector: (_) async => const GgufInfo(valid: true),
    );
    await engineController.loadActiveModel();
    expect(engineController.isLoaded, isTrue);

    final channel = const MethodChannel('ir.infinit/memory');
    final lifecycle = ModelMemoryLifecycle(
      controller: engineController,
      profile: profile,
      channel: channel,
      attachObserver: false,
    );
    addTearDown(lifecycle.dispose);

    final messenger = TestDefaultBinaryMessengerBinding
        .instance
        .defaultBinaryMessenger;
    await messenger.handlePlatformMessage(
      channel.name,
      const StandardMethodCodec().encodeMethodCall(
        const MethodCall('onTrimMemory', 25),
      ),
      (_) {},
    );
    await _waitFor(() => !engineController.isLoaded);
    expect(lifecycle.lastTrimLevel, 25);
    expect(lifecycle.lastReason, 'trim_memory:25');
  });
}
