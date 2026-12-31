import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/assistant_engine_controller.dart';
import 'package:infinit/src/features/assistant/storage/assistant_database.dart';
import 'package:infinit/src/features/assistant/storage/message_store.dart';
import 'package:infinit/src/features/assistant/storage/session_store.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/pages/assistant_page.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/features/assistant/widgets/global_assistant_host.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<void> _pumpUntil(
  WidgetTester tester,
  bool Function() condition, {
  int tries = 80,
}) async {
  for (var i = 0; i < tries; i++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 20)),
    );
    await tester.pump();
    if (condition()) return;
  }
}

class _TrackingAssistantController extends AssistantEngineController {
  int resolveCalls = 0;

  @override
  Future<void> resolveSelection() async {
    resolveCalls++;
  }
}

/// Holds its first stream open until the test releases it so a chat turn stays
/// busy while the page widget is updated with a new seed.
class _GatedLlmEngine extends MockLlmEngine {
  final releaseFirst = Completer<void>();
  int _streams = 0;

  @override
  Stream<String> generate({
    required String promptDelta,
    String? grammarGbnf,
    List<String> stopSequences = const [],
  }) async* {
    generateCalls.add({
      'prompt': promptDelta,
      'grammar': grammarGbnf,
      'stops': List<String>.of(stopSequences),
    });
    final index = _streams++;
    if (index == 0) await releaseFirst.future;
    if (cancelRequested) return;
    yield 'Answer ${index + 1}.';
  }
}

void _seedRestoredHistory(Directory directory) {
  directory.createSync(recursive: true);
  final db = AssistantDatabase.open(directory: directory);
  try {
    SessionStore(db)
        .create(id: 'restored-session', title: 'Restored conversation');
    final messages = MessageStore(db);
    messages.add(
      id: 'restored-user',
      sessionId: 'restored-session',
      role: 'user',
      content: 'Earlier question about x = 3',
    );
    messages.add(
      id: 'restored-assistant',
      sessionId: 'restored-session',
      role: 'assistant',
      content: 'Earlier verified answer',
      metadata: const {
        'status': 'SUCCESS',
        'core_card': {'verified': true, 'result': '3'},
      },
    );
  } finally {
    db.close();
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  late Directory temp;
  late ModelStorage storage;
  late ModelSpec spec;

  setUp(() async {
    temp = await Directory.systemTemp.createTemp('infinit-assistant-ui-');
    storage = ModelStorage(Directory('${temp.path}/models'));
    spec = ModelSpec(
      id: 'fixture-ui',
      name: 'Fixture UI',
      url: 'http://example.invalid/fixture.gguf',
      sha256: 'abc',
      sizeBytes: 4,
      minRamMb: 512,
      contextLength: 4096,
      quantization: 'Q4',
    );
  });

  tearDown(() async {
    if (await temp.exists()) await temp.delete(recursive: true);
  });

  testWidgets(
    'restores history and sends a partial turn without a model installed',
    (tester) async {
      final stateDir = Directory('${temp.path}/state');
      _seedRestoredHistory(stateDir);
      final engine = MockLlmEngine();

      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: SingleChildScrollView(
              child: AssistantPage(
                l10n: const L10n(Locale('en')),
                catalog: const [],
                storage: storage,
                engine: engine,
                stateDirectory: stateDir,
                knowledgeRetrieverLoader: () async => null,
              ),
            ),
          ),
        ),
      );
      await _pumpUntil(
        tester,
        () =>
            find
                .byKey(const ValueKey('assistant-unloaded-banner'))
                .evaluate()
                .isNotEmpty &&
            find
                .textContaining('Earlier verified answer')
                .evaluate()
                .isNotEmpty,
      );
      expect(find.text('No math model installed'), findsOneWidget);
      expect(
        find.text('Offline core + docs stay active without a model.'),
        findsOneWidget,
      );
      expect(
        find.textContaining('Earlier question about x = 3'),
        findsOneWidget,
      );
      expect(find.textContaining('Earlier verified answer'), findsOneWidget);
      expect(find.byKey(const ValueKey('assistant-core-card')), findsOneWidget);
      expect(find.byKey(const ValueKey('assistant-input')), findsOneWidget);

      await tester.ensureVisible(find.byKey(const ValueKey('assistant-input')));
      await tester.pumpAndSettle();
      await tester.enterText(
        find.byKey(const ValueKey('assistant-input')),
        'solve 2*x+3=9',
      );
      await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('assistant-send')));
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pump();
      await _pumpUntil(
        tester,
        () =>
            find
                .byKey(const ValueKey('assistant-status-partial'))
                .evaluate()
                .isNotEmpty &&
            find
                .byKey(const ValueKey('assistant-warning-model_unavailable'))
                .evaluate()
                .isNotEmpty &&
            find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
        tries: 400,
      );

      expect(find.textContaining('solve 2*x+3=9'), findsOneWidget);
      expect(
        find.byKey(const ValueKey('assistant-warning-model_unavailable')),
        findsOneWidget,
      );
      expect(
        find.byKey(const ValueKey('assistant-status-partial')),
        findsOneWidget,
      );
      expect(find.byKey(const ValueKey('assistant-send')), findsOneWidget);
      expect(engine.loadCount, 0);
      expect(engine.generateCalls, isEmpty);
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 100)),
      );
      await tester.pump();
    },
  );

  testWidgets('restores history and sends without loading an available model', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final stateDir = Directory('${temp.path}/state');
    _seedRestoredHistory(stateDir);
    final engine = MockLlmEngine(
      responder: (_, _, _) => const ['The model must not run.'],
    );

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: [spec],
              storage: storage,
              engine: engine,
              activeModelId: spec.id,
              stateDirectory: stateDir,
              knowledgeRetrieverLoader: () async => null,
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () =>
          find
              .byKey(const ValueKey('assistant-load-card'))
              .evaluate()
              .isNotEmpty &&
          find.textContaining('Earlier verified answer').evaluate().isNotEmpty,
    );
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-load-card')),
        matching: find.text('Fixture UI'),
      ),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-model-picker')),
        matching: find.text('Fixture UI'),
      ),
      findsOneWidget,
    );
    expect(find.textContaining('512 MB'), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-load-model')), findsOneWidget);
    expect(
      find.text('Offline core + docs stay active without a model.'),
      findsOneWidget,
    );
    expect(find.textContaining('Earlier verified answer'), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-input')), findsOneWidget);
    expect(engine.loadCount, 0);

    await tester.ensureVisible(find.byKey(const ValueKey('assistant-input')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const ValueKey('assistant-input')),
      'solve 2*x+3=9',
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('assistant-send')));
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pump();
    await _pumpUntil(
      tester,
      () =>
          find
              .byKey(const ValueKey('assistant-status-partial'))
              .evaluate()
              .isNotEmpty &&
          find
              .byKey(const ValueKey('assistant-warning-model_unavailable'))
              .evaluate()
              .isNotEmpty &&
          find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
      tries: 400,
    );

    expect(find.textContaining('solve 2*x+3=9'), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-load-card')), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-send')), findsOneWidget);
    expect(engine.loadCount, 0);
    expect(engine.generateCalls, isEmpty);
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
  });

  testWidgets(
    '360x800 keeps the assistant composer pinned above the keyboard',
    (tester) async {
      tester.view.physicalSize = const Size(360, 800);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final stateDir = Directory('${temp.path}/state');

      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Builder(
            builder: (context) => MediaQuery(
              data: MediaQuery.of(context).copyWith(
                size: const Size(360, 800),
                viewInsets: const EdgeInsets.only(bottom: 240),
              ),
              child: Scaffold(
                body: AssistantPage(
                  l10n: const L10n(Locale('en')),
                  catalog: const [],
                  storage: storage,
                  engine: MockLlmEngine(),
                  stateDirectory: stateDir,
                  knowledgeRetrieverLoader: () async => null,
                ),
              ),
            ),
          ),
        ),
      );
      await _pumpUntil(
        tester,
        () =>
            find.byKey(const ValueKey('assistant-input')).evaluate().isNotEmpty,
      );

      final list = find.byKey(const ValueKey('assistant-message-list'));
      final input = find.byKey(const ValueKey('assistant-input'));
      expect(list, findsOneWidget);
      expect(input, findsOneWidget);
      expect(tester.takeException(), isNull);

      final listRect = tester.getRect(list);
      final inputRect = tester.getRect(input);
      expect(inputRect.top, greaterThanOrEqualTo(listRect.bottom));
      expect(inputRect.bottom, lessThanOrEqualTo(800 - 240));
      expect(
        find.ancestor(of: input, matching: list),
        findsNothing,
        reason: 'composer must be outside the scrollable message list',
      );

      await tester.drag(list, const Offset(0, -200));
      await tester.pumpAndSettle();
      expect(tester.getRect(input), inputRect);
      expect(tester.takeException(), isNull);
    },
  );

  testWidgets('shows a model CTA that opens the model manager', (tester) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: const [],
              storage: storage,
              engine: MockLlmEngine(),
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find.text('No math model installed').evaluate().isNotEmpty,
    );
    expect(find.text('No math model installed'), findsOneWidget);
    expect(
      find.text(
        'Download a local model to use the math reasoning assistant offline.',
      ),
      findsOneWidget,
    );

    await tester.tap(find.text('Open model manager'));
    await tester.pumpAndSettle();
    expect(find.byType(ModelManagerPage), findsOneWidget);
  });

  testWidgets(
    'runs a seeded explain turn through the deterministic orchestrator',
    (tester) async {
      storage.root.createSync(recursive: true);
      storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
      final engine = MockLlmEngine(
        responder: (_, _, _) => const ['The seeded explanation.'],
      );

      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: SingleChildScrollView(
              child: AssistantPage(
                l10n: const L10n(Locale('en')),
                catalog: [spec],
                storage: storage,
                engine: engine,
                activeModelId: spec.id,
                knowledgeRetrieverLoader: () async => null,
                seed: const AssistantSeed(
                  problem: '2+2',
                  steps: ['Combine the two numbers'],
                  result: '4',
                  workbench: 'calc',
                ),
              ),
            ),
          ),
        ),
      );

      await _pumpUntil(
        tester,
        () => find
            .byKey(const ValueKey('assistant-load-model'))
            .evaluate()
            .isNotEmpty,
      );
      expect(engine.loadCount, 0);
      await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
      await tester.pump();

      await _pumpUntil(
        tester,
        () => find
            .textContaining('The seeded explanation.')
            .evaluate()
            .isNotEmpty,
        tries: 200,
      );

      final prompt = engine.generateCalls.last['prompt'] as String;
      expect(prompt, contains('Explain the exact solution below'));
      expect(prompt, contains('2+2'));
      expect(prompt, contains('Combine the two numbers'));
      expect(prompt, contains('Exact result: 4'));
      expect(engine.generateCalls.last['grammar'], isNull);
      expect(find.textContaining('The seeded explanation.'), findsOneWidget);
      expect(find.byKey(const ValueKey('assistant-core-card')), findsNothing);
      await _pumpUntil(
        tester,
        () =>
            find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
        tries: 200,
      );

      // The composer accepts a follow-up turn on the same session.
      await tester.ensureVisible(find.byKey(const ValueKey('assistant-input')));
      await tester.pumpAndSettle();
      await tester.enterText(
        find.byKey(const ValueKey('assistant-input')),
        'What is 2+2?',
      );
      await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('assistant-send')));
      await _pumpUntil(
        tester,
        () => engine.generateCalls.length >= 2,
        tries: 200,
      );
      expect(engine.generateCalls.length, greaterThanOrEqualTo(2));
      expect(engine.resetCount, greaterThanOrEqualTo(2));
      await _pumpUntil(
        tester,
        () =>
            find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
        tries: 200,
      );
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 100)),
      );
      await tester.pump();
    },
  );

  testWidgets('sends a seed that arrives while a chat turn is busy', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = _GatedLlmEngine();

    Widget build({AssistantSeed? seed}) => MaterialApp(
      theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
      home: Scaffold(
        body: SingleChildScrollView(
          child: AssistantPage(
            l10n: const L10n(Locale('en')),
            catalog: [spec],
            storage: storage,
            engine: engine,
            activeModelId: spec.id,
            knowledgeRetrieverLoader: () async => null,
            seed: seed,
          ),
        ),
      ),
    );

    await tester.pumpWidget(build());
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await tester.pump();
    await _pumpUntil(
      tester,
      () => find.byKey(const ValueKey('assistant-input')).evaluate().isNotEmpty,
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-input')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const ValueKey('assistant-input')),
      'Explain this step',
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('assistant-send')));
    await _pumpUntil(tester, () => engine.generateCalls.isNotEmpty, tries: 200);
    expect(engine.generateCalls, hasLength(1));

    await tester.pumpWidget(
      build(
        seed: const AssistantSeed(
          problem: '2+2',
          steps: ['Combine the two numbers'],
          result: '4',
          workbench: 'calc',
        ),
      ),
    );
    await tester.pump();
    expect(engine.generateCalls, hasLength(1));

    engine.releaseFirst.complete();
    await _pumpUntil(
      tester,
      () => engine.generateCalls.length >= 2,
      tries: 300,
    );
    expect(engine.generateCalls, hasLength(2));
    expect(engine.generateCalls.last['prompt'] as String, contains('2+2'));
    await _pumpUntil(
      tester,
      () =>
          find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
      tries: 300,
    );
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
  });

  testWidgets('sends a new seed when the controller is replaced with it', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final firstEngine = MockLlmEngine(
      responder: (_, _, _) => const ['First answer.'],
    );
    final secondEngine = MockLlmEngine(
      responder: (_, _, _) => const ['Second answer.'],
    );
    final firstController = AssistantEngineController(
      engine: firstEngine,
      storage: storage,
      catalog: [spec],
    );
    final secondController = AssistantEngineController(
      engine: secondEngine,
      storage: storage,
      catalog: [spec],
    );
    addTearDown(firstController.dispose);
    addTearDown(secondController.dispose);

    Widget build({
      required AssistantEngineController controller,
      required AssistantSeed seed,
    }) => MaterialApp(
      theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
      home: Scaffold(
        body: SingleChildScrollView(
          child: AssistantPage(
            l10n: const L10n(Locale('en')),
            controller: controller,
            catalog: [spec],
            storage: storage,
            activeModelId: spec.id,
            knowledgeRetrieverLoader: () async => null,
            seed: seed,
          ),
        ),
      ),
    );

    await tester.pumpWidget(
      build(
        controller: firstController,
        seed: const AssistantSeed(problem: 'first-problem', result: '1'),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await tester.pump();
    await _pumpUntil(
      tester,
      () => firstEngine.generateCalls.isNotEmpty,
      tries: 300,
    );
    expect(firstEngine.generateCalls.first['prompt'] as String, contains('first-problem'));
    await _pumpUntil(
      tester,
      () =>
          find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
      tries: 300,
    );
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pump();

    await tester.pumpWidget(
      build(
        controller: secondController,
        seed: const AssistantSeed(problem: 'second-problem', result: '2'),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await tester.pump();
    await _pumpUntil(
      tester,
      () => secondEngine.generateCalls.isNotEmpty,
      tries: 300,
    );
    expect(
      secondEngine.generateCalls.first['prompt'] as String,
      contains('second-problem'),
    );
    await _pumpUntil(
      tester,
      () =>
          find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
      tries: 300,
    );
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
  });

  testWidgets('sends the current page context with a question', (tester) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = MockLlmEngine(responder: (_, _, _) => const ['Explained.']);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: [spec],
              storage: storage,
              engine: engine,
              activeModelId: spec.id,
              knowledgeRetrieverLoader: () async => null,
              contextProvider: () => const {
                'title': 'Derivatives',
                'page_id': 4,
              },
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await tester.pump();
    await _pumpUntil(
      tester,
      () => find.byKey(const ValueKey('assistant-input')).evaluate().isNotEmpty,
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-input')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const ValueKey('assistant-input')),
      'Explain why this step works',
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('assistant-send')));
    await _pumpUntil(tester, () => engine.generateCalls.isNotEmpty, tries: 300);
    expect(engine.generateCalls, isNotEmpty);
    final prompt = engine.generateCalls.last['prompt'] as String;
    expect(prompt, contains('[workbench_context]'));
    expect(prompt, contains('"title": "Derivatives"'));
    expect(prompt, contains('"page_id": 4'));
  });

  testWidgets('global host opens the assistant from any page with context', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = MockLlmEngine(responder: (_, _, _) => const ['Here.']);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            l10n: const L10n(Locale('en')),
            contextProvider: () => const {'title': 'Derivatives', 'page_id': 4},
            storage: storage,
            catalog: [spec],
            engine: engine,
            activeModelId: spec.id,
            knowledgeRetrieverLoader: () async => null,
            child: const Center(child: Text('Some page')),
          ),
        ),
      ),
    );
    expect(find.text('Some page'), findsOneWidget);
    await tester.tap(find.byKey(const ValueKey('global-assistant-fab')));
    await tester.pump();
    expect(
      find.byKey(const ValueKey('global-assistant-panel')),
      findsOneWidget,
    );
    expect(find.text('From: Derivatives'), findsOneWidget);

    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await tester.pump();
    await _pumpUntil(
      tester,
      () => find.byKey(const ValueKey('assistant-input')).evaluate().isNotEmpty,
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-input')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const ValueKey('assistant-input')),
      'Explain this step',
    );
    await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('assistant-send')));
    await _pumpUntil(tester, () => engine.generateCalls.isNotEmpty, tries: 300);
    expect(engine.generateCalls, isNotEmpty);
    final prompt = engine.generateCalls.last['prompt'] as String;
    expect(prompt, contains('"title": "Derivatives"'));
    expect(prompt, contains('"page_id": 4'));
  });

  testWidgets(
    'assistant opens as a modal side sheet below 1280 dp without squeezing',
    (tester) async {
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final controller = _TrackingAssistantController();
      addTearDown(controller.dispose);
      final engine = MockLlmEngine();

      Widget build(double width) => MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            key: ValueKey('host-$width'),
            l10n: const L10n(Locale('en')),
            controller: controller,
            contextProvider: () => const {'title': 'Derivatives'},
            storage: storage,
            catalog: [spec],
            engine: engine,
            activeModelId: spec.id,
            knowledgeRetrieverLoader: () async => null,
            child: Builder(
              builder: (context) {
                final host = AssistantHostScope.maybeOf(context)!;
                return LayoutBuilder(
                  builder: (context, constraints) => Column(
                    children: [
                      Text(
                        '${constraints.maxWidth.round()}',
                        key: const ValueKey('workspace-width'),
                      ),
                      TextButton(
                        key: const ValueKey('test-open-assistant'),
                        onPressed: host.onToggle,
                        child: const Text('Open assistant'),
                      ),
                    ],
                  ),
                );
              },
            ),
          ),
        ),
      );

      for (final width in const [1024.0, 1279.0]) {
        tester.view.physicalSize = Size(width, 800);
        await tester.pumpWidget(build(width));
        await tester.pump();
        expect(
          tester
              .widget<Text>(find.byKey(const ValueKey('workspace-width')))
              .data,
          '${width.round()}',
          reason: '$width',
        );
        expect(
          find.byKey(const ValueKey('global-assistant-barrier')),
          findsNothing,
          reason: '$width',
        );

        await tester.tap(find.byKey(const ValueKey('test-open-assistant')));
        await tester.pump();

        expect(
          find.byKey(const ValueKey('global-assistant-panel')),
          findsOneWidget,
          reason: '$width',
        );
        expect(
          find.byKey(const ValueKey('global-assistant-barrier')),
          findsOneWidget,
          reason: '$width',
        );
        expect(
          find.byKey(const ValueKey('global-assistant-close')),
          findsOneWidget,
          reason: '$width',
        );
        expect(
          find.byKey(const ValueKey('assistant-panel-toggle')),
          findsNothing,
          reason: '$width',
        );
        expect(
          tester
              .widget<Text>(find.byKey(const ValueKey('workspace-width')))
              .data,
          '${width.round()}',
          reason: '$width',
        );
        expect(
          tester
              .getSize(find.byKey(const ValueKey('global-assistant-panel')))
              .width,
          lessThanOrEqualTo(480),
          reason: '$width',
        );

        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pump();
      }
    },
  );

  testWidgets('assistant docks beside the workspace from 1280 dp', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1280, 800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final controller = _TrackingAssistantController();
    addTearDown(controller.dispose);
    final engine = MockLlmEngine();

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            l10n: const L10n(Locale('en')),
            controller: controller,
            contextProvider: () => const {'title': 'Derivatives'},
            storage: storage,
            catalog: [spec],
            engine: engine,
            activeModelId: spec.id,
            knowledgeRetrieverLoader: () async => null,
            child: Builder(
              builder: (context) {
                final host = AssistantHostScope.maybeOf(context)!;
                return LayoutBuilder(
                  builder: (context, constraints) => Column(
                    children: [
                      Text(
                        '${constraints.maxWidth.round()}',
                        key: const ValueKey('workspace-width'),
                      ),
                      TextButton(
                        key: const ValueKey('test-open-assistant'),
                        onPressed: host.onToggle,
                        child: const Text('Open assistant'),
                      ),
                    ],
                  ),
                );
              },
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(
      tester.widget<Text>(find.byKey(const ValueKey('workspace-width'))).data,
      '1280',
    );
    await tester.tap(find.byKey(const ValueKey('test-open-assistant')));
    await tester.pump();

    expect(
      find.byKey(const ValueKey('global-assistant-panel')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('global-assistant-barrier')),
      findsNothing,
    );
    expect(
      find.byKey(const ValueKey('assistant-panel-toggle')),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('global-assistant-close')), findsNothing);
    expect(
      tester
          .getSize(find.byKey(const ValueKey('global-assistant-panel')))
          .width,
      closeTo(400, 0.5),
    );
    expect(
      tester.widget<Text>(find.byKey(const ValueKey('workspace-width'))).data,
      '879',
    );
  });

  testWidgets('result view offers explain with assistant when scoped', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': true,
      'mode': 'topic',
      'type_id': 'growth',
      'solution': {'plain': 'e^x', 'latex': 'e^x'},
      'steps': [
        {
          'title': 'Recognize the pattern',
          'note': '',
          'math': {'plain': 'y = e^x'},
        },
      ],
    });
    AssistantExplainRequest? captured;

    await tester.pumpWidget(
      MaterialApp(
        theme: ThemeData(extensions: const [OdeColors.light]),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantActionsScope(
              onExplain: (request) => captured = request,
              child: ResultView(
                result: result,
                l10n: const L10n(Locale('en')),
                problem: 'dy/dx = y',
              ),
            ),
          ),
        ),
      ),
    );

    final button = find.text('Explain with Assistant');
    expect(button, findsOneWidget);
    await tester.tap(button);
    await tester.pump();

    expect(captured, isNotNull);
    expect(captured!.problem, 'dy/dx = y');
    expect(captured!.result, 'e^x');
    expect(captured!.steps, ['Recognize the pattern — y = e^x']);
    expect(captured!.workbench, 'topic');
  });

  testWidgets('result view publishes the visible result to the page reader', (
    tester,
  ) async {
    final reading = AssistantPageReading();
    final result = SolveResult.fromJson({
      'ok': true,
      'mode': 'topic',
      'type_id': 'growth',
      'solution': {'plain': 'e^x', 'latex': 'e^x'},
      'steps': [
        {
          'title': 'Recognize the pattern',
          'note': '',
          'math': {'plain': 'y = e^x'},
        },
      ],
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: ThemeData(extensions: const [OdeColors.light]),
        home: AssistantPageReadingScope(
          reading: reading,
          child: Scaffold(
            body: SingleChildScrollView(
              child: ResultView(
                result: result,
                l10n: const L10n(Locale('en')),
                problem: 'dy/dx = y',
                problemFields: const {'workbench': 'topic'},
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final visible = reading.snapshot;
    expect(visible['problem'], 'dy/dx = y');
    expect(visible['answer'], 'e^x');
    expect(visible['workbench'], 'topic');
    expect(visible['type_id'], 'growth');
    expect(visible['steps'], ['Recognize the pattern — y = e^x']);
    expect(visible['fields'], {'workbench': 'topic'});

    reading.clearResult();
    expect(reading.snapshot, isEmpty);
  });

  testWidgets('does not auto-load on mount and loads only on request', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = MockLlmEngine(responder: (_, _, _) => const ['Hello.']);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: [spec],
              storage: storage,
              engine: engine,
              activeModelId: spec.id,
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.pump(const Duration(milliseconds: 100));

    expect(engine.loadCount, 0);
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-load-card')),
        matching: find.text('Fixture UI'),
      ),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-model-picker')),
        matching: find.text('Fixture UI'),
      ),
      findsOneWidget,
    );
    expect(find.textContaining('512 MB'), findsOneWidget);
    expect(find.text('Load Model'), findsOneWidget);

    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await _pumpUntil(tester, () => engine.loadCount == 1);
    await _pumpUntil(
      tester,
      () => find.byKey(const ValueKey('assistant-input')).evaluate().isNotEmpty,
    );
    expect(find.byKey(const ValueKey('assistant-input')), findsOneWidget);
    expect(find.text('Unload / Free RAM'), findsOneWidget);

    await tester.tap(find.byKey(const ValueKey('assistant-unload')));
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    expect(engine.unloadCount, 1);
    expect(find.text('Load Model'), findsOneWidget);
  });

  testWidgets('disabled host is hidden and never constructs the panel', (
    tester,
  ) async {
    final engine = MockLlmEngine();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            l10n: const L10n(Locale('en')),
            enabled: false,
            floatingButton: false,
            storage: storage,
            catalog: [spec],
            engine: engine,
            activeModelId: spec.id,
            contextProvider: () => const {'title': 'Home', 'page_id': 0},
            child: const Center(child: Text('Child page')),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.text('Child page'), findsOneWidget);
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);
    expect(find.byKey(const ValueKey('global-assistant-panel')), findsNothing);
    expect(engine.loadCount, 0);
    expect(engine.generateCalls, isEmpty);
  });

  testWidgets('disabled host stays unbound until the assistant is enabled', (
    tester,
  ) async {
    final controller = _TrackingAssistantController();
    addTearDown(controller.dispose);

    Widget build(bool enabled) => MaterialApp(
      theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
      home: Scaffold(
        body: GlobalAssistantHost(
          l10n: const L10n(Locale('en')),
          enabled: enabled,
          controller: controller,
          contextProvider: () => const {},
          child: const Center(child: Text('Child page')),
        ),
      ),
    );

    await tester.pumpWidget(build(false));
    await tester.pump();
    expect(controller.resolveCalls, 0);
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);

    await tester.pumpWidget(build(true));
    await tester.pump();
    expect(controller.resolveCalls, 1);
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsOneWidget);

    await tester.pumpWidget(build(false));
    await tester.pump();
    expect(controller.resolveCalls, 1);
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);

    await tester.pumpWidget(build(true));
    await tester.pump();
    expect(controller.resolveCalls, 2);
  });

  testWidgets(
    'hiding the floating button keeps the header entry point usable',
    (tester) async {
      final controller = _TrackingAssistantController();
      addTearDown(controller.dispose);

      Widget build({required bool floatingButton}) => MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            l10n: const L10n(Locale('en')),
            controller: controller,
            storage: storage,
            catalog: [spec],
            floatingButton: floatingButton,
            contextProvider: () => const {},
            child: Builder(
              builder: (context) {
                final host = AssistantHostScope.maybeOf(context)!;
                return Column(
                  children: [
                    Text(
                      'host-enabled:${host.enabled}',
                      key: const ValueKey('host-enabled'),
                    ),
                    TextButton(
                      key: const ValueKey('test-open-assistant'),
                      onPressed: host.onToggle,
                      child: const Text('Open assistant'),
                    ),
                  ],
                );
              },
            ),
          ),
        ),
      );

      await tester.pumpWidget(build(floatingButton: true));
      await tester.pump();
      await tester.tap(find.byKey(const ValueKey('global-assistant-fab')));
      await tester.pumpAndSettle();
      expect(
        find.byKey(
          const ValueKey('global-assistant-panel'),
          skipOffstage: false,
        ),
        findsOneWidget,
      );

      await tester.tap(find.byKey(const ValueKey('global-assistant-close')));
      await tester.pumpAndSettle();

      await tester.pumpWidget(build(floatingButton: false));
      await tester.pump();
      expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);
      expect(find.text('host-enabled:true'), findsOneWidget);

      await tester.tap(find.byKey(const ValueKey('test-open-assistant')));
      await tester.pump();
      expect(
        find.byKey(const ValueKey('global-assistant-panel')),
        findsOneWidget,
      );
    },
  );

  testWidgets(
    'floating assistant trigger is compact and steps aside when busy',
    (tester) async {
      tester.view.physicalSize = const Size(390, 844);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final controller = _TrackingAssistantController();
      addTearDown(controller.dispose);

      addTearDown(tester.view.resetViewInsets);

      Widget build({bool hidden = false, Widget? child}) => MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            l10n: const L10n(Locale('en')),
            controller: controller,
            storage: storage,
            catalog: [spec],
            contextProvider: () => const {'title': 'Home'},
            hideFloatingButton: hidden,
            child: child ?? const Center(child: Text('Child page')),
          ),
        ),
      );

      await tester.pumpWidget(build());
      await tester.pump();
      final fab = find.byKey(const ValueKey('global-assistant-fab'));
      expect(fab, findsOneWidget);
      // A full 48 dp tap target wraps a smaller 42 dp visual circle.
      expect(tester.getSize(fab).width, 48);
      expect(tester.getSize(fab).height, 48);
      expect(find.byType(FloatingActionButton), findsNothing);

      await tester.pumpWidget(build(hidden: true));
      await tester.pump();
      expect(fab, findsNothing);

      await tester.pumpWidget(build());
      await tester.pump();
      tester.view.viewInsets = const FakeViewPadding(bottom: 300);
      await tester.pump();
      expect(fab, findsNothing);
      tester.view.resetViewInsets();
      await tester.pump();
      expect(fab, findsOneWidget);

      await tester.pumpWidget(
        build(
          child: ListView(
            key: const ValueKey('fab-scroll'),
            children: const [
              SizedBox(height: 400),
              SizedBox(height: 1600, child: Text('Long page')),
            ],
          ),
        ),
      );
      await tester.pump();
      expect(fab, findsOneWidget);
      await tester.drag(
        find.byKey(const ValueKey('fab-scroll')),
        const Offset(0, -300),
      );
      await tester.pump();
      expect(fab, findsNothing);
      await tester.pump(const Duration(milliseconds: 700));
      expect(fab, findsOneWidget);
    },
  );

  testWidgets('floating button can be disabled while assistant is enabled', (
    tester,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: GlobalAssistantHost(
            l10n: const L10n(Locale('en')),
            enabled: true,
            floatingButton: false,
            contextProvider: () => const {},
            child: const Center(child: Text('Child page')),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);
  });

  testWidgets('disabled assistant shows a banner and enables in one tap', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2200);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    await settings.setAssistantEnabled(false);
    expect(settings.assistantEnabled, isFalse);
    await tester.pumpWidget(
      SettingsScope(
        settings: settings,
        child: MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: SingleChildScrollView(
              child: AssistantPage(
                l10n: const L10n(Locale('en')),
                catalog: const [],
                storage: storage,
                engine: MockLlmEngine(),
              ),
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-disabled-banner'))
          .evaluate()
          .isNotEmpty,
    );

    expect(
      find.byKey(const ValueKey('assistant-disabled-banner')),
      findsOneWidget,
    );
    expect(find.text('Assistant is off'), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-enable')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-model-settings')),
      findsOneWidget,
    );

    await tester.ensureVisible(find.byKey(const ValueKey('assistant-enable')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('assistant-enable')));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 100));

    expect(settings.assistantEnabled, isTrue);
    expect(
      find.byKey(const ValueKey('assistant-disabled-banner')),
      findsNothing,
    );
    expect(
      find.byKey(const ValueKey('assistant-model-settings')),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('assistant-send')), findsOneWidget);
  });

  testWidgets('assistant model settings sheet exposes model controls', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    await tester.pumpWidget(
      SettingsScope(
        settings: settings,
        child: MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: const [],
              storage: storage,
              engine: MockLlmEngine(),
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-model-settings'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-model-settings')));
    await tester.pumpAndSettle();

    expect(
      find.byKey(const ValueKey('assistant-model-settings-sheet')),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-model-settings-sheet')),
        matching: find.text('Model settings'),
      ),
      findsOneWidget,
    );
    expect(find.text('Enable assistant'), findsOneWidget);
    expect(find.text('Floating button'), findsOneWidget);
    expect(find.text('Manage models'), findsOneWidget);

    await tester.tap(find.text('Advanced'));
    await tester.pumpAndSettle();
    expect(find.text('Worker threads'), findsOneWidget);
    expect(find.text('Context window'), findsOneWidget);
    expect(find.byKey(const ValueKey('settings-hf-host')), findsOneWidget);
    expect(find.byKey(const ValueKey('settings-hf-token')), findsOneWidget);
  });

  testWidgets('command palette reaches the assistant without a model', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 1800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    await tester.pumpWidget(
      InfinitApp(settings: settings, assistantStorage: storage),
    );
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.search_rounded).first);
    await tester.pumpAndSettle();
    final field = find.descendant(
      of: find.byType(Dialog),
      matching: find.byType(TextField),
    );
    await tester.enterText(field, 'Assistant');
    await tester.pumpAndSettle();
    await tester.tap(
      find
          .descendant(of: find.byType(Dialog), matching: find.text('Assistant'))
          .last,
    );
    await tester.pumpAndSettle();
    await _pumpUntil(
      tester,
      () => find.text('No math model installed').evaluate().isNotEmpty,
    );

    expect(find.text('No math model installed'), findsOneWidget);
    expect(find.text('Open model manager'), findsWidgets);
  });

  testWidgets('composer model picker selects, loads and unloads installed models', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final second = ModelSpec(
      id: 'fixture-second',
      name: 'Second UI',
      url: 'http://example.invalid/second.gguf',
      sha256: 'def',
      sizeBytes: 4,
      minRamMb: 512,
      contextLength: 4096,
      quantization: 'Q4',
    );
    storage.modelFile(second.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = MockLlmEngine();
    final selected = <String?>[];

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: [spec, second],
              storage: storage,
              engine: engine,
              activeModelId: spec.id,
              onActiveModelChanged: (id) async => selected.add(id),
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-model-picker'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.pump(const Duration(milliseconds: 50));

    await tester.ensureVisible(
      find.byKey(const ValueKey('assistant-model-picker')),
    );
    await tester.tap(find.byKey(const ValueKey('assistant-model-picker')));
    await tester.pumpAndSettle();
    expect(find.text('Model'), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-model-option-fixture-ui')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('assistant-model-option-fixture-second')),
      findsOneWidget,
    );

    await tester.tap(
      find.byKey(const ValueKey('assistant-model-option-fixture-second')),
    );
    await _pumpUntil(tester, () => selected.contains('fixture-second'));
    await tester.pumpAndSettle();
    expect(selected, ['fixture-second']);
    expect(engine.loadCount, 0);
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-model-picker')),
        matching: find.text('Second UI'),
      ),
      findsOneWidget,
    );

    await tester.tap(find.byKey(const ValueKey('assistant-model-picker')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('assistant-picker-load')));
    await _pumpUntil(tester, () => engine.loadCount == 1);
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-unload'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.pumpAndSettle();
    expect(engine.loadCount, 1);

    await tester.tap(find.byKey(const ValueKey('assistant-model-picker')));
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('assistant-picker-unload')),
      findsOneWidget,
    );
    await tester.tap(find.byKey(const ValueKey('assistant-picker-unload')));
    await _pumpUntil(tester, () => engine.unloadCount == 1);
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-load-model'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.pumpAndSettle();
    expect(engine.unloadCount, 1);
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pump();
  });

  testWidgets('composer model picker can open the model manager', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AssistantPage(
              l10n: const L10n(Locale('en')),
              catalog: [spec],
              storage: storage,
              engine: MockLlmEngine(),
              activeModelId: spec.id,
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-model-picker'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.ensureVisible(
      find.byKey(const ValueKey('assistant-model-picker')),
    );
    await tester.tap(find.byKey(const ValueKey('assistant-model-picker')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('assistant-picker-manage')));
    await tester.pumpAndSettle();
    expect(find.text('Math reasoning models'), findsWidgets);
  });

  testWidgets('composer model picker wraps the empty-state message', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(320, 640);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    storage.root.createSync(recursive: true);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: AssistantPage(
            l10n: const L10n(Locale('en')),
            catalog: const [],
            storage: storage,
            engine: MockLlmEngine(),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-model-picker'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.ensureVisible(
      find.byKey(const ValueKey('assistant-model-picker')),
    );
    await tester.tap(find.byKey(const ValueKey('assistant-model-picker')));
    await tester.pumpAndSettle();

    final message = find.byKey(
      const ValueKey('assistant-picker-empty-message'),
    );
    expect(message, findsOneWidget);
    final rect = tester.getRect(message);
    expect(rect.left, greaterThanOrEqualTo(0));
    expect(rect.right, lessThanOrEqualTo(320));
    expect(rect.height, greaterThan(28));
    expect(
      find.byKey(const ValueKey('assistant-picker-manage')),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets('composer model picker fits a narrow RTL phone', (tester) async {
    tester.view.physicalSize = const Size(320, 640);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        locale: const Locale('fa'),
        home: Directionality(
          textDirection: TextDirection.rtl,
          child: Scaffold(
            body: AssistantPage(
              l10n: const L10n(Locale('fa')),
              catalog: [spec],
              storage: storage,
              engine: MockLlmEngine(),
              activeModelId: spec.id,
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-model-picker'))
          .evaluate()
          .isNotEmpty,
    );
    await tester.ensureVisible(
      find.byKey(const ValueKey('assistant-model-picker')),
    );
    await tester.tap(find.byKey(const ValueKey('assistant-model-picker')));
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('assistant-model-option-fixture-ui')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('assistant-picker-manage')),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  test('assistant preferences persist across restarts', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();
    await first.setActiveModelId('fixture-ui');
    await first.setLlmThreads(4);
    await first.setLlmMaxCtx(8192);

    final second = AppSettings(persistence: store);
    await second.load();
    expect(second.activeModelId, 'fixture-ui');
    expect(second.llmThreads, 4);
    expect(second.llmMaxCtx, 8192);
  });
}
