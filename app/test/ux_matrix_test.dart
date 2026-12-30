import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';

import 'support/ux_harness.dart';

/// The visual matrix from the redesign plan: phone, tablet and desktop in
/// light and dark, in English and German. Persian RTL behaviour is covered
/// by semantic widget tests rather than duplicated pixel goldens.
///
/// Goldens are pixel comparisons, so they only run on Linux with the bundled
/// fonts, and they must be regenerated after an intentional visual change:
///
///   flutter test --update-goldens test/ux_matrix_test.dart
///
/// "Desktop" here is 1280 dp: the breakpoint at 1024 dp shows the collapsible
/// sidebar and inline search, matching the expanded shell tier.
const _sizes = <String, Size>{
  'phone': phoneSize,
  'tablet': tabletSize,
  'desktop': Size(1280, 900),
};

const _locales = ['en', 'de'];

Future<void> _check(
  WidgetTester tester,
  String screen,
  String sizeName,
  Size size,
  String language,
  bool dark, {
  int startPage = 0,
}) async {
  final settings = await uxSettings(
    locale: Locale(language),
    dark: dark,
    startPage: startPage,
  );
  await pumpApp(tester, settings, size);
  await expectLater(
    find.byKey(shotKey),
    matchesGoldenFile(
      'goldens/matrix/$screen-$sizeName-$language-${dark ? 'dark' : 'light'}.png',
    ),
  );
  await tester.pumpWidget(const SizedBox.shrink());
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    await loadUxFonts();
    I18n.instance = await I18n.load();
    // The blink phase of a focused cursor depends on wall-clock timing, which
    // made the workbench goldens differ by a caret between local runs and CI.
    EditableText.debugDeterministicCursor = true;
  });
  tearDownAll(() => EditableText.debugDeterministicCursor = false);
  setUp(guardLayoutErrors);

  testWidgets('home: every size, theme and language', (tester) async {
    for (final entry in _sizes.entries) {
      for (final language in _locales) {
        for (final dark in const [false, true]) {
          await _check(tester, 'home', entry.key, entry.value, language, dark);
        }
      }
    }
  });

  testWidgets('a workbench: input pane and empty answer', (tester) async {
    for (final entry in _sizes.entries) {
      for (final dark in const [false, true]) {
        await _check(
          tester,
          'workbench',
          entry.key,
          entry.value,
          'en',
          dark,
          startPage: 2,
        );
      }
    }
  });

  testWidgets('settings: every size, light and dark', (tester) async {
    for (final entry in _sizes.entries) {
      for (final dark in const [false, true]) {
        await _check(
          tester,
          'settings',
          entry.key,
          entry.value,
          'en',
          dark,
          startPage: 22,
        );
      }
    }
  });

  testWidgets('the seven Tools branch chips share one height in Persian', (
    tester,
  ) async {
    final settings = await uxSettings(locale: const Locale('fa'), dark: true);
    await pumpApp(tester, settings, desktopSize);

    final l10n = L10n(const Locale('fa'));
    await tester.tap(
      find
          .descendant(
            of: find.byKey(const ValueKey('nav-side')),
            matching: find.text(l10n.t('ui.tools')),
          )
          .first,
    );
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);

    const branches = [
      ('calculus', 'ui.area.calculus'),
      ('de', 'ui.area.de'),
      ('linalg', 'ui.area.linalg'),
      ('geometry', 'ui.area.geometry'),
      ('discrete', 'ui.area.discrete'),
      ('probability', 'ui.area.probability'),
      ('visual3d', 'ui.home.visual3d'),
    ];
    final heights = <double>{};
    for (final (id, key) in branches) {
      final chip = find.byKey(ValueKey('tools-branch-$id'));
      expect(chip, findsOneWidget, reason: key);
      final title = find.descendant(of: chip, matching: find.text(l10n.t(key)));
      expect(title, findsOneWidget, reason: key);
      heights.add(tester.getSize(chip).height);
    }
    expect(heights, hasLength(1), reason: 'chip heights: $heights');
  });

  testWidgets('the matrix ran with the bundled fonts', (tester) async {
    expect(Platform.isLinux, isTrue);
    expect(Directory('assets/fonts').existsSync(), isTrue);
  });
}
