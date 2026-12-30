import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';
import 'package:infinit/src/features/scanner/flow/scan_confirm.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

import 'support/ux_harness.dart';

/// Widget rendering checks that do not depend on golden files, so the same
/// assertions run on Linux and Windows: layout without overflow, text
/// direction, localised labels, drawers, palette, sheets and painted pixels.
const _sizes = <String, Size>{
  'phone': phoneSize,
  'tablet': tabletSize,
  'desktop': desktopSize,
};

// A 1x1 transparent PNG, small enough to decode in a widget test.
final _pixel = Uint8List.fromList(const [
  0x89,
  0x50,
  0x4E,
  0x47,
  0x0D,
  0x0A,
  0x1A,
  0x0A,
  0x00,
  0x00,
  0x00,
  0x0D,
  0x49,
  0x48,
  0x44,
  0x52,
  0x00,
  0x00,
  0x00,
  0x01,
  0x00,
  0x00,
  0x00,
  0x01,
  0x08,
  0x06,
  0x00,
  0x00,
  0x00,
  0x1F,
  0x15,
  0xC4,
  0x89,
  0x00,
  0x00,
  0x00,
  0x0A,
  0x49,
  0x44,
  0x41,
  0x54,
  0x78,
  0x9C,
  0x63,
  0x00,
  0x01,
  0x00,
  0x00,
  0x05,
  0x00,
  0x01,
  0x0D,
  0x0A,
  0x2D,
  0xB4,
  0x00,
  0x00,
  0x00,
  0x00,
  0x49,
  0x45,
  0x4E,
  0x44,
  0xAE,
  0x42,
  0x60,
  0x82,
]);

ScanResult _reading({String expression = 'x+1=2', double confidence = 0.9}) {
  return ScanResult(
    expression: expression,
    latex: r'x + 1 = 2',
    kind: 'expression',
    parts: const {},
    confidence: confidence,
    width: 100,
    height: 60,
    lines: [expression],
    status: 'ok',
    parseValid: true,
  );
}

Future<void> _pumpScreen(
  WidgetTester tester, {
  required Size size,
  Locale locale = const Locale('en'),
  bool dark = false,
  int startPage = 0,
  double textScale = 1,
}) async {
  final settings = await uxSettings(
    locale: locale,
    dark: dark,
    textScale: textScale,
    startPage: startPage,
  );
  await pumpApp(tester, settings, size);
}

Future<void> _dispose(WidgetTester tester) async {
  await tester.pumpWidget(const SizedBox.shrink());
  await tester.pump();
}

/// Captures a few aggregate pixel facts from the app's repaint boundary.
Future<({int unique, double opaque, double luma})> _pixelStats(
  WidgetTester tester,
) async {
  final boundary = await shotBoundary(tester);
  final image = await tester.runAsync(() => boundary.toImage(pixelRatio: 1));
  expect(image, isNotNull, reason: 'toImage returned no frame');
  final frame = image!;
  final bytes = await tester.runAsync(
    () => frame.toByteData(format: ui.ImageByteFormat.rawRgba),
  );
  expect(bytes, isNotNull, reason: 'rawRgba returned no pixels');
  final data = bytes!.buffer.asUint8List();
  final colors = <int>{};
  var opaque = 0;
  var luma = 0.0;
  var samples = 0;
  // Sample an 11 x 11 grid; enough to catch a blank frame or a stale palette
  // without allocating a colour histogram for a 1080p frame.
  for (var gy = 0; gy < 11; gy++) {
    for (var gx = 0; gx < 11; gx++) {
      final x = (gx * (frame.width - 1) / 10).round();
      final y = (gy * (frame.height - 1) / 10).round();
      final i = (y * frame.width + x) * 4;
      final r = data[i];
      final g = data[i + 1];
      final b = data[i + 2];
      final a = data[i + 3];
      colors.add((r << 24) | (g << 16) | (b << 8) | a);
      if (a >= 250) opaque++;
      luma += 0.2126 * r + 0.7152 * g + 0.0722 * b;
      samples++;
    }
  }
  frame.dispose();
  return (
    unique: colors.length,
    opaque: opaque / samples,
    luma: luma / samples,
  );
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    await loadUxFonts();
    I18n.instance = await I18n.load();
    EditableText.debugDeterministicCursor = true;
  });
  tearDownAll(() => EditableText.debugDeterministicCursor = false);
  setUp(guardLayoutErrors);

  for (final entry in _sizes.entries) {
    testWidgets('home paints on ${entry.key} in light/dark and every locale', (
      tester,
    ) async {
      for (final language in const ['en', 'fa', 'de']) {
        for (final dark in const [false, true]) {
          final locale = Locale(language);
          final l10n = L10n(locale);
          await _pumpScreen(
            tester,
            size: entry.value,
            locale: locale,
            dark: dark,
          );
          expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
          expect(find.byKey(const ValueKey('home-notebook')), findsNothing);
          expect(find.byKey(const ValueKey('notebook')), findsNothing);
          expect(
            find
                    .byKey(const ValueKey('solve-2d-input'))
                    .evaluate()
                    .isNotEmpty ||
                find
                    .byKey(const ValueKey('solve-text-input'))
                    .evaluate()
                    .isNotEmpty,
            isTrue,
          );
          expect(find.text(l10n.t('ui.home')), findsWidgets);
          final direction = Directionality.of(
            tester.element(find.byType(Scaffold).first),
          );
          expect(
            direction,
            language == 'fa' ? TextDirection.rtl : TextDirection.ltr,
            reason: '$language on ${entry.key} dark=$dark',
          );
          await _dispose(tester);
        }
      }
    });
  }

  testWidgets(
    'the ODE workbench renders on all viewports without native core',
    (tester) async {
      for (final entry in _sizes.entries) {
        for (final dark in const [false, true]) {
          await _pumpScreen(
            tester,
            size: entry.value,
            dark: dark,
            startPage: 2,
          );
          expect(find.byKey(const ValueKey('ode-')), findsOneWidget);
          expect(
            find.text(L10n(const Locale('en')).t('ui.solve_equation')),
            findsWidgets,
          );
          await _dispose(tester);
        }
      }
    },
  );

  testWidgets('settings renders on phone and desktop in both themes', (
    tester,
  ) async {
    for (final size in const [phoneSize, desktopSize]) {
      for (final dark in const [false, true]) {
        await _pumpScreen(tester, size: size, dark: dark, startPage: 22);
        expect(find.byKey(const ValueKey('settings')), findsOneWidget);
        expect(
          find.text(L10n(const Locale('en')).t('ui.appearance_language')),
          findsWidgets,
        );
        await _dispose(tester);
      }
    }
  });

  testWidgets('notebook renders on phone and desktop in both themes', (
    tester,
  ) async {
    for (final size in const [phoneSize, desktopSize]) {
      for (final dark in const [false, true]) {
        await _pumpScreen(tester, size: size, dark: dark, startPage: 263);
        expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
        expect(
          find.text(L10n(const Locale('en')).t('ui.notebook')),
          findsWidgets,
        );
        await _dispose(tester);
      }
    }
  });

  testWidgets('assistant, saved and about screens paint without native core', (
    tester,
  ) async {
    for (final startPage in const [163, 164, 303]) {
      for (final dark in const [false, true]) {
        await _pumpScreen(
          tester,
          size: desktopSize,
          dark: dark,
          startPage: startPage,
        );
        expect(find.byKey(shotKey), findsOneWidget);
        expect(find.byType(Scaffold), findsWidgets);
        await _dispose(tester);
      }
    }
  });

  testWidgets('bottom navigation follows the reading direction', (
    tester,
  ) async {
    for (final language in const ['en', 'fa']) {
      final locale = Locale(language);
      final l10n = L10n(locale);
      await _pumpScreen(tester, size: phoneSize, locale: locale, dark: true);
      expect(find.byType(Drawer), findsNothing);
      final bar = find.byKey(const ValueKey('nav-bottom'));
      expect(bar, findsOneWidget);
      final keys = const ['ui.home', 'ui.tools', 'ui.notebook', 'ui.library'];
      final xs = <double>[];
      for (final key in keys) {
        final label = find.descendant(
          of: bar,
          matching: find.text(l10n.t(key)),
        );
        expect(label, findsOneWidget, reason: '$language/$key');
        xs.add(tester.getTopLeft(label).dx);
      }
      for (var i = 1; i < xs.length; i++) {
        if (language == 'fa') {
          expect(
            xs[i],
            lessThan(xs[i - 1]),
            reason: 'RTL destinations run right to left',
          );
        } else {
          expect(
            xs[i],
            greaterThan(xs[i - 1]),
            reason: 'LTR destinations run left to right',
          );
        }
      }
      await _dispose(tester);
    }
  });

  testWidgets('command palette opens with Ctrl+K and filters on desktop', (
    tester,
  ) async {
    await _pumpScreen(tester, size: desktopSize, dark: false);
    await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.keyK);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsOneWidget);
    final field = find.descendant(
      of: find.byType(Dialog),
      matching: find.byType(TextField),
    );
    await tester.enterText(field, 'Taylor');
    await tester.pumpAndSettle();
    expect(
      find.descendant(
        of: find.byType(Dialog),
        matching: find.textContaining('Taylor'),
      ),
      findsWidgets,
    );
    await tester.sendKeyEvent(LogicalKeyboardKey.escape);
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsNothing);
    await _dispose(tester);
  });

  testWidgets('scanner confirmation sheet paints sure and unsure readings', (
    tester,
  ) async {
    tester.view.devicePixelRatio = 1;
    tester.view.physicalSize = phoneSize;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    for (final entry in const [
      ('en', false, 0.9),
      ('fa', true, 0.9),
      ('fa', false, 0.2),
    ]) {
      final (language, dark, confidence) = entry;
      final locale = Locale(language);
      final l10n = L10n(locale);
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: dark),
          locale: locale,
          supportedLocales: const [Locale('en'), Locale('fa')],
          localizationsDelegates: const [
            GlobalMaterialLocalizations.delegate,
            GlobalWidgetsLocalizations.delegate,
            GlobalCupertinoLocalizations.delegate,
          ],
          home: Scaffold(
            body: Builder(
              builder: (context) => Center(
                child: FilledButton(
                  onPressed: () {
                    showScanConfirm(
                      context,
                      l10n: l10n,
                      result: _reading(confidence: confidence),
                      image: _pixel,
                    );
                  },
                  child: const Text('open'),
                ),
              ),
            ),
          ),
        ),
      );
      await tester.tap(find.text('open'));
      await tester.pumpAndSettle();
      expect(find.text(l10n.t('scan.confirm.title')), findsOneWidget);
      expect(find.text(l10n.t('scan.confirm.insert')), findsOneWidget);
      if (confidence < 0.55) {
        expect(find.text(l10n.t('scan.confirm.unsure')), findsOneWidget);
      }
      await tester.sendKeyEvent(LogicalKeyboardKey.escape);
      await tester.pumpAndSettle();
      await tester.pumpWidget(const SizedBox.shrink());
      await tester.pump();
    }
  });

  testWidgets('light and dark frames paint distinct non-blank pixels', (
    tester,
  ) async {
    await _pumpScreen(tester, size: phoneSize, dark: false);
    final light = await _pixelStats(tester);
    await _dispose(tester);
    await _pumpScreen(tester, size: phoneSize, dark: true);
    final dark = await _pixelStats(tester);
    await _dispose(tester);

    expect(light.unique, greaterThanOrEqualTo(6));
    expect(dark.unique, greaterThanOrEqualTo(6));
    expect(light.opaque, greaterThan(0.9));
    expect(dark.opaque, greaterThan(0.9));
    expect(light.luma, greaterThan(dark.luma + 30));
  });

  testWidgets('larger text scale keeps the Persian home free of overflow', (
    tester,
  ) async {
    for (final dark in const [false, true]) {
      await _pumpScreen(
        tester,
        size: phoneSize,
        locale: const Locale('fa'),
        dark: dark,
        textScale: 1.25,
      );
      expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
      expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
      expect(find.text(L10n(const Locale('fa')).t('ui.home')), findsWidgets);
      await _dispose(tester);
    }
  });
}
