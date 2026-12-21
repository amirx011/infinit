import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/about/pages/about_page.dart';
import 'package:infinit/src/features/about/pages/licenses_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the page lists the app, fonts and packages', (tester) async {
    tester.view.physicalSize = const Size(900, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: LicencesPage(l10n: const L10n(Locale('en'))),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('Licences'), findsWidgets);
    expect(find.textContaining('Apache License 2.0'), findsOneWidget);
    expect(find.text('Vazirmatn'), findsOneWidget);
    expect(find.text('Space Grotesk'), findsOneWidget);
    expect(find.text('three.js · React · htm'), findsOneWidget);
    expect(find.text('Native components'), findsOneWidget);
    expect(
      find.text('llama.cpp · ggml · ONNX Runtime · stb · OpenCV'),
      findsOneWidget,
    );
  });

  test('the native notice names every bundled runtime', () {
    final notices = File('assets/legal/NATIVE_NOTICES.txt').readAsStringSync();
    expect(notices, contains('llama.cpp'));
    expect(notices, contains('The ggml authors'));
    expect(notices, contains('ONNX Runtime'));
    expect(notices, contains('stb_image'));
    expect(notices, contains('OpenCV'));
    expect(notices, contains('Apache License'));
  });

  test('the study library notice names every bundled runtime', () {
    final notices = File('assets/legal/STUDY_NOTICES.txt').readAsStringSync();
    expect(notices, contains('three.js r187'));
    expect(notices, contains('React 18'));
    expect(notices, contains('htm 3.1.1'));
    expect(notices, contains('THE SOFTWARE IS PROVIDED "AS IS"'));
    expect(notices, contains('Apache License 2.0'));
  });

  testWidgets('the page renders in Persian without overflow', (tester) async {
    tester.view.physicalSize = const Size(390, 2000);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: LicencesPage(l10n: const L10n(Locale('fa'))),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('مجوزها'), findsWidgets);
    expect(find.text('فونت‌ها'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('About carries version and privacy but no licence card', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(900, 2000);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: AboutPage(
              l10n: const L10n(Locale('en')),
              engineVersion: '',
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('Third-party licences'), findsNothing);
    expect(find.textContaining('Version'), findsWidgets);
    expect(find.text('Works offline'), findsWidgets);
  });
}
