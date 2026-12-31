import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/domains/calculus/pages/domain_range_page.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<void> _awaitFinder(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The expected widget did not arrive within 4 seconds.');
}

Finder _mathText(String text) => find.byWidgetPredicate(
  (widget) => widget is MathText && widget.text == text,
);

Widget _host(Widget child) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Scaffold(
    body: SingleChildScrollView(
      padding: const EdgeInsets.all(24),
      child: child,
    ),
  ),
);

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
      _host(
        CurvePlot(
          engine: NativeEngine.instance,
          // An unclosed bracket parses as an error, so the plot fails the
          // same way a pathological function would.
          expression: 'sin(',
          l10n: const L10n(Locale('en')),
        ),
      ),
    );

    await _awaitFinder(tester, find.byType(ErrorBanner));

    expect(find.byType(ErrorBanner), findsOneWidget);
    expect(find.text('The plot could not be drawn'), findsOneWidget);
    expect(find.text('Try again'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('an ODE solution error key is shown translated', (tester) async {
    const l10n = L10n(Locale('en'));
    await tester.pumpWidget(
      _host(
        OdeSolutionPlot(
          engine: NativeEngine.instance,
          // A first-order equation is below the numeric solution plot's
          // supported order; the engine reports the key plot.numeric_order.
          expression: "y' = y",
          l10n: l10n,
        ),
      ),
    );

    final message = l10n.t('plot.numeric_order');
    expect(message, isNot('plot.numeric_order'));
    await _awaitFinder(tester, _mathText(message));

    expect(_mathText(message), findsOneWidget);
    expect(_mathText('plot.numeric_order'), findsNothing);
  });

  testWidgets('a surface plot error key is shown translated', (tester) async {
    const l10n = L10n(Locale('en'));
    await tester.pumpWidget(
      _host(
        SurfacePlot(
          engine: NativeEngine.instance,
          expression: 'x^2 + y^2',
          // The engine rejects an inverted sampling window with
          // plot.empty_window, which must reach the reader in words.
          xmin: 4,
          xmax: -4,
          l10n: l10n,
        ),
      ),
    );

    final message = l10n.t('plot.empty_window');
    expect(message, isNot('plot.empty_window'));
    await _awaitFinder(tester, _mathText(message));

    expect(_mathText(message), findsOneWidget);
    expect(_mathText('plot.empty_window'), findsNothing);
  });

  testWidgets('a domain scan error key is shown translated', (tester) async {
    const l10n = L10n(Locale('en'));
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(
      _host(
        DomainRangePage(
          engine: NativeEngine.instance,
          l10n: l10n,
          // The parser rejects the open bracket and the engine reports
          // plot.failed instead of a localized sentence.
          initial: 'sin(',
        ),
      ),
    );
    await tester.pump();

    final button = find.text(l10n.t('ui.find_domain_and_range'));
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await tester.pump();

    final message = l10n.t('plot.failed');
    expect(message, isNot('plot.failed'));
    await _awaitFinder(tester, _mathText(message));

    expect(_mathText(message), findsOneWidget);
    expect(_mathText('plot.failed'), findsNothing);
  });
}
