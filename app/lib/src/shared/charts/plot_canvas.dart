part of 'charts.dart';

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
    tickStyle.copyWith(fontSize: (tickStyle.fontSize ?? OdeType.micro) * 0.72),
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
  PlotWindow? window,
}) {
  final bounds = window ?? resolvePlotBounds(spec);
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
    this.color,
  });

  final double x;
  final double y;
  final Offset pixel;
  final String? label;
  final Color? color;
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
    this.controller,
  });

  final PlotSpec spec;
  final double height;
  final bool legend;
  final String? caption;

  /// Optional shared interaction state.  The toolbar in a [PlotCard] drives
  /// zoom, grid visibility and legend toggles through this controller.
  final MathPlotController? controller;

  @override
  State<MathPlot> createState() => _MathPlotState();
}

class _MathPlotState extends State<MathPlot> {
  // Local position of the pointer, or null when it is outside the canvas.
  Offset? _pointer;
  MathPlotController? _fallback;
  final Map<int, Offset> _pointers = <int, Offset>{};
  double? _pinchDistance;
  bool _mouseInput = false;
  Offset? _lastDragPosition;

  MathPlotController get _controller =>
      widget.controller ?? (_fallback ??= MathPlotController());

  @override
  void initState() {
    super.initState();
    if (widget.controller == null) _fallback = MathPlotController();
    _controller.addListener(_onControllerChanged);
  }

  @override
  void didUpdateWidget(covariant MathPlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller) {
      final previous = oldWidget.controller ?? _fallback;
      previous?.removeListener(_onControllerChanged);
      if (widget.controller == null && _fallback == null) {
        _fallback = MathPlotController();
      }
      _controller.addListener(_onControllerChanged);
    }
  }

  @override
  void dispose() {
    _controller.removeListener(_onControllerChanged);
    _fallback?.dispose();
    super.dispose();
  }

  void _onControllerChanged() {
    if (mounted) setState(() {});
  }

  void _move(Offset position) {
    if (_pointer == position) return;
    setState(() => _pointer = position);
  }

  void _clear() {
    if (_pointer == null) return;
    setState(() => _pointer = null);
  }

  double _pointerDistance() {
    final points = _pointers.values.take(2).toList();
    if (points.length < 2) return 0;
    return (points[0] - points[1]).distance;
  }

  _PlotReadout? _nearest(
    PlotFrame frame,
    PlotSpec spec,
    MathPlotController controller,
  ) {
    final pointer = _pointer;
    if (pointer == null || !frame.rect.inflate(14).contains(pointer)) {
      return null;
    }
    final rect = frame.rect;
    double bestSquared = 26 * 26;
    _PlotReadout? found;

    void consider(double x, double y, String? label, Color color) {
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
      found = _PlotReadout(
        x: x,
        y: y,
        pixel: Offset(px, py),
        label: label,
        color: color,
      );
    }

    for (final series in spec.series) {
      final label = series.label;
      if (label != null && controller.isHidden(label)) continue;
      final n = math.min(series.xs.length, series.ys.length);
      // A long sampled curve does not need every point for a pixel-accurate
      // snap; a bounded stride keeps a hover cheap.
      final step = n > 2000 ? n ~/ 2000 + 1 : 1;
      for (var i = 0; i < n; i += step) {
        consider(series.xs[i], series.ys[i], label, series.color);
      }
    }
    for (final marker in spec.markers) {
      consider(marker.x, marker.y, marker.label, marker.color);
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
    final color = readout.color ?? c.accent;
    final left = (readout.pixel.dx + 12)
        .clamp(4.0, math.max(4.0, size.width - 198))
        .toDouble();
    final top = (readout.pixel.dy - 66)
        .clamp(4.0, math.max(4.0, size.height - 78))
        .toDouble();
    final style = Theme.of(context).textTheme.bodySmall?.copyWith(
      fontFeatures: const [FontFeature.tabularFigures()],
    );
    return Positioned(
      left: left,
      top: top,
      child: IgnorePointer(
        child: Container(
          constraints: const BoxConstraints(maxWidth: 190),
          padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 7),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(10),
            border: Border.all(color: c.line),
            boxShadow: [
              BoxShadow(
                color: Colors.black.withValues(
                  alpha: Theme.of(context).brightness == Brightness.dark
                      ? 0.28
                      : 0.08,
                ),
                blurRadius: 10,
                offset: const Offset(0, 3),
              ),
            ],
          ),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Container(
                    width: 9,
                    height: 9,
                    decoration: BoxDecoration(
                      color: color,
                      shape: BoxShape.circle,
                    ),
                  ),
                  const SizedBox(width: 6),
                  Flexible(
                    child: Text(
                      yName,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: style?.copyWith(
                        color: c.muted,
                        fontSize: OdeType.micro,
                        fontFamily: 'Vazirmatn',
                      ),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 3),
              Text(
                '$xName = ${_trim(readout.x)}',
                style: style?.copyWith(fontFamily: 'Vazirmatn'),
              ),
              Text(
                _trim(readout.y),
                style: style?.copyWith(
                  fontFamily: 'Vazirmatn',
                  fontWeight: FontWeight.w700,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  static bool _isLabelDashed(PlotSpec spec, String label) {
    for (final series in spec.series) {
      if (series.label == label) return series.dashed;
    }
    return false;
  }

  @override
  Widget build(BuildContext context) {
    final spec = widget.spec;
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final controller = _controller;
    final showLegend = widget.legend && spec.legend.isNotEmpty;
    final tickStyle = TextStyle(
      color: c.muted,
      fontSize: OdeType.micro,
      fontFamily: 'Vazirmatn',
      fontFeatures: const [FontFeature.tabularFigures()],
    );
    final fill = _PlotFillScope.fillsOf(context);
    final canvas = Container(
      height: fill ? null : widget.height,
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
                    final size = Size(
                      constraints.maxWidth,
                      constraints.maxHeight,
                    );
                    final baseBounds = resolvePlotBounds(spec);
                    final window = baseBounds == null
                        ? null
                        : controller.effectiveWindow(baseBounds);
                    final frame = resolvePlotFrame(
                      spec,
                      size,
                      tickStyle: tickStyle,
                      window: window,
                    );
                    final readout = frame == null
                        ? null
                        : _nearest(frame, spec, controller);
                    final gridVisible = controller.gridVisible(spec);
                    return Listener(
                      onPointerDown: (event) {
                        _mouseInput =
                            event.kind == PointerDeviceKind.mouse ||
                            event.kind == PointerDeviceKind.trackpad;
                        _pointers[event.pointer] = event.localPosition;
                        if (_mouseInput) {
                          _lastDragPosition = event.localPosition;
                        }
                        if (_pointers.length == 2) {
                          _pinchDistance = _pointerDistance();
                        }
                      },
                      onPointerMove: (event) {
                        if (!_pointers.containsKey(event.pointer)) return;
                        _pointers[event.pointer] = event.localPosition;
                        if (_mouseInput &&
                            _pointers.length == 1 &&
                            baseBounds != null &&
                            frame != null) {
                          final last =
                              _lastDragPosition ?? event.localPosition;
                          final delta = event.localPosition - last;
                          if (delta != Offset.zero) {
                            controller.panBy(baseBounds, delta, size);
                          }
                          _lastDragPosition = event.localPosition;
                          return;
                        }
                        if (_pointers.length >= 2 &&
                            baseBounds != null &&
                            frame != null &&
                            _pinchDistance != null) {
                          final distance = _pointerDistance();
                          if (_pinchDistance! > 0 && distance > 0) {
                            final factor = distance / _pinchDistance!;
                            if ((factor - 1).abs() > 0.003) {
                              final points = _pointers.values.take(2).toList();
                              final focal = (points[0] + points[1]) / 2;
                              controller.zoomAt(
                                baseBounds,
                                focal,
                                frame.rect,
                                factor,
                              );
                              _pinchDistance = distance;
                            }
                          }
                        }
                      },
                      onPointerUp: (event) {
                        _pointers.remove(event.pointer);
                        _pinchDistance = null;
                        _lastDragPosition = null;
                      },
                      onPointerCancel: (event) {
                        _pointers.remove(event.pointer);
                        _pinchDistance = null;
                        _lastDragPosition = null;
                      },
                      onPointerSignal: (event) {
                        if (event is! PointerScrollEvent) return;
                        if (baseBounds == null || frame == null) return;
                        final factor = event.scrollDelta.dy < 0
                            ? 1.15
                            : 1 / 1.15;
                        controller.zoomAt(
                          baseBounds,
                          event.localPosition,
                          frame.rect,
                          factor,
                        );
                      },
                      child: MouseRegion(
                        onHover: (event) => _move(event.localPosition),
                        onExit: (_) => _clear(),
                        child: GestureDetector(
                          behavior: HitTestBehavior.opaque,
                          onTapDown: (details) =>
                              _move(details.localPosition),
                          onTapUp: (_) => _clear(),
                          onTapCancel: _clear,
                          // Mouse drags are handled by the raw listener above
                          // so they pan on both axes; a touch horizontal drag
                          // only scrubs the curve and never claims the vertical
                          // page scroll.
                          onHorizontalDragStart: (details) {
                            if (!_mouseInput) _move(details.localPosition);
                          },
                          onHorizontalDragUpdate: (details) {
                            if (!_mouseInput && _pointers.length < 2) {
                              _move(details.localPosition);
                            }
                          },
                          onHorizontalDragEnd: (_) {
                            if (!_mouseInput) _clear();
                          },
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
                                          .t(I18nKeys.plot_no_finite_samples),
                                  window: window,
                                  hiddenLabels: controller.hiddenLabels,
                                  showGrid: gridVisible,
                                  snap: readout,
                                ),
                                size: Size.infinite,
                              ),
                              if (readout != null)
                                _readoutCard(context, readout, size),
                            ],
                          ),
                        ),
                      ),
                    );
                  },
                ),
              ),
            );
    return AnimatedBuilder(
      animation: controller,
      builder: (context, _) {
        return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            if (fill) Expanded(child: canvas) else canvas,
            if (showLegend) ...[
              const SizedBox(height: 10),
              Wrap(
                spacing: 8,
                runSpacing: 6,
                children: [
                  for (final label in spec.legend)
                    _PlotLegendPill(
                      label: label,
                      color: spec.colorOfLabel(label) ?? c.accent,
                      dashed: _isLabelDashed(spec, label),
                      visible: !controller.isHidden(label),
                      interactive: spec.legend.length > 1,
                      onTap: () => controller.toggleLabel(label),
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
      },
    );
  }
}

class _PlotLegendPill extends StatelessWidget {
  const _PlotLegendPill({
    required this.label,
    required this.color,
    required this.dashed,
    required this.visible,
    required this.interactive,
    required this.onTap,
  });

  final String label;
  final Color color;
  final bool dashed;
  final bool visible;
  final bool interactive;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.pill);
    final pill = Container(
      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 5),
      decoration: BoxDecoration(
        color: visible ? c.card : Colors.transparent,
        borderRadius: radius,
        border: Border.all(
          color: visible ? c.line : c.line.withValues(alpha: 0.55),
        ),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          CustomPaint(
            size: const Size(18, 8),
            painter: _LegendLinePainter(
              color: visible ? color : color.withValues(alpha: 0.4),
              dashed: dashed,
            ),
          ),
          const SizedBox(width: 7),
          Flexible(
            child: Text(
              label,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                fontFamily: 'Vazirmatn',
                color: visible ? c.text : c.muted,
                decoration: visible ? null : TextDecoration.lineThrough,
              ),
            ),
          ),
        ],
      ),
    );
    if (!interactive) return pill;
    return Semantics(
      button: true,
      selected: visible,
      child: Material(
        type: MaterialType.transparency,
        child: InkWell(
          key: ValueKey('plot-legend-$label'),
          borderRadius: radius,
          onTap: onTap,
          child: pill,
        ),
      ),
    );
  }
}

class _LegendLinePainter extends CustomPainter {
  const _LegendLinePainter({required this.color, required this.dashed});

  final Color color;
  final bool dashed;

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint()
      ..color = color
      ..strokeWidth = 2
      ..strokeCap = StrokeCap.round;
    final y = size.height / 2;
    if (!dashed) {
      canvas.drawLine(Offset(0, y), Offset(size.width, y), paint);
      return;
    }
    for (var x = 0.0; x < size.width; x += 6) {
      canvas.drawLine(
        Offset(x, y),
        Offset(math.min(x + 3.5, size.width), y),
        paint,
      );
    }
  }

  @override
  bool shouldRepaint(covariant _LegendLinePainter oldDelegate) =>
      oldDelegate.color != color || oldDelegate.dashed != dashed;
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
    this.window,
    this.hiddenLabels = const <String>{},
    this.showGrid = true,
    this.snap,
  });

  final PlotSpec spec;
  final OdeColors colors;
  final TextDirection textDirection;
  final TextStyle tickStyle;
  final String emptyMessage;
  final PlotWindow? window;
  final Set<String> hiddenLabels;
  final bool showGrid;
  final _PlotReadout? snap;

  TextStyle get _tickStyle => tickStyle;

  TextStyle get _axisLabelStyle => TextStyle(
    color: colors.muted,
    fontSize: OdeType.micro,
    fontFamily: 'Vazirmatn',
    fontStyle: FontStyle.italic,
  );

  @override
  void paint(Canvas canvas, Size size) {
    // Tick labels decide the left margin: a long label such as −100000 must
    // not be cut by the frame edge.  The frame helper is shared with the
    // pointer readout so both agree on where the plot lives.
    final frame = resolvePlotFrame(
      spec,
      size,
      tickStyle: _tickStyle,
      window: window,
    );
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

    if (showGrid) _drawGrid(canvas, rect, bounds, px, py);

    // A tint that reads as a gentle wash on a dark canvas turns the whole
    // light chart lavender, so scale it to the surface brightness.
    final bandAlpha = colors.background.computeLuminance() > 0.5 ? 0.05 : 0.09;
    for (final band in spec.bands) {
      if (band.label != null && hiddenLabels.contains(band.label)) continue;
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
      if (series.label != null && hiddenLabels.contains(series.label)) {
        continue;
      }
      _drawSeries(canvas, rect, bounds, series, px, py);
    }

    for (final marker in spec.markers) {
      if (!marker.x.isFinite || !marker.y.isFinite) continue;
      if (marker.label != null && hiddenLabels.contains(marker.label)) {
        continue;
      }
      final p = Offset(px(marker.x), py(marker.y));
      if (!rect.inflate(8).contains(p)) continue;
      _drawMarker(canvas, p, marker);
    }

    final snapPoint = snap;
    if (snapPoint != null) _drawSnap(canvas, rect, snapPoint);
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
    final major = Paint()
      ..color = colors.line.withValues(alpha: 0.48)
      ..strokeWidth = 1;
    final minor = Paint()
      ..color = colors.line.withValues(alpha: 0.18)
      ..strokeWidth = 0.8;
    final xTicks = plotTicks(b.x0, b.x1);
    final yTicks = plotTicks(b.y0, b.y1);
    // Subtle half-step cues between the major grid lines.
    if (xTicks.length >= 2) {
      final step = xTicks[1] - xTicks[0];
      final minors = <double>[
        xTicks.first - step / 2,
        for (var i = 0; i + 1 < xTicks.length; i++)
          (xTicks[i] + xTicks[i + 1]) / 2,
        xTicks.last + step / 2,
      ];
      for (final x in minors) {
        if (x <= b.x0 || x >= b.x1) continue;
        final sx = px(x);
        canvas.drawLine(
          Offset(sx, rect.top),
          Offset(sx, rect.bottom),
          minor,
        );
      }
    }
    if (yTicks.length >= 2) {
      final step = yTicks[1] - yTicks[0];
      final minors = <double>[
        yTicks.first - step / 2,
        for (var i = 0; i + 1 < yTicks.length; i++)
          (yTicks[i] + yTicks[i + 1]) / 2,
        yTicks.last + step / 2,
      ];
      for (final y in minors) {
        if (y <= b.y0 || y >= b.y1) continue;
        final sy = py(y);
        canvas.drawLine(
          Offset(rect.left, sy),
          Offset(rect.right, sy),
          minor,
        );
      }
    }
    for (final x in xTicks) {
      final sx = px(x);
      canvas.drawLine(Offset(sx, rect.top), Offset(sx, rect.bottom), major);
    }
    for (final y in yTicks) {
      final sy = py(y);
      canvas.drawLine(Offset(rect.left, sy), Offset(rect.right, sy), major);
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
      ..color = colors.text.withValues(alpha: 0.54)
      ..strokeWidth = 1.5;
    if (b.y0 <= 0 && b.y1 >= 0) {
      final y = py(0);
      canvas.drawLine(Offset(rect.left, y), Offset(rect.right, y), paint);
    }
    if (b.x0 <= 0 && b.x1 >= 0) {
      final x = px(0);
      canvas.drawLine(Offset(x, rect.top), Offset(x, rect.bottom), paint);
    }
  }

  void _drawSnap(Canvas canvas, Rect rect, _PlotReadout snap) {
    final p = snap.pixel;
    if (!rect.inflate(1).contains(p)) return;
    final cross = colors.muted.withValues(alpha: 0.42);
    _dashedLine(
      canvas,
      Offset(p.dx, rect.top),
      Offset(p.dx, rect.bottom),
      cross,
      dash: 4,
      gap: 4,
      width: 1,
    );
    _dashedLine(
      canvas,
      Offset(rect.left, p.dy),
      Offset(rect.right, p.dy),
      cross,
      dash: 4,
      gap: 4,
      width: 1,
    );
    final color = snap.color ?? colors.accent;
    canvas.drawCircle(p, 10, Paint()..color = color.withValues(alpha: 0.14));
    canvas.drawCircle(p, 6.5, Paint()..color = colors.cardAlt);
    canvas.drawCircle(
      p,
      6.5,
      Paint()
        ..color = color
        ..style = PaintingStyle.stroke
        ..strokeWidth = 2,
    );
    canvas.drawCircle(
      p,
      9.5,
      Paint()
        ..color = color.withValues(alpha: 0.45)
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1,
    );
    canvas.drawCircle(p, 2.8, Paint()..color = color);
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
            _tickStyle.copyWith(
              fontSize: (_tickStyle.fontSize ?? OdeType.micro) * 0.72,
            ),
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
          fontSize: OdeType.caption,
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

  static void _dashedLine(
    Canvas canvas,
    Offset a,
    Offset b,
    Color color, {
    double dash = 5.0,
    double gap = 4.0,
    double width = 1.3,
  }) {
    final paint = Paint()
      ..color = color
      ..strokeWidth = width;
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
      oldDelegate.tickStyle != tickStyle ||
      oldDelegate.window != window ||
      !setEquals(oldDelegate.hiddenLabels, hiddenLabels) ||
      oldDelegate.showGrid != showGrid ||
      oldDelegate.snap != snap;
}

/// The sentence under a failed plot. A timeout names its own cause; every
/// other failure keeps the generic message.
String? _plotFailure(Object error, L10n l10n) {
  // Cancel is not a failure: the caller clears its busy flag and shows no
  // banner, exactly like the solve path.
  if (error is EngineCancelled) return null;
  return error is EngineTimeout
      ? l10n.t(I18nKeys.ui_plot_timed_out, {
          'seconds': '${NativeEngine.timeout.inSeconds}',
        })
      : l10n.t(I18nKeys.ui_plot_error);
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
            title: l10n.t(I18nKeys.ui_could_not_draw_the_plot),
            message: message,
            hint: l10n.t(I18nKeys.ui_try_a_smaller_interval),
            onRetry: onRetry,
            retryLabel: l10n.t(I18nKeys.ui_try_again),
          ),
        ),
      ),
    );
  }
}
