// Probability charts must stay drawable for the boundary inputs the
// workbenches accept: a coin that always lands heads, a Poisson law with no
// mass, and counts far outside the visible support.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/charts.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/theme.dart';

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  Future<void> pumpChart(
    WidgetTester tester,
    String family,
    Map<String, dynamic> params,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: DiscreteDistributionChart(
              family: family,
              params: params,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
  }

  testWidgets('a degenerate binomial draws without NaN geometry', (
    tester,
  ) async {
    await pumpChart(tester, 'binomial', {'n': 10, 'k': 0, 'p': 0.0});
    expect(tester.takeException(), isNull);
    await pumpChart(tester, 'binomial', {'n': 10, 'k': 10, 'p': 1.0});
    expect(tester.takeException(), isNull);
  });

  testWidgets('a zero-rate Poisson draws without NaN geometry', (tester) async {
    await pumpChart(tester, 'poisson', {'k': 0, 'lambda': 0.0});
    expect(tester.takeException(), isNull);
  });

  testWidgets('a saturated hypergeometric draws without NaN geometry', (
    tester,
  ) async {
    await pumpChart(tester, 'hypergeometric', {
      'population': 10,
      'successes': 10,
      'draws': 10,
      'k': 10,
    });
    expect(tester.takeException(), isNull);
  });

  testWidgets('a huge negative-binomial failure count is clamped', (
    tester,
  ) async {
    await pumpChart(tester, 'negbinom', {
      'failures': 200000,
      'successes': 2,
      'p': 0.5,
    });
    expect(tester.takeException(), isNull);
  });
}
