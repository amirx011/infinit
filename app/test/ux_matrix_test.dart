import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';

import 'support/ux_harness.dart';

/// The visual matrix from the redesign plan: phone, tablet and desktop in
/// light and dark, in English, Persian and German.
///
/// Goldens are pixel comparisons, so they only run on Linux with the bundled
/// fonts, and they must be regenerated after an intentional visual change:
///
///   flutter test --update-goldens test/ux_matrix_test.dart
///
/// "Desktop" here is 1280 dp: wide enough for the shell to show its inline
/// search, still narrow enough that the sidebar is hidden. The sidebar carries
/// the engine version, which would otherwise pin every desktop golden to a
/// build number. The 1440 dp desktop with the sidebar is captured as a review
/// image in `reports/ux/after/`.
const _sizes = <String, Size>{
  'phone': phoneSize,
  'tablet': tabletSize,
  'desktop': Size(1280, 900),
};

const _locales = ['en', 'fa', 'de'];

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

  testWidgets('the six area cards share one height in Persian', (tester) async {
    final settings = await uxSettings(locale: const Locale('fa'), dark: true);
    await pumpApp(tester, settings, desktopSize);

    final l10n = L10n(const Locale('fa'));
    final heights = <double>{};
    for (final key in const [
      'ui.area.de',
      'ui.area.calculus',
      'ui.area.linalg',
      'ui.area.applications',
      'ui.area.geometry',
      'ui.area.workbenches',
    ]) {
      final title = find.text(l10n.t(key));
      expect(title, findsOneWidget, reason: key);
      final card = find.ancestor(of: title, matching: find.byType(Material));
      heights.add(tester.getSize(card.first).height);
    }
    // A one-line blurb used to make its card shorter than the rest.
    expect(heights, hasLength(1), reason: 'card heights: $heights');
  });

  testWidgets('the home examples open their workbenches with their values', (
    tester,
  ) async {
    final settings = await uxSettings(locale: const Locale('en'));
    await pumpApp(tester, settings, desktopSize);
    await tester.pumpAndSettle();

    List<String?> fieldTexts() => tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();

    Future<void> openRow(String label) async {
      var row = find.text(label);
      if (row.evaluate().isEmpty) {
        // Returning from a workbench rebuilds the home page with the list
        // collapsed again.
        final toggle = find.byKey(const ValueKey('home-examples-toggle'));
        await tester.ensureVisible(toggle);
        await tester.pumpAndSettle();
        await tester.tap(toggle);
        await tester.pumpAndSettle();
        row = find.text(label);
      }
      await tester.ensureVisible(row);
      await tester.pumpAndSettle();
      await tester.tap(row);
      await tester.pumpAndSettle();
      expect(find.text('Show the answer and steps'), findsOneWidget);
    }

    Future<void> backHome() async {
      await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
      await tester.pumpAndSettle();
    }

    await openRow('Determinant');
    expect(fieldTexts(), containsAll(<String>['1', '2', '3', '4']));
    await backHome();

    await openRow('Matrix inverse');
    expect(fieldTexts(), containsAll(<String>['2', '1', '1']));
    await backHome();

    await openRow('Euler method');
    expect(fieldTexts(), contains('x + y'));
    await backHome();

    await openRow('Triangle solver');
    expect(fieldTexts(), containsAll(<String>['3', '4', '5']));
  });

  testWidgets('the matrix ran with the bundled fonts', (tester) async {
    expect(Platform.isLinux, isTrue);
    expect(Directory('assets/fonts').existsSync(), isTrue);
  });
}
