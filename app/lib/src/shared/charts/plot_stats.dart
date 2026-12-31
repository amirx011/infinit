part of 'charts.dart';

// ---------------------------------------------------------------------------
// Discrete mathematics and probability figures.
//
// These widgets are self-contained: they read the same workbench inputs the
// engine just solved and draw the corresponding distribution, fit or graph.
// Nothing is simulated or cached, so the picture always matches the request.
// ---------------------------------------------------------------------------

/// Natural log of the gamma function (Lanczos, g = 7).
double _lgamma(double x) {
  const coefficients = <double>[
    0.99999999999980993,
    676.5203681218851,
    -1259.1392167224028,
    771.32342877765313,
    -176.61502916214059,
    12.507343278686905,
    -0.13857109526572012,
    9.9843695780195716e-6,
    1.5056327351493116e-7,
  ];
  if (x < 0.5) {
    return math.log(math.pi / math.sin(math.pi * x)) - _lgamma(1 - x);
  }
  final z = x - 1;
  var a = coefficients[0];
  final t = z + 7.5;
  for (var i = 1; i < coefficients.length; i++) {
    a += coefficients[i] / (z + i);
  }
  return 0.5 * math.log(2 * math.pi) +
      (z + 0.5) * math.log(t) -
      t +
      math.log(a);
}

double _logChoose(int n, int k) =>
    _lgamma(n + 1) - _lgamma(k + 1) - _lgamma(n - k + 1);

double _binomialPmf(int n, int k, double p) {
  if (k < 0 || k > n) return 0;
  // A degenerate coin has a point mass at 0 or n; log(0) must not leak a NaN
  // into the bar heights.
  if (p <= 0) return k == 0 ? 1 : 0;
  if (p >= 1) return k == n ? 1 : 0;
  return math.exp(
    _logChoose(n, k) + k * math.log(p) + (n - k) * math.log(1 - p),
  );
}

double _geometricPmf(int k, double p) {
  if (k < 1) return 0;
  if (!p.isFinite || p <= 0 || p > 1) return 0;
  return math.pow(1 - p, k - 1).toDouble() * p;
}

double _geometricProbability(dynamic value) {
  final p = _asDouble(value, 0.5);
  if (!p.isFinite || p <= 0 || p > 1) return 0.5;
  return p;
}

double _negativeBinomialPmf(int failures, int successes, double p) {
  if (failures < 0) return 0;
  if (p <= 0) return 0;
  if (p >= 1) return failures == 0 ? 1 : 0;
  final combinations = math.exp(_logChoose(failures + successes - 1, failures));
  return combinations *
      math.pow(p, successes).toDouble() *
      math.pow(1 - p, failures).toDouble();
}

double _poissonPmf(int k, double lambda) {
  if (k < 0) return 0;
  if (lambda <= 0) return k == 0 ? 1 : 0;
  return math.exp(-lambda + k * math.log(lambda) - _lgamma(k + 1));
}

double _hypergeometricPmf(int population, int successes, int draws, int k) {
  if (population < 0 || draws < 0 || draws > population) return 0;
  if (successes < 0 || successes > population) return 0;
  if (k < 0 || k > draws || k > successes) return 0;
  if (draws - k > population - successes) return 0;
  return math.exp(
    _logChoose(successes, k) +
        _logChoose(population - successes, draws - k) -
        _logChoose(population, draws),
  );
}

double _asDouble(dynamic value, [double fallback = 0]) {
  if (value is num) return value.isFinite ? value.toDouble() : fallback;
  final text = value?.toString().trim() ?? '';
  final slash = text.indexOf('/');
  if (slash > 0) {
    final numerator = double.tryParse(text.substring(0, slash));
    final denominator = double.tryParse(text.substring(slash + 1));
    if (numerator != null &&
        denominator != null &&
        denominator != 0 &&
        numerator.isFinite &&
        denominator.isFinite) {
      final ratio = numerator / denominator;
      if (ratio.isFinite) return ratio;
    }
  }
  final parsed = double.tryParse(text);
  return parsed != null && parsed.isFinite ? parsed : fallback;
}

/// Converts a requested support bound into an integer index without letting a
/// non-finite or extreme value reach `ceil`, which throws on NaN.
int _supportLast(double raw, int min, int max) {
  if (!raw.isFinite) return max;
  if (raw <= min) return min;
  if (raw >= max) return max;
  return raw.ceil().clamp(min, max);
}

/// Rounds a parsed count parameter inside a safe range before it can drive a
/// loop, a square root or a support calculation.
int _asInt(dynamic value, int fallback, {int min = 0, int max = 1 << 40}) {
  final raw = _asDouble(value, fallback.toDouble());
  if (raw <= min) return min;
  if (raw >= max) return max;
  return raw.round().clamp(min, max);
}

/// Bars and a cumulative curve for an exact discrete distribution.
/// A shaded one-standard-deviation band around the mean.
///
/// The label is mathematical notation («μ ± σ»), not prose, so it reads the
/// same in every language catalogue.
PlotBand? _meanSigmaBand(double mean, double sd, Color color) {
  if (!mean.isFinite || !sd.isFinite || sd <= 0) return null;
  return PlotBand(
    interval: IntervalView(
      lo: mean - sd,
      hi: mean + sd,
      loInfinite: false,
      hiInfinite: false,
      loOpen: false,
      hiOpen: false,
    ),
    color: color,
    label: 'μ ± σ',
  );
}

({double mean, double sd}) _discreteMoments(
  String family,
  Map<String, dynamic> p,
) {
  double mean = 0;
  double variance = 0;
  switch (family) {
    case 'geometric':
      final probability = _geometricProbability(p['p']);
      mean = 1 / probability;
      variance = (1 - probability) / (probability * probability);
    case 'poisson':
      mean = _asDouble(p['lambda'], 2.5);
      variance = mean;
    case 'negbinom':
      final successes = _asInt(p['successes'], 2);
      final probability = _asDouble(p['p'], 0.5).clamp(1e-12, 1.0);
      mean = successes * (1 - probability) / probability;
      variance = successes * (1 - probability) / (probability * probability);
    case 'hypergeometric':
      final population = _asInt(p['population'], 50);
      final successes = _asInt(p['successes'], 10);
      final draws = _asInt(p['draws'], 5);
      if (population > 0) {
        final share = successes / population;
        mean = draws * share;
        if (population > 1) {
          variance =
              draws *
              share *
              (1 - share) *
              (population - draws) /
              (population - 1);
        }
      }
    default:
      final n = _asInt(p['n'], 10, max: 400);
      final probability = _asDouble(p['p'], 0.5).clamp(0.0, 1.0);
      mean = n * probability;
      variance = n * probability * (1 - probability);
  }
  if (!variance.isFinite || variance < 0) variance = 0;
  return (mean: mean, sd: math.sqrt(variance));
}

({double mean, double sd}) _continuousMoments(
  String family,
  Map<String, dynamic> p,
) {
  double mean = 0;
  double variance = 0;
  switch (family) {
    case 'gamma':
      final shape = math.max(_asDouble(p['shape'], 3), 0.1);
      final rate = math.max(_asDouble(p['rate'], 2), 0.01);
      mean = shape / rate;
      variance = shape / (rate * rate);
    case 'beta':
      final a = math.max(_asDouble(p['a'], 2), 0.05);
      final b = math.max(_asDouble(p['b'], 3), 0.05);
      mean = a / (a + b);
      variance = a * b / ((a + b) * (a + b) * (a + b + 1));
    case 'chi2':
      final df = math.max(_asDouble(p['df'], 4), 0.5);
      mean = df;
      variance = 2 * df;
    case 't':
      final df = math.max(_asDouble(p['df'], 10), 0.5);
      mean = 0;
      // The variance is infinite (and the mean undefined for df <= 1), so no
      // band is drawn for those heavy tails.
      variance = df > 2 ? df / (df - 2) : double.infinity;
    case 'f':
      final df1 = math.max(_asDouble(p['df1'], 5), 0.5);
      final df2 = math.max(_asDouble(p['df2'], 10), 0.5);
      mean = df2 > 2 ? df2 / (df2 - 2) : double.infinity;
      variance = df2 > 4
          ? 2 *
                df2 *
                df2 *
                (df1 + df2 - 2) /
                (df1 * (df2 - 2) * (df2 - 2) * (df2 - 4))
          : double.infinity;
    default:
      mean = _asDouble(p['mu'], 0);
      final sigma = math.max(_asDouble(p['sigma'], 1), 0.01);
      variance = sigma * sigma;
  }
  return (mean: mean, sd: math.sqrt(variance));
}

class DiscreteDistributionChart extends StatelessWidget {
  const DiscreteDistributionChart({
    super.key,
    required this.family,
    required this.params,
    required this.l10n,
    this.height = 280,
  });

  final String family;
  final Map<String, dynamic> params;
  final L10n l10n;
  final double height;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final p = params;
    final xs = <double>[];
    final pmf = <double>[];
    final cdf = <double>[];
    switch (family) {
      case 'geometric':
        final probability = _geometricProbability(p['p']);
        final last = (12 / math.max(probability, 0.05)).ceil().clamp(6, 40);
        var running = 0.0;
        for (var k = 1; k <= last; k++) {
          final value = _geometricPmf(k, probability);
          running += value;
          xs.add(k.toDouble());
          pmf.add(value);
          cdf.add(running);
        }
      case 'poisson':
        final lambda = _asDouble(p['lambda'], 2.5);
        final rate = lambda > 0 ? lambda : 0.0;
        final last = _supportLast(rate + 4 * math.sqrt(rate) + 2, 6, 60);
        var running = 0.0;
        for (var k = 0; k <= last; k++) {
          final value = _poissonPmf(k, lambda);
          running += value;
          xs.add(k.toDouble());
          pmf.add(value);
          cdf.add(running);
        }
      case 'negbinom':
        final failures = _asInt(p['failures'], 4);
        final successes = _asInt(p['successes'], 2);
        final probability = _asDouble(p['p'], 0.5);
        // The workbench accepts a wide failure count for exact arithmetic, but
        // a bar chart cannot draw millions of points.
        final last = _supportLast(
          failures + 4 * math.sqrt(failures + 1) + 2,
          0,
          400,
        );
        var running = 0.0;
        for (var k = 0; k <= last; k++) {
          final value = _negativeBinomialPmf(k, successes, probability);
          running += value;
          xs.add(k.toDouble());
          pmf.add(value);
          cdf.add(running);
        }
      case 'hypergeometric':
        final population = _asInt(p['population'], 50);
        final successes = _asInt(p['successes'], 10);
        final draws = _asInt(p['draws'], 5);
        final last = math.min(math.min(draws, successes), 400);
        var running = 0.0;
        for (var k = 0; k <= last; k++) {
          final value = _hypergeometricPmf(population, successes, draws, k);
          running += value;
          xs.add(k.toDouble());
          pmf.add(value);
          cdf.add(running);
        }
      default:
        // Counts far above the visible support are capped the same way the
        // negative-binomial chart caps its failures.
        final n = _asInt(p['n'], 10, max: 400);
        final probability = _asDouble(p['p'], 0.5);
        var running = 0.0;
        for (var k = 0; k <= n; k++) {
          final value = _binomialPmf(n, k, probability);
          running += value;
          xs.add(k.toDouble());
          pmf.add(value);
          cdf.add(running);
        }
    }
    final moments = _discreteMoments(family, p);
    final band = _meanSigmaBand(moments.mean, moments.sd, c.accent);
    final markers = <PlotMarker>[
      for (var i = 0; i < xs.length; i++)
        PlotMarker(x: xs[i], y: pmf[i], color: c.accent),
    ];
    return InteractivePlot(
      height: height,
      spec: PlotSpec(
        series: [
          PlotSeries(
            xs: xs,
            ys: pmf,
            color: c.accent,
            label: l10n.t(I18nKeys.plot_pmf),
            width: 2.4,
          ),
          PlotSeries(
            xs: xs,
            ys: cdf,
            color: c.accent.withValues(alpha: 0.55),
            label: l10n.t(I18nKeys.plot_cdf),
            width: 1.6,
            dashed: true,
          ),
        ],
        markers: markers,
        bands: [?band],
        guides: [if (moments.mean.isFinite) moments.mean],
        xMin: xs.isEmpty ? 0 : xs.first - 0.6,
        xMax: xs.isEmpty ? 1 : xs.last + 0.6,
        yMin: 0,
        yMax: 1.05,
        xLabel: 'k',
        yLabel: 'P',
      ),
    );
  }
}

/// Density curve with the CDF up to the requested point shaded in.
class ContinuousPdfCdfChart extends StatelessWidget {
  const ContinuousPdfCdfChart({
    super.key,
    required this.family,
    required this.params,
    required this.l10n,
    this.markX,
    this.height = 280,
  });

  final String family;
  final Map<String, dynamic> params;
  final L10n l10n;

  /// The value at which the CDF is read, or null for quantiles.
  final double? markX;
  final double height;

  ({double min, double max}) _window() {
    final p = params;
    switch (family) {
      case 'gamma':
        final shape = math.max(_asDouble(p['shape'], 3), 0.1);
        final rate = math.max(_asDouble(p['rate'], 2), 0.01);
        final mean = shape / rate;
        final sd = math.sqrt(shape) / rate;
        return (min: 0, max: mean + 4 * sd + 1e-6);
      case 'beta':
        return (min: 0, max: 1);
      case 'chi2':
        final df = math.max(_asDouble(p['df'], 4), 0.5);
        return (min: 0, max: df + 4 * math.sqrt(2 * df));
      case 't':
        final df = math.max(_asDouble(p['df'], 10), 0.5);
        final span = df > 4 ? 4.5 : 8.0;
        return (min: -span, max: span);
      case 'f':
        final df2 = math.max(_asDouble(p['df2'], 10), 0.5);
        return (min: 0, max: df2 > 4 ? 6 : 20);
      default:
        final mu = _asDouble(p['mu'], 0);
        final sigma = math.max(_asDouble(p['sigma'], 1), 0.01);
        return (min: mu - 4.2 * sigma, max: mu + 4.2 * sigma);
    }
  }

  double _pdf(double x) {
    final p = params;
    switch (family) {
      case 'gamma':
        final shape = math.max(_asDouble(p['shape'], 3), 0.1);
        final rate = math.max(_asDouble(p['rate'], 2), 0.01);
        if (x <= 0) return 0;
        return math.exp(
          shape * math.log(rate) +
              (shape - 1) * math.log(x) -
              rate * x -
              _lgamma(shape),
        );
      case 'beta':
        final a = math.max(_asDouble(p['a'], 2), 0.05);
        final b = math.max(_asDouble(p['b'], 3), 0.05);
        if (x <= 0 || x >= 1) return 0;
        final logBeta = _lgamma(a) + _lgamma(b) - _lgamma(a + b);
        return math.exp(
          (a - 1) * math.log(x) + (b - 1) * math.log(1 - x) - logBeta,
        );
      case 'chi2':
        final df = math.max(_asDouble(p['df'], 4), 0.5);
        if (x <= 0) return 0;
        const rate = 0.5;
        final shape = df / 2;
        return math.exp(
          shape * math.log(rate) +
              (shape - 1) * math.log(x) -
              rate * x -
              _lgamma(shape),
        );
      case 't':
        final df = math.max(_asDouble(p['df'], 10), 0.5);
        final logNorm =
            _lgamma((df + 1) / 2) -
            _lgamma(df / 2) -
            0.5 * math.log(df * math.pi);
        return math.exp(logNorm - ((df + 1) / 2) * math.log(1 + x * x / df));
      case 'f':
        final df1 = math.max(_asDouble(p['df1'], 5), 0.5);
        final df2 = math.max(_asDouble(p['df2'], 10), 0.5);
        if (x <= 0) return 0;
        final logNorm =
            (df1 / 2) * math.log(df1) +
            (df2 / 2) * math.log(df2) -
            _lgamma(df1 / 2) -
            _lgamma(df2 / 2) +
            _lgamma((df1 + df2) / 2);
        return math.exp(
          logNorm +
              (df1 / 2 - 1) * math.log(x) -
              ((df1 + df2) / 2) * math.log(df2 + df1 * x),
        );
      default:
        final mu = _asDouble(p['mu'], 0);
        final sigma = math.max(_asDouble(p['sigma'], 1), 0.01);
        final z = (x - mu) / sigma;
        return math.exp(-0.5 * z * z) / (sigma * math.sqrt(2 * math.pi));
    }
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final rawWindow = _window();
    final window =
        rawWindow.min.isFinite &&
            rawWindow.max.isFinite &&
            rawWindow.max > rawWindow.min
        ? rawWindow
        : (min: 0.0, max: 1.0);
    final moments = _continuousMoments(family, params);
    final band = _meanSigmaBand(moments.mean, moments.sd, c.accent);
    const samples = 220;
    final xs = <double>[];
    final ys = <double>[];
    for (var i = 0; i <= samples; i++) {
      final x = window.min + (window.max - window.min) * (i / samples);
      xs.add(x);
      ys.add(_pdf(x));
    }
    final shadedXs = <double>[];
    final shadedYs = <double>[];
    final cut = markX;
    if (cut != null && cut > window.min) {
      for (var i = 0; i < xs.length; i++) {
        if (xs[i] > cut) break;
        shadedXs.add(xs[i]);
        shadedYs.add(ys[i]);
      }
      if (shadedXs.isNotEmpty) {
        shadedXs.add(cut.clamp(window.min, window.max));
        shadedYs.add(_pdf(cut.clamp(window.min, window.max)));
      }
    }
    var peak = 0.0;
    for (final y in ys) {
      if (y.isFinite && y > peak) peak = y;
    }
    final maxY = (peak > 0 ? peak : 1.0) * 1.18;
    return InteractivePlot(
      height: height,
      spec: PlotSpec(
        series: [
          if (shadedXs.length > 1)
            PlotSeries(
              xs: shadedXs,
              ys: shadedYs,
              color: c.accent.withValues(alpha: 0.35),
              fill: true,
              width: 0,
              label: l10n.t(I18nKeys.plot_cdf),
            ),
          PlotSeries(
            xs: xs,
            ys: ys,
            color: c.accent,
            label: l10n.t(I18nKeys.plot_pdf),
            width: 2.2,
          ),
        ],
        markers: [
          if (cut != null && cut >= window.min && cut <= window.max)
            PlotMarker(
              x: cut,
              y: _pdf(cut),
              color: c.accent,
              label: l10n.t(I18nKeys.plot_mark),
            ),
        ],
        bands: [?band],
        guides: [
          if (moments.mean.isFinite &&
              moments.mean >= window.min &&
              moments.mean <= window.max)
            moments.mean,
        ],
        xMin: window.min,
        xMax: window.max,
        yMin: 0,
        yMax: maxY,
        xLabel: 'x',
        yLabel: 'f(x)',
      ),
    );
  }
}

/// Density of the test statistic under the null hypothesis, with the
/// rejection region shaded and the observed statistic marked.
class RejectionRegionChart extends StatelessWidget {
  const RejectionRegionChart({
    super.key,
    required this.density,
    required this.statistic,
    required this.critical,
    required this.alternative,
    required this.l10n,
    this.df,
    this.height = 280,
  });

  /// `normal` for the z test, `t` for the t tests.
  final String density;
  final double statistic;
  final double critical;
  final String alternative;
  final double? df;
  final L10n l10n;
  final double height;

  double _pdf(double x) {
    if (density != 't') {
      return math.exp(-0.5 * x * x) / math.sqrt(2 * math.pi);
    }
    final known = df;
    final v = known != null && known.isFinite ? math.max(known, 0.5) : 10.0;
    final logNorm =
        _lgamma((v + 1) / 2) - _lgamma(v / 2) - 0.5 * math.log(v * math.pi);
    return math.exp(logNorm - ((v + 1) / 2) * math.log(1 + x * x / v));
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final cutoff = critical.abs();
    if (!statistic.isFinite || !cutoff.isFinite || cutoff <= 0) {
      return const SizedBox.shrink();
    }
    final span = math
        .max(4.2, math.max(statistic.abs(), cutoff) * 1.25)
        .clamp(3.0, 14.0);
    const samples = 240;
    final xs = <double>[];
    final ys = <double>[];
    for (var i = 0; i <= samples; i++) {
      final x = -span + 2 * span * i / samples;
      xs.add(x);
      ys.add(_pdf(x));
    }

    List<PlotSeries> tail({
      required double from,
      required double to,
      required String label,
      bool labelled = false,
    }) {
      final tailXs = <double>[];
      final tailYs = <double>[];
      const steps = 120;
      for (var i = 0; i <= steps; i++) {
        final x = from + (to - from) * i / steps;
        tailXs.add(x);
        tailYs.add(_pdf(x));
      }
      return [
        PlotSeries(
          xs: tailXs,
          ys: tailYs,
          color: c.accent.withValues(alpha: 0.32),
          fill: true,
          width: 0,
          label: labelled ? label : null,
        ),
      ];
    }

    final label = l10n.t(I18nKeys.plot_rejection_region);
    final series = <PlotSeries>[
      PlotSeries(
        xs: xs,
        ys: ys,
        color: c.accent,
        label: l10n.t(I18nKeys.plot_pdf),
        width: 2.2,
      ),
    ];
    final side = alternative.toLowerCase();
    final guides = <double>[];
    if (side == 'less') {
      guides.add(-cutoff);
      series.addAll(
        tail(from: -span, to: -cutoff, label: label, labelled: true),
      );
    } else if (side == 'greater') {
      guides.add(cutoff);
      series.addAll(tail(from: cutoff, to: span, label: label, labelled: true));
    } else {
      guides.addAll([-cutoff, cutoff]);
      series.addAll(
        tail(from: -span, to: -cutoff, label: label, labelled: true),
      );
      series.addAll(tail(from: cutoff, to: span, label: label));
    }

    final maxY = ys.reduce(math.max) * 1.18;
    return InteractivePlot(
      height: height,
      spec: PlotSpec(
        series: series,
        markers: [
          PlotMarker(
            x: statistic.clamp(-span, span),
            y: _pdf(statistic.clamp(-span, span)),
            color: c.creative,
            label: l10n.t(I18nKeys.plot_observed_statistic),
          ),
        ],
        guides: guides,
        xMin: -span,
        xMax: span,
        yMin: 0,
        yMax: maxY,
        xLabel: density == 't' ? 't' : 'z',
        yLabel: 'f',
      ),
    );
  }
}

/// Scatter of the observations with the ordinary-least-squares line.
class RegressionScatterChart extends StatelessWidget {
  const RegressionScatterChart({
    super.key,
    required this.xText,
    required this.yText,
    required this.l10n,
    this.height = 280,
  });

  final String xText;
  final String yText;
  final L10n l10n;
  final double height;

  static List<double> _parse(String text) => [
    for (final token in text.split(RegExp(r'[,;\s]+')))
      if (double.tryParse(token) case final value? when value.isFinite) value,
  ];

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final x = _parse(xText);
    final y = _parse(yText);
    final n = math.min(x.length, y.length);
    if (n < 2) return const SizedBox.shrink();
    var sumX = 0.0, sumY = 0.0;
    for (var i = 0; i < n; i++) {
      sumX += x[i];
      sumY += y[i];
    }
    final meanX = sumX / n;
    final meanY = sumY / n;
    var sxx = 0.0, sxy = 0.0;
    for (var i = 0; i < n; i++) {
      sxx += (x[i] - meanX) * (x[i] - meanX);
      sxy += (x[i] - meanX) * (y[i] - meanY);
    }
    final slope = sxx == 0 ? 0.0 : sxy / sxx;
    final intercept = meanY - slope * meanX;
    final minX = x.sublist(0, n).reduce(math.min);
    final maxX = x.sublist(0, n).reduce(math.max);
    final spread = math.max(maxX - minX, 1e-9);
    return InteractivePlot(
      height: height,
      spec: PlotSpec(
        series: [
          PlotSeries(
            xs: [minX - 0.05 * spread, maxX + 0.05 * spread],
            ys: [
              intercept + slope * (minX - 0.05 * spread),
              intercept + slope * (maxX + 0.05 * spread),
            ],
            color: c.accent,
            label: l10n.t(I18nKeys.plot_fit),
            width: 2.0,
          ),
        ],
        markers: [
          for (var i = 0; i < n; i++)
            PlotMarker(
              x: x[i],
              y: y[i],
              color: c.accent.withValues(alpha: 0.7),
            ),
        ],
        xMin: minX - 0.1 * spread,
        xMax: maxX + 0.1 * spread,
        xLabel: 'x',
        yLabel: 'y',
      ),
    );
  }
}

/// A circle layout of the vertices and edges the graph workbench solved.
class GraphTopologyView extends StatelessWidget {
  const GraphTopologyView({
    super.key,
    required this.vertexCount,
    required this.edgesText,
    required this.l10n,
    this.height = 300,
  });

  final int vertexCount;
  final String edgesText;
  final L10n l10n;
  final double height;

  static List<({int from, int to})> _parse(String text) {
    final out = <({int from, int to})>[];
    for (final token in text.split(RegExp(r'[,;\s]+'))) {
      if (token.isEmpty) continue;
      final dash = token.indexOf('-');
      if (dash <= 0) continue;
      final colon = token.indexOf(':', dash);
      final from = int.tryParse(token.substring(0, dash));
      final to = int.tryParse(
        colon < 0
            ? token.substring(dash + 1)
            : token.substring(dash + 1, colon),
      );
      if (from != null && to != null) out.add((from: from, to: to));
    }
    return out;
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    return ZoomableDiagramCard(
      header: Text(
        l10n.t(I18nKeys.ui_graph),
        style: Theme.of(
          context,
        ).textTheme.titleMedium?.copyWith(fontSize: OdeType.body),
      ),
      height: height,
      builder: (context, chartHeight) => Container(
        height: chartHeight,
        decoration: BoxDecoration(
          color: c.cardAlt,
          borderRadius: BorderRadius.circular(16),
          border: Border.all(color: c.line),
        ),
        clipBehavior: Clip.antiAlias,
        child: CustomPaint(
          painter: _GraphTopologyPainter(
            vertexCount: vertexCount,
            edges: _parse(edgesText),
            colors: c,
          ),
          size: Size.infinite,
        ),
      ),
    );
  }
}

class _GraphTopologyPainter extends CustomPainter {
  _GraphTopologyPainter({
    required this.vertexCount,
    required this.edges,
    required this.colors,
  });

  final int vertexCount;
  final List<({int from, int to})> edges;
  final OdeColors colors;

  @override
  void paint(Canvas canvas, Size size) {
    if (vertexCount <= 0) return;
    final center = Offset(size.width / 2, size.height / 2);
    final radius = math.min(size.width, size.height) * 0.36;
    final points = <Offset>[];
    for (var i = 0; i < vertexCount; i++) {
      final angle = -math.pi / 2 + 2 * math.pi * i / vertexCount;
      points.add(
        center + Offset(math.cos(angle) * radius, math.sin(angle) * radius),
      );
    }
    final edgePaint = Paint()
      ..color = colors.accent.withValues(alpha: 0.55)
      ..strokeWidth = 1.6;
    for (final edge in edges) {
      if (edge.from < 0 || edge.from >= points.length) continue;
      if (edge.to < 0 || edge.to >= points.length) continue;
      canvas.drawLine(points[edge.from], points[edge.to], edgePaint);
    }
    final nodePaint = Paint()..color = colors.accent;
    final textPainter = TextPainter(textDirection: TextDirection.ltr);
    for (var i = 0; i < points.length; i++) {
      canvas.drawCircle(points[i], 11, nodePaint);
      textPainter.text = TextSpan(
        text: '$i',
        style: TextStyle(color: colors.card, fontSize: OdeType.micro),
      );
      textPainter.layout();
      textPainter.paint(
        canvas,
        points[i] - Offset(textPainter.width / 2, textPainter.height / 2),
      );
    }
  }

  @override
  bool shouldRepaint(covariant _GraphTopologyPainter oldDelegate) =>
      oldDelegate.vertexCount != vertexCount ||
      !listEquals(oldDelegate.edges, edges) ||
      oldDelegate.colors != colors;
}

/// The basis functions of the B-spline the engine just evaluated.
///
/// The native topic prints `basis_grid` and one `basis_i` line per control
/// point; the chart only plots those samples, so it never recomputes a curve.
class SplineBasisChart extends StatelessWidget {
  const SplineBasisChart({
    super.key,
    required this.grid,
    required this.basis,
    required this.l10n,
    this.height = 260,
  });

  final List<double> grid;
  final List<List<double>> basis;
  final L10n l10n;
  final double height;

  static List<double> _numbers(String text) => [
    for (final token in text.split(','))
      if (double.tryParse(token.trim()) case final value? when value.isFinite)
        value,
  ];

  static SplineBasisChart? fromResult(SolveResult? result, L10n l10n) {
    if (result == null || !result.ok) return null;
    List<double>? grid;
    final curves = <List<double>>[];
    for (final line in result.functions) {
      final split = line.indexOf(' = ');
      if (split < 0) continue;
      final name = line.substring(0, split);
      if (name == 'basis_grid') {
        grid = _numbers(line.substring(split + 3));
      } else if (name.startsWith('basis_')) {
        final values = _numbers(line.substring(split + 3));
        if (values.length >= 2) curves.add(values);
      }
    }
    if (grid == null || grid.length < 2 || curves.isEmpty) return null;
    return SplineBasisChart(grid: grid, basis: curves, l10n: l10n);
  }

  @override
  Widget build(BuildContext context) {
    final colors = [
      context.colors.accent,
      context.colors.accentAlt,
      context.colors.info,
      context.colors.creative,
      context.colors.success,
      context.colors.warning,
    ];
    final series = <PlotSeries>[];
    for (var i = 0; i < basis.length; i++) {
      final count = math.min(grid.length, basis[i].length);
      if (count < 2) continue;
      series.add(
        PlotSeries(
          xs: grid.sublist(0, count),
          ys: basis[i].sublist(0, count),
          color: colors[i % colors.length],
          label: 'N$i',
          width: 1.8,
        ),
      );
    }
    if (series.isEmpty) return const SizedBox.shrink();
    return InteractivePlot(
      height: height,
      spec: PlotSpec(
        series: series,
        xLabel: 't',
        yLabel: 'N',
        yMin: 0,
        yMax: 1.05,
      ),
      caption: l10n.t(I18nKeys.plot_spline_basis),
    );
  }
}
