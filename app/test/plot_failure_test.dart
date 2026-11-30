import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/charts.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/native_engine.dart';
import 'package:infinit/src/theme.dart';
import 'package:infinit/src/widgets.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('a plot that cannot sample offers a retry, not a dead end', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(900, 900);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            padding: const EdgeInsets.all(24),
            child: CurvePlot(
              engine: NativeEngine.instance,
              // An unclosed bracket parses as an error, so the plot fails the
              // same way a pathological function would.
              expression: 'sin(',
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );

    for (var attempt = 0; attempt < 40; attempt++) {
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pump();
      if (find.byType(ErrorBanner).evaluate().isNotEmpty) break;
    }

    expect(find.byType(ErrorBanner), findsOneWidget);
    expect(find.text('The plot could not be drawn'), findsOneWidget);
    expect(find.text('Try again'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });
}
