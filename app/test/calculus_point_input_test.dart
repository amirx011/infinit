// The calculus pages that draw a guide at the evaluation point must read that
// point with the same scalar grammar the engine uses, so `sin(1)` or `pi/2`
// place the guide, tangent and window at the solved point instead of zero.
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';
import 'package:infinit/src/domains/calculus/pages/continuity_page.dart';
import 'package:infinit/src/domains/calculus/pages/limit_page.dart';
import 'package:infinit/src/domains/calculus/pages/tangent_page.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The calculus result did not arrive within 8 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  const l10n = L10n(Locale('en'));

  testWidgets('the tangent guide and lines use the evaluated point sin(1)', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: TangentPage(
              engine: NativeEngine.instance,
              l10n: l10n,
              initial: 'x^2',
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final atField = find.byWidgetPredicate(
      (w) =>
          w is TextField &&
          w.decoration?.labelText == l10n.t(I18nKeys.ui_at_x_a),
    );
    expect(atField, findsOneWidget);
    await tester.enterText(atField, 'sin(1)');
    await tester.pump();

    final button = find.text(l10n.t(I18nKeys.ui_find_the_two_lines));
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await tester.pump();
    await _waitFor(tester, find.byType(ResultView));
    await tester.pump();
    await _waitFor(tester, find.byKey(const ValueKey('curve-ready')));
    await tester.pump();

    final expected = math.sin(1);
    final plot = tester.widget<CurvePlot>(find.byType(CurvePlot).first);
    expect(plot.guides, hasLength(1));
    expect(plot.guides.single, closeTo(expected, 1e-9));
    expect(plot.markers, hasLength(1));
    expect(plot.markers.single.x, closeTo(expected, 1e-9));
    expect(plot.extraSeries, hasLength(2));
    expect(plot.xmin, lessThan(expected));
    expect(plot.xmax, greaterThan(expected));
  });

  testWidgets('the limit guide at pi/2 is placed at the solved point', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: LimitPage(
              engine: NativeEngine.instance,
              l10n: l10n,
              initial: {
                'expression': 'cos(x)',
                'variable': 'x',
                'point': 'pi/2',
              },
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final button = find.text(l10n.t(I18nKeys.ui_compute_the_limit));
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await tester.pump();
    await _waitFor(tester, find.byType(ResultView));
    await tester.pump();
    await _waitFor(tester, find.byKey(const ValueKey('curve-ready')));
    await tester.pump();

    final expected = math.pi / 2;
    final plot = tester.widget<CurvePlot>(find.byType(CurvePlot).first);
    expect(plot.guides, hasLength(1));
    expect(plot.guides.single, closeTo(expected, 1e-9));
    expect(plot.xmin, closeTo(expected - 4, 1e-9));
    expect(plot.xmax, closeTo(expected + 4, 1e-9));
  });

  testWidgets('the continuity guide at pi/2 is placed at the solved point', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ContinuityPage(
              engine: NativeEngine.instance,
              l10n: l10n,
              initial: 'cos(x)',
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final pointField = find.byWidgetPredicate(
      (w) =>
          w is TextField &&
          w.decoration?.labelText == l10n.t(I18nKeys.ui_point),
    );
    expect(pointField, findsOneWidget);
    await tester.enterText(pointField, 'pi/2');
    await tester.pump();

    final button = find.text(l10n.t(I18nKeys.ui_check_continuity));
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await tester.pump();
    await _waitFor(tester, find.byType(ResultView));
    await tester.pump();
    await _waitFor(tester, find.byKey(const ValueKey('curve-ready')));
    await tester.pump();

    final expected = math.pi / 2;
    final plot = tester.widget<CurvePlot>(find.byType(CurvePlot).first);
    expect(plot.guides, hasLength(1));
    expect(plot.guides.single, closeTo(expected, 1e-9));
    expect(plot.xmin, lessThan(expected));
    expect(plot.xmax, greaterThan(expected));
  });
}
