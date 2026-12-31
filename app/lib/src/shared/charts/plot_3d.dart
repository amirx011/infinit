part of 'charts.dart';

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
  final _view = PlotCanvasController(minZoom: 0.5, maxZoom: 16);
  SurfaceResult? _result;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void dispose() {
    _view.dispose();
    super.dispose();
  }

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
      _view.reset();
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
          I18nKeys.ui_the_native_engine_is_not_loaded_so_the_surface_c,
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
                  ? widget.l10n.t(I18nKeys.ui_the_surface_could_not_be_sampled)
                  : widget.l10n.t(result.error));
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
    final height = responsivePlotHeight(context, widget.height);
    final rangeText = result == null
        ? ''
        : '${widget.xVariable}: ${_short(result.xmin)} … ${_short(result.xmax)}'
              '   ·   ${widget.yVariable}: ${_short(result.ymin)} … ${_short(result.ymax)}';
    final canvas = result == null
        ? null
        : _PanZoomArea(
            controller: _view,
            minZoom: 0.5,
            maxZoom: 16,
            height: height,
            builder: (context, zoom, pan) => CustomPaint(
              painter: _SurfacePainter(
                result: result,
                colors: c,
                zoom: zoom,
                pan: pan,
              ),
              size: Size.infinite,
            ),
          );
    return PlotCard(
      title: widget.title,
      actions: [
        if (result != null)
          PlotToolbar(
            onZoomIn: () => _view.zoomBy(1.3),
            onZoomOut: () => _view.zoomBy(1 / 1.3),
            onReset: _view.reset,
          ),
      ],
      fullscreen: result == null
          ? null
          : (context, available) => Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                _PanZoomArea(
                  controller: _view,
                  minZoom: 0.5,
                  maxZoom: 16,
                  height: math.max(160, available - 52),
                  builder: (context, zoom, pan) => CustomPaint(
                    painter: _SurfacePainter(
                      result: result,
                      colors: c,
                      zoom: zoom,
                      pan: pan,
                    ),
                    size: Size.infinite,
                  ),
                ),
                const SizedBox(height: 8),
                Directionality(
                  textDirection: TextDirection.ltr,
                  child: Text(
                    rangeText,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
              ],
            ),
      child: Builder(
        builder: (context) {
          if (_busy) return PlotLoading(height: height);
          if (_error != null) {
            return _PlotFailure(
              message: _error!,
              height: height,
              l10n: widget.l10n,
              onRetry: _load,
            );
          }
          if (result == null) return const SizedBox.shrink();
          final fill = _PlotFillScope.fillsOf(context);
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              if (fill)
                Expanded(child: canvas!)
              else
                canvas!,
              const SizedBox(height: 8),
              Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  rangeText,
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
          );
        },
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
  _SurfacePainter({
    required this.result,
    required this.colors,
    this.zoom = 1.0,
    this.pan = Offset.zero,
  });

  final SurfaceResult result;
  final OdeColors colors;
  final double zoom;
  final Offset pan;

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
    canvas.save();
    canvas.clipRect(Offset.zero & size);
    canvas.translate(size.width / 2 + pan.dx, size.height / 2 + pan.dy);
    canvas.scale(zoom);
    canvas.translate(-size.width / 2, -size.height / 2);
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
    canvas.restore();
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
      oldDelegate.result != result ||
      oldDelegate.colors != colors ||
      oldDelegate.zoom != zoom ||
      oldDelegate.pan != pan;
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
  final _view = PlotCanvasController(minZoom: 1.0, maxZoom: 12.0);
  GeomScene2D? _scene;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void dispose() {
    _view.dispose();
    super.dispose();
  }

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
      _view.reset();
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
          _error = widget.l10n.t(I18nKeys.ui_preview_unavailable);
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
    final height = responsivePlotHeight(context, widget.height);
    Widget sceneCanvas(double chartHeight) => _PanZoomArea(
      controller: _view,
      minZoom: 1.0,
      maxZoom: 12.0,
      height: chartHeight,
      builder: (context, zoom, pan) => Semantics(
        label: widget.l10n.t(I18nKeys.ui_graph),
        child: CustomPaint(
          key: const ValueKey('geom-scene-ready'),
          painter: _GeomScenePainter(
            scene: scene!,
            colors: c,
            zoom: zoom,
            pan: pan,
          ),
          size: Size.infinite,
        ),
      ),
    );
    return PlotCard(
      title: widget.title,
      actions: [
        if (scene != null)
          PlotToolbar(
            onZoomIn: () => _view.zoomBy(1.3),
            onZoomOut: () => _view.zoomBy(1 / 1.3),
            onReset: _view.reset,
          ),
      ],
      fullscreen: scene == null
          ? null
          : (context, available) => sceneCanvas(math.max(180, available)),
      child: _busy
          ? PlotLoading(height: height)
          : _error != null
          ? _PlotFailure(
              message: _error!,
              height: height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          : scene != null
          ? sceneCanvas(height)
          : const SizedBox.shrink(),
    );
  }
}

/// A canvas area that supports pinch zoom, one-finger pan and mouse drag while
/// sharing its zoom/pan with a [PlotCanvasController].  Vertical page scroll is
/// left to the surrounding scrollable because the area only claims drags that
/// start on the canvas and double-tap resets the view.
class _PanZoomArea extends StatefulWidget {
  const _PanZoomArea({
    required this.controller,
    required this.minZoom,
    required this.maxZoom,
    required this.height,
    required this.builder,
  });

  final PlotCanvasController controller;
  final double minZoom;
  final double maxZoom;
  final double height;
  final Widget Function(BuildContext context, double zoom, Offset pan) builder;

  @override
  State<_PanZoomArea> createState() => _PanZoomAreaState();
}

class _PanZoomAreaState extends State<_PanZoomArea> {
  double _startZoom = 1;
  Offset _startPan = Offset.zero;
  Offset _startFocal = Offset.zero;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return SizedBox(
      height: widget.height,
      child: ClipRRect(
        borderRadius: BorderRadius.circular(16),
        child: DecoratedBox(
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(16),
            border: Border.all(color: c.line),
          ),
          child: Listener(
            onPointerSignal: (event) {
              if (event is! PointerScrollEvent) return;
              widget.controller.zoomBy(
                event.scrollDelta.dy < 0 ? 1.15 : 1 / 1.15,
              );
            },
            child: GestureDetector(
              behavior: HitTestBehavior.opaque,
              onScaleStart: (details) {
                _startZoom = widget.controller.zoom;
                _startPan = widget.controller.pan;
                _startFocal = details.localFocalPoint;
              },
              onScaleUpdate: (details) {
                final zoom = (_startZoom * details.scale).clamp(
                  widget.minZoom,
                  widget.maxZoom,
                );
                widget.controller.setView(
                  zoom,
                  _startPan + (details.localFocalPoint - _startFocal),
                );
              },
              onDoubleTap: widget.controller.reset,
              child: ListenableBuilder(
                listenable: widget.controller,
                builder: (context, _) => widget.builder(
                  context,
                  widget.controller.zoom,
                  widget.controller.pan,
                ),
              ),
            ),
          ),
        ),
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
