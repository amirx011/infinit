part of 'charts.dart';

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
  final _controller = MathPlotController();
  SampleResult? _sample;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _controller.addListener(_onPlotChanged);
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  void _onPlotChanged() {
    if (mounted) setState(() {});
  }

  @override
  void dispose() {
    _controller.removeListener(_onPlotChanged);
    _controller.dispose();
    super.dispose();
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
              ? widget.l10n.t(I18nKeys.ui_could_not_sample_the_function)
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
    final height = responsivePlotHeight(context, widget.height);
    final baseBounds = resolvePlotBounds(spec);
    return PlotCard(
      accent: accent,
      title: widget.title,
      actions: [
        PlotToolbar(
          onZoomIn: baseBounds == null
              ? null
              : () => _controller.zoomBy(baseBounds, 1.35),
          onZoomOut: baseBounds == null
              ? null
              : () => _controller.zoomBy(baseBounds, 1 / 1.35),
          onReset: _controller.resetView,
          onToggleGrid: () => _controller.toggleGrid(spec),
          gridVisible: _controller.gridVisible(spec),
        ),
      ],
      fullscreen: (context, available) => MathPlot(
        spec: spec,
        height: fullscreenPlotHeight(
          available,
          spec,
          caption: widget.caption,
        ),
        caption: widget.caption,
        controller: _controller,
      ),
      child: _busy
          ? PlotLoading(height: height, color: accent)
          : _error != null
          ? _PlotFailure(
              message: _error!,
              height: height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          : MathPlot(
              key: const ValueKey('curve-ready'),
              spec: spec,
              height: height,
              caption: widget.caption,
              controller: _controller,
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
  final _controller = MathPlotController();
  FieldResult? _field;
  List<SampleResult?> _extraSamples = const [];
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _controller.addListener(_onPlotChanged);
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  void _onPlotChanged() {
    if (mounted) setState(() {});
  }

  @override
  void dispose() {
    _controller.removeListener(_onPlotChanged);
    _controller.dispose();
    super.dispose();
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
              ? widget.l10n.t(I18nKeys.ui_could_not_build_the_direction_field)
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
      final label = l.t(I18nKeys.ui_solution_through, {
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
    final spec = field == null ? null : _spec(field, c, widget.l10n);
    final base = spec == null ? null : resolvePlotBounds(spec);
    final height = responsivePlotHeight(context, widget.height);
    final formula = field != null && field.rhs.isNotEmpty
        ? Padding(
            padding: const EdgeInsets.only(bottom: 10),
            child: Directionality(
              textDirection: TextDirection.ltr,
              child: MathInline(
                math: ExView(
                  plain: '${widget.yVariable}\' = ${field.rhs}',
                  pretty: '${widget.yVariable}′ = ${field.rhs}',
                  latex: field.rhsLatex.isEmpty
                      ? '${widget.yVariable}\' = ${field.rhs}'
                      : '${widget.yVariable}\' = ${field.rhsLatex}',
                ),
                size: OdeType.body,
                color: c.muted,
              ),
            ),
          )
        : null;
    return PlotCard(
      title: widget.title,
      actions: [
        if (spec != null)
          PlotToolbar(
            onZoomIn: base == null
                ? null
                : () => _controller.zoomBy(base, 1.35),
            onZoomOut: base == null
                ? null
                : () => _controller.zoomBy(base, 1 / 1.35),
            onReset: _controller.resetView,
            onToggleGrid: () => _controller.toggleGrid(spec),
            gridVisible: _controller.gridVisible(spec),
          ),
      ],
      fullscreen: spec == null
          ? null
          : (context, available) => Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                if (formula != null) formula,
                MathPlot(
                  spec: spec,
                  height: fullscreenPlotHeight(
                    available - (formula == null ? 0 : 30),
                    spec,
                    caption: widget.caption,
                  ),
                  caption: widget.caption,
                  controller: _controller,
                ),
              ],
            ),
      child: Builder(
        builder: (context) {
          final fill = _PlotFillScope.fillsOf(context);
          final plot = _busy
              ? PlotLoading(height: height)
              : _error != null
              ? _PlotFailure(
                  message: _error!,
                  height: height,
                  l10n: widget.l10n,
                  onRetry: _load,
                )
              : spec != null
              ? MathPlot(
                  key: const ValueKey('field-ready'),
                  spec: spec,
                  height: height,
                  caption: widget.caption,
                  controller: _controller,
                )
              : const SizedBox.shrink();
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              if (formula != null) formula,
              if (fill) Expanded(child: plot) else plot,
            ],
          );
        },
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
  final _controller = MathPlotController();
  List<SampleResult?> _samples = const [];
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _controller.addListener(_onPlotChanged);
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  void _onPlotChanged() {
    if (mounted) setState(() {});
  }

  @override
  void dispose() {
    _controller.removeListener(_onPlotChanged);
    _controller.dispose();
    super.dispose();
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
              ? widget.l10n.t(I18nKeys.ui_could_not_sample_the_function)
              : widget.l10n.t(r.error);
          out.add(null);
        } else {
          out.add(r);
        }
      } catch (e) {
        if (!mounted || generation != _generation) return;
        if (e is! EngineCancelled) {
          failure ??= _plotFailure(e, widget.l10n);
        }
        out.add(null);
      }
    }
    if (!mounted || generation != _generation) return;
    // Only cover the card with a failure banner when every curve failed; a
    // single bad family member must not hide the curves that did sample.
    final allFailed = out.isNotEmpty && out.every((sample) => sample == null);
    // A run where every curve was cancelled has nothing to draw: keep the
    // failure card with its retry instead of leaving the canvas blank.
    final message = failure ??
        (allFailed ? widget.l10n.t(I18nKeys.ui_plot_error) : null);
    setState(() {
      _busy = false;
      _samples = out;
      _error = allFailed ? message : null;
    });
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final spec = PlotSpec(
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
    );
    final base = resolvePlotBounds(spec);
    final height = responsivePlotHeight(context, widget.height);
    return PlotCard(
      title: widget.title,
      actions: [
        PlotToolbar(
          onZoomIn: base == null
              ? null
              : () => _controller.zoomBy(base, 1.35),
          onZoomOut: base == null
              ? null
              : () => _controller.zoomBy(base, 1 / 1.35),
          onReset: _controller.resetView,
          onToggleGrid: () => _controller.toggleGrid(spec),
          gridVisible: _controller.gridVisible(spec),
        ),
      ],
      fullscreen: (context, available) => MathPlot(
        spec: spec,
        height: fullscreenPlotHeight(
          available,
          spec,
          caption: widget.caption,
        ),
        caption: widget.caption,
        controller: _controller,
      ),
      child: _busy
          ? PlotLoading(height: height)
          : _error != null
          ? _PlotFailure(
              message: _error!,
              height: height,
              l10n: widget.l10n,
              onRetry: _load,
            )
          : MathPlot(
              key: const ValueKey('multi-curve-ready'),
              height: height,
              spec: spec,
              caption: widget.caption,
              controller: _controller,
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
  final _controller = MathPlotController();
  TrajectoryResult? _result;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _controller.addListener(_onPlotChanged);
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  void _onPlotChanged() {
    if (mounted) setState(() {});
  }

  @override
  void dispose() {
    _controller.removeListener(_onPlotChanged);
    _controller.dispose();
    super.dispose();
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
          I18nKeys.ui_the_native_engine_is_not_loaded_so_the_solution,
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
                      I18nKeys.ui_the_solution_curves_could_not_be_computed,
                    )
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
    final spec = result == null ? null : _spec(result, c, widget.l10n);
    final base = spec == null ? null : resolvePlotBounds(spec);
    final height = responsivePlotHeight(context, widget.height);
    final formula = result != null && result.rhs.isNotEmpty
        ? Padding(
            padding: const EdgeInsets.only(bottom: 10),
            child: Directionality(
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
                size: OdeType.body,
                color: c.muted,
              ),
            ),
          )
        : null;
    return PlotCard(
      title: widget.title,
      actions: [
        if (spec != null)
          PlotToolbar(
            onZoomIn: base == null
                ? null
                : () => _controller.zoomBy(base, 1.35),
            onZoomOut: base == null
                ? null
                : () => _controller.zoomBy(base, 1 / 1.35),
            onReset: _controller.resetView,
            onToggleGrid: () => _controller.toggleGrid(spec),
            gridVisible: _controller.gridVisible(spec),
          ),
      ],
      fullscreen: spec == null
          ? null
          : (context, available) => Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                if (formula != null) formula,
                MathPlot(
                  spec: spec,
                  height: fullscreenPlotHeight(
                    available - (formula == null ? 0 : 30),
                    spec,
                    caption: widget.caption,
                  ),
                  caption: widget.caption,
                  controller: _controller,
                ),
              ],
            ),
      child: Builder(
        builder: (context) {
          final fill = _PlotFillScope.fillsOf(context);
          final plot = _busy
              ? PlotLoading(height: height)
              : _error != null
              ? _PlotFailure(
                  message: _error!,
                  height: height,
                  l10n: widget.l10n,
                  onRetry: _load,
                )
              : spec != null
              ? MathPlot(
                  key: const ValueKey('ode-solution-ready'),
                  spec: spec,
                  height: height,
                  caption: widget.caption,
                  controller: _controller,
                )
              : const SizedBox.shrink();
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              if (formula != null) formula,
              if (fill) Expanded(child: plot) else plot,
            ],
          );
        },
      ),
    );
  }
}
