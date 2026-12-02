import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/pages/licenses_page.dart';
import 'package:infinit/src/theme.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the page lists the app, fonts, models and packages', (
    tester,
  ) async {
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
    expect(find.text('pix2text-mfr (int8)'), findsOneWidget);
    expect(find.text('MIT'), findsWidgets);
    expect(find.text('Bundled'), findsWidgets);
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
}
