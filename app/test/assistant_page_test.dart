import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/orchestrator/tool_dispatcher.dart';
import 'package:infinit/src/features/assistant/pages/assistant_page.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/features/settings/pages/settings_page.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

class _FakeBridge implements MathCoreBridge {
  final List<String> expressions = [];

  @override
  Future<Map<String, dynamic>> evaluateExpression({
    required String expression,
    required String action,
    String variable = 'x',
    String mode = 'strict_exact',
    Map<String, dynamic>? env,
  }) async {
    expressions.add(expression);
    return const {'ok': true, 'closed_form': true, 'value': '4'};
  }

  @override
  Future<Map<String, dynamic>> solveRequest(
    Map<String, dynamic> request,
  ) async {
    return const {'ok': true, 'closed_form': true};
  }

  @override
  Future<void> dispose() async {}
}

class _TrackingEngine extends MockLlmEngine {
  _TrackingEngine();

  int calls = 0;

  @override
  Stream<String> generate({
    required String promptDelta,
    String? grammarGbnf,
    List<String> stopSequences = const [],
  }) {
    calls++;
    if (grammarGbnf != null) {
      if (calls == 1) {
        return Stream<String>.fromIterable(const [
          '<tool_call>{"tool":"calc_eval","args":{"expr":"2+2"}}</tool_call>',
        ]);
      }
      return Stream<String>.fromIterable(const ['<answer>']);
    }
    return Stream<String>.fromIterable(const [
      'The exact core evaluated 2 + 2 = 4.',
    ]);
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
    await tester.pumpAndSettle();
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
    'runs a seeded explain turn through a tool and streams the answer',
    (tester) async {
      storage.root.createSync(recursive: true);
      storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
      final bridge = _FakeBridge();
      final engine = _TrackingEngine();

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
                coreBridge: bridge,
                seed: const AssistantSeed(
                  problem: '2+2',
                  steps: ['Add the two numbers'],
                  result: '4',
                  workbench: 'calc',
                ),
              ),
            ),
          ),
        ),
      );

      String conversation = '';
      for (var i = 0; i < 60; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
        final texts = tester
            .widgetList<Text>(find.byType(Text))
            .map((text) => text.data ?? '')
            .join('\n');
        conversation = texts;
        if (texts.contains('The exact core evaluated') &&
            !texts.contains('Working with the exact core...')) {
          break;
        }
      }
      await tester.pump();

      expect(conversation, contains('Explain the exact solution below'));
      expect(conversation, contains('Problem: 2+2'));
      expect(conversation, contains('Add the two numbers'));
      expect(conversation, contains('Exact result: 4'));
      expect(
        find.textContaining('The exact core evaluated 2 + 2 = 4.'),
        findsOneWidget,
      );
      expect(
        find.textContaining('Exact calculator · Verified'),
        findsOneWidget,
      );
      expect(bridge.expressions, ['2+2']);
      expect(engine.calls, 3);

      // The composer accepts a follow-up turn on the same session.
      await tester.enterText(
        find.byKey(const ValueKey('assistant-input')),
        'What is 2+2?',
      );
      await tester.tap(find.byKey(const ValueKey('assistant-send')));
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 80)),
      );
      await tester.pump();
      expect(engine.resetCount, greaterThanOrEqualTo(2));
    },
  );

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
    await tester.pumpWidget(InfinitApp(settings: settings));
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
