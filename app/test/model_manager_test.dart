import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/pages/model_manager_page.dart';
import 'package:infinit/src/recognition/model_repository.dart';
import 'package:infinit/src/theme.dart';

Widget _host({Locale locale = const Locale('en'), double width = 800}) =>
    MaterialApp(
      theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
      home: ModelManagerPage(
        l10n: L10n(locale),
        repository: FakeModelRepository(delay: Duration.zero),
        desktop: false,
        preview: true,
      ),
      builder: (context, child) => Center(
        child: SizedBox(width: width, child: child),
      ),
    );

void _size(WidgetTester tester, Size size) {
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the list shows the built-in scanner and the packages', (
    tester,
  ) async {
    _size(tester, const Size(820, 1500));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.text('Template scanner'), findsOneWidget);
    expect(find.text('pix2text-mfr (int8)'), findsOneWidget);
    expect(find.text('pix2text-mfr (fp32)'), findsOneWidget);
    expect(find.text('Active'), findsOneWidget);
    expect(find.text('Available'), findsOneWidget);
    expect(find.text('Incompatible'), findsOneWidget);

    // The measured number is shown as measured, with its metric.
    expect(find.textContaining('oracle@3 (25/124)'), findsOneWidget);
    expect(find.text('31 MB'), findsOneWidget);
  });

  testWidgets('install then activate moves the active badge', (tester) async {
    _size(tester, const Size(820, 1500));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    await tester.tap(find.text('Install'));
    await tester.pumpAndSettle();
    expect(find.text('Installed'), findsOneWidget);
    expect(find.text('Set active'), findsOneWidget);

    await tester.tap(find.text('Set active'));
    await tester.pumpAndSettle();

    // The licence gate names the licence before anything changes.
    expect(find.text('Licence before activation'), findsOneWidget);
    expect(find.textContaining('listed as MIT'), findsOneWidget);
    await tester.tap(
      find.descendant(
        of: find.byType(AlertDialog),
        matching: find.widgetWithText(FilledButton, 'Set active'),
      ),
    );
    await tester.pumpAndSettle();

    // Two models now carry a badge in the active slot: the new one is Active
    // and the built-in scanner becomes Installed.
    expect(find.text('Active'), findsOneWidget);
    expect(find.text('Installed'), findsOneWidget);
  });

  testWidgets('the installed packages report their disk use', (tester) async {
    _size(tester, const Size(820, 1500));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    // Only the built-in template scanner is installed at first.
    expect(find.textContaining('on disk'), findsOneWidget);
    expect(find.textContaining('MB'), findsWidgets);
  });

  testWidgets('cancelling the licence gate changes nothing', (tester) async {
    _size(tester, const Size(820, 1500));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    await tester.tap(find.text('Install'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Set active'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Cancel').last);
    await tester.pumpAndSettle();

    expect(find.text('Active'), findsOneWidget);
  });

  testWidgets('an incompatible package explains itself and offers no install', (
    tester,
  ) async {
    _size(tester, const Size(820, 1700));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.textContaining('8 GB target allows'), findsOneWidget);
    // One install button: the int8 package. The fp32 card has none.
    expect(find.text('Install'), findsOneWidget);
  });

  testWidgets('test speed reports the measured time', (tester) async {
    _size(tester, const Size(820, 1500));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    await tester.tap(find.text('Test speed').first);
    await tester.pumpAndSettle();
    expect(find.textContaining('Measured on this machine'), findsOneWidget);
  });

  testWidgets('the preview notice is not hidden', (tester) async {
    _size(tester, const Size(820, 1500));
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();
    expect(find.textContaining('Preview: this screen'), findsOneWidget);
  });

  testWidgets('the screen renders in Persian at a phone width', (tester) async {
    _size(tester, const Size(360, 1600));

    await tester.pumpWidget(_host(locale: const Locale('fa'), width: 360));
    await tester.pumpAndSettle();

    expect(find.text('مدل‌های تشخیص'), findsWidgets);
    expect(find.text('نصب'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  test('the fake repository refuses to remove the built-in scanner', () async {
    final repo = FakeModelRepository(delay: Duration.zero);
    await expectLater(
      repo.remove('builtin'),
      throwsA(
        isA<ModelActionException>().having(
          (error) => error.messageKey,
          'messageKey',
          'ui.model_builtin_cannot_be_removed',
        ),
      ),
    );
  });
}
