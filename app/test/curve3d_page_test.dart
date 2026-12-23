// The space-curve page end to end: the native series arrives, the painter is
// attached and the point count is reported.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/domains/geometry/pages/curve3d_page.dart';
import 'package:infinit/src/domains/geometry/widgets/curve3d_plot.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The curve did not arrive within 8 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('the space-curve page draws its polyline', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: Curve3DPage(
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    await _waitFor(tester, find.byKey(const ValueKey('curve3d-ready')));
    expect(find.textContaining(RegExp(r'\d+ points')), findsOneWidget);
  });

  testWidgets('picking an example resets the curve variable to t', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: const Scaffold(
          body: SingleChildScrollView(
            child: Curve3DPage(
              engine: null,
              l10n: L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final variable = find.byWidgetPredicate(
      (w) => w is TextField && w.decoration?.labelText == 'Variable',
    );
    expect(variable, findsOneWidget);
    await tester.enterText(variable, 's');
    await tester.pump();
    expect(
      tester.widget<TextField>(variable).controller!.text,
      's',
    );

    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('(t, t^2, 0)'));
    await tester.pumpAndSettle();
    expect(
      tester.widget<TextField>(variable).controller!.text,
      't',
    );
  });

  testWidgets('the curve plot error follows the active language', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(900, 700));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    const en = L10n(Locale('en'));
    const fa = L10n(Locale('fa'));
    Widget host(L10n l10n) => MaterialApp(
      theme: buildOdeTheme(dark: true),
      home: Scaffold(
        body: SingleChildScrollView(
          child: Curve3DPlot(
            engine: null,
            xExpr: 'cos(t)',
            yExpr: 'sin(t)',
            zExpr: 't/4',
            l10n: l10n,
          ),
        ),
      ),
    );

    await tester.pumpWidget(host(en));
    await tester.pump();
    await tester.pump();
    final key = 'ui.the_native_engine_is_not_loaded_so_the_curve_c';
    expect(find.text(en.t(key)), findsOneWidget);

    await tester.pumpWidget(host(fa));
    await tester.pump();
    expect(find.text(fa.t(key)), findsOneWidget);
    expect(find.text(en.t(key)), findsNothing);
  });
}
