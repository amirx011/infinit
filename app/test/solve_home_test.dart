import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/editor/math_editor_view.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<AppSettings> _settings({Locale locale = const Locale('en')}) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(locale);
  return settings;
}

Future<void> _awaitEngine(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The native engine did not finish within 8 seconds.');
}

void _size(WidgetTester tester, double width, [double height = 900]) {
  tester.view.physicalSize = Size(width, height);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Future<void> _pumpShell(WidgetTester tester, AppSettings settings) async {
  await tester.pumpWidget(InfinitApp(settings: settings));
  await tester.pump(const Duration(milliseconds: 300));
}

Future<void> _pumpHome(
  WidgetTester tester,
  AppSettings settings, {
  double width = 1000,
  NativeEngine? engine,
}) async {
  final l10n = L10n(settings.locale);
  await tester.pumpWidget(
    MaterialApp(
      theme: buildOdeTheme(dark: successDark(settings)),
      home: SettingsScope(
        settings: settings,
        child: Scaffold(
          body: SolveHomePage(
            l10n: l10n,
            onOpen: (page, {seed, fields}) {},
            onScan: (_) {},
            onSaved: () {},
            onOpenNotebook: (_) {},
            engine: engine,
          ),
        ),
      ),
    ),
  );
  await tester.pump(const Duration(milliseconds: 200));
}

class _ThrowingEngine implements NativeEngine {
  _ThrowingEngine(this.error);

  final Object error;

  @override
  Future<SolveResult> solveAnythingAsync(
    String input, {
    String x = 'x',
    String lang = 'en',
    Map<String, dynamic>? env,
  }) => Future<SolveResult>.error(error);

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

bool successDark(AppSettings settings) {
  final palette = OdePalette.byId(settings.palette);
  return palette.isDark;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('desktop home is the decoupled Quick Solve centerpiece', (
    tester,
  ) async {
    _size(tester, 1280, 1000);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
    expect(find.byKey(const ValueKey('solve-hero')), findsOneWidget);
    expect(find.byKey(const ValueKey('home-notebook')), findsNothing);
    expect(find.byKey(const ValueKey('notebook')), findsNothing);
    // The 2D editor is the default everywhere; text is opt-in.
    expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
    expect(find.byKey(const ValueKey('solve-text-input')), findsNothing);
    expect(find.byType(TextField), findsNothing);
    expect(find.byKey(const ValueKey('solve-submit')), findsOneWidget);
    expect(find.text('Ctrl'), findsOneWidget);
    final hint = find.byKey(const ValueKey('solve-syntax-hint'));
    expect(hint, findsOneWidget);
    expect(
      find.descendant(
        of: hint,
        matching: find.textContaining("y' = y"),
      ),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: hint,
        matching: find.textContaining('integral(x^2, x)'),
      ),
      findsOneWidget,
    );
    // First-class input actions are directly visible.
    expect(find.byKey(const ValueKey('solve-action-scan')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('solve-action-handwrite')),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('solve-action-notebook')), findsOneWidget);
    // Four one-tap examples keep a full tap target around a compact pill.
    for (var i = 0; i < 4; i++) {
      final chip = find.byKey(ValueKey('solve-example-$i'));
      expect(chip, findsOneWidget);
      expect(tester.getSize(chip).height, greaterThanOrEqualTo(48));
    }
    for (final pill
        in find.byKey(const ValueKey('solve-example-visual')).evaluate()) {
      final height = (pill.renderObject! as RenderBox).size.height;
      expect(height, lessThan(34));
    }
    // Pills hug their label, so the first two share a row instead of each
    // stretching across the full wrap width.
    final first = tester.getTopLeft(
      find.byKey(const ValueKey('solve-example-0')),
    );
    final second = tester.getTopLeft(
      find.byKey(const ValueKey('solve-example-1')),
    );
    expect(second.dy, closeTo(first.dy, 0.5));
    expect(second.dx, greaterThan(first.dx));
    // Seven domain cards generated from the Tools branches.
    for (var i = 0; i < 7; i++) {
      expect(find.byKey(ValueKey('home-area-$i')), findsOneWidget);
    }
    // No continuity strip until there is something to resume.
    expect(find.byKey(const ValueKey('home-continuity')), findsNothing);
    expect(tester.takeException(), isNull);
  });

  testWidgets('compact home defaults to 2D with a focus-gated keyboard', (
    tester,
  ) async {
    _size(tester, 390, 844);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
    expect(find.byKey(const ValueKey('solve-syntax-hint')), findsOneWidget);
    expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('solve-hero')),
        matching: find.byType(TextField),
      ),
      findsNothing,
    );

    await tester.tap(find.byKey(const ValueKey('solve-2d-input')));
    await tester.pump();
    await tester.pump();
    expect(find.byKey(const ValueKey('math-keyboard')), findsOneWidget);
    // The docked math keyboard owns the bottom edge, so the floating trigger
    // steps aside instead of covering its keys.
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);

    // Dismissing via the keyboard's hide control collapses it again.
    await tester.tap(find.byIcon(Icons.keyboard_hide_rounded).first);
    await tester.pump();
    await tester.pump();
    expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
    expect(find.byKey(const ValueKey('global-assistant-fab')), findsOneWidget);

    // Re-focus and solve inline with the docked keys.
    await tester.tap(find.byKey(const ValueKey('solve-2d-input')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('math-key-2')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('math-key-+')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('math-key-2')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('solve-submit')));
    await tester.pump();
    await _awaitEngine(tester, find.byKey(const ValueKey('home-result')));
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
    expect(find.byKey(const ValueKey('home-result')), findsOneWidget);
    expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
    expect(find.byKey(const ValueKey('home-open-notebook')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('home-explain-assistant')),
      findsOneWidget,
    );
  });

  testWidgets('input mode toggle persists across visits', (tester) async {
    _size(tester, 390, 844);
    final settings = await _settings();
    await _pumpShell(tester, settings);
    expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);

    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    expect(settings.inputMode, 'text');
    expect(find.byKey(const ValueKey('solve-text-input')), findsOneWidget);
    expect(find.byKey(const ValueKey('solve-syntax-hint')), findsOneWidget);

    // A fresh shell with the same persisted settings starts in text mode.
    await tester.pumpWidget(const SizedBox.shrink());
    await _pumpShell(tester, settings);
    expect(find.byKey(const ValueKey('solve-text-input')), findsOneWidget);
    expect(find.byKey(const ValueKey('solve-2d-input')), findsNothing);
  });

  testWidgets('solving inline shows result and opens notebook or assistant', (
    tester,
  ) async {
    _size(tester, 1280, 950);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField).first, '2+2');
    await tester.tap(find.byKey(const ValueKey('solve-submit')));
    await tester.pump();
    await _awaitEngine(tester, find.byKey(const ValueKey('home-result')));
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('home-result')), findsOneWidget);
    final solved = tester.widget<ResultView>(find.byType(ResultView).last);
    expect(solved.result.ok, isTrue);

    // Explain with Assistant opens the assistant page seeded from the result.
    final explain = find.byKey(const ValueKey('home-explain-assistant'));
    await tester.ensureVisible(explain);
    await tester.pumpAndSettle();
    await tester.tap(explain);
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('assistant-message-list')),
      findsOneWidget,
    );
  });

  testWidgets('Open in Notebook sends the solved expression to the workspace', (
    tester,
  ) async {
    _size(tester, 1280, 950);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField).first, '2+2');
    await tester.tap(find.byKey(const ValueKey('solve-submit')));
    await tester.pump();
    await _awaitEngine(tester, find.byKey(const ValueKey('home-result')));
    await tester.pumpAndSettle();

    final open = find.byKey(const ValueKey('home-open-notebook'));
    await tester.ensureVisible(open);
    await tester.pumpAndSettle();
    await tester.tap(open);
    await tester.pump();
    await _awaitEngine(tester, find.text('Out [1]'));
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
    expect(find.text('2+2'), findsWidgets);
    expect(find.text('Out [1]'), findsOneWidget);
  });

  testWidgets('all four examples fill and solve with real engine results', (
    tester,
  ) async {
    _size(tester, 1280, 950);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    for (var i = 0; i < 4; i++) {
      final example = find.byKey(ValueKey('solve-example-$i'));
      await tester.ensureVisible(example);
      await tester.pumpAndSettle();
      await tester.tap(example);
      await tester.pump();
      await _awaitEngine(tester, find.byKey(const ValueKey('home-result')));
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('home-result')), findsOneWidget);
      expect(find.byKey(const ValueKey('home-solve-error')), findsNothing);
      final solved = tester.widget<ResultView>(find.byType(ResultView).last);
      expect(solved.result.ok, isTrue, reason: 'example $i');
      expect(
        solved.result.solution?.plain.trim(),
        isNotEmpty,
        reason: 'example $i',
      );
      if (i == 2) {
        // Matrix determinant of [[1, 2], [3, 4]] is -2 via the bare literal route.
        expect(solved.result.solution?.plain, contains('-2'));
      }
    }
  });

  testWidgets('continuity strip appears only with pinned or saved work', (
    tester,
  ) async {
    _size(tester, 1280, 1200);
    final settings = await _settings();
    await _pumpShell(tester, settings);
    expect(find.byKey(const ValueKey('home-continuity')), findsNothing);

    await settings.toggleModuleFavorite(kGeomTriangleSolverPage);
    await settings.toggleFavorite(
      const LibraryEntry(page: 5, input: 'x^2', answer: '2x', at: 1),
    );
    await tester.pumpWidget(const SizedBox.shrink());
    await _pumpShell(tester, settings);
    expect(find.byKey(const ValueKey('home-continuity')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('home-pin-$kGeomTriangleSolverPage')),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('home-saved-5-1')), findsOneWidget);

    // Mobile continuity uses a horizontal strip without overflow.
    await tester.pumpWidget(const SizedBox.shrink());
    _size(tester, 360, 844);
    await _pumpShell(tester, settings);
    expect(find.byKey(const ValueKey('home-continuity')), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('domain hub uses 1/2/3/4 balanced columns by width', (
    tester,
  ) async {
    final settings = await _settings();
    Future<Map<int, Offset>> positions(double width) async {
      _size(tester, width, 1800);
      await tester.pumpWidget(const SizedBox.shrink());
      await _pumpHome(tester, settings, width: width);
      final result = <int, Offset>{};
      for (var i = 0; i < 7; i++) {
        result[i] = tester.getTopLeft(find.byKey(ValueKey('home-area-$i')));
      }
      return result;
    }

    final narrow = await positions(360);
    expect(narrow[1]!.dy, greaterThan(narrow[0]!.dy));

    final phone = await positions(600);
    expect(phone[1]!.dy, phone[0]!.dy);
    expect(phone[2]!.dy, greaterThan(phone[0]!.dy));

    final desktop = await positions(1100);
    expect(desktop[2]!.dy, desktop[0]!.dy);
    expect(desktop[3]!.dy, greaterThan(desktop[0]!.dy));

    final ultra = await positions(1500);
    expect(ultra[3]!.dy, ultra[0]!.dy);
    expect(ultra[4]!.dy, greaterThan(ultra[0]!.dy));
  });

  testWidgets('hero grows and centers on fullscreen desktop widths', (
    tester,
  ) async {
    final settings = await _settings();
    _size(tester, 1600, 1000);
    await _pumpHome(tester, settings, width: 1600);
    final laptopWidth = tester
        .getSize(find.byKey(const ValueKey('solve-hero')))
        .width;
    expect(laptopWidth, lessThanOrEqualTo(1280.5));
    expect(laptopWidth, greaterThan(1100));

    await tester.pumpWidget(const SizedBox.shrink());
    _size(tester, 2400, 1200);
    await _pumpHome(tester, settings, width: 2400);
    final fullscreenWidth = tester
        .getSize(find.byKey(const ValueKey('solve-hero')))
        .width;
    expect(fullscreenWidth, lessThanOrEqualTo(1560.5));
    expect(fullscreenWidth, greaterThan(laptopWidth + 200));
  });

  testWidgets('2D Quick Solve caret blinks while focused', (tester) async {
    _size(tester, 1280, 900);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    final input = tester.getRect(find.byKey(const ValueKey('solve-2d-input')));
    await tester.tapAt(input.topLeft + const Offset(80, 32));
    await tester.pump();
    final caret = find.byKey(const ValueKey('math-editor-caret'));
    expect(caret, findsOneWidget);
    expect(tester.widget<Opacity>(caret).opacity, 1);
    final editor = tester.widget<MathEditorView>(find.byType(MathEditorView));
    expect(
      tester.getSize(caret).height,
      closeTo(editor.fontSize * 1.1, 0.5),
      reason: 'the empty-slot caret matches the text caret height',
    );
    expect(tester.getSize(caret).width, lessThanOrEqualTo(4.5));

    await tester.pump(const Duration(milliseconds: 600));
    expect(tester.widget<Opacity>(caret).opacity, 0);

    await tester.pump(const Duration(milliseconds: 600));
    expect(tester.widget<Opacity>(caret).opacity, 1);
  });

  testWidgets('desktop home focuses the Quick Solve input when it opens', (
    tester,
  ) async {
    _size(tester, 1280, 900);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
    expect(find.byKey(const ValueKey('math-editor-caret')), findsOneWidget);
    expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
    expect(tester.takeException(), isNull);
  }, variant: TargetPlatformVariant.only(TargetPlatform.linux));

  testWidgets('desktop text mode opens with the field focused', (tester) async {
    _size(tester, 1280, 900);
    final settings = await _settings();
    await settings.setInputMode('text');
    await _pumpShell(tester, settings);

    final field = find.descendant(
      of: find.byKey(const ValueKey('solve-text-input')),
      matching: find.byType(TextField),
    );
    expect(field, findsOneWidget);
    expect(tester.widget<TextField>(field).focusNode?.hasFocus, isTrue);
    expect(tester.takeException(), isNull);
  }, variant: TargetPlatformVariant.only(TargetPlatform.linux));

  testWidgets('mobile home opens unfocused so no keyboard pops up', (
    tester,
  ) async {
    _size(tester, 390, 844);
    final settings = await _settings();
    await _pumpShell(tester, settings);

    expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
    expect(find.byKey(const ValueKey('math-editor-caret')), findsNothing);
    expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
    expect(tester.takeException(), isNull);
  }, variant: TargetPlatformVariant.only(TargetPlatform.android));

  testWidgets('Quick Solve shows a localized timeout and hides cancellation', (
    tester,
  ) async {
    _size(tester, 1000, 900);
    final settings = await _settings();
    await _pumpHome(
      tester,
      settings,
      engine: _ThrowingEngine(EngineTimeout('slow computation')),
    );
    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.descendant(
        of: find.byKey(const ValueKey('solve-text-input')),
        matching: find.byType(TextField),
      ),
      '2+2',
    );
    await tester.tap(find.byKey(const ValueKey('solve-submit')));
    await tester.pump();
    await tester.pump();
    expect(find.byKey(const ValueKey('home-solve-error')), findsOneWidget);
    expect(
      find.textContaining('${NativeEngine.timeout.inSeconds} seconds'),
      findsOneWidget,
    );
    expect(find.textContaining('slow computation'), findsNothing);

    await tester.pumpWidget(const SizedBox.shrink());
    final cancelSettings = await _settings();
    await _pumpHome(
      tester,
      cancelSettings,
      engine: _ThrowingEngine(EngineCancelled()),
    );
    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.descendant(
        of: find.byKey(const ValueKey('solve-text-input')),
        matching: find.byType(TextField),
      ),
      '2+2',
    );
    await tester.tap(find.byKey(const ValueKey('solve-submit')));
    await tester.pump();
    await tester.pump();
    expect(find.byKey(const ValueKey('home-solve-error')), findsNothing);
    expect(find.byKey(const ValueKey('home-solving')), findsNothing);
  });

  testWidgets('switching back to 2D with empty text clears the old tree', (
    tester,
  ) async {
    _size(tester, 1280, 900);
    final settings = await _settings();
    await _pumpShell(tester, settings);
    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.descendant(
        of: find.byKey(const ValueKey('solve-text-input')),
        matching: find.byType(TextField),
      ),
      'x^2 + 1',
    );
    await tester.tap(find.byKey(const ValueKey('solve-mode-2d')));
    await tester.pumpAndSettle();
    final editor = tester.widget<MathEditorView>(find.byType(MathEditorView));
    expect(editor.controller.canonicalText, isNotEmpty);

    await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.descendant(
        of: find.byKey(const ValueKey('solve-text-input')),
        matching: find.byType(TextField),
      ),
      '',
    );
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('solve-mode-2d')));
    await tester.pumpAndSettle();
    final cleared = tester.widget<MathEditorView>(find.byType(MathEditorView));
    expect(cleared.controller.canonicalText, isEmpty);
  });

  testWidgets('Persian home is RTL and overflow-free on phone and desktop', (
    tester,
  ) async {
    for (final width in const [320.0, 390.0, 1280.0]) {
      _size(tester, width, 900);
      final settings = await _settings(locale: const Locale('fa'));
      await tester.pumpWidget(const SizedBox.shrink());
      await _pumpShell(tester, settings);
      expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
      expect(find.byKey(const ValueKey('solve-syntax-hint')), findsOneWidget);
      expect(tester.takeException(), isNull, reason: 'fa/$width');
    }
  });
}
