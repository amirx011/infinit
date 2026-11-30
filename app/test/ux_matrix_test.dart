import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';

import 'support/ux_harness.dart';

/// The visual matrix from the redesign plan: phone, tablet and desktop in
/// light and dark, in English, Persian, Arabic and German.
///
/// Goldens are pixel comparisons, so they only run on Linux with the bundled
/// fonts, and they must be regenerated after an intentional visual change:
///
///   flutter test --update-goldens test/ux_matrix_test.dart
///
/// "Desktop" here is 1280 dp: wide enough for the two-pane workbench, still
/// narrow enough that the shell hides its sidebar. The sidebar carries the
/// engine version, which would otherwise pin every desktop golden to a build
/// number. The 1440 dp desktop with the sidebar is captured as a review image
/// in `reports/ux/after/`.
const _sizes = <String, Size>{
  'phone': phoneSize,
  'tablet': tabletSize,
  'desktop': const Size(1280, 900),
};

const _locales = ['en', 'fa', 'ar', 'de'];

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
  });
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

  testWidgets('the matrix ran with the bundled fonts', (tester) async {
    expect(Platform.isLinux, isTrue);
    expect(Directory('assets/fonts').existsSync(), isTrue);
  });
}
