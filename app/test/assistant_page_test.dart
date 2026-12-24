import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/storage/assistant_database.dart';
import 'package:infinit/src/features/assistant/storage/message_store.dart';
import 'package:infinit/src/features/assistant/storage/session_store.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/pages/assistant_page.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/features/assistant/widgets/global_assistant_host.dart';
import 'package:infinit/src/features/settings/pages/settings_page.dart';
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


void _seedRestoredHistory(Directory directory) {
  directory.createSync(recursive: true);
  final db = AssistantDatabase.open(directory: directory);
  try {
    SessionStore(db).create(
      id: 'restored-session',
      title: 'Restored conversation',
    );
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
        'core_card': {
          'verified': true,
          'result': '3',
        },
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
            find.textContaining('Earlier verified answer').evaluate().isNotEmpty,
      );
      expect(find.text('No math model installed'), findsOneWidget);
      expect(
        find.text('Offline core + docs stay active without a model.'),
        findsOneWidget,
      );
      expect(find.textContaining('Earlier question about x = 3'), findsOneWidget);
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
            find
                .byKey(const ValueKey('assistant-send'))
                .evaluate()
                .isNotEmpty,
        tries: 400,
      );

      expect(find.textContaining('solve 2*x+3=9'), findsOneWidget);
      expect(
        find.byKey(const ValueKey('assistant-warning-model_unavailable')),
        findsOneWidget,
      );
      expect(find.byKey(const ValueKey('assistant-status-partial')), findsOneWidget);
      expect(find.byKey(const ValueKey('assistant-send')), findsOneWidget);
      expect(engine.loadCount, 0);
      expect(engine.generateCalls, isEmpty);
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 100)),
      );
      await tester.pump();
    },
  );

  testWidgets(
    'restores history and sends without loading an available model',
    (tester) async {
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
            find.byKey(const ValueKey('assistant-load-card')).evaluate().isNotEmpty &&
            find.textContaining('Earlier verified answer').evaluate().isNotEmpty,
      );
      expect(find.text('Fixture UI'), findsOneWidget);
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
            find
                .byKey(const ValueKey('assistant-send'))
                .evaluate()
                .isNotEmpty,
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
        () => find.textContaining('The seeded explanation.').evaluate().isNotEmpty,
        tries: 200,
      );

      final prompt = engine.generateCalls.last['prompt'] as String;
      expect(prompt, contains('Explain the exact solution below'));
      expect(prompt, contains('2+2'));
      expect(prompt, contains('Combine the two numbers'));
      expect(prompt, contains('Exact result: 4'));
      expect(engine.generateCalls.last['grammar'], isNull);
      expect(
        find.textContaining('The seeded explanation.'),
        findsOneWidget,
      );
      expect(find.byKey(const ValueKey('assistant-core-card')), findsNothing);
      await _pumpUntil(
        tester,
        () => find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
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
        () => find.byKey(const ValueKey('assistant-send')).evaluate().isNotEmpty,
        tries: 200,
      );
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 100)),
      );
      await tester.pump();
    },
  );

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
    expect(find.text('Fixture UI'), findsOneWidget);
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

  testWidgets('settings exposes the math reasoning models controls', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: SettingsPage(
              settings: settings,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('Math reasoning models'), findsWidgets);
    expect(find.text('Worker threads'), findsOneWidget);
    expect(find.text('Context window'), findsOneWidget);
    expect(find.text('Manage models'), findsOneWidget);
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

    expect(find.text('No math model installed'), findsOneWidget);
    expect(find.text('Open model manager'), findsWidgets);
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
