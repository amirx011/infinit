import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/features/settings/pages/settings_page.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/editor/math_editor_controller.dart';
import 'package:infinit/src/shared/editor/math_editor_view.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<AppSettings> _settings({
  Locale locale = const Locale('en'),
  double textScale = 1,
}) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(locale);
  await settings.setTextScale(textScale);
  return settings;
}

void _phone(WidgetTester tester) {
  tester.view.physicalSize = const Size(390, 844);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the home screen meets the tap-target and label guidelines', (
    tester,
  ) async {
    final semantics = tester.ensureSemantics();
    _phone(tester);
    await tester.pumpWidget(InfinitApp(settings: await _settings()));
    await tester.pump(const Duration(milliseconds: 400));

    expect(tester, meetsGuideline(androidTapTargetGuideline));
    expect(tester, meetsGuideline(labeledTapTargetGuideline));
    semantics.dispose();
  });

  testWidgets('the settings screen meets the tap-target guideline', (
    tester,
  ) async {
    final semantics = tester.ensureSemantics();
    _phone(tester);
    final settings = await _settings();
    await settings.setStartPage(22);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(tester, meetsGuideline(androidTapTargetGuideline));
    expect(tester, meetsGuideline(labeledTapTargetGuideline));
    semantics.dispose();
  });

  testWidgets(
    'the 2D math editor palette meets the phone tap-target guideline',
    (tester) async {
      final semantics = tester.ensureSemantics();
      _phone(tester);
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: SingleChildScrollView(
              child: MathEditorView(controller: MathEditorController()),
            ),
          ),
        ),
      );
      await tester.pump();

      expect(tester, meetsGuideline(androidTapTargetGuideline));
      // Keys must wrap inline as a compact palette, not stretch one per row.
      expect(
        tester.getTopLeft(find.text('7')).dy,
        tester.getTopLeft(find.text('8')).dy,
      );
      expect(tester.getSize(find.text('7')).width, lessThan(64));
      semantics.dispose();
    },
  );

  testWidgets('a formula has a spoken alternative', (tester) async {
    final semantics = tester.ensureSemantics();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: Center(
            child: SizedBox(
              width: 320,
              child: MathBlock(
                math: const ExView(
                  plain: 'y = x^2 + 2*x',
                  pretty: 'y = x² + 2x',
                  latex: r'y = x^{2} + 2x',
                ),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    expect(
      find.bySemanticsLabel(RegExp(r'y equals x to the power of 2')),
      findsOneWidget,
    );
    semantics.dispose();
  });

  testWidgets('every key screen survives the largest in-app text', (
    tester,
  ) async {
    // The app's own ceiling is 125% (kTextScaleOptions.last). This check sits
    // inside the real shell, which replaces the platform text scaler with that
    // setting, so it exercises the largest size the reader can pick. A separate
    // test below keeps a raw 2.0 MediaQuery on the Settings widget alone, which
    // also covers a platform-level request larger than the in-app ceiling.
    for (final page in const [0, 1, 22]) {
      _phone(tester);
      final settings = await _settings(textScale: kTextScaleOptions.last);
      await settings.setStartPage(page);
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 400));
      expect(
        tester.takeException(),
        isNull,
        reason: 'page $page at ${kTextScaleOptions.last}x',
      );
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('settings at 200% text keeps its groups readable', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(390, 2600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: MediaQuery(
          data: const MediaQueryData(
            size: Size(390, 2600),
            devicePixelRatio: 1,
            textScaler: TextScaler.linear(2),
          ),
          child: Scaffold(
            body: SingleChildScrollView(
              child: SettingsPage(
                settings: await _settings(textScale: 2),
                l10n: const L10n(Locale('en')),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();
    expect(tester.takeException(), isNull);
  });

  test('the in-app text scale stops at 125%', () async {
    expect(kTextScaleOptions.last, 1.25);
    final settings = await _settings();
    await settings.setTextScale(2);
    expect(settings.textScale, 1.25);
  });

  testWidgets('directional icons mirror in a right-to-left context', (
    tester,
  ) async {
    Widget host(TextDirection direction) => Directionality(
      textDirection: direction,
      child: const Center(
        child: MirrorIcon(Icons.arrow_forward_rounded, size: 16),
      ),
    );

    await tester.pumpWidget(host(TextDirection.ltr));
    expect(find.byType(Transform), findsNothing);

    await tester.pumpWidget(host(TextDirection.rtl));
    final flipped = tester
        .widgetList<Transform>(find.byType(Transform))
        .where((transform) => transform.transform.storage[0] == -1);
    // Material's directional glyph already mirrors inside Icon; MirrorIcon
    // must not add a second flip that would cancel it out.
    expect(flipped, hasLength(1));

    await tester.pumpWidget(
      Directionality(
        textDirection: TextDirection.rtl,
        child: const Center(child: MirrorIcon(Icons.circle_outlined, size: 16)),
      ),
    );
    final staticFlip = tester
        .widgetList<Transform>(find.byType(Transform))
        .where((transform) => transform.transform.storage[0] == -1);
    expect(staticFlip, hasLength(1));
  });

  testWidgets(
    'home, Tools and command palette arrows follow RTL without double flips',
    (tester) async {
      debugDefaultTargetPlatformOverride = TargetPlatform.linux;
      try {
        tester.view.physicalSize = const Size(1200, 3000);
        tester.view.devicePixelRatio = 1;
        addTearDown(tester.view.resetPhysicalSize);
        addTearDown(tester.view.resetDevicePixelRatio);

        await tester.pumpWidget(
          InfinitApp(settings: await _settings(locale: const Locale('fa'))),
        );
        await tester.pump(const Duration(milliseconds: 400));

        // Home is only the notebook; the Tools hub link cards carry the
        // directional arrows.
        expect(find.byIcon(Icons.arrow_back_rounded), findsNothing);
        await tester.tap(
          find
              .descendant(
                of: find.byKey(const ValueKey('nav-side')),
                matching: find.text('ابزارها'),
              )
              .first,
        );
        await tester.pumpAndSettle();
        expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
        expect(find.byIcon(Icons.arrow_forward_rounded), findsWidgets);

        await tester.tap(find.byIcon(Icons.search_rounded).first);
        await tester.pumpAndSettle();
        final dialog = find.byType(Dialog);
        expect(
          find.descendant(
            of: dialog,
            matching: find.byIcon(Icons.arrow_back_rounded),
          ),
          findsNothing,
        );
        expect(
          find.descendant(
            of: dialog,
            matching: find.byIcon(Icons.arrow_forward_rounded),
          ),
          findsWidgets,
        );
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    },
  );

  test('animations stay short enough to read as feedback', () {
    for (final duration in [OdeMotion.fast, OdeMotion.base, OdeMotion.slow]) {
      expect(duration.inMilliseconds, lessThanOrEqualTo(250));
    }
  });
}
