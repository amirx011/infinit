// The implicit-surface page end to end: the native mesh arrives, the painter
// is attached and the triangle count is reported.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/domains/geometry/pages/implicit_surface_page.dart';
import 'package:infinit/src/domains/geometry/widgets/implicit_surface_plot.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The implicit mesh did not arrive within 8 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('the implicit surface page draws its mesh', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ImplicitSurfacePage(
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    await _waitFor(
      tester,
      find.byKey(const ValueKey('implicit-surface-ready')),
    );
    expect(find.textContaining(RegExp(r'\d+ triangles')), findsOneWidget);
  });

  testWidgets('picking an example resets the implicit variables to x, y, z', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: const Scaffold(
          body: SingleChildScrollView(
            child: ImplicitSurfacePage(
              engine: null,
              l10n: L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final variables = find.byWidgetPredicate(
      (w) => w is TextField && w.decoration?.labelText == 'Variable',
    );
    expect(variables, findsNWidgets(3));
    await tester.enterText(variables.at(0), 's');
    await tester.enterText(variables.at(1), 'r');
    await tester.enterText(variables.at(2), 'q');
    await tester.pump();

    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('z - (x^2 - y^2)'));
    await tester.pumpAndSettle();
    expect(tester.widget<TextField>(variables.at(0)).controller!.text, 'x');
    expect(tester.widget<TextField>(variables.at(1)).controller!.text, 'y');
    expect(tester.widget<TextField>(variables.at(2)).controller!.text, 'z');
  });

  testWidgets('the implicit plot error follows the active language', (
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
          child: ImplicitSurfacePlot(
            engine: null,
            expression: 'x^2 + y^2 + z^2 - 4',
            l10n: l10n,
          ),
        ),
      ),
    );

    await tester.pumpWidget(host(en));
    await tester.pump();
    await tester.pump();
    final key = 'ui.the_native_engine_is_not_loaded_so_the_surface_c';
    expect(find.text(en.t(key)), findsOneWidget);

    await tester.pumpWidget(host(fa));
    await tester.pump();
    expect(find.text(fa.t(key)), findsOneWidget);
    expect(find.text(en.t(key)), findsNothing);
  });
}
