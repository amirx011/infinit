// Responsive UI QA matrix.
//
// Every surface is checked against all eight themes plus High Contrast, all
// six locales (including RTL Persian), and the nine explicit widths 320, 360,
// 390, 768, 1024, 1280, 1360, 1920 and 2560. Each test below locks one axis of
// that matrix and fails on the first layout exception or overflow reported by
// the framework.

import 'dart:math' as math;

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/breakpoints.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/domains/geometry/widgets/solid_preview.dart';

const _widths = <double>[320, 360, 390, 768, 1024, 1280, 1360, 1920, 2560];
const _locales = <String>['en', 'fa', 'de', 'es', 'fr', 'ru'];

double _heightFor(double width) => width < 600 ? 640 : 900;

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
  String language = 'en',
  int page = 0,
}) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(Locale(language));
  await settings.setStartPage(page);
  return settings;
}

void _registerViewReset(WidgetTester tester) {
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

Future<void> _disposeApp(WidgetTester tester) async {
  await tester.pumpWidget(const SizedBox.shrink());
  // Workbenches may start a plot request on their first build; give the
  // engine call a chance to finish or time out before the next screen.
  await tester.pump(const Duration(minutes: 2));
}

Future<List<String>> _captureErrors(Future<void> Function() body) async {
  final errors = <String>[];
  final previous = FlutterError.onError;
  FlutterError.onError = (details) => errors.add(details.exceptionAsString());
  try {
    await body();
  } finally {
    FlutterError.onError = previous;
  }
  return errors;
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

Future<void> _openSettings(WidgetTester tester) async {
  tester.state<HomeScreenState>(find.byType(HomeScreen)).openSettings();
  await tester.pumpAndSettle();
}

Future<void> _scrollHome(WidgetTester tester, {int steps = 3}) async {
  for (var i = 0; i < steps; i++) {
    final scroll = find.byKey(const ValueKey('home-scroll'));
    if (scroll.evaluate().isEmpty) return;
    await tester.drag(scroll, const Offset(0, -320));
    await tester.pump();
  }
}

Widget _chartApp({
  required Widget child,
  required OdePalette palette,
  required bool highContrast,
  String language = 'en',
}) {
  return MaterialApp(
    locale: Locale(language),
    supportedLocales: const [
      Locale('en'),
      Locale('fa'),
      Locale('de'),
      Locale('es'),
      Locale('fr'),
      Locale('ru'),
    ],
    localizationsDelegates: const [
      GlobalMaterialLocalizations.delegate,
      GlobalWidgetsLocalizations.delegate,
      GlobalCupertinoLocalizations.delegate,
    ],
    theme: buildOdeTheme(
      dark: palette.isDark,
      palette: palette,
      highContrast: highContrast,
    ),
    home: Directionality(
      textDirection: language == 'fa'
          ? TextDirection.rtl
          : TextDirection.ltr,
      child: Scaffold(body: SingleChildScrollView(child: child)),
    ),
  );
}

PlotSpec _sampleSpec(Color color) => PlotSpec(
  series: [
    PlotSeries(
      xs: const [0, 1, 2, 3],
      ys: const [0, 0.75, 2.4, 3],
      color: color,
      label: 'curve',
    ),
  ],
  xMin: 0,
  xMax: 3,
  yMin: 0,
  yMax: 3,
  xLabel: 'x',
  yLabel: 'y',
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('all nine responsive widths render every shell destination', (
    tester,
  ) async {
    _registerViewReset(tester);
    final problems = <String>[];
    final l10n = const L10n(Locale('en'));

    for (final width in _widths) {
      final size = Size(width, _heightFor(width));
      debugDefaultTargetPlatformOverride = width < 1024
          ? TargetPlatform.android
          : TargetPlatform.linux;
      try {
        final settings = await _settings();
        final errors = await _captureErrors(() async {
          await _pumpApp(tester, settings, size);
        });
        void add(String step, List<String> found) {
          for (final message in found) {
            problems.add('${width.toInt()}dp $step: $message');
          }
        }

        add('home', errors);
        if (width < OdeBreakpoints.compact) {
          expect(
            find.byKey(const ValueKey('nav-bottom')),
            findsOneWidget,
            reason: '${width.toInt()} bottom nav',
          );
        } else if (width < OdeBreakpoints.medium) {
          expect(
            find.byKey(const ValueKey('nav-rail')),
            findsOneWidget,
            reason: '${width.toInt()} rail',
          );
        } else {
          expect(
            find.byKey(const ValueKey('nav-side')),
            findsOneWidget,
            reason: '${width.toInt()} sidebar',
          );
        }
        expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);

        final homeScrollErrors = await _captureErrors(() => _scrollHome(tester));
        add('home scroll', homeScrollErrors);

        final toolsErrors = await _captureErrors(
          () => _openDestination(tester, l10n.t('ui.tools')),
        );
        add('tools', toolsErrors);
        expect(
          find.byKey(const ValueKey('tools-page')),
          findsOneWidget,
          reason: '${width.toInt()} tools',
        );
        expect(
          find.byKey(const ValueKey('tools-branch-calculus')),
          findsOneWidget,
        );
        final toolsScrollErrors = await _captureErrors(
          () => _scrollHome(tester, steps: 2),
        );
        add('tools scroll', toolsScrollErrors);

        final notebookErrors = await _captureErrors(
          () => _openDestination(tester, l10n.t('ui.notebook')),
        );
        add('notebook', notebookErrors);
        expect(
          find.byKey(const ValueKey('notebook')),
          findsOneWidget,
          reason: '${width.toInt()} notebook',
        );

        final libraryErrors = await _captureErrors(
          () => _openDestination(tester, l10n.t('ui.library')),
        );
        add('library', libraryErrors);
        expect(
          find.byKey(const ValueKey('saved')),
          findsOneWidget,
          reason: '${width.toInt()} library',
        );

        final settingsErrors = await _captureErrors(() => _openSettings(tester));
        add('settings', settingsErrors);
        expect(
          find.byKey(const ValueKey('settings')),
          findsOneWidget,
          reason: '${width.toInt()} settings',
        );
        final settingsScrollErrors = await _captureErrors(
          () => _scrollHome(tester, steps: 3),
        );
        add('settings scroll', settingsScrollErrors);

        await _disposeApp(tester);
        expect(
          tester.takeException(),
          isNull,
          reason: '${width.toInt()} left an exception behind',
        );
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    }

    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets(
    'all eight palettes plus High Contrast stay valid at every width',
    (tester) async {
      _registerViewReset(tester);
      debugDefaultTargetPlatformOverride = TargetPlatform.linux;
      try {
        final settings = await _settings();
        await _pumpApp(tester, settings, const Size(390, 640));
        final problems = <String>[];

        for (final palette in OdePalette.all) {
          await settings.setPalette(palette.id);
          await tester.pumpAndSettle();
          for (final width in _widths) {
            tester.view.physicalSize = Size(width, _heightFor(width));
            await tester.pumpAndSettle();
            final context = tester.element(
              find.byKey(const ValueKey('solve-home')),
            );
            final theme = Theme.of(context);
            final colors = theme.extension<OdeColors>()!;
            final expected = OdeColors.themed(
              palette: palette,
              dark: palette.isDark,
            );
            final tag =
                '${palette.id}/${palette.isDark ? 'dark' : 'light'}@${width.toInt()}';
            if (theme.brightness !=
                (palette.isDark ? Brightness.dark : Brightness.light)) {
              problems.add('$tag brightness');
            }
            if (colors.background != expected.background ||
                colors.card != expected.card ||
                colors.text != expected.text) {
              problems.add('$tag palette tokens mismatch');
            }
            if (_contrast(colors.text, colors.card) < 4.5 ||
                _contrast(colors.muted, colors.background) < 4.5) {
              problems.add('$tag contrast');
            }
            final error = tester.takeException();
            if (error != null) problems.add('$tag $error');
          }
        }

        for (final palette in OdePalette.all) {
          await settings.setPalette(palette.id);
          await settings.setHighContrast(true);
          await tester.pumpAndSettle();
          for (final width in _widths) {
            tester.view.physicalSize = Size(width, _heightFor(width));
            await tester.pumpAndSettle();
            final context = tester.element(
              find.byKey(const ValueKey('solve-home')),
            );
            final theme = Theme.of(context);
            final colors = theme.extension<OdeColors>()!;
            final expected = OdeColors.themed(
              palette: palette,
              dark: palette.isDark,
              highContrast: true,
            );
            final tag =
                '${palette.id}/hc@${width.toInt()}';
            if (colors.background != expected.background ||
                colors.card != expected.card ||
                colors.text != expected.text ||
                colors.line != expected.line) {
              problems.add('$tag high-contrast tokens mismatch');
            }
            if (_contrast(colors.text, colors.card) < 4.5 ||
                _contrast(colors.muted, colors.background) < 4.5) {
              problems.add('$tag high-contrast ratio');
            }
            final error = tester.takeException();
            if (error != null) problems.add('$tag $error');
          }
          await settings.setHighContrast(false);
          await tester.pumpAndSettle();
        }

        await _disposeApp(tester);
        expect(problems, isEmpty, reason: problems.join('\n'));
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    },
  );

  testWidgets('all six locales fit every responsive width and keep direction', (
    tester,
  ) async {
    _registerViewReset(tester);
    final problems = <String>[];

    for (final language in _locales) {
      final l10n = L10n(Locale(language));
      for (final width in _widths) {
        final size = Size(width, _heightFor(width));
        debugDefaultTargetPlatformOverride = width < 1024
            ? TargetPlatform.android
            : TargetPlatform.linux;
        try {
          final settings = await _settings(language: language);
          final label = '$language/${width.toInt()}dp';
          final errors = await _captureErrors(() async {
            await _pumpApp(tester, settings, size);
          });
          void add(String step, List<String> found) {
            for (final message in found) {
              problems.add('$label $step: $message');
            }
          }

          add('home', errors);
          final direction = Directionality.of(
            tester.element(find.byKey(const ValueKey('app-header'))),
          );
          final expectedDirection = language == 'fa'
              ? TextDirection.rtl
              : TextDirection.ltr;
          if (direction != expectedDirection) {
            problems.add('$label direction $direction');
          }
          add(
            'home scroll',
            await _captureErrors(() => _scrollHome(tester, steps: 3)),
          );

          add(
            'tools',
            await _captureErrors(
              () => _openDestination(tester, l10n.t('ui.tools')),
            ),
          );
          if (find.byKey(const ValueKey('tools-page')).evaluate().isEmpty) {
            problems.add('$label tools page missing');
          }
          add(
            'tools scroll',
            await _captureErrors(() => _scrollHome(tester, steps: 2)),
          );

          add(
            'notebook',
            await _captureErrors(
              () => _openDestination(tester, l10n.t('ui.notebook')),
            ),
          );
          if (find.byKey(const ValueKey('notebook')).evaluate().isEmpty) {
            problems.add('$label notebook missing');
          }

          add(
            'library',
            await _captureErrors(
              () => _openDestination(tester, l10n.t('ui.library')),
            ),
          );
          if (find.byKey(const ValueKey('saved')).evaluate().isEmpty) {
            problems.add('$label library missing');
          }

          add(
            'settings',
            await _captureErrors(() => _openSettings(tester)),
          );
          if (find.byKey(const ValueKey('settings')).evaluate().isEmpty) {
            problems.add('$label settings missing');
          }
          add(
            'settings scroll',
            await _captureErrors(() => _scrollHome(tester, steps: 3)),
          );

          await _disposeApp(tester);
          final leftover = tester.takeException();
          if (leftover != null) problems.add('$label leftover: $leftover');
        } finally {
          debugDefaultTargetPlatformOverride = null;
        }
      }
    }

    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('workbenches and 3D pages fit every width in LTR and RTL', (
    tester,
  ) async {
    _registerViewReset(tester);
    // A calculus workbench, a matrix workbench, the implicit-surface page and
    // the solid-geometry preview each exercise a distinct form/chart layout.
    const pages = [2, 28, 206, 177];
    final problems = <String>[];

    Future<void> checkPage(
      double width,
      String language,
      int page,
    ) async {
      final size = Size(width, width < 600 ? 640 : 900);
      debugDefaultTargetPlatformOverride = width < 1024
          ? TargetPlatform.android
          : TargetPlatform.linux;
      try {
        final settings = await _settings(language: language, page: page);
        final label = '$language/${width.toInt()}dp/page $page';
        final errors = await _captureErrors(() async {
          await _pumpApp(tester, settings, size);
        });
        for (final message in errors) {
          problems.add('$label: $message');
        }
        final scrollErrors = await _captureErrors(
          () => _scrollHome(tester, steps: 2),
        );
        for (final message in scrollErrors) {
          problems.add('$label scroll: $message');
        }
        await _disposeApp(tester);
        final leftover = tester.takeException();
        if (leftover != null) problems.add('$label leftover: $leftover');
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    }

    for (final width in _widths) {
      for (final page in pages) {
        await checkPage(width, 'en', page);
      }
    }
    for (final width in const [320.0, 768.0, 1024.0, 1360.0, 2560.0]) {
      for (final page in pages) {
        await checkPage(width, 'fa', page);
      }
    }

    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets(
    'chart cards, fullscreen and 3D preview stay overflow-free across themes',
    (tester) async {
      _registerViewReset(tester);
      final problems = <String>[];
      const fa = L10n(Locale('fa'));

      Future<void> checkChart({
        required String name,
        required Widget Function(OdePalette palette) build,
        required OdePalette palette,
        required bool highContrast,
        required double width,
        required String language,
      }) async {
        final size = Size(width, _heightFor(width));
        tester.view.devicePixelRatio = 1;
        tester.view.physicalSize = size;
        final label =
            '$name/${palette.id}${highContrast ? '/hc' : ''}/${language == 'fa' ? 'rtl' : 'ltr'}@${width.toInt()}';
        final errors = await _captureErrors(() async {
          await tester.pumpWidget(
            _chartApp(
              palette: palette,
              highContrast: highContrast,
              language: language,
              child: Padding(
                padding: const EdgeInsets.all(12),
                child: build(palette),
              ),
            ),
          );
          await tester.pump();
          final plotCard = find.byType(PlotCard);
          if (plotCard.evaluate().isEmpty) {
            problems.add('$label missing PlotCard');
            return;
          }
          final context = tester.element(plotCard.first);
          final c = context.colors;
          final expected = OdeColors.themed(
            palette: palette,
            dark: palette.isDark,
            highContrast: highContrast,
          );
          if (c.card != expected.card || c.line != expected.line) {
            problems.add('$label chart palette mismatch');
          }
          final fullscreen = find.byKey(const ValueKey('plot-fullscreen'));
          if (fullscreen.evaluate().isEmpty) {
            problems.add('$label fullscreen action missing');
            return;
          }
          await tester.ensureVisible(fullscreen);
          await tester.pump();
          await tester.tap(fullscreen);
          await tester.pumpAndSettle();
          if (find.byIcon(Icons.fullscreen_exit_rounded).evaluate().isEmpty) {
            problems.add('$label fullscreen did not open');
            return;
          }
          await tester.tap(find.byIcon(Icons.fullscreen_exit_rounded));
          await tester.pumpAndSettle();
          if (find.byIcon(Icons.fullscreen_exit_rounded).evaluate().isNotEmpty) {
            problems.add('$label fullscreen did not close');
          }
        });
        for (final message in errors) {
          problems.add('$label: $message');
        }
        await tester.pumpWidget(const SizedBox.shrink());
      }

      Widget interactive(OdePalette palette) => InteractivePlot(
        spec: _sampleSpec(
          buildOdeTheme(
            dark: palette.isDark,
            palette: palette,
          ).extension<OdeColors>()!.accent,
        ),
        title: 'Sample plot',
        caption: 'Interactive caption',
        height: 300,
      );

      Widget zoomable(OdePalette palette) => ZoomableDiagramCard(
        title: 'Diagram',
        builder: (context, height) => Container(
          color: context.colors.cardAlt,
          alignment: Alignment.center,
          child: Text('diagram', style: Theme.of(context).textTheme.bodySmall),
        ),
        height: 300,
      );

      Widget solid(OdePalette palette) => SolidPreview(
        params: const {'solid': 'sphere', 'r': 2},
        l10n: fa,
        height: 300,
      );

      final builders = <String, Widget Function(OdePalette)>{
        'interactive-plot': interactive,
        'zoomable-diagram': zoomable,
        'solid-preview': solid,
      };

      for (final entry in builders.entries) {
        // Width sweep on the default palette.
        for (final width in _widths) {
          await checkChart(
            name: entry.key,
            build: entry.value,
            palette: OdePalette.indigo,
            highContrast: false,
            width: width,
            language: 'en',
          );
        }
        // Every palette and High Contrast at phone and desktop widths.
        for (final palette in OdePalette.all) {
          for (final highContrast in const [false, true]) {
            for (final width in const [320.0, 1360.0]) {
              await checkChart(
                name: entry.key,
                build: entry.value,
                palette: palette,
                highContrast: highContrast,
                width: width,
                language: 'en',
              );
            }
          }
        }
        // Persian RTL toolbar/caption fit at the narrowest and widest sizes.
        for (final width in const [320.0, 2560.0]) {
          await checkChart(
            name: entry.key,
            build: entry.value,
            palette: OdePalette.catppuccin,
            highContrast: false,
            width: width,
            language: 'fa',
          );
        }
      }

      expect(problems, isEmpty, reason: problems.join('\n'));
    },
  );
}
