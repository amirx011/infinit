import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/pages/assistant_page.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/features/assistant/storage/assistant_database.dart';
import 'package:infinit/src/features/assistant/storage/message_store.dart';
import 'package:infinit/src/features/assistant/storage/session_store.dart';
import 'package:infinit/src/features/assistant/widgets/global_assistant_host.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Future<void> _pumpUntil(
  WidgetTester tester,
  bool Function() condition, {
  int tries = 100,
}) async {
  for (var i = 0; i < tries; i++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 20)),
    );
    await tester.pump();
    if (condition()) return;
  }
}

void _seedHistory(Directory directory) {
  directory.createSync(recursive: true);
  final db = AssistantDatabase.open(directory: directory);
  try {
    SessionStore(db).create(id: 'seed-session', title: 'Seeded conversation');
    final messages = MessageStore(db);
    messages.add(
      id: 'seed-user',
      sessionId: 'seed-session',
      role: 'user',
      content: 'Earlier question about 2 + 2',
    );
    messages.add(
      id: 'seed-assistant',
      sessionId: 'seed-session',
      role: 'assistant',
      content: 'The earlier verified answer was 4.',
      metadata: const {'status': 'SUCCESS'},
    );
  } finally {
    db.close();
  }
}

class _StalledDownloader extends ModelDownloader {
  _StalledDownloader({required super.storage});

  final completer = Completer<File>();

  @override
  Future<File> download(
    ModelSpec spec, {
    DeviceCaps? caps,
    DownloadProgress? onProgress,
    bool Function()? isCancelled,
  }) {
    onProgress?.call(spec.sizeBytes ~/ 2, spec.sizeBytes);
    return completer.future;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  late Directory temp;
  late ModelStorage storage;
  late ModelSpec spec;

  setUp(() async {
    temp = await Directory.systemTemp.createTemp('infinit-assistant-redesign-');
    storage = ModelStorage(Directory('${temp.path}/models'));
    spec = ModelSpec(
      id: 'fixture-ui',
      name: 'Fixture UI',
      url: 'http://example.invalid/fixture.gguf',
      sha256: 'abc',
      sizeBytes: 512 * 1024 * 1024,
      minRamMb: 512,
      contextLength: 4096,
      quantization: 'Q4',
    );
  });

  tearDown(() async {
    if (await temp.exists()) await temp.delete(recursive: true);
  });

  Widget hostApp({
    required GlobalAssistantHost host,
    Size size = const Size(1000, 800),
  }) {
    return MaterialApp(
      theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
      home: Scaffold(body: host),
    );
  }

  testWidgets('compact header shows the offline core status pill', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(900, 800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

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
          .byKey(const ValueKey('assistant-empty-state'))
          .evaluate()
          .isNotEmpty,
    );

    expect(find.byKey(const ValueKey('assistant-header')), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-status-pill')), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-status-dot')), findsOneWidget);
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-status-pill')),
        matching: find.text('Offline core ready'),
      ),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('assistant-new-chat')), findsOneWidget);
  });

  testWidgets('header status pill switches to model loaded after load', (
    tester,
  ) async {
    storage.root.createSync(recursive: true);
    storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
    final engine = MockLlmEngine(responder: (_, _, _) => const ['Hi.']);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: AssistantPage(
            l10n: const L10n(Locale('en')),
            catalog: [spec],
            storage: storage,
            engine: engine,
            activeModelId: spec.id,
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
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-status-pill')),
        matching: find.text('Offline core ready'),
      ),
      findsOneWidget,
    );

    await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
    await _pumpUntil(
      tester,
      () => find.text('Model loaded').evaluate().isNotEmpty,
    );
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-status-pill')),
        matching: find.text('Model loaded'),
      ),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('assistant-status-pill')),
        matching: find.text('Offline core ready'),
      ),
      findsNothing,
    );
  });

  testWidgets('New chat clears the active conversation', (tester) async {
    final stateDir = Directory('${temp.path}/state');
    _seedHistory(stateDir);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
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
    );
    await _pumpUntil(
      tester,
      () =>
          find
              .textContaining('Earlier verified answer')
              .evaluate()
              .isNotEmpty &&
          find
              .byKey(const ValueKey('assistant-new-chat'))
              .evaluate()
              .isNotEmpty,
    );
    expect(
      find.byKey(const ValueKey('assistant-user-message')),
      findsOneWidget,
    );

    await tester.tap(find.byKey(const ValueKey('assistant-new-chat')));
    await tester.pump();
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-empty-state'))
          .evaluate()
          .isNotEmpty,
    );

    expect(find.byKey(const ValueKey('assistant-empty-state')), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-user-message')), findsNothing);
    expect(find.textContaining('Earlier verified answer'), findsNothing);
  });

  testWidgets('starter prompts react to page context and can send', (
    tester,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: AssistantPage(
            l10n: const L10n(Locale('en')),
            catalog: const [],
            storage: storage,
            engine: MockLlmEngine(),
            knowledgeRetrieverLoader: () async => null,
            contextProvider: () => const {'title': 'Derivatives'},
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-starter-0'))
          .evaluate()
          .isNotEmpty,
    );

    expect(find.text('Suggested questions'), findsOneWidget);
    expect(
      find.text('Explain how to find the derivative of x^2.'),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('assistant-starter-0')), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-starter-2')), findsOneWidget);

    await tester.ensureVisible(
      find.byKey(const ValueKey('assistant-starter-0')),
    );
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('assistant-starter-0')));
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-user-message'))
          .evaluate()
          .isNotEmpty,
    );
    expect(
      find.byKey(const ValueKey('assistant-user-message')),
      findsOneWidget,
    );
  });

  testWidgets('page with a visible result offers an explanation starter', (
    tester,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: AssistantPage(
            l10n: const L10n(Locale('en')),
            catalog: const [],
            storage: storage,
            engine: MockLlmEngine(),
            knowledgeRetrieverLoader: () async => null,
            contextProvider: () => const {
              'title': 'Workbench',
              'visible_result': 'x = 3',
            },
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find
          .byKey(const ValueKey('assistant-starter-0'))
          .evaluate()
          .isNotEmpty,
    );
    expect(
      find.text('Explain the result shown on this page step by step.'),
      findsOneWidget,
    );
  });

  testWidgets('composer gains a focus ring and grows to five lines', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(390, 844);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: AssistantPage(
            l10n: const L10n(Locale('en')),
            catalog: const [],
            storage: storage,
            engine: MockLlmEngine(),
            knowledgeRetrieverLoader: () async => null,
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find.byKey(const ValueKey('assistant-input')).evaluate().isNotEmpty,
    );

    final field = tester.widget<TextField>(
      find.byKey(const ValueKey('assistant-input')),
    );
    expect(field.minLines, 1);
    expect(field.maxLines, 5);

    BoxDecoration decoration() {
      final container = tester.widget<AnimatedContainer>(
        find.byKey(const ValueKey('assistant-composer')),
      );
      return container.decoration! as BoxDecoration;
    }

    expect((decoration().border! as Border).top.width, OdeBorder.hairline);

    final before = tester.getSize(
      find.byKey(const ValueKey('assistant-input')),
    );
    await tester.tap(find.byKey(const ValueKey('assistant-input')));
    await tester.pump();
    expect((decoration().border! as Border).top.width, OdeBorder.focusRing);

    await tester.enterText(
      find.byKey(const ValueKey('assistant-input')),
      'line one\nline two\nline three\nline four',
    );
    await tester.pumpAndSettle();
    final after = tester.getSize(find.byKey(const ValueKey('assistant-input')));
    expect(after.height, greaterThan(before.height));
  });

  testWidgets('docked host can expand and collapse the panel', (tester) async {
    tester.view.physicalSize = const Size(1400, 800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      hostApp(
        host: GlobalAssistantHost(
          l10n: const L10n(Locale('en')),
          storage: storage,
          catalog: [spec],
          engine: MockLlmEngine(),
          contextProvider: () => const {'title': 'Workbench'},
          child: Builder(
            builder: (context) {
              final host = AssistantHostScope.maybeOf(context)!;
              return Center(
                child: TextButton(
                  key: const ValueKey('test-open'),
                  onPressed: host.onToggle,
                  child: const Text('Open'),
                ),
              );
            },
          ),
        ),
      ),
    );
    await tester.tap(find.byKey(const ValueKey('test-open')));
    await tester.pumpAndSettle();

    final panel = find.byKey(const ValueKey('global-assistant-panel'));
    expect(tester.getSize(panel).width, closeTo(400, 0.5));
    expect(
      find.byKey(const ValueKey('assistant-panel-toggle')),
      findsOneWidget,
    );

    await tester.tap(find.byKey(const ValueKey('assistant-panel-expand')));
    await tester.pumpAndSettle();
    expect(tester.getSize(panel).width, greaterThan(400));

    await tester.tap(find.byKey(const ValueKey('assistant-panel-expand')));
    await tester.pumpAndSettle();
    expect(tester.getSize(panel).width, closeTo(400, 0.5));

    await tester.tap(find.byKey(const ValueKey('assistant-panel-toggle')));
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('global-assistant-panel'), skipOffstage: false),
      findsOneWidget,
    );
  });

  testWidgets('overlay host expands and closes from the header', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1000, 800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      hostApp(
        host: GlobalAssistantHost(
          l10n: const L10n(Locale('en')),
          storage: storage,
          catalog: [spec],
          engine: MockLlmEngine(),
          contextProvider: () => const {'title': 'Workbench'},
          child: const Center(child: Text('Page')),
        ),
      ),
    );
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('global-assistant-fab')));
    await tester.pumpAndSettle();

    final panel = find.byKey(const ValueKey('global-assistant-panel'));
    final initialWidth = tester.getSize(panel).width;
    expect(initialWidth, lessThanOrEqualTo(480));

    await tester.tap(find.byKey(const ValueKey('assistant-panel-expand')));
    await tester.pumpAndSettle();
    expect(tester.getSize(panel).width, greaterThan(initialWidth));

    await tester.tap(find.byKey(const ValueKey('global-assistant-close')));
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('global-assistant-panel')), findsNothing);
  });

  testWidgets('model manager cards show RAM, size badges and progress', (
    tester,
  ) async {
    final downloader = _StalledDownloader(storage: storage);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ModelManagerPage(
              l10n: const L10n(Locale('en')),
              catalog: [spec],
              storage: storage,
              downloader: downloader,
            ),
          ),
        ),
      ),
    );
    await _pumpUntil(
      tester,
      () => find.text('Fixture UI').evaluate().isNotEmpty,
    );

    expect(find.byKey(const ValueKey('ram-fixture-ui')), findsOneWidget);
    expect(find.text('512 MB RAM'), findsOneWidget);
    expect(find.text('512 MB'), findsOneWidget);
    expect(find.text('4096 ctx'), findsOneWidget);

    await tester.ensureVisible(
      find.byKey(const ValueKey('download-fixture-ui')),
    );
    await tester.tap(find.byKey(const ValueKey('download-fixture-ui')));
    await tester.pump();
    expect(
      find.byKey(const ValueKey('model-progress-fixture-ui')),
      findsOneWidget,
    );
    expect(find.text('50%'), findsOneWidget);
    expect(find.byKey(const ValueKey('cancel-fixture-ui')), findsOneWidget);

    await tester.tap(find.byKey(const ValueKey('cancel-fixture-ui')));
    await tester.pump();
    expect(downloader.completer.isCompleted, isFalse);
  });
}
