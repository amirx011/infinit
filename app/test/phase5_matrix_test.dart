import 'dart:math' as math;

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/editor/math_editor_view.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/breakpoints.dart';
import 'package:infinit/src/shared/ui/theme.dart';

/// Phase 5 regression matrix: the responsive shell, fluid grids, theme
/// switching and RTL/LTR behaviour at the explicit sizes required by the
/// redesign blueprint.
const _locales = ['en', 'fa', 'de', 'es', 'fr', 'ru'];

double _luminance(Color color) {
  double channel(double c) {
    final v = c <= 0.03928
        ? c / 12.92
        : math.pow((c + 0.055) / 1.055, 2.4).toDouble();
    return v;
  }

  return 0.2126 * channel(color.r) +
      0.7152 * channel(color.g) +
      0.0722 * channel(color.b);
}

double _contrast(Color a, Color b) {
  final la = _luminance(a);
  final lb = _luminance(b);
  final hi = math.max(la, lb);
  final lo = math.min(la, lb);
  return (hi + 0.05) / (lo + 0.05);
}

Future<AppSettings> _settings({
  MemorySettingsPersistence? persistence,
  Locale locale = const Locale('en'),
  int page = 0,
}) async {
  final settings = AppSettings(
    persistence: persistence ?? MemorySettingsPersistence(),
  );
  await settings.load();
  await settings.setLocale(locale);
  await settings.setStartPage(page);
  return settings;
}

void _useSize(WidgetTester tester, Size size) {
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = size;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Future<void> _pumpApp(
  WidgetTester tester,
  AppSettings settings,
  Size size,
) async {
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = size;
  await tester.pumpWidget(InfinitApp(settings: settings));
  await tester.pump(const Duration(milliseconds: 400));
}

Future<void> _scrollUntilVisible(WidgetTester tester, Finder target) async {
  await tester.dragUntilVisible(
    target,
    find.byKey(const ValueKey('home-scroll')),
    const Offset(0, -300),
  );
  await tester.pumpAndSettle();
}

Future<void> _openDestination(WidgetTester tester, String label) async {
  for (final key in const ['nav-side', 'nav-rail', 'nav-bottom']) {
    final shell = find.byKey(ValueKey(key));
    if (shell.evaluate().isEmpty) continue;
    final text = find.descendant(of: shell, matching: find.text(label));
    if (text.evaluate().isEmpty) continue;
    if (key == 'nav-rail') {
      final ink = find.ancestor(
        of: text.first,
        matching: find.byWidgetPredicate((widget) => widget is InkResponse),
      );
      await tester.tap(ink.evaluate().isNotEmpty ? ink.first : text.first);
    } else {
      await tester.tap(text.first);
    }
    await tester.pumpAndSettle();
    return;
  }
  fail('destination "$label" in the shell nav');
}

Finder _toolLinkCards() => find.byWidgetPredicate((widget) {
  final key = widget.key;
  return widget is SizedBox &&
      key is ValueKey<String> &&
      key.value.startsWith('tools-link-');
});

Future<void> _openToolsGrid(WidgetTester tester) async {
  await _openDestination(tester, 'Tools');
  expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
  final search = find.byKey(const ValueKey('tools-search'));
  await tester.enterText(search, 'method');
  await tester.pumpAndSettle();
  expect(find.byKey(const ValueKey('tools-link-grid')), findsOneWidget);
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  test('breakpoints, gutters and fluid typography follow the four tiers', () {
    expect(OdeBreakpoints.tierFor(360), OdeBreakpointTier.compact);
    expect(OdeBreakpoints.tierFor(768), OdeBreakpointTier.medium);
    expect(OdeBreakpoints.tierFor(1280), OdeBreakpointTier.expanded);
    expect(OdeBreakpoints.tierFor(1920), OdeBreakpointTier.ultra);
    expect(OdeBreakpoints.tierFor(2560), OdeBreakpointTier.ultra);

    expect(OdeBreakpoints.outerPadding(360).left, 16);
    expect(OdeBreakpoints.outerPadding(768).left, 20);
    expect(OdeBreakpoints.outerPadding(1280).left, 24);
    expect(OdeBreakpoints.outerPadding(1920).left, 32);
    expect(OdeBreakpoints.outerPadding(2560).left, 32);

    expect(OdeBreakpoints.sidebarWidth(1280), 248);
    expect(OdeBreakpoints.sidebarWidth(1920), 280);

    double headline(double width) => buildOdeTheme(
      dark: false,
      palette: OdePalette.indigo,
      viewportWidth: width,
    ).textTheme.headlineSmall!.fontSize!;

    expect(headline(360), closeTo(25, 0.001));
    expect(headline(768), closeTo(25, 0.001));
    expect(headline(1280), closeTo(25 * 1.04, 0.001));
    expect(headline(1360), closeTo(25 * 1.08, 0.001));
    expect(headline(1920), closeTo(25 * 1.12, 0.001));
    expect(headline(2560), closeTo(25 * 1.12, 0.001));
  });

  testWidgets(
    '360x800 phone: bottom navigation, Quick Solve home, persisted input mode and no overflow',
    (tester) async {
      debugDefaultTargetPlatformOverride = TargetPlatform.android;
      try {
        _useSize(tester, const Size(360, 800));
        final store = MemorySettingsPersistence();
        final settings = await _settings(persistence: store);
        await _pumpApp(tester, settings, const Size(360, 800));

        expect(tester.takeException(), isNull);
        expect(find.byKey(const ValueKey('nav-bottom')), findsOneWidget);
        expect(find.byType(NavigationBar), findsOneWidget);
        expect(find.byKey(const ValueKey('nav-rail')), findsNothing);
        expect(find.byKey(const ValueKey('nav-side')), findsNothing);
        expect(find.byType(Drawer), findsNothing);
        expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
        expect(find.byKey(const ValueKey('home-notebook')), findsNothing);
        expect(find.byKey(const ValueKey('notebook')), findsNothing);
        expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
        expect(find.byType(TextField), findsNothing);
        expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
        expect(settings.inputModeFor(compact: true), '2d');

        await tester.tap(find.byIcon(Icons.settings_rounded).first);
        await tester.pumpAndSettle();
        final textMode = find.byKey(const ValueKey('input-mode-text'));
        await tester.ensureVisible(textMode);
        await tester.pumpAndSettle();
        await tester.tap(textMode);
        await tester.pumpAndSettle();
        expect(settings.inputMode, 'text');

        // A new launch reading the same persistence must remember the choice.
        await tester.pumpWidget(const SizedBox.shrink());
        final restored = await _settings(persistence: store);
        expect(restored.inputMode, 'text');
        await _pumpApp(tester, restored, const Size(360, 800));
        expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
        expect(find.byKey(const ValueKey('solve-text-input')), findsOneWidget);
        expect(find.byType(TextField), findsOneWidget);
        expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);

        // Scroll the whole compact home so lazily built lower sections are
        // laid out and checked for overflow as well.
        for (var i = 0; i < 8; i++) {
          await tester.drag(
            find.byKey(const ValueKey('home-scroll')),
            const Offset(0, -350),
          );
          await tester.pump();
          expect(tester.takeException(), isNull, reason: 'scroll step $i');
        }
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    },
  );

  testWidgets('compact phone notebook cell switches to the 2D math editor', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.android;
    try {
      _useSize(tester, const Size(360, 800));
      final settings = await _settings();
      await _pumpApp(tester, settings, const Size(360, 800));

      await _openDestination(tester, 'Notebook');
      expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
      expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
      expect(find.byType(MathEditorView), findsNothing);
      await tester.tap(find.byTooltip('2D editor'));
      await tester.pumpAndSettle();
      final editor = find.byType(MathEditorView);
      expect(editor, findsOneWidget);
      expect(find.byType(TextField), findsNothing);

      final palette = find.descendant(
        of: editor,
        matching: find.byType(InkWell),
      );
      expect(palette, findsWidgets);
      for (final label in const ['3', '+', '2']) {
        final key = find.descendant(of: editor, matching: find.text(label));
        await tester.ensureVisible(key.first);
        await tester.pump();
        await tester.tap(key.last);
        await tester.pump();
      }
      final math = tester.widget<MathEditorView>(editor);
      expect(math.controller.canonicalText, '3+2');
      expect(tester.takeException(), isNull);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('768x1024 tablet: navigation rail and fluid card grid', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.android;
    try {
      _useSize(tester, const Size(768, 1024));
      final settings = await _settings();
      await _pumpApp(tester, settings, const Size(768, 1024));

      expect(tester.takeException(), isNull);
      expect(find.byKey(const ValueKey('nav-rail')), findsOneWidget);
      expect(find.byKey(const ValueKey('nav-bottom')), findsNothing);
      expect(find.byKey(const ValueKey('nav-side')), findsNothing);
      expect(find.byType(Drawer), findsNothing);

      await _openToolsGrid(tester);
      final grid = find.byKey(const ValueKey('tools-link-grid'));
      expect(grid, findsOneWidget);
      expect(tester.takeException(), isNull);
      final gridWidth = tester.getSize(grid).width;
      expect(gridWidth, closeTo(768 - OdeBreakpoints.railWidth - 2 * 20, 0.5));

      final cards = _toolLinkCards();
      expect(cards, findsAtLeastNWidgets(3));
      final first = cards.at(0);
      final second = cards.at(1);
      final third = cards.at(2);
      const gap = 16.0;
      final itemWidth = (gridWidth - gap) / 2;
      expect(tester.getSize(first).width, closeTo(itemWidth, 0.5));
      expect(
        tester.getTopLeft(first).dy,
        closeTo(tester.getTopLeft(second).dy, 0.5),
      );
      expect(
        tester.getTopLeft(third).dy,
        greaterThan(tester.getTopLeft(first).dy + 20),
      );
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets(
    '1280x800 laptop: minimal sidebar and full-width workspace cards',
    (tester) async {
      debugDefaultTargetPlatformOverride = TargetPlatform.linux;
      try {
        _useSize(tester, const Size(1280, 800));
        final settings = await _settings();
        await _pumpApp(tester, settings, const Size(1280, 800));

        expect(tester.takeException(), isNull);
        expect(find.byKey(const ValueKey('nav-side')), findsOneWidget);
        expect(find.byKey(const ValueKey('nav-rail')), findsNothing);
        expect(find.byKey(const ValueKey('nav-bottom')), findsNothing);
        expect(
          tester.getSize(find.byKey(const ValueKey('nav-side'))).width,
          closeTo(OdeBreakpoints.sidebarWidth(1280), 0.5),
        );

        expect(find.byKey(const ValueKey('home-tools')), findsNothing);
        expect(find.byKey(const ValueKey('home-footer')), findsNothing);
        await _openToolsGrid(tester);
        final available = 1280 - OdeBreakpoints.sidebarWidth(1280) - 2 * 24;
        expect(
          tester.getSize(find.byKey(const ValueKey('tools-page'))).width,
          closeTo(available, 0.5),
        );
        final grid = find.byKey(const ValueKey('tools-link-grid'));
        expect(tester.getSize(grid).width, closeTo(available, 0.5));
        expect(tester.takeException(), isNull);
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    },
  );

  testWidgets(
    '1920x1080 and 2560x1440 desktops expand cards/grids beyond 1120px',
    (tester) async {
      debugDefaultTargetPlatformOverride = TargetPlatform.linux;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      try {
        final widths = <double>[];
        for (final size in const [Size(1920, 1080), Size(2560, 1440)]) {
          await tester.pumpWidget(const SizedBox.shrink());
          final settings = await _settings();
          await _pumpApp(tester, settings, size);

          expect(tester.takeException(), isNull, reason: '$size shell');
          expect(find.byKey(const ValueKey('nav-side')), findsOneWidget);
          expect(
            tester.getSize(find.byKey(const ValueKey('nav-side'))).width,
            closeTo(OdeBreakpoints.sidebarWidth(size.width), 0.5),
            reason: '$size sidebar',
          );

          await _openToolsGrid(tester);
          final gridWidth = tester
              .getSize(find.byKey(const ValueKey('tools-link-grid')))
              .width;
          final expected =
              size.width - OdeBreakpoints.sidebarWidth(size.width) - 2 * 32;
          expect(gridWidth, closeTo(expected, 0.5), reason: '$size grid');
          expect(gridWidth, greaterThan(1120), reason: '$size grid > 1120');
          expect(tester.takeException(), isNull, reason: '$size tools grid');
          widths.add(gridWidth);
        }
        // The wider monitor gets the difference, not a fixed 1120 px cap.
        expect(widths[1] - widths[0], closeTo(2560 - 1920, 0.5));
        expect(OdeBreakpoints.fluidScale(1920), closeTo(1.12, 0.0001));
        expect(OdeBreakpoints.fluidScale(2560), closeTo(1.12, 0.0001));
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    },
  );

  testWidgets(
    'all eight palettes switch cleanly without contrast regressions',
    (tester) async {
      _useSize(tester, const Size(1280, 800));
      final settings = await _settings();
      await _pumpApp(tester, settings, const Size(1280, 800));
      expect(tester.takeException(), isNull);

      for (final palette in OdePalette.all) {
        await settings.setPalette(palette.id);
        await tester.pumpAndSettle();
        expect(tester.takeException(), isNull, reason: palette.id);

        final context = tester.element(
          find.byKey(const ValueKey('solve-home')),
        );
        final theme = Theme.of(context);
        final colors = theme.extension<OdeColors>()!;
        final expected = OdeColors.themed(
          palette: palette,
          dark: palette.isDark,
        );
        expect(
          theme.brightness,
          palette.isDark ? Brightness.dark : Brightness.light,
          reason: palette.id,
        );
        expect(colors.background, expected.background, reason: palette.id);
        expect(colors.card, expected.card, reason: palette.id);
        expect(
          _contrast(colors.text, colors.card),
          greaterThanOrEqualTo(4.5),
          reason: '${palette.id} text/card',
        );
        expect(
          _contrast(colors.muted, colors.background),
          greaterThanOrEqualTo(4.5),
          reason: '${palette.id} muted/background',
        );
      }

      expect(OdePalette.all.map((palette) => palette.id).toList(), [
        'indigo',
        'catppuccin',
        'dracula',
        'nord',
        'gruvbox',
        'tokyo_night',
        'paper',
        'frost',
      ]);
    },
  );

  testWidgets(
    'RTL and LTR mirror cleanly across all six locales at phone and laptop',
    (tester) async {
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final problems = <String>[];
      for (final size in const [Size(360, 800), Size(1280, 800)]) {
        for (final language in _locales) {
          for (final page in const [0, 22]) {
            final settings = await _settings(
              locale: Locale(language),
              page: page,
            );
            await _pumpApp(tester, settings, size);
            final label =
                '$language/${size.width.toInt()}x${size.height.toInt()}/page $page';
            final error = tester.takeException();
            if (error != null) {
              problems.add('$label initial: $error');
              await tester.pumpWidget(const SizedBox.shrink());
              continue;
            }
            final direction = Directionality.of(
              tester.element(find.byKey(const ValueKey('app-header'))),
            );
            final expectedDirection = language == 'fa'
                ? TextDirection.rtl
                : TextDirection.ltr;
            if (direction != expectedDirection) {
              problems.add('$label direction $direction != $expectedDirection');
            }
            if (page == 0) {
              for (var i = 0; i < 4; i++) {
                await tester.drag(
                  find.byKey(const ValueKey('home-scroll')),
                  const Offset(0, -300),
                );
                await tester.pump();
              }
              expect(find.byKey(const ValueKey('home-footer')), findsNothing);
            } else {
              final l10n = L10n(Locale(language));
              await _scrollUntilVisible(
                tester,
                find.text(l10n.t('ui.restore_defaults_2')),
              );
            }
            final scrollError = tester.takeException();
            if (scrollError != null) {
              problems.add('$label scrolled: $scrollError');
            }
            await tester.pumpWidget(const SizedBox.shrink());
          }
        }
      }
      expect(problems, isEmpty, reason: problems.join('\n'));
    },
  );
}
