// Lightweight plotting for the Flutter UI.
//
// Every chart is painted with a CustomPainter so the same widget runs on
// Linux, Android and the web without a Python or gnuplot dependency.
import 'dart:math' as math;

import 'package:flutter/foundation.dart' show mapEquals;
import 'package:flutter/material.dart';

import 'app_state.dart';
import 'l10n.dart';
import 'models.dart';
import 'native_engine.dart';
import 'theme.dart';
import 'widgets.dart';

enum PlotMarkerKind { hole, point, singular }

class PlotSeries {
  const PlotSeries({
    required this.xs,
    required this.ys,
    required this.color,
    this.label,
    this.width = 2.2,
    this.dashed = false,
    this.fill = false,
  });

  final List<double> xs;
  final List<double> ys;
  final Color color;
  final String? label;
  final double width;
  final bool dashed;

  /// Shades the area between the curve and the x-axis.
  final bool fill;
}

class PlotMarker {
  const PlotMarker({
    required this.x,
    required this.y,
    required this.color,
    this.kind = PlotMarkerKind.point,
    this.label,
  });

  final double x;
  final double y;
  final Color color;
  final PlotMarkerKind kind;
  final String? label;
}

/// A vertical shaded band, used to show the domain on an x-axis.
class PlotBand {
  const PlotBand({
    required this.interval,
    required this.color,
    this.label,
    this.horizontal = false,
  });

  final IntervalView interval;
  final Color color;
  final String? label;

  /// When true the interval is shaded on the y-axis (a range band).
  final bool horizontal;
}

/// One direction-field arrow at (x, y) with local slope y'.
class PlotArrow {
  const PlotArrow({required this.x, required this.y, required this.slope});

  final double x;
  final double y;
  final double slope;
}

class PlotSpec {
  const PlotSpec({
    this.series = const [],
    this.markers = const [],
    this.bands = const [],
    this.asymptotes = const [],
    this.guides = const [],
    this.arrows = const [],
    this.xMin,
    this.xMax,
    this.yMin,
    this.yMax,
    this.xLabel,
    this.yLabel,
    this.showGrid = true,
    this.showAxes = true,
    this.emptyMessage,
  });

  final List<PlotSeries> series;
  final List<PlotMarker> markers;
  final List<PlotBand> bands;
  final List<double> asymptotes;

  /// Vertical reference lines (for example the point a limit approaches).
  final List<double> guides;
  final List<PlotArrow> arrows;
  final double? xMin;
  final double? xMax;
  final double? yMin;
  final double? yMax;
  final String? xLabel;
  final String? yLabel;
  final bool showGrid;
  final bool showAxes;
  final String? emptyMessage;

  List<String> get legend {
    final seen = <String>{};
    final out = <String>[];
    for (final s in series) {
      final label = s.label;
      if (label == null || label.isEmpty) continue;
      if (seen.add(label)) out.add(label);
    }
    // A labelled band (the mean ± one standard deviation, for instance) is a
    // first-class part of the plot and belongs in the legend too.
    for (final b in bands) {
      final label = b.label;
      if (label == null || label.isEmpty) continue;
      if (seen.add(label)) out.add(label);
    }
    return out;
  }

  Color? colorOfLabel(String label) {
    for (final s in series) {
      if (s.label == label) return s.color;
    }
    for (final b in bands) {
      if (b.label == label) return b.color;
    }
    return null;
  }
}

/// The data window and pixel rectangle a plot actually draws in.
///
/// The painter and the pointer readout share this geometry, so a hover always
/// lands on the sample the reader sees under the cursor.
class PlotFrame {
  const PlotFrame(this.bounds, this.rect, this.xTicks, this.yTicks);

  final PlotWindow bounds;
  final Rect rect;
  final List<double> xTicks;
  final List<double> yTicks;
}

const double _plotMinPadLeft = 46.0;
const double _plotPadTop = 14.0;
const double _plotPadRight = 16.0;
const double _plotPadBottom = 28.0;

TextPainter _layoutText(String text, TextStyle style) {
  return TextPainter(
    text: TextSpan(text: text, style: style),
    textDirection: TextDirection.ltr,
    textAlign: TextAlign.left,
  )..layout();
}

/// Width of one tick label, including the raised power of ten.
double _tickLabelWidth(double value, TextStyle tickStyle) {
  final parts = plotTickText(value);
  final body = _layoutText(
    parts.exponent == null ? parts.body : '${parts.body}×10',
    tickStyle,
  );
  if (parts.exponent == null) return body.width;
  final power = _layoutText(
    parts.exponent! < 0 ? '−${parts.exponent!.abs()}' : '${parts.exponent}',
    tickStyle.copyWith(fontSize: (tickStyle.fontSize ?? 10) * 0.72),
  );
  return body.width + power.width;
}

/// The frame [spec] occupies inside a canvas of [size], or null when the spec
/// has no finite window.  Mirrors the painter's layout exactly.
@visibleForTesting
PlotFrame? resolvePlotFrame(
  PlotSpec spec,
  Size size, {
  required TextStyle tickStyle,
}) {
  final bounds = resolvePlotBounds(spec);
  if (bounds == null || !bounds.valid) return null;
  final xTicks = plotTicks(bounds.x0, bounds.x1);
  final yTicks = plotTicks(bounds.y0, bounds.y1);
  var widestY = 0.0;
  for (final value in yTicks) {
    widestY = math.max(widestY, _tickLabelWidth(value, tickStyle));
  }
  final left = math.max(_plotMinPadLeft, widestY + 14);
  final top = spec.yLabel == null ? _plotPadTop : 26.0;
  final bottom = _plotPadBottom + (spec.xLabel == null ? 0 : 14.0);
  final rect = Rect.fromLTRB(
    left,
    top,
    math.max(left + 10, size.width - _plotPadRight),
    math.max(top + 10, size.height - bottom),
  );
  return PlotFrame(bounds, rect, xTicks, yTicks);
}

class _PlotReadout {
  const _PlotReadout({
    required this.x,
    required this.y,
    required this.pixel,
    this.label,
  });

  final double x;
  final double y;
  final Offset pixel;
  final String? label;
}

/// A responsive plot with axes, ticks, optional domain bands, asymptotes,
/// direction-field arrows and a pointer readout.
///
/// Hovering with a mouse (or dragging a finger) snaps to the nearest sample
/// and shows its exact coordinates.  The distance is measured in pixels, so
/// dense clusters and sparse tails behave the same way.
class MathPlot extends StatefulWidget {
  const MathPlot({
    super.key,
    required this.spec,
    this.height = 300,
    this.legend = true,
    this.caption,
  });

  final PlotSpec spec;
  final double height;
  final bool legend;
  final String? caption;

  @override
  State<MathPlot> createState() => _MathPlotState();
}

class _MathPlotState extends State<MathPlot> {
  // Local position of the pointer, or null when it is outside the canvas.
  Offset? _pointer;

  void _move(Offset position) {
    if (_pointer == position) return;
    setState(() => _pointer = position);
  }

  void _clear() {
    if (_pointer == null) return;
    setState(() => _pointer = null);
  }

  _PlotReadout? _nearest(PlotFrame frame, PlotSpec spec) {
    final pointer = _pointer;
    if (pointer == null || !frame.rect.inflate(14).contains(pointer)) {
      return null;
    }
    final rect = frame.rect;
    double bestSquared = 26 * 26;
    _PlotReadout? found;

    void consider(double x, double y, String? label) {
      if (!x.isFinite || !y.isFinite) return;
      final px =
          rect.left + (x - frame.bounds.x0) / frame.bounds.xSpan * rect.width;
      final py =
          rect.bottom -
          (y - frame.bounds.y0) / frame.bounds.ySpan * rect.height;
      if (!rect.inflate(2).contains(Offset(px, py))) return;
      final dx = px - pointer.dx;
      final dy = py - pointer.dy;
      final squared = dx * dx + dy * dy;
      if (squared > bestSquared) return;
      bestSquared = squared;
      found = _PlotReadout(x: x, y: y, pixel: Offset(px, py), label: label);
    }

    for (final series in spec.series) {
      final n = math.min(series.xs.length, series.ys.length);
      // A long sampled curve does not need every point for a pixel-accurate
      // snap; a bounded stride keeps a hover cheap.
      final step = n > 2000 ? n ~/ 2000 + 1 : 1;
      for (var i = 0; i < n; i += step) {
        consider(series.xs[i], series.ys[i], series.label);
      }
    }
    for (final marker in spec.markers) {
      consider(marker.x, marker.y, marker.label);
    }
    return found;
  }

  Widget _readoutCard(BuildContext context, _PlotReadout readout, Size size) {
    final c = context.colors;
    final spec = widget.spec;
    final xName = spec.xLabel == null || spec.xLabel!.isEmpty
        ? 'x'
        : spec.xLabel!;
    final yName = readout.label == null || readout.label!.isEmpty
        ? (spec.yLabel == null || spec.yLabel!.isEmpty ? 'y' : spec.yLabel!)
        : readout.label!;
    final left = (readout.pixel.dx + 12)
        .clamp(4.0, math.max(4.0, size.width - 190))
        .toDouble();
    final top = (readout.pixel.dy - 58)
        .clamp(4.0, math.max(4.0, size.height - 64))
        .toDouble();
    final style = Theme.of(context).textTheme.bodySmall;
    return Positioned(
      left: left,
      top: top,
      child: IgnorePointer(
        child: Container(
          constraints: const BoxConstraints(maxWidth: 180),
          padding: const EdgeInsets.symmetric(horizontal: 9, vertical: 6),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(9),
            border: Border.all(color: c.line),
          ),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                yName,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: style?.copyWith(
                  color: c.muted,
                  fontSize: 10,
                  fontFamily: 'Vazirmatn',
                ),
              ),
              Text(
                '$xName = ${_trim(readout.x)}',
                style: style?.copyWith(fontFamily: 'Vazirmatn'),
              ),
              Text(
                _trim(readout.y),
                style: style?.copyWith(
                  fontFamily: 'Vazirmatn',
                  fontWeight: FontWeight.w600,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final spec = widget.spec;
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final showLegend = widget.legend && spec.legend.isNotEmpty;
    final tickStyle = TextStyle(
      color: c.muted,
      fontSize: 10,
      fontFamily: 'Vazirmatn',
    );
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Container(
          height: widget.height,
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(16),
            border: Border.all(color: c.line),
          ),
          clipBehavior: Clip.antiAlias,
          child: Directionality(
            textDirection: TextDirection.ltr,
            child: LayoutBuilder(
              builder: (context, constraints) {
                final size = Size(constraints.maxWidth, constraints.maxHeight);
                final frame = resolvePlotFrame(
                  spec,
                  size,
                  tickStyle: tickStyle,
                );
                final readout = frame == null ? null : _nearest(frame, spec);
                return MouseRegion(
                  onHover: (event) => _move(event.localPosition),
                  onExit: (_) => _clear(),
                  child: GestureDetector(
                    behavior: HitTestBehavior.opaque,
                    onTapDown: (details) => _move(details.localPosition),
                    onTapUp: (_) => _clear(),
                    onTapCancel: _clear,
                    // A horizontal drag reads the curve without stealing the
                    // vertical scroll gesture from the page.
                    onHorizontalDragStart: (details) =>
                        _move(details.localPosition),
                    onHorizontalDragUpdate: (details) =>
                        _move(details.localPosition),
                    onHorizontalDragEnd: (_) => _clear(),
                    onHorizontalDragCancel: _clear,
                    child: Stack(
                      fit: StackFit.expand,
                      children: [
                        CustomPaint(
                          painter: _PlotPainter(
                            spec: spec,
                            colors: c,
                            textDirection: Directionality.of(context),
                            tickStyle: tickStyle,
                            emptyMessage:
                                spec.emptyMessage ??
                                L10n(Localizations.localeOf(context))
                                    .t('plot.no_finite_samples'),
                          ),
                          size: Size.infinite,
                        ),
                        if (readout != null)
                          _readoutCard(context, readout, size),
                      ],
                    ),
                  ),
                );
              },
            ),
          ),
        ),
        if (showLegend) ...[
          const SizedBox(height: 10),
          Wrap(
            spacing: 14,
            runSpacing: 6,
            children: [
              for (final label in spec.legend)
                Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Container(
                      width: 9,
                      height: 9,
                      decoration: BoxDecoration(
                        color: spec.colorOfLabel(label) ?? c.accent,
                        shape: BoxShape.circle,
                      ),
                    ),
                    const SizedBox(width: 6),
                    Text(label, style: Theme.of(context).textTheme.bodySmall),
                  ],
                ),
            ],
          ),
        ],
        if (widget.caption != null) ...[
          const SizedBox(height: 8),
          MathText(
            widget.caption!,
            style: Theme.of(context).textTheme.bodySmall,
          ),
        ],
      ],
    );
  }
}

/// The window a plot draws, in data coordinates.
class PlotWindow {
  const PlotWindow(this.x0, this.x1, this.y0, this.y1);

  final double x0;
  final double x1;
  final double y0;
  final double y1;

  double get xSpan => x1 - x0;
  double get ySpan => y1 - y0;

  bool get valid => xSpan > 0 && ySpan > 0;
}

/// The range that holds almost every finite value.
///
/// A pole turns a handful of samples into huge numbers; plotting them at face
/// value flattens the rest of the curve into a line. When the full span is more
/// than eight times the 2 %…98 % band the band wins, so the interesting part
/// keeps its shape. A well-behaved data set is returned untouched.
@visibleForTesting
({double lo, double hi})? robustValueRange(Iterable<double> values) {
  final finite = values.where((v) => v.isFinite).toList()..sort();
  if (finite.isEmpty) return null;
  var lo = finite.first;
  var hi = finite.last;
  if (finite.length > 8 && hi - lo > 1e-12) {
    final coreLo = finite[(finite.length * 0.02).floor()];
    final coreHiIndex = (finite.length * 0.98)
        .ceil()
        .clamp(0, finite.length - 1)
        .toInt();
    final coreHi = finite[coreHiIndex];
    final core = coreHi - coreLo;
    if (core > 1e-12 && hi - lo > 8 * core) {
      lo = coreLo;
      hi = coreHi;
    }
  }
  return (lo: lo, hi: hi);
}

/// Picks the window for a spec. An explicit side always wins; a missing side
/// falls back to the data, so a caller may pin only `xMin` or only `yMax`.
///
/// Automatic y sides use [robustValueRange], so a pole's huge samples do not
/// flatten the interesting part while a caller's own limits are never silently
/// moved.
@visibleForTesting
PlotWindow? resolvePlotBounds(PlotSpec spec) {
  final xs = <double>[];
  final ys = <double>[];
  for (final s in spec.series) {
    final n = math.min(s.xs.length, s.ys.length);
    for (var i = 0; i < n; i++) {
      final x = s.xs[i];
      final y = s.ys[i];
      if (x.isFinite && y.isFinite) {
        xs.add(x);
        ys.add(y);
      }
    }
  }
  for (final m in spec.markers) {
    if (m.x.isFinite && m.y.isFinite) {
      xs.add(m.x);
      ys.add(m.y);
    }
  }
  for (final b in spec.bands) {
    final target = b.horizontal ? ys : xs;
    if (!b.interval.loInfinite) target.add(b.interval.lo);
    if (!b.interval.hiInfinite) target.add(b.interval.hi);
  }
  for (final a in spec.asymptotes) {
    if (a.isFinite) xs.add(a);
  }
  for (final a in spec.arrows) {
    if (a.x.isFinite) xs.add(a.x);
    if (a.y.isFinite) ys.add(a.y);
  }

  double? x0 = spec.xMin;
  double? x1 = spec.xMax;
  if (x0 == null || x1 == null) {
    if (xs.isEmpty) return null;
    x0 ??= xs.reduce(math.min);
    x1 ??= xs.reduce(math.max);
    if (x1 - x0 < 1e-12) {
      // Widen only the side the caller left free.
      if (spec.xMin == null && spec.xMax == null) {
        x0 -= 1;
        x1 += 1;
      } else if (spec.xMin == null) {
        x0 = x1 - 1;
      } else {
        x1 = x0 + 1;
      }
    }
  } else if (x1 - x0 < 1e-12) {
    return null;
  }

  final robust = robustValueRange(ys);
  double? y0 = spec.yMin;
  double? y1 = spec.yMax;
  if (y0 == null || y1 == null) {
    if (robust == null) {
      if (spec.series.isEmpty && spec.arrows.isEmpty) return null;
      // Keep the pinned side and give the other a readable unit span.
      if (y0 == null && y1 == null) {
        y0 = -1;
        y1 = 1;
      } else if (y0 == null) {
        y0 = y1! - 1;
      } else {
        y1 = y0 + 1;
      }
    } else {
      y0 ??= robust.lo;
      y1 ??= robust.hi;
    }
  }

  if (y1 - y0 < 1e-12) {
    // A degenerate explicit window is an error; an automatic one gets padding.
    if (spec.yMin != null && spec.yMax != null) return null;
    final pad = math.max(0.5, y0.abs() * 0.2);
    if (spec.yMin == null) y0 -= pad;
    if (spec.yMax == null) y1 += pad;
    if (y1 - y0 < 1e-12) return null;
  }

  final xPad = (x1 - x0) * 0.03;
  final yPad = (y1 - y0) * 0.06;
  return PlotWindow(x0 - xPad, x1 + xPad, y0 - yPad, y1 + yPad);
}

/// Tick positions at a "nice" step, always inside `[lo, hi]`.
@visibleForTesting
List<double> plotTicks(double lo, double hi) {
  if (!lo.isFinite || !hi.isFinite || hi <= lo) return const [];
  final step = _niceStep((hi - lo) / 5);
  final first = (lo / step).ceil() * step;
  final count = ((hi - first) / step + 1e-9).floor();
  final out = <double>[];
  for (var i = 0; i <= count && out.length < 24; i++) {
    final v = first + step * i;
    out.add(v.abs() < step * 1e-9 ? 0 : v);
  }
  return out;
}

/// A tick label split into its body and, for very large or very small
/// magnitudes, a power of ten: `2.5×10⁴` is drawn as `2.5×10` plus a raised
/// `4`. The exponent is painted separately so it stays readable even when the
/// UI font has no superscript glyphs.
class PlotTickText {
  const PlotTickText(this.body, [this.exponent]);

  final String body;
  final int? exponent;
}

@visibleForTesting
PlotTickText plotTickText(double v) {
  if (v == 0) return const PlotTickText('0');
  final a = v.abs();
  if (a >= 1e6 || a < 1e-4) {
    var exp = (math.log(a) / math.ln10).floor();
    var mant = v / math.pow(10, exp);
    // A mantissa rounded to four decimals must not print as 10×10ⁿ; carry it
    // into the exponent instead.
    if (mant.abs() >= 9.99995) {
      mant /= 10;
      exp += 1;
    }
    final m = mant.abs() < 1e-9 ? '0' : _trim(mant);
    return PlotTickText(m.replaceAll('-', '−'), exp);
  }
  return PlotTickText(_trim(v).replaceAll('-', '−'));
}

double _niceStep(double raw) {
  if (!raw.isFinite || raw <= 0) return 1;
  final mag = math.pow(10, (math.log(raw) / math.ln10).floor()).toDouble();
  final norm = raw / mag;
  double nice;
  // 2.5 keeps a wide window from falling back to three lonely ticks: an
  // 16-unit span gets 2.5 spacing instead of 5.
  if (norm < 1.5) {
    nice = 1;
  } else if (norm < 2.25) {
    nice = 2;
  } else if (norm < 3.5) {
    nice = 2.5;
  } else if (norm < 7.5) {
    nice = 5;
  } else {
    nice = 10;
  }
  return nice * mag;
}

String _trim(double v) {
  var s = v.toStringAsFixed(4);
  s = s.replaceFirst(RegExp(r'0+$'), '');
  s = s.replaceFirst(RegExp(r'\.$'), '');
  return s == '-0' ? '0' : s;
}

/// One measured tick label. [body] holds the number (and `×10`), [power] the
/// raised exponent when the value is written in scientific notation.
class _TickLabel {
  _TickLabel(this.body, this.power);

  final TextPainter body;
  final TextPainter? power;

  double get width => body.width + (power?.width ?? 0);
  double get height => body.height;
}

class _PlotPainter extends CustomPainter {
  _PlotPainter({
    required this.spec,
    required this.colors,
    required this.textDirection,
    required this.tickStyle,
    required this.emptyMessage,
  });

  final PlotSpec spec;
  final OdeColors colors;
  final TextDirection textDirection;
  final TextStyle tickStyle;
  final String emptyMessage;

  TextStyle get _tickStyle => tickStyle;

  TextStyle get _axisLabelStyle => TextStyle(
    color: colors.muted,
    fontSize: 11,
    fontFamily: 'Vazirmatn',
    fontStyle: FontStyle.italic,
  );

  @override
  void paint(Canvas canvas, Size size) {
    // Tick labels decide the left margin: a long label such as −100000 must
    // not be cut by the frame edge.  The frame helper is shared with the
    // pointer readout so both agree on where the plot lives.
    final frame = resolvePlotFrame(spec, size, tickStyle: _tickStyle);
    if (frame == null) {
      _drawEmpty(canvas, size);
      return;
    }
    final bounds = frame.bounds;
    final rect = frame.rect;
    final xTicks = frame.xTicks;
    final yTicks = frame.yTicks;
    final xLabels = [for (final v in xTicks) _tickLabel(v)];
    final yLabels = [for (final v in yTicks) _tickLabel(v)];

    double px(double x) =>
        rect.left + (x - bounds.x0) / bounds.xSpan * rect.width;
    double py(double y) =>
        rect.bottom - (y - bounds.y0) / bounds.ySpan * rect.height;

    canvas.save();
    canvas.clipRect(rect);

    if (spec.showGrid) _drawGrid(canvas, rect, bounds, px, py);

    // A tint that reads as a gentle wash on a dark canvas turns the whole
    // light chart lavender, so scale it to the surface brightness.
    final bandAlpha = colors.background.computeLuminance() > 0.5 ? 0.05 : 0.09;
    for (final band in spec.bands) {
      if (band.horizontal) {
        // An infinite lower bound reaches the bottom of the plot, not the top:
        // py() grows downward, so lo/hi must be mapped to their own edges.
        final y0 = band.interval.loInfinite
            ? rect.bottom
            : py(band.interval.lo);
        final y1 = band.interval.hiInfinite ? rect.top : py(band.interval.hi);
        final top = math.max(rect.top, math.min(y0, y1));
        final bottom = math.min(rect.bottom, math.max(y0, y1));
        if (bottom <= top) continue;
        canvas.drawRect(
          Rect.fromLTRB(rect.left, top, rect.right, bottom),
          Paint()..color = band.color.withValues(alpha: bandAlpha),
        );
      } else {
        final x0 = band.interval.loInfinite ? rect.left : px(band.interval.lo);
        final x1 = band.interval.hiInfinite ? rect.right : px(band.interval.hi);
        final left = math.max(rect.left, math.min(x0, x1));
        final right = math.min(rect.right, math.max(x0, x1));
        if (right <= left) continue;
        canvas.drawRect(
          Rect.fromLTRB(left, rect.top, right, rect.bottom),
          Paint()..color = band.color.withValues(alpha: bandAlpha),
        );
      }
    }

    for (final a in spec.asymptotes) {
      if (!a.isFinite || a < bounds.x0 || a > bounds.x1) continue;
      _dashedLine(
        canvas,
        Offset(px(a), rect.top),
        Offset(px(a), rect.bottom),
        colors.warning.withValues(alpha: 0.55),
      );
    }

    for (final g in spec.guides) {
      if (!g.isFinite || g < bounds.x0 || g > bounds.x1) continue;
      _dashedLine(
        canvas,
        Offset(px(g), rect.top),
        Offset(px(g), rect.bottom),
        colors.accent.withValues(alpha: 0.35),
      );
    }

    if (spec.showAxes) {
      _drawAxes(canvas, rect, bounds, px, py);
    }

    for (final arrow in spec.arrows) {
      _drawArrow(canvas, rect, bounds, arrow, px, py);
    }

    for (final series in spec.series) {
      _drawSeries(canvas, rect, bounds, series, px, py);
    }

    for (final marker in spec.markers) {
      if (!marker.x.isFinite || !marker.y.isFinite) continue;
      final p = Offset(px(marker.x), py(marker.y));
      if (!rect.inflate(8).contains(p)) continue;
      _drawMarker(canvas, p, marker);
    }

    canvas.restore();
    _drawTicks(canvas, rect, xTicks, yTicks, px, py, xLabels, yLabels);
    _drawAxisLabels(canvas, rect);
  }

  void _drawGrid(
    Canvas canvas,
    Rect rect,
    PlotWindow b,
    double Function(double) px,
    double Function(double) py,
  ) {
    final paint = Paint()
      ..color = colors.line.withValues(alpha: 0.45)
      ..strokeWidth = 1;
    for (final x in plotTicks(b.x0, b.x1)) {
      final sx = px(x);
      canvas.drawLine(Offset(sx, rect.top), Offset(sx, rect.bottom), paint);
    }
    for (final y in plotTicks(b.y0, b.y1)) {
      final sy = py(y);
      canvas.drawLine(Offset(rect.left, sy), Offset(rect.right, sy), paint);
    }
  }

  void _drawAxes(
    Canvas canvas,
    Rect rect,
    PlotWindow b,
    double Function(double) px,
    double Function(double) py,
  ) {
    final paint = Paint()
      ..color = colors.muted.withValues(alpha: 0.75)
      ..strokeWidth = 1.3;
    if (b.y0 <= 0 && b.y1 >= 0) {
      final y = py(0);
      canvas.drawLine(Offset(rect.left, y), Offset(rect.right, y), paint);
    }
    if (b.x0 <= 0 && b.x1 >= 0) {
      final x = px(0);
      canvas.drawLine(Offset(x, rect.top), Offset(x, rect.bottom), paint);
    }
  }

  void _drawSeries(
    Canvas canvas,
    Rect rect,
    PlotWindow b,
    PlotSeries series,
    double Function(double) px,
    double Function(double) py,
  ) {
    final n = math.min(series.xs.length, series.ys.length);
    if (n < 2) {
      if (n == 1) {
        final x = series.xs[0];
        final y = series.ys[0];
        if (x.isFinite && y.isFinite) {
          canvas.drawCircle(
            Offset(px(x), py(y)),
            2,
            Paint()..color = series.color,
          );
        }
      }
      return;
    }
    final path = Path();
    final fill = Path();
    // A filled area runs to the x-axis, not to the bottom of the frame: when
    // the window does not include y = 0 the baseline is clamped to the edge.
    final baseline = py(0).clamp(rect.top, rect.bottom);
    var penDown = false;
    var lastY = double.nan;
    var lastX = rect.left;
    final jumpLimit = b.ySpan * 1.6;
    for (var i = 0; i < n; i++) {
      final x = series.xs[i];
      final y = series.ys[i];
      if (!x.isFinite || !y.isFinite) {
        // A hole ends the area at the last real x instead of dragging it to
        // the next finite sample across the gap.
        if (penDown) {
          fill.lineTo(lastX, baseline);
          penDown = false;
        }
        lastY = double.nan;
        continue;
      }
      final p = Offset(px(x), py(y));
      final prevX = lastX;
      lastX = p.dx;
      if (!penDown) {
        path.moveTo(p.dx, p.dy);
        fill.moveTo(p.dx, baseline);
        fill.lineTo(p.dx, p.dy);
        penDown = true;
      } else {
        final jump = (y - lastY).abs();
        if (jump > jumpLimit) {
          // Close the previous slice at its own x before starting the next,
          // otherwise the fill spans the asymptote as a solid block.
          fill.lineTo(prevX, baseline);
          path.moveTo(p.dx, p.dy);
          fill.moveTo(p.dx, baseline);
          fill.lineTo(p.dx, p.dy);
        } else {
          path.lineTo(p.dx, p.dy);
          fill.lineTo(p.dx, p.dy);
        }
      }
      lastY = y;
    }
    if (series.fill) {
      fill.lineTo(lastX, baseline);
      fill.close();
      canvas.drawPath(
        fill,
        Paint()..color = series.color.withValues(alpha: 0.12),
      );
    }
    if (series.dashed) {
      _drawDashedPath(canvas, path, series.color, series.width);
    } else {
      canvas.drawPath(
        path,
        Paint()
          ..color = series.color
          ..style = PaintingStyle.stroke
          ..strokeWidth = series.width
          ..strokeCap = StrokeCap.round
          ..strokeJoin = StrokeJoin.round
          ..isAntiAlias = true,
      );
    }
  }

  void _drawMarker(Canvas canvas, Offset p, PlotMarker marker) {
    switch (marker.kind) {
      case PlotMarkerKind.hole:
        canvas.drawCircle(p, 4.5, Paint()..color = colors.cardAlt);
        canvas.drawCircle(
          p,
          4.5,
          Paint()
            ..color = marker.color
            ..style = PaintingStyle.stroke
            ..strokeWidth = 1.8,
        );
      case PlotMarkerKind.singular:
        final paint = Paint()
          ..color = marker.color
          ..style = PaintingStyle.stroke
          ..strokeWidth = 1.8;
        canvas.drawLine(p.translate(-3, -3), p.translate(3, 3), paint);
        canvas.drawLine(p.translate(3, -3), p.translate(-3, 3), paint);
      case PlotMarkerKind.point:
        canvas.drawCircle(p, 3.6, Paint()..color = marker.color);
        canvas.drawCircle(
          p,
          3.6,
          Paint()
            ..color = colors.cardAlt
            ..style = PaintingStyle.stroke
            ..strokeWidth = 1.2,
        );
    }
  }

  void _drawArrow(
    Canvas canvas,
    Rect rect,
    PlotWindow b,
    PlotArrow arrow,
    double Function(double) px,
    double Function(double) py,
  ) {
    if (!arrow.x.isFinite || !arrow.y.isFinite || !arrow.slope.isFinite) {
      return;
    }
    final x = arrow.x;
    final y = arrow.y;
    if (x < b.x0 || x > b.x1 || y < b.y0 || y > b.y1) return;
    final scaleX = rect.width / b.xSpan;
    final scaleY = rect.height / b.ySpan;
    var vx = scaleX;
    var vy = -arrow.slope * scaleY;
    final len = math.sqrt(vx * vx + vy * vy);
    if (!len.isFinite || len <= 0) return;
    vx /= len;
    vy /= len;
    final half = 4.6;
    final centre = Offset(px(x), py(y));
    final a = centre.translate(-vx * half, -vy * half);
    final tip = centre.translate(vx * half, vy * half);
    final paint = Paint()
      ..color = colors.accent.withValues(alpha: 0.55)
      ..strokeWidth = 1.15
      ..strokeCap = StrokeCap.round;
    canvas.drawLine(a, tip, paint);
    final back = 2.6;
    final wing = 1.7;
    canvas.drawLine(
      tip,
      tip.translate(-vx * back + vy * wing, -vy * back - vx * wing),
      paint,
    );
    canvas.drawLine(
      tip,
      tip.translate(-vx * back - vy * wing, -vy * back + vx * wing),
      paint,
    );
  }

  void _drawTicks(
    Canvas canvas,
    Rect rect,
    List<double> xTicks,
    List<double> yTicks,
    double Function(double) px,
    double Function(double) py,
    List<_TickLabel> xLabels,
    List<_TickLabel> yLabels,
  ) {
    for (var i = 0; i < xTicks.length && i < xLabels.length; i++) {
      final sx = px(xTicks[i]);
      if (sx < rect.left - 1 || sx > rect.right + 1) continue;
      final label = xLabels[i];
      // Keep the label inside the frame instead of letting the first and last
      // tick be cut in half by the chart edge.
      var dx = sx - label.width / 2;
      dx = math.min(dx, rect.right - label.width);
      dx = math.max(dx, rect.left);
      _paintTickLabel(canvas, label, Offset(dx, rect.bottom + 7));
    }
    for (var i = 0; i < yTicks.length && i < yLabels.length; i++) {
      final sy = py(yTicks[i]);
      if (sy < rect.top - 1 || sy > rect.bottom + 1) continue;
      final label = yLabels[i];
      _paintTickLabel(
        canvas,
        label,
        Offset(rect.left - 7 - label.width, sy - label.height / 2),
      );
    }
  }

  _TickLabel _tickLabel(double value) {
    final parts = plotTickText(value);
    final body = _layout(
      parts.exponent == null ? parts.body : '${parts.body}×10',
      _tickStyle,
    );
    final power = parts.exponent == null
        ? null
        : _layout(
            parts.exponent! < 0
                ? '−${parts.exponent!.abs()}'
                : '${parts.exponent}',
            _tickStyle.copyWith(fontSize: (_tickStyle.fontSize ?? 10) * 0.72),
          );
    return _TickLabel(body, power);
  }

  /// Draws the body and, when present, the raised power of ten.
  void _paintTickLabel(Canvas canvas, _TickLabel label, Offset at) {
    label.body.paint(canvas, at);
    final power = label.power;
    if (power != null) {
      power.paint(
        canvas,
        Offset(at.dx + label.body.width, at.dy - label.body.height * 0.34),
      );
    }
  }

  /// Axis names live outside the frame: y above the top-left corner and x
  /// under the bottom-right one, where the ticks have already made room.
  void _drawAxisLabels(Canvas canvas, Rect rect) {
    final yLabel = spec.yLabel;
    if (yLabel != null && yLabel.isNotEmpty) {
      _text(
        canvas,
        yLabel,
        Offset(rect.left, 2),
        _axisLabelStyle,
        align: TextAlign.left,
        direction: TextDirection.ltr,
      );
    }
    final xLabel = spec.xLabel;
    if (xLabel != null && xLabel.isNotEmpty) {
      _text(
        canvas,
        xLabel,
        Offset(rect.right, rect.bottom + 20),
        _axisLabelStyle,
        align: TextAlign.right,
        direction: TextDirection.ltr,
      );
    }
  }

  TextPainter _layout(String text, TextStyle style) => _layoutText(text, style);

  void _text(
    Canvas canvas,
    String text,
    Offset offset,
    TextStyle style, {
    TextAlign align = TextAlign.left,
    TextDirection? direction,
  }) {
    final tp = TextPainter(
      text: TextSpan(text: text, style: style),
      textDirection: direction ?? textDirection,
      textAlign: align,
    )..layout();
    var dx = offset.dx;
    if (align == TextAlign.center) dx -= tp.width / 2;
    if (align == TextAlign.right) dx -= tp.width;
    tp.paint(canvas, Offset(dx, offset.dy));
  }

  void _drawEmpty(Canvas canvas, Size size) {
    final tp = TextPainter(
      text: TextSpan(
        text: emptyMessage,
        style: TextStyle(
          fontFamily: 'Vazirmatn',
          color: colors.muted,
          fontSize: 12.5,
        ),
      ),
      textDirection: textDirection,
      textAlign: TextAlign.center,
    )..layout(maxWidth: size.width - 32);
    tp.paint(
      canvas,
      Offset((size.width - tp.width) / 2, (size.height - tp.height) / 2),
    );
  }

  static void _dashedLine(Canvas canvas, Offset a, Offset b, Color color) {
    final paint = Paint()
      ..color = color
      ..strokeWidth = 1.3;
    const dash = 5.0;
    const gap = 4.0;
    final delta = b - a;
    final length = delta.distance;
    if (length <= 0) return;
    final unit = delta / length;
    var t = 0.0;
    while (t < length) {
      final end = math.min(t + dash, length);
      canvas.drawLine(a + unit * t, a + unit * end, paint);
      t = end + gap;
    }
  }

  static void _drawDashedPath(
    Canvas canvas,
    Path path,
    Color color,
    double width,
  ) {
    final paint = Paint()
      ..color = color
      ..style = PaintingStyle.stroke
      ..strokeWidth = width
      ..strokeCap = StrokeCap.round;
    for (final metric in path.computeMetrics()) {
      var distance = 0.0;
      while (distance < metric.length) {
        final end = math.min(distance + 6, metric.length);
        canvas.drawPath(metric.extractPath(distance, end), paint);
        distance = end + 4;
      }
    }
  }

  @override
  bool shouldRepaint(covariant _PlotPainter oldDelegate) =>
      oldDelegate.spec != spec ||
      oldDelegate.colors != colors ||
      oldDelegate.textDirection != textDirection ||
      oldDelegate.tickStyle != tickStyle;
}

/// The sentence under a failed plot. A timeout names its own cause; every
/// other failure keeps the generic message.
String? _plotFailure(Object error, L10n l10n) {
  // Cancel is not a failure: the caller clears its busy flag and shows no
  // banner, exactly like the solve path.
  if (error is EngineCancelled) return null;
  return error is EngineTimeout
      ? l10n.t('ui.plot_timed_out', {
          'seconds': '${NativeEngine.timeout.inSeconds}',
        })
      : l10n.t('ui.plot_error');
}

/// A failed plot with the one action that usually helps: sample again.
class _PlotFailure extends StatelessWidget {
  const _PlotFailure({
    required this.message,
    required this.height,
    required this.l10n,
    required this.onRetry,
  });

  final String message;
  final double height;
  final L10n l10n;
  final VoidCallback onRetry;

  @override
  Widget build(BuildContext context) {
    return SizedBox(
      height: height,
      child: Center(
        child: SingleChildScrollView(
          padding: const EdgeInsets.symmetric(horizontal: 6),
          child: ErrorBanner(
            title: l10n.t('ui.could_not_draw_the_plot'),
            message: message,
            hint: l10n.t('ui.try_a_smaller_interval'),
            onRetry: onRetry,
            retryLabel: l10n.t('ui.try_again'),
          ),
        ),
      ),
    );
  }
}

/// Samples a function through the native engine and paints it, keeping the
/// loading/error states local to the chart.
class CurvePlot extends StatefulWidget {
  const CurvePlot({
    super.key,
    required this.engine,
    required this.expression,
    required this.l10n,
    this.variable = 'x',
    this.xmin = -10,
    this.xmax = 10,
    this.samples = 600,
    this.height = 300,
    this.title,
    this.caption,
    this.markers = const [],
    this.asymptotes = const [],
    this.guides = const [],
    this.bands = const [],
    this.extraSeries = const [],
    this.yMin,
    this.yMax,
    this.color,
  });

  final NativeEngine? engine;
  final String expression;
  final L10n l10n;
  final String variable;
  final double xmin;
  final double xmax;
  final int samples;
  final double height;
  final String? title;
  final String? caption;
  final List<PlotMarker> markers;
  final List<double> asymptotes;
  final List<double> guides;
  final List<PlotBand> bands;
  final List<PlotSeries> extraSeries;
  final double? yMin;
  final double? yMax;
  final Color? color;

  @override
  State<CurvePlot> createState() => _CurvePlotState();
}

class _CurvePlotState extends State<CurvePlot> {
  SampleResult? _sample;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant CurvePlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.expression != widget.expression ||
        oldWidget.variable != widget.variable ||
        oldWidget.xmin != widget.xmin ||
        oldWidget.xmax != widget.xmax ||
        oldWidget.samples != widget.samples ||
        oldWidget.engine != widget.engine) {
      _load();
    }
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    final expression = widget.expression.trim();
    if (engine == null || expression.isEmpty) {
      setState(() {
        _sample = null;
        _error = null;
        _busy = false;
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final result = await engine.sampleAsync(
        expression,
        x: widget.variable.trim().isEmpty ? 'x' : widget.variable.trim(),
        xmin: widget.xmin,
        xmax: widget.xmax,
        samples: widget.samples,
      );
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        if (!result.ok) {
          _sample = null;
          _error = result.error.isEmpty
              ? widget.l10n.t('ui.could_not_sample_the_function')
              : widget.l10n.t(result.error);
        } else {
          _sample = result;
        }
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _sample = null;
        _error = _plotFailure(e, widget.l10n);
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final accent = widget.color ?? c.accent;
    final sample = _sample;
    final spec = PlotSpec(
      series: [
        if (sample != null)
          PlotSeries(
            xs: sample.xs,
            ys: sample.ys,
            color: accent,
            label: 'y = ${widget.expression}',
          ),
        ...widget.extraSeries,
      ],
      markers: widget.markers,
      asymptotes: widget.asymptotes,
      guides: widget.guides,
      bands: widget.bands,
      yMin: widget.yMin,
      yMax: widget.yMax,
      xMin: widget.xmin,
      xMax: widget.xmax,
    );
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: accent,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(context).textTheme.titleMedium
                        ?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            _PlotFailure(
              message: _error!,
              height: widget.height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          else
            MathPlot(
              key: const ValueKey('curve-ready'),
              spec: spec,
              height: widget.height,
              caption: widget.caption,
            ),
        ],
      ),
    );
  }
}

/// Direction field for a first-order equation plus several RK4 trajectories.
class FieldPlot extends StatefulWidget {
  const FieldPlot({
    super.key,
    required this.engine,
    required this.expression,
    required this.l10n,
    this.xVariable = 'x',
    this.yVariable = 'y',
    this.xmin = -6,
    this.xmax = 6,
    this.ymin = -6,
    this.ymax = 6,
    this.cols = 17,
    this.rows = 17,
    this.curves = 6,
    this.height = 330,
    this.title,
    this.caption,
    this.extraCurves = const [],
  });

  final NativeEngine? engine;
  final String expression;
  final L10n l10n;
  final String xVariable;
  final String yVariable;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final int cols;
  final int rows;
  final int curves;
  final double height;
  final String? title;
  final String? caption;

  /// Curves drawn on top of the direction field, for example the original
  /// family whose orthogonal trajectories are being plotted.
  final List<PlotCurveSpec> extraCurves;

  @override
  State<FieldPlot> createState() => _FieldPlotState();
}

class _FieldPlotState extends State<FieldPlot> {
  FieldResult? _field;
  List<SampleResult?> _extraSamples = const [];
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant FieldPlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.expression != widget.expression ||
        oldWidget.xVariable != widget.xVariable ||
        oldWidget.yVariable != widget.yVariable ||
        oldWidget.xmin != widget.xmin ||
        oldWidget.xmax != widget.xmax ||
        oldWidget.ymin != widget.ymin ||
        oldWidget.ymax != widget.ymax ||
        oldWidget.cols != widget.cols ||
        oldWidget.rows != widget.rows ||
        oldWidget.curves != widget.curves ||
        oldWidget.engine != widget.engine ||
        _extraCurvesChanged(oldWidget.extraCurves)) {
      _load();
    }
  }

  bool _extraCurvesChanged(List<PlotCurveSpec> oldCurves) {
    if (oldCurves.length != widget.extraCurves.length) return true;
    for (var i = 0; i < oldCurves.length; i++) {
      final a = oldCurves[i];
      final b = widget.extraCurves[i];
      if (a.expression != b.expression) return true;
      if (a.constants.toString() != b.constants.toString()) return true;
    }
    return false;
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    final expression = widget.expression.trim();
    if (engine == null || expression.isEmpty) {
      setState(() {
        _field = null;
        _extraSamples = const [];
        _busy = false;
        _error = null;
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final result = await engine.fieldAsync(
        expression,
        x: widget.xVariable.trim().isEmpty ? 'x' : widget.xVariable.trim(),
        y: widget.yVariable.trim().isEmpty ? 'y' : widget.yVariable.trim(),
        xmin: widget.xmin,
        xmax: widget.xmax,
        ymin: widget.ymin,
        ymax: widget.ymax,
        cols: widget.cols,
        rows: widget.rows,
        curves: widget.curves,
      );
      if (!mounted || generation != _generation) return;
      if (!result.ok) {
        setState(() {
          _busy = false;
          _field = null;
          _extraSamples = const [];
          _error = result.error.isEmpty
              ? widget.l10n.t('ui.could_not_build_the_direction_field')
              : widget.l10n.t(result.error);
        });
        return;
      }
      final extras = <SampleResult?>[];
      for (final curve in widget.extraCurves) {
        try {
          final s = await engine.sampleAsync(
            curve.expression,
            x: widget.xVariable.trim().isEmpty ? 'x' : widget.xVariable.trim(),
            xmin: widget.xmin,
            xmax: widget.xmax,
            samples: 400,
            constants: curve.constants,
          );
          if (!mounted || generation != _generation) return;
          extras.add(s.ok ? s : null);
        } catch (_) {
          if (!mounted || generation != _generation) return;
          extras.add(null);
        }
      }
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _field = result;
        _extraSamples = extras;
        _error = null;
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _field = null;
        _extraSamples = const [];
        _error = _plotFailure(e, widget.l10n);
      });
    }
  }

  PlotSpec _spec(FieldResult field, OdeColors c, L10n l) {
    final arrows = <PlotArrow>[];
    if (field.cols > 1 && field.rows > 1) {
      final dx = (field.xmax - field.xmin) / (field.cols - 1);
      final dy = (field.ymax - field.ymin) / (field.rows - 1);
      for (var r = 0; r < field.rows && r < field.slopes.length; r++) {
        final row = field.slopes[r];
        for (var col = 0; col < field.cols && col < row.length; col++) {
          final slope = row[col];
          if (!slope.isFinite || slope.abs() > 1e4) continue;
          arrows.add(
            PlotArrow(
              x: field.xmin + col * dx,
              y: field.ymin + r * dy,
              slope: slope,
            ),
          );
        }
      }
    }
    final palette = <Color>[
      c.accent,
      c.success,
      c.warning,
      c.accentAlt,
      c.info,
      c.creative,
    ];
    final series = <PlotSeries>[];
    final markers = <PlotMarker>[];
    for (var i = 0; i < field.curves.length; i++) {
      final curve = field.curves[i];
      final color = palette[i % palette.length];
      // The point is a numeric run inside a translated sentence: isolate it
      // so an RTL paragraph cannot move the minus sign after the digits.
      final label = l.t('ui.solution_through', {
        'point': '\u2066(${_short(curve.icX)}, ${_short(curve.icY)})\u2069',
      });
      series.add(
        PlotSeries(xs: curve.xs, ys: curve.ys, color: color, label: label),
      );
      markers.add(PlotMarker(x: curve.icX, y: curve.icY, color: color));
    }
    // Original-family curves drawn on top of the orthogonal field. They are
    // sampled with c substituted, so each member keeps its own constant.
    for (
      var i = 0;
      i < _extraSamples.length && i < widget.extraCurves.length;
      i++
    ) {
      final sample = _extraSamples[i];
      if (sample == null) continue;
      final curve = widget.extraCurves[i];
      series.add(
        PlotSeries(
          xs: sample.xs,
          ys: sample.ys,
          color: curve.color,
          label: curve.label,
          width: curve.width,
          dashed: curve.dashed,
        ),
      );
    }
    return PlotSpec(
      arrows: arrows,
      series: series,
      markers: markers,
      xMin: field.xmin,
      xMax: field.xmax,
      yMin: field.ymin,
      yMax: field.ymax,
    );
  }

  static String _short(double v) {
    var s = v.toStringAsFixed(2);
    s = s.replaceFirst(RegExp(r'0+$'), '');
    s = s.replaceFirst(RegExp(r'\.$'), '');
    return s;
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final field = _field;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: c.accent,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(context).textTheme.titleMedium
                        ?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (field != null && field.rhs.isNotEmpty) ...[
            Directionality(
              textDirection: TextDirection.ltr,
              child: MathInline(
                math: ExView(
                  plain: '${widget.yVariable}\' = ${field.rhs}',
                  pretty: '${widget.yVariable}′ = ${field.rhs}',
                  latex: field.rhsLatex.isEmpty
                      ? '${widget.yVariable}\' = ${field.rhs}'
                      : '${widget.yVariable}\' = ${field.rhsLatex}',
                ),
                size: 13.5,
                color: c.muted,
              ),
            ),
            const SizedBox(height: 10),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: c.accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            _PlotFailure(
              message: _error!,
              height: widget.height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          else if (field != null)
            MathPlot(
              key: const ValueKey('field-ready'),
              spec: _spec(field, c, widget.l10n),
              height: widget.height,
              caption: widget.caption,
            ),
        ],
      ),
    );
  }
}

/// One curve in a [MultiCurvePlot].
class PlotCurveSpec {
  const PlotCurveSpec({
    required this.expression,
    required this.color,
    required this.label,
    this.dashed = false,
    this.width = 2.2,
    this.constants = const {},
  });

  final String expression;
  final Color color;
  final String label;
  final bool dashed;
  final double width;

  /// Numeric values substituted before sampling, for example c = 2 in a
  /// one-parameter family y(x, c).
  final Map<String, double> constants;
}

/// Draws several sampled curves in one coordinate system. The Cauchy mean value
/// theorem needs f and g side by side, and comparing them is far clearer when
/// they share axes.
class MultiCurvePlot extends StatefulWidget {
  const MultiCurvePlot({
    super.key,
    required this.engine,
    required this.l10n,
    required this.curves,
    required this.xmin,
    required this.xmax,
    this.variable = 'x',
    this.samples = 600,
    this.height = 320,
    this.title,
    this.caption,
    this.markers = const [],
    this.guides = const [],
    this.asymptotes = const [],
    this.extraSeries = const [],
  });

  final NativeEngine? engine;
  final L10n l10n;
  final List<PlotCurveSpec> curves;

  /// Ready-made series drawn on top, for example a tangent computed from the
  /// exact slope rather than sampled from an expression.
  final List<PlotSeries> extraSeries;
  final double xmin;
  final double xmax;
  final String variable;
  final int samples;
  final double height;
  final String? title;
  final String? caption;
  final List<PlotMarker> markers;
  final List<double> guides;
  final List<double> asymptotes;

  @override
  State<MultiCurvePlot> createState() => _MultiCurvePlotState();
}

class _MultiCurvePlotState extends State<MultiCurvePlot> {
  List<SampleResult?> _samples = const [];
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant MultiCurvePlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    final changed =
        oldWidget.xmin != widget.xmin ||
        oldWidget.xmax != widget.xmax ||
        oldWidget.variable != widget.variable ||
        oldWidget.samples != widget.samples ||
        oldWidget.engine != widget.engine ||
        oldWidget.curves.length != widget.curves.length;
    var curvesChanged = false;
    if (!changed) {
      for (var i = 0; i < widget.curves.length; i++) {
        final a = oldWidget.curves[i];
        final b = widget.curves[i];
        // A family member is identified by its expression *and* its constant:
        // changing c must resample the curve, not repaint the old one.
        if (a.expression != b.expression ||
            !mapEquals(a.constants, b.constants)) {
          curvesChanged = true;
          break;
        }
      }
    }
    if (changed || curvesChanged) _load();
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    if (engine == null) {
      setState(() {
        _samples = const [];
        _busy = false;
        _error = null;
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    final out = <SampleResult?>[];
    String? failure;
    for (final curve in widget.curves) {
      try {
        final r = await engine.sampleAsync(
          curve.expression,
          x: widget.variable,
          xmin: widget.xmin,
          xmax: widget.xmax,
          samples: widget.samples,
          constants: curve.constants,
        );
        if (!mounted || generation != _generation) return;
        if (!r.ok) {
          failure ??= r.error.isEmpty
              ? widget.l10n.t('ui.could_not_sample_the_function')
              : widget.l10n.t(r.error);
          out.add(null);
        } else {
          out.add(r);
        }
      } catch (e) {
        if (!mounted || generation != _generation) return;
        if (e is EngineCancelled) {
          out.add(null);
          continue;
        }
        failure ??= widget.l10n.t('ui.plot_error');
        out.add(null);
      }
    }
    if (!mounted || generation != _generation) return;
    // Only cover the card with a failure banner when every curve failed; a
    // single bad family member must not hide the curves that did sample.
    final allFailed = out.isNotEmpty && out.every((sample) => sample == null);
    setState(() {
      _busy = false;
      _samples = out;
      _error = allFailed ? failure : null;
    });
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: c.accent,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(context).textTheme.titleMedium
                        ?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: c.accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            _PlotFailure(
              message: _error!,
              height: widget.height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          else
            MathPlot(
              key: const ValueKey('multi-curve-ready'),
              height: widget.height,
              spec: PlotSpec(
                series: [
                  for (var i = 0; i < widget.curves.length; i++)
                    if (i < _samples.length && _samples[i] != null)
                      PlotSeries(
                        xs: _samples[i]!.xs,
                        ys: _samples[i]!.ys,
                        color: widget.curves[i].color,
                        label: widget.curves[i].label,
                        dashed: widget.curves[i].dashed,
                        width: widget.curves[i].width,
                      ),
                  ...widget.extraSeries,
                ],
                markers: widget.markers,
                guides: widget.guides,
                asymptotes: widget.asymptotes,
                xMin: widget.xmin,
                xMax: widget.xmax,
              ),
              caption: widget.caption,
            ),
        ],
      ),
    );
  }
}

/// Solution curves for a second-order (or reduced higher-order) equation.
///
/// The native engine reduces y'' = f(x, y, y') to the first-order system
/// (y, v) and integrates it with RK4 in both directions. This widget draws the
/// resulting family, which is the only honest visual for equations without a
/// closed form.
class OdeSolutionPlot extends StatefulWidget {
  const OdeSolutionPlot({
    super.key,
    required this.engine,
    required this.expression,
    required this.l10n,
    this.xVariable = 'x',
    this.yVariable = 'y',
    this.xmin = -6,
    this.xmax = 6,
    this.curves = 7,
    this.height = 330,
    this.title,
    this.caption,
  });

  final NativeEngine? engine;
  final String expression;
  final L10n l10n;
  final String xVariable;
  final String yVariable;
  final double xmin;
  final double xmax;
  final int curves;
  final double height;
  final String? title;
  final String? caption;

  @override
  State<OdeSolutionPlot> createState() => _OdeSolutionPlotState();
}

class _OdeSolutionPlotState extends State<OdeSolutionPlot> {
  TrajectoryResult? _result;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant OdeSolutionPlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.expression != widget.expression ||
        oldWidget.xmin != widget.xmin ||
        oldWidget.xmax != widget.xmax ||
        oldWidget.curves != widget.curves ||
        oldWidget.engine != widget.engine ||
        oldWidget.xVariable != widget.xVariable ||
        oldWidget.yVariable != widget.yVariable) {
      _load();
    }
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    if (engine == null) {
      setState(() {
        _busy = false;
        _error = widget.l10n.t(
          'ui.the_native_engine_is_not_loaded_so_the_solution',
        );
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final result = await engine.odeTrajectoryAsync(
        widget.expression,
        x: widget.xVariable.trim().isEmpty ? 'x' : widget.xVariable.trim(),
        y: widget.yVariable.trim().isEmpty ? 'y' : widget.yVariable.trim(),
        xmin: widget.xmin,
        xmax: widget.xmax,
        curves: widget.curves,
      );
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _result = result.ok ? result : null;
        _error = result.ok
            ? null
            : (result.error.isEmpty
                  ? widget.l10n.t(
                      'ui.the_solution_curves_could_not_be_computed',
                    )
                  : result.error);
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _result = null;
        _error = _plotFailure(e, widget.l10n);
      });
    }
  }

  PlotSpec _spec(TrajectoryResult result, OdeColors c, L10n l) {
    final palette = <Color>[
      c.accent,
      c.success,
      c.warning,
      c.accentAlt,
      c.info,
      c.creative,
    ];
    final series = <PlotSeries>[];
    final markers = <PlotMarker>[];
    for (var i = 0; i < result.curves.length; i++) {
      final curve = result.curves[i];
      final color = palette[i % palette.length];
      final label = 'y(${_short(curve.x0)}) = ${_short(curve.y0)}';
      series.add(
        PlotSeries(xs: curve.xs, ys: curve.ys, color: color, label: label),
      );
      markers.add(PlotMarker(x: curve.x0, y: curve.y0, color: color));
    }
    // The y window stays automatic on purpose: a solution that blows up at the
    // edge of the window must not squeeze the whole family into a flat line.
    // The bounds resolver trims such tails, and the markers keep every initial
    // condition visible.
    return PlotSpec(
      series: series,
      markers: markers,
      xMin: result.xmin,
      xMax: result.xmax,
      xLabel: widget.xVariable,
      yLabel: widget.yVariable,
    );
  }

  static String _short(double v) {
    var s = v.toStringAsFixed(2);
    s = s.replaceFirst(RegExp(r'0+$'), '');
    s = s.replaceFirst(RegExp(r'\.$'), '');
    return s;
  }

  static String _prime(int order) {
    const primes = ['', '′', '″', '‴', '⁗', '⁵', '⁶'];
    if (order >= 0 && order < primes.length) return primes[order];
    return '($order)';
  }

  /// LaTeX primes: `y'`, `y''`, and `y^{(n)}` beyond the third derivative.
  static String _primeLatex(int order) {
    if (order <= 0) return '';
    if (order <= 3) return "'" * order;
    return '^{($order)}';
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final result = _result;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: c.accent,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(context).textTheme.titleMedium
                        ?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (result != null && result.rhs.isNotEmpty) ...[
            Directionality(
              textDirection: TextDirection.ltr,
              child: MathInline(
                math: ExView(
                  plain:
                      '${widget.yVariable}${_prime(result.order)} = ${result.rhs}',
                  pretty:
                      '${widget.yVariable}${_prime(result.order)} = ${result.rhs}',
                  latex: result.rhsLatex.isEmpty
                      ? '${widget.yVariable}${_primeLatex(result.order)} = ${result.rhs}'
                      : '${widget.yVariable}${_primeLatex(result.order)} = ${result.rhsLatex}',
                ),
                size: 13.5,
                color: c.muted,
              ),
            ),
            const SizedBox(height: 10),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: c.accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            _PlotFailure(
              message: _error!,
              height: widget.height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          else if (result != null)
            MathPlot(
              key: const ValueKey('ode-solution-ready'),
              spec: _spec(result, c, widget.l10n),
              height: widget.height,
              caption: widget.caption,
            ),
        ],
      ),
    );
  }
}

/// Heat map for z = f(x, y), used by the partial-derivative page.
class SurfacePlot extends StatefulWidget {
  const SurfacePlot({
    super.key,
    required this.engine,
    required this.expression,
    required this.l10n,
    this.xVariable = 'x',
    this.yVariable = 'y',
    this.xmin = -4,
    this.xmax = 4,
    this.ymin = -4,
    this.ymax = 4,
    this.height = 320,
    this.title,
    this.caption,
  });

  final NativeEngine? engine;
  final String expression;
  final L10n l10n;
  final String xVariable;
  final String yVariable;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final double height;
  final String? title;
  final String? caption;

  @override
  State<SurfacePlot> createState() => _SurfacePlotState();
}

class _SurfacePlotState extends State<SurfacePlot> {
  SurfaceResult? _result;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant SurfacePlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.expression != widget.expression ||
        oldWidget.xVariable != widget.xVariable ||
        oldWidget.yVariable != widget.yVariable ||
        oldWidget.xmin != widget.xmin ||
        oldWidget.xmax != widget.xmax ||
        oldWidget.ymin != widget.ymin ||
        oldWidget.ymax != widget.ymax ||
        oldWidget.engine != widget.engine) {
      _load();
    }
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    if (engine == null) {
      setState(() {
        _busy = false;
        _error = widget.l10n.t(
          'ui.the_native_engine_is_not_loaded_so_the_surface_c',
        );
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final result = await engine.surfaceAsync(
        widget.expression,
        x: widget.xVariable.trim().isEmpty ? 'x' : widget.xVariable.trim(),
        y: widget.yVariable.trim().isEmpty ? 'y' : widget.yVariable.trim(),
        xmin: widget.xmin,
        xmax: widget.xmax,
        ymin: widget.ymin,
        ymax: widget.ymax,
      );
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _result = result.ok ? result : null;
        _error = result.ok
            ? null
            : (result.error.isEmpty
                  ? widget.l10n.t('ui.the_surface_could_not_be_sampled')
                  : result.error);
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _result = null;
        _error = _plotFailure(e, widget.l10n);
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final result = _result;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: c.accent,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(context).textTheme.titleMedium
                        ?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: c.accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            _PlotFailure(
              message: _error!,
              height: widget.height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          else if (result != null)
            Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Container(
                  height: widget.height,
                  decoration: BoxDecoration(
                    color: c.cardAlt,
                    borderRadius: BorderRadius.circular(16),
                    border: Border.all(color: c.line),
                  ),
                  clipBehavior: Clip.antiAlias,
                  child: Directionality(
                    textDirection: TextDirection.ltr,
                    child: CustomPaint(
                      painter: _SurfacePainter(result: result, colors: c),
                      size: Size.infinite,
                    ),
                  ),
                ),
                const SizedBox(height: 8),
                Directionality(
                  textDirection: TextDirection.ltr,
                  child: Text(
                    '${widget.xVariable}: ${_short(result.xmin)} … ${_short(result.xmax)}'
                    '   ·   ${widget.yVariable}: ${_short(result.ymin)} … ${_short(result.ymax)}',
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
                if (widget.caption != null) ...[
                  const SizedBox(height: 6),
                  MathText(
                    widget.caption!,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ],
              ],
            ),
        ],
      ),
    );
  }

  static String _short(double v) {
    var s = v.toStringAsFixed(2);
    s = s.replaceFirst(RegExp(r'0+$'), '');
    s = s.replaceFirst(RegExp(r'\.$'), '');
    return s;
  }
}

class _SurfacePainter extends CustomPainter {
  _SurfacePainter({required this.result, required this.colors});

  final SurfaceResult result;
  final OdeColors colors;

  @override
  void paint(Canvas canvas, Size size) {
    final nx = result.nx;
    final ny = result.ny;
    if (nx < 2 || ny < 2 || result.zs.length < ny) return;
    // A pole in one cell must not wash the whole map to a single colour.
    final range = robustValueRange(result.zs.expand((row) => row));
    if (range == null) return;
    var zMin = range.lo;
    var zMax = range.hi;
    if ((zMax - zMin).abs() < 1e-12) {
      zMin -= 1;
      zMax += 1;
    }
    final cellW = size.width / nx;
    final cellH = size.height / ny;
    for (var r = 0; r < ny; r++) {
      final row = result.zs[r];
      for (var col = 0; col < nx && col < row.length; col++) {
        final z = row[col];
        if (!z.isFinite) continue;
        final t = ((z - zMin) / (zMax - zMin)).clamp(0.0, 1.0);
        final paint = Paint()..color = _ramp(t);
        canvas.drawRect(
          Rect.fromLTWH(
            col * cellW,
            size.height - (r + 1) * cellH,
            cellW + 0.6,
            cellH + 0.6,
          ),
          paint,
        );
      }
    }
    // A thin frame keeps the heat map from bleeding into the card.
    canvas.drawRect(
      Offset.zero & size,
      Paint()
        ..color = colors.line
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1,
    );
  }

  Color _ramp(double t) {
    final low = colors.info;
    final mid = colors.accentAlt;
    final high = colors.creative;
    if (t < 0.5) {
      return Color.lerp(low, mid, t * 2)!;
    }
    return Color.lerp(mid, high, (t - 0.5) * 2)!;
  }

  @override
  bool shouldRepaint(covariant _SurfacePainter oldDelegate) =>
      oldDelegate.result != result || oldDelegate.colors != colors;
}

/// Draws the two-line geometry scene: the lines, the query point, its foot,
/// the reflection and the dashed construction segments.
class GeomScenePlot extends StatefulWidget {
  const GeomScenePlot({
    super.key,
    required this.engine,
    required this.params,
    required this.l10n,
    this.height = 320,
    this.title,
  });

  final NativeEngine? engine;
  final Map<String, dynamic> params;
  final L10n l10n;
  final double height;
  final String? title;

  @override
  State<GeomScenePlot> createState() => _GeomScenePlotState();
}

class _GeomScenePlotState extends State<GeomScenePlot> {
  GeomScene2D? _scene;
  String? _error;
  bool _busy = false;
  int _generation = 0;
  double _zoom = 1.0;
  Offset _pan = Offset.zero;
  double _startZoom = 1.0;
  Offset _startPan = Offset.zero;
  Offset _startFocal = Offset.zero;

  static const double _maxZoom = 12.0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant GeomScenePlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.engine != widget.engine ||
        !mapEquals(oldWidget.params, widget.params)) {
      // A new figure starts at the default view; keeping the old pan/zoom
      // would show a different region of the new scene.
      _zoom = 1.0;
      _pan = Offset.zero;
      _load();
    }
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    if (engine == null) {
      setState(() {
        _scene = null;
        _error = null;
        _busy = false;
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final scene = await engine.geomScene2dAsync(widget.params);
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        if (!scene.ok) {
          _scene = null;
          _error = widget.l10n.t('ui.preview_unavailable');
        } else {
          _scene = scene;
        }
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _scene = null;
        _error = _plotFailure(e, widget.l10n);
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final scene = _scene;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: c.accent,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(context).textTheme.titleMedium
                        ?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: c.accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            _PlotFailure(
              message: _error!,
              height: widget.height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          else if (scene != null)
            GestureDetector(
              behavior: HitTestBehavior.opaque,
              onScaleStart: (details) {
                _startZoom = _zoom;
                _startPan = _pan;
                _startFocal = details.localFocalPoint;
              },
              onScaleUpdate: (details) {
                setState(() {
                  _zoom = (_startZoom * details.scale).clamp(1.0, _maxZoom);
                  _pan = _startPan + (details.localFocalPoint - _startFocal);
                });
              },
              onDoubleTap: () => setState(() {
                _zoom = 1.0;
                _pan = Offset.zero;
              }),
              child: SizedBox(
                height: widget.height,
                child: Stack(
                  children: [
                    Positioned.fill(
                      child: Semantics(
                        label: widget.l10n.t('ui.graph'),
                        child: CustomPaint(
                          key: const ValueKey('geom-scene-ready'),
                          painter: _GeomScenePainter(
                            scene: scene,
                            colors: c,
                            zoom: _zoom,
                            pan: _pan,
                          ),
                          size: Size.infinite,
                        ),
                      ),
                    ),
                    if (_zoom > 1.0 || _pan != Offset.zero)
                      Positioned(
                        top: 4,
                        right: 4,
                        child: Material(
                          color: c.card.withValues(alpha: 0.88),
                          shape: const CircleBorder(),
                          child: IconButton(
                            tooltip: widget.l10n.t('ui.reset_view'),
                            iconSize: 18,
                            onPressed: () => setState(() {
                              _zoom = 1.0;
                              _pan = Offset.zero;
                            }),
                            icon: const Icon(Icons.restart_alt_rounded),
                          ),
                        ),
                      ),
                  ],
                ),
              ),
            ),
        ],
      ),
    );
  }
}

class _GeomScenePainter extends CustomPainter {
  _GeomScenePainter({
    required this.scene,
    required this.colors,
    this.zoom = 1.0,
    this.pan = Offset.zero,
  });

  final GeomScene2D scene;
  final OdeColors colors;
  final double zoom;
  final Offset pan;

  static const double _eps = 1e-9;

  @override
  void paint(Canvas canvas, Size size) {
    final side = math.min(size.width, size.height);
    if (side <= 0) return;
    final ox = (size.width - side) / 2;
    final oy = (size.height - side) / 2;
    final rect = Rect.fromLTWH(ox, oy, side, side);
    final spanX = scene.xmax - scene.xmin;
    final spanY = scene.ymax - scene.ymin;
    if (spanX.abs() < _eps || spanY.abs() < _eps) return;

    double sx(double x) => ox + (x - scene.xmin) / spanX * side;
    double sy(double y) => oy + side - (y - scene.ymin) / spanY * side;

    canvas.save();
    canvas.clipRect(rect);
    // Zoom about the plot centre and pan in screen pixels; every primitive is
    // then drawn through the same scene-to-screen map.
    canvas.translate(rect.center.dx + pan.dx, rect.center.dy + pan.dy);
    canvas.scale(zoom);
    canvas.translate(-rect.center.dx, -rect.center.dy);
    _paintGrid(canvas, rect, sx, sy);
    _paintAxes(canvas, rect, sx, sy);

    for (final prim in scene.prims) {
      if (prim.kind != GeomPrimKind.line) continue;
      final points = _clipLine(prim.a, prim.b, prim.c);
      if (points.length < 2) continue;
      final paint = Paint()
        ..color = prim.role == 'l2' ? colors.accentAlt : colors.accent
        ..strokeWidth = 2.2 / zoom
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round;
      canvas.drawLine(
        Offset(sx(points[0].dx), sy(points[0].dy)),
        Offset(sx(points[1].dx), sy(points[1].dy)),
        paint,
      );
    }

    for (final prim in scene.prims) {
      if (prim.kind != GeomPrimKind.segment) continue;
      final color = switch (prim.role) {
        'tri' || 'poly' => colors.accent,
        'hull' => colors.accentAlt,
        'bisector' => colors.warning,
        'angle_bisector' => colors.info,
        'circum' => colors.muted.withValues(alpha: 0.7),
        'c1' => colors.accent,
        'c2' => colors.accentAlt,
        'c3' => colors.info,
        'curve' => colors.accent,
        'evolute' => colors.accentAlt,
        'osculating' => colors.info,
        'tangent' => colors.success,
        'normal' => colors.warning,
        'isocline' => colors.info,
        'field' => colors.muted.withValues(alpha: 0.55),
        'nullcline_x' => colors.info,
        'nullcline_y' => colors.warning,
        'stable' => colors.success,
        'unstable' => colors.warning,
        _ => colors.muted,
      };
      final width = switch (prim.role) {
        'tri' || 'poly' || 'hull' || 'curve' || 'evolute' => 2.0,
        'field' => 1.0,
        _ => 1.4,
      };
      final paint = Paint()
        ..color = color
        ..strokeWidth = width / zoom
        ..style = PaintingStyle.stroke;
      final a = Offset(sx(prim.x), sy(prim.y));
      final b = Offset(sx(prim.x2), sy(prim.y2));
      if (prim.dashed) {
        _dashedLine(canvas, a, b, paint);
      } else {
        canvas.drawLine(a, b, paint);
      }
    }

    for (final prim in scene.prims) {
      if (prim.kind != GeomPrimKind.circle) continue;
      final color = switch (prim.role) {
        'c1' => colors.accent,
        'c2' => colors.accentAlt,
        'c3' => colors.info,
        'osculating' => colors.info,
        _ => colors.muted,
      };
      final paint = Paint()
        ..color = color
        ..strokeWidth = (prim.role == 'osculating' ? 1.6 : 1.4) / zoom
        ..style = PaintingStyle.stroke;
      // The axes can have different spans, so map the radius through each
      // axis; on the square scene bounds this is a circle.
      final rx = prim.radius * side / spanX;
      final ry = prim.radius * side / spanY;
      canvas.drawOval(
        Rect.fromCenter(
          center: Offset(sx(prim.x), sy(prim.y)),
          width: 2 * rx,
          height: 2 * ry,
        ),
        paint,
      );
    }

    for (final prim in scene.prims) {
      if (prim.kind != GeomPrimKind.point) continue;
      final center = Offset(sx(prim.x), sy(prim.y));
      final color = switch (prim.role) {
        'p' => colors.success,
        'q' => colors.text,
        'f' => colors.warning,
        'r' => colors.info,
        'v1' || 'v2' || 'v3' => colors.text,
        'g' || 'centroid' => colors.accent,
        'o' || 'o1' || 'o2' || 'o3' => colors.accentAlt,
        'i' || 'i1' || 'i2' => colors.success,
        'h' => colors.warning,
        'n' => colors.info,
        'external' => colors.info,
        'mid' => colors.warning,
        'angle_bisector' => colors.accentAlt,
        'radical' => colors.accentAlt,
        'center' => colors.accentAlt,
        _ => colors.accent,
      };
      canvas.drawCircle(center, 5.5 / zoom, Paint()..color = colors.card);
      canvas.drawCircle(center, 4.2 / zoom, Paint()..color = color);
      final label = switch (prim.role) {
        'p' => 'P',
        'q' => 'Q',
        'f' => 'F',
        'r' => 'R',
        'v1' => 'A',
        'v2' => 'B',
        'v3' => 'C',
        'g' => 'G',
        'o' => 'O',
        'i' => 'I',
        'h' => 'H',
        'n' => 'N',
        'centroid' => 'C',
        'external' => 'Q',
        'mid' => 'M',
        'angle_bisector' => 'D',
        'radical' => 'R',
        'i1' => 'I₁',
        'i2' => 'I₂',
        'o1' => 'O₁',
        'o2' => 'O₂',
        'o3' => 'O₃',
        _ => '',
      };
      if (label.isNotEmpty) {
        final painter = TextPainter(
          text: TextSpan(
            text: label,
            style: TextStyle(
              color: color,
              fontSize: 12 / zoom,
              fontWeight: FontWeight.w700,
            ),
          ),
          textDirection: TextDirection.ltr,
        )..layout();
        final anchor = center + Offset(7 / zoom, -17 / zoom);
        painter.paint(canvas, anchor);
      }
    }
    canvas.restore();
  }

  void _paintGrid(
    Canvas canvas,
    Rect rect,
    double Function(double) sx,
    double Function(double) sy,
  ) {
    final span = math.max(scene.xmax - scene.xmin, scene.ymax - scene.ymin);
    final step = _niceStep(span / zoom / 6);
    if (step <= 0) return;
    final grid = Paint()
      ..color = colors.line.withValues(alpha: 0.45)
      ..strokeWidth = 1 / zoom;
    final firstX = (scene.xmin / step).ceil() * step;
    for (var x = firstX; x <= scene.xmax + _eps; x += step) {
      final px = sx(x);
      canvas.drawLine(Offset(px, rect.top), Offset(px, rect.bottom), grid);
    }
    final firstY = (scene.ymin / step).ceil() * step;
    for (var y = firstY; y <= scene.ymax + _eps; y += step) {
      final py = sy(y);
      canvas.drawLine(Offset(rect.left, py), Offset(rect.right, py), grid);
    }
  }

  void _paintAxes(
    Canvas canvas,
    Rect rect,
    double Function(double) sx,
    double Function(double) sy,
  ) {
    final axis = Paint()
      ..color = colors.muted.withValues(alpha: 0.7)
      ..strokeWidth = 1.2 / zoom;
    if (scene.ymin <= 0 && 0 <= scene.ymax) {
      final py = sy(0);
      canvas.drawLine(Offset(rect.left, py), Offset(rect.right, py), axis);
    }
    if (scene.xmin <= 0 && 0 <= scene.xmax) {
      final px = sx(0);
      canvas.drawLine(Offset(px, rect.top), Offset(px, rect.bottom), axis);
    }
  }

  static double _niceStep(double raw) {
    if (!raw.isFinite || raw <= 0) return 1;
    final magnitude = math
        .pow(10, (math.log(raw) / math.ln10).floor())
        .toDouble();
    final normal = raw / magnitude;
    final nice = normal <= 1
        ? 1
        : normal <= 2
        ? 2
        : normal <= 5
        ? 5
        : 10;
    return nice * magnitude;
  }

  List<Offset> _clipLine(double a, double b, double c) {
    final points = <Offset>[];
    void add(double x, double y) {
      if (!x.isFinite || !y.isFinite) return;
      if (x < scene.xmin - _eps ||
          x > scene.xmax + _eps ||
          y < scene.ymin - _eps ||
          y > scene.ymax + _eps) {
        return;
      }
      final p = Offset(
        x.clamp(scene.xmin, scene.xmax).toDouble(),
        y.clamp(scene.ymin, scene.ymax).toDouble(),
      );
      for (final q in points) {
        if ((q - p).distance < 1e-6) return;
      }
      points.add(p);
    }

    if (b.abs() > _eps) {
      add(scene.xmin, -(a * scene.xmin + c) / b);
      add(scene.xmax, -(a * scene.xmax + c) / b);
    }
    if (a.abs() > _eps) {
      add(-(b * scene.ymin + c) / a, scene.ymin);
      add(-(b * scene.ymax + c) / a, scene.ymax);
    }
    return points;
  }

  void _dashedLine(Canvas canvas, Offset a, Offset b, Paint paint) {
    const dash = 6.0;
    const gap = 4.0;
    final total = (b - a).distance;
    if (total <= 0) return;
    final direction = (b - a) / total;
    var travelled = 0.0;
    while (travelled < total) {
      final end = math.min(travelled + dash, total);
      canvas.drawLine(a + direction * travelled, a + direction * end, paint);
      travelled = end + gap;
    }
  }

  @override
  bool shouldRepaint(covariant _GeomScenePainter oldDelegate) =>
      oldDelegate.scene != scene ||
      oldDelegate.colors != colors ||
      oldDelegate.zoom != zoom ||
      oldDelegate.pan != pan;
}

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
  return math.pow(1 - p, k - 1).toDouble() * p;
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
  if (value is num) return value.toDouble();
  final text = value?.toString().trim() ?? '';
  final slash = text.indexOf('/');
  if (slash > 0) {
    final numerator = double.tryParse(text.substring(0, slash));
    final denominator = double.tryParse(text.substring(slash + 1));
    if (numerator != null && denominator != null && denominator != 0) {
      return numerator / denominator;
    }
  }
  return double.tryParse(text) ?? fallback;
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
      final probability = _asDouble(p['p'], 0.5).clamp(1e-12, 1.0);
      mean = 1 / probability;
      variance = (1 - probability) / (probability * probability);
    case 'poisson':
      mean = _asDouble(p['lambda'], 2.5);
      variance = mean;
    case 'negbinom':
      final successes = _asDouble(p['successes'], 2).round();
      final probability = _asDouble(p['p'], 0.5).clamp(1e-12, 1.0);
      mean = successes * (1 - probability) / probability;
      variance = successes * (1 - probability) / (probability * probability);
    case 'hypergeometric':
      final population = _asDouble(p['population'], 50).round();
      final successes = _asDouble(p['successes'], 10).round();
      final draws = _asDouble(p['draws'], 5).round();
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
      final n = _asDouble(p['n'], 10).round();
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
        final probability = _asDouble(p['p'], 0.5);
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
        final last = (lambda + 4 * math.sqrt(lambda) + 2).ceil().clamp(6, 60);
        var running = 0.0;
        for (var k = 0; k <= last; k++) {
          final value = _poissonPmf(k, lambda);
          running += value;
          xs.add(k.toDouble());
          pmf.add(value);
          cdf.add(running);
        }
      case 'negbinom':
        final failures = _asDouble(p['failures'], 4).round();
        final successes = _asDouble(p['successes'], 2).round();
        final probability = _asDouble(p['p'], 0.5);
        // The workbench accepts a wide failure count for exact arithmetic, but
        // a bar chart cannot draw millions of points.
        final last = (failures + 4 * math.sqrt(failures + 1) + 2).ceil().clamp(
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
        final population = _asDouble(p['population'], 50).round();
        final successes = _asDouble(p['successes'], 10).round();
        final draws = _asDouble(p['draws'], 5).round();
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
        final n = _asDouble(p['n'], 10).round();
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
    return MathPlot(
      height: height,
      spec: PlotSpec(
        series: [
          PlotSeries(
            xs: xs,
            ys: pmf,
            color: c.accent,
            label: l10n.t('plot.pmf'),
            width: 2.4,
          ),
          PlotSeries(
            xs: xs,
            ys: cdf,
            color: c.accent.withValues(alpha: 0.55),
            label: l10n.t('plot.cdf'),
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
    final window = _window();
    final moments = _continuousMoments(family, params);
    final band = _meanSigmaBand(moments.mean, moments.sd, c.accent);
    const samples = 220;
    final xs = <double>[];
    final ys = <double>[];
    for (var i = 0; i <= samples; i++) {
      final x = window.min + (window.max - window.min) * i / samples;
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
    final maxY = ys.isEmpty ? 1.0 : ys.reduce(math.max) * 1.18;
    return MathPlot(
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
              label: l10n.t('plot.cdf'),
            ),
          PlotSeries(
            xs: xs,
            ys: ys,
            color: c.accent,
            label: l10n.t('plot.pdf'),
            width: 2.2,
          ),
        ],
        markers: [
          if (cut != null && cut >= window.min && cut <= window.max)
            PlotMarker(
              x: cut,
              y: _pdf(cut),
              color: c.accent,
              label: l10n.t('plot.mark'),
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
      if (double.tryParse(token) != null) double.parse(token),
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
    return MathPlot(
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
            label: l10n.t('plot.fit'),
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
    return Container(
      height: height,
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
        style: TextStyle(color: colors.card, fontSize: 11),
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
      oldDelegate.edges.length != edges.length ||
      oldDelegate.colors != colors;
}
