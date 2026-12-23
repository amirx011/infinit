// Probability charts must stay drawable for the boundary inputs the
// workbenches accept: a coin that always lands heads, a Poisson law with no
// mass, and counts far outside the visible support.
import 'package:flutter/gestures.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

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

  Future<void> pumpContinuous(
    WidgetTester tester,
    String family,
    Map<String, dynamic> params,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ContinuousPdfCdfChart(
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

  testWidgets('a huge binomial trial count is capped', (tester) async {
    await pumpChart(tester, 'binomial', {'n': 2000000000, 'p': 0.5});
    expect(tester.takeException(), isNull);
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.series.first.xs.length, lessThanOrEqualTo(401));
  });

  testWidgets('negative or non-finite parameters draw without throwing', (
    tester,
  ) async {
    await pumpChart(tester, 'poisson', {'k': 0, 'lambda': -3.5});
    expect(tester.takeException(), isNull);
    await pumpChart(tester, 'negbinom', {
      'failures': -4,
      'successes': 2,
      'p': 0.5,
    });
    expect(tester.takeException(), isNull);
    await pumpChart(tester, 'binomial', {'n': double.nan, 'p': 0.5});
    expect(tester.takeException(), isNull);
    await pumpChart(tester, 'poisson', {'lambda': double.infinity});
    expect(tester.takeException(), isNull);
    await pumpContinuous(tester, 'gamma', {
      'shape': double.nan,
      'rate': double.infinity,
    });
    expect(tester.takeException(), isNull);
  });

  testWidgets('the chart marks the mean and one standard deviation', (
    tester,
  ) async {
    await pumpChart(tester, 'binomial', {'n': 10, 'p': 0.5});
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.guides, contains(5.0));
    final band = spec.bands.where((b) => b.label == 'μ ± σ');
    expect(band, hasLength(1));
    expect(band.first.interval.lo, closeTo(5 - 1.5811388300841898, 1e-9));
    expect(band.first.interval.hi, closeTo(5 + 1.5811388300841898, 1e-9));
    expect(spec.legend, contains('μ ± σ'));
  });

  testWidgets('hovering a bar reads the exact PMF', (tester) async {
    await pumpChart(tester, 'binomial', {'n': 4, 'p': 0.5});
    final plot = tester.widget<MathPlot>(find.byType(MathPlot));
    final spec = plot.spec;
    final origin = tester.getTopLeft(find.byType(MathPlot));
    final canvasSize = Size(tester.getSize(find.byType(MathPlot)).width, 280);
    final frame = resolvePlotFrame(
      spec,
      canvasSize,
      tickStyle: const TextStyle(fontSize: 10, fontFamily: 'Vazirmatn'),
    );
    expect(frame, isNotNull);
    final marker = spec.markers.firstWhere((m) => m.x == 2);
    final px =
        frame!.rect.left +
        (marker.x - frame.bounds.x0) / frame.bounds.xSpan * frame.rect.width;
    final py =
        frame.rect.bottom -
        (marker.y - frame.bounds.y0) / frame.bounds.ySpan * frame.rect.height;

    final mouse = await tester.createGesture(kind: PointerDeviceKind.mouse);
    await mouse.addPointer(location: origin);
    await mouse.moveTo(origin + Offset(px, py));
    await tester.pump();

    expect(find.text('k = 2'), findsOneWidget);
    expect(find.text('0.375'), findsOneWidget);
    await mouse.removePointer();
  });

  testWidgets('a normal density marks μ and shades μ ± σ', (tester) async {
    await pumpContinuous(tester, 'normal', {'mu': 2.0, 'sigma': 1.0});
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.guides, contains(2.0));
    final band = spec.bands.singleWhere((b) => b.label == 'μ ± σ');
    expect(band.interval.lo, 1.0);
    expect(band.interval.hi, 3.0);
  });

  Future<void> pumpRejection(
    WidgetTester tester, {
    required String density,
    required double statistic,
    required double critical,
    required String alternative,
    double? df,
  }) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: RejectionRegionChart(
              density: density,
              statistic: statistic,
              critical: critical,
              alternative: alternative,
              df: df,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
  }

  testWidgets('a two-sided z test shades both tails', (tester) async {
    await pumpRejection(
      tester,
      density: 'normal',
      statistic: 6.7082039,
      critical: 1.959964,
      alternative: 'two_sided',
    );
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.series.where((s) => s.fill), hasLength(2));
    expect(spec.guides, contains(-1.959964));
    expect(spec.guides, contains(1.959964));
    final marker = spec.markers.singleWhere(
      (m) => m.label == 'Observed statistic',
    );
    expect(marker.x, 6.7082039);
    expect(tester.takeException(), isNull);
  });

  testWidgets('a one-sided t test shades only its tail', (tester) async {
    await pumpRejection(
      tester,
      density: 't',
      statistic: 4.2426407,
      critical: 2.1318468,
      alternative: 'less',
      df: 4,
    );
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.series.where((s) => s.fill), hasLength(1));
    expect(spec.guides, [-2.1318468]);
    expect(spec.markers.single.x, 4.2426407);
  });

  testWidgets('a one-degree-of-freedom t density stays finite', (tester) async {
    await pumpRejection(
      tester,
      density: 't',
      statistic: 12.0,
      critical: 12.7062047,
      alternative: 'two_sided',
      df: 1,
    );
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.series.every((s) => s.ys.every((y) => y.isFinite)), isTrue);
    expect(tester.takeException(), isNull);
  });

  testWidgets('a heavy-tailed t density omits the infinite band', (
    tester,
  ) async {
    await pumpContinuous(tester, 't', {'df': 2.0});
    final spec = tester.widget<MathPlot>(find.byType(MathPlot)).spec;
    expect(spec.bands.where((b) => b.label == 'μ ± σ'), isEmpty);
    expect(tester.takeException(), isNull);
  });
}
