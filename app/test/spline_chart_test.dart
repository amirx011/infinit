// The B-spline basis chart draws the samples the native topic reports and
// stays out of the way when those samples are missing.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('the basis chart draws one curve per control point', (
    tester,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: const Scaffold(
          body: SingleChildScrollView(
            child: SplineBasisChart(
              grid: [0, 0.5, 1],
              basis: [
                [1, 0.5, 0],
                [0, 0.5, 1],
              ],
              l10n: L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);
    expect(find.byType(MathPlot), findsOneWidget);
    expect(find.text('B-spline basis functions'), findsOneWidget);
  });

  testWidgets('fromResult parses the native basis lines', (tester) async {
    final result = SolveResult.fromJson({
      'ok': true,
      'functions': [
        'basis_grid = 0, 0.5, 1',
        'basis_0 = 1, 0.5, 0',
        'basis_1 = 0, 0.5, 1',
      ],
    });
    final chart = SplineBasisChart.fromResult(result, const L10n(Locale('en')));
    expect(chart, isNotNull);
    final parsed = chart!;
    expect(parsed.grid, [0, 0.5, 1]);
    expect(parsed.basis.length, 2);
    expect(SplineBasisChart.fromResult(null, const L10n(Locale('en'))), isNull);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(body: parsed),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);
  });

  testWidgets('an empty sample set draws nothing', (tester) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: const Scaffold(
          body: SplineBasisChart(grid: [], basis: [], l10n: L10n(Locale('en'))),
        ),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);
    expect(find.byType(MathPlot), findsNothing);
  });
}
