// Generic curriculum workbench.
//
// Every implemented topic shares the same contract: a set of named inputs, a
// `mode: "topic"` request and a result that already contains the short answer,
// the steps and the checks.  This page renders that contract without knowing
// which topic it is showing.
import 'dart:math' as math;

import 'package:flutter/foundation.dart' show mapEquals;
import 'package:flutter/material.dart';

import '../widgets/calc_widgets.dart';
import '../charts/charts.dart';
import '../i18n/l10n.dart';
import '../models/models.dart';
import '../../engine/native_engine.dart';
import '../../features/scanner/matrix/matrix_input.dart';
import '../../domains/geometry/widgets/solid_preview.dart';
import '../ui/theme.dart';
import '../catalog/topic_catalog.dart';
import '../ux/two_pane.dart';
import '../widgets/widgets.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class TopicWorkbenchPage extends StatefulWidget {
  const TopicWorkbenchPage({
    super.key,
    required this.spec,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
  });

  final TopicSpec spec;
  final NativeEngine? engine;
  final L10n l10n;
  final String? engineError;

  /// Values restored from a recent or favourite entry.  Unknown keys are
  /// ignored, so an older entry never breaks a changed workbench.
  final Map<String, String>? initial;

  @override
  State<TopicWorkbenchPage> createState() => _TopicWorkbenchPageState();
}

class _TopicWorkbenchPageState extends State<TopicWorkbenchPage> {
  final _controllers = <String, TextEditingController>{};
  final _inputFocus = FocusNode();
  final _resultKey = GlobalKey();
  SolveResult? _result;
  Map<String, dynamic> _params = const {};
  String? _error;
  bool _busy = false;

  /// Bumped for every submission and whenever the workbench is reseeded, so a
  /// slow answer from an older spec cannot land on the new inputs.
  int _runToken = 0;

  @override
  void initState() {
    super.initState();
    for (final field in widget.spec.fields) {
      final restored = widget.initial?[field.key];
      _controllers[field.key] = TextEditingController(
        text: restored == null || restored.isEmpty ? field.initial : restored,
      );
      _listenForSlider(field);
      _listenForSample(field);
    }
  }

  /// Keeps a solid's slider thumb on the number the reader typed. Without the
  /// listener the thumb only moved on the next rebuild, so a typed edge and the
  /// slider disagreed until the engine ran.
  void _listenForSlider(TopicField field) {
    if (!widget.spec.solid || !field.numeric) return;
    if (!_solidSliderRanges.containsKey(field.key)) return;
    _controllers[field.key]!.addListener(_onDimensionTyped);
  }

  void _onDimensionTyped() {
    if (!mounted) return;
    setState(() {});
  }

  /// Rebuilds the live sample-size line while a column is typed or pasted.
  void _listenForSample(TopicField field) {
    if (!field.sample) return;
    _controllers[field.key]!.addListener(_onSampleTyped);
  }

  void _onSampleTyped() {
    if (!mounted) return;
    setState(() {});
  }

  /// Counts the observations in a comma, semicolon or whitespace separated
  /// list, matching how the core parses a pasted spreadsheet column.
  int _sampleSize(String text) {
    var count = 0;
    for (final token in text.split(RegExp(r'[,;\s]+'))) {
      if (token.trim().isNotEmpty) count++;
    }
    return count;
  }

  @override
  void didUpdateWidget(covariant TopicWorkbenchPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.spec.id != widget.spec.id) {
      for (final controller in _controllers.values) {
        controller.dispose();
      }
      _controllers.clear();
      for (final field in widget.spec.fields) {
        final restored = widget.initial?[field.key];
        _controllers[field.key] = TextEditingController(
          text: restored == null || restored.isEmpty ? field.initial : restored,
        );
        _listenForSlider(field);
        _listenForSample(field);
      }
      _invalidateResult();
    } else if (!mapEquals(oldWidget.initial, widget.initial) &&
        widget.initial != null) {
      // A scanner reading or a "open again" card reseeds the fields even when
      // the workbench itself stays on screen.
      for (final field in widget.spec.fields) {
        final restored = widget.initial![field.key];
        if (restored != null && restored.isNotEmpty) {
          _controllers[field.key]?.text = restored;
        }
      }
      _invalidateResult();
    } else if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      _invalidateResult();
    }
  }

  void _invalidateResult() {
    _runToken++;
    _busy = false;
    _result = null;
    _params = const {};
    _error = null;
  }

  @override
  void dispose() {
    for (final controller in _controllers.values) {
      controller.dispose();
    }
    _inputFocus.dispose();
    super.dispose();
  }

  Future<void> _run() async {
    if (_busy) return;
    final engine = widget.engine;
    final l = widget.l10n;
    if (engine == null) {
      setState(
        () => _error =
            widget.engineError ??
            l.t(I18nKeys.ui_the_computation_engine_is_unavailable),
      );
      return;
    }
    final params = <String, dynamic>{};
    for (final field in widget.spec.fields) {
      final text = _controllers[field.key]?.text.trim() ?? '';
      if (text.isEmpty) continue;
      if (field.numeric) {
        final geometryField =
            widget.spec.scene ||
            widget.spec.solid ||
            widget.spec.backendId.startsWith('geom_');
        if (geometryField) {
          // Geometry coordinates accept exact text such as sqrt(2) or pi/3;
          // the engine's parseCoord keeps the exact form. Sending the string
          // is what preserves it instead of rounding through a double.
          params[field.key] = text.replaceAll('−', '-');
        } else if (widget.spec.backendId.startsWith('discrete_') &&
            int.tryParse(text.replaceAll('−', '-')) != null) {
          // Number-theory workbenches take 64-bit integers (a large modulus,
          // a source index). Rounding them through a double loses precision
          // above 2^53, so they travel as the exact text the core reads with
          // strtoll.
          params[field.key] = text.replaceAll('−', '-');
        } else {
          final value = parseScalar(text);
          if (value == null) {
            setState(() {
              _error = l.t(I18nKeys.ui_field_must_be_a_number, {
                'field': l.t(field.labelKey),
              });
              _result = null;
            });
            return;
          }
          params[field.key] = value;
        }
      } else {
        params[field.key] = text;
      }
    }
    final token = ++_runToken;
    setState(() {
      _busy = true;
      _result = null;
      _error = null;
    });
    try {
      final r = await engine.topicAsync(
        widget.spec.backendId,
        params: params,
        lang: l.isFa ? 'fa' : 'en',
      );
      if (!mounted || token != _runToken) return;
      setState(() {
        _result = r;
        _params = params;
        _busy = false;
      });
      revealWidget(_resultKey);
    } on EngineCancelled {
      if (mounted && token == _runToken) setState(() => _busy = false);
    } catch (e) {
      if (!mounted || token != _runToken) return;
      setState(() {
        _error = engineFailureMessage(e, l);
        _result = null;
        _busy = false;
      });
    }
  }

  static const Set<String> _wideKeys = <String>{
    'coeffs',
    'ics',
    'matrix',
    'matrix_a',
    'matrix_b',
    'matrix_c',
    'matrix_q',
    'matrix_r',
    'rhs',
    'f',
    'F',
    'g',
    'bc',
    'technique',
    'family',
    'domain',
    'system',
    'case',
    'method',
    // Discrete, statistics, probability and computational geometry lists.
    'edges',
    'formula',
    'moduli',
    'residues',
    'initials',
    'priors',
    'likelihoods',
    'data',
    'data2',
    'observed',
    'expected',
    'groups',
    'points',
    'vertices',
    'faces',
    'subject',
    'window',
  };

  bool _wideField(TopicField field) =>
      field.matrix || (!field.numeric && _wideKeys.contains(field.key));

  static const _solidSliderRanges = <String, (double, double)>{
    'a': (0.5, 10),
    'b': (0.5, 10),
    'h': (0.5, 10),
    'r': (0.2, 5),
    'r1': (0.2, 5),
    'r2': (0.2, 5),
    'R': (0.5, 10),
  };

  ({double min, double max})? _sliderRange(TopicField field) {
    if (!widget.spec.solid || !field.numeric) return null;
    final range = _solidSliderRanges[field.key];
    if (range == null) return null;
    return (min: range.$1, max: range.$2);
  }

  /// A drag updates the preview immediately but still leaves the typed text as
  /// the exact source; `onChangeEnd` runs the engine once with the new value.
  Widget _dimensionSlider(TopicField field) {
    final range = _sliderRange(field)!;
    final controller = _controllers[field.key]!;
    final parsed = parseScalar(controller.text);
    final value = (parsed ?? range.min).clamp(range.min, range.max).toDouble();
    return Row(
      children: [
        Icon(Icons.tune_rounded, size: 16, color: context.colors.muted),
        Expanded(
          child: Slider(
            value: value,
            min: range.min,
            max: range.max,
            onChanged: (next) {
              final text = next.toStringAsFixed(2);
              controller.text = text;
              setState(() => _params = {..._params, field.key: text});
            },
            onChangeEnd: (_) => _run(),
          ),
        ),
      ],
    );
  }

  /// The scan button belongs on a field that takes a written expression, not
  /// on a number, a single symbol, a coordinate list or a matrix.  A coefficient
  /// such as the conic's `a` is still a number even though the catalogue does
  /// not mark every one of them `numeric`, so a letterless initial value is
  /// treated as numeric too.
  bool _scanWorthy(TopicField field) {
    if (field.numeric || field.matrix || field.choices.isNotEmpty) return false;
    if (const {
      'var',
      'param',
      'vector',
      'vectors',
      'basis',
      'basis_b',
      'basis_c',
      'points',
    }.contains(field.key)) {
      return false;
    }
    final initial = field.initial.trim();
    if (initial.isNotEmpty && !RegExp(r'[A-Za-z]').hasMatch(initial)) {
      return false;
    }
    return true;
  }

  Widget? _visual(SolveResult r, L10n l) {
    final children = <Widget>[];
    if (widget.spec.scene) {
      final params = <String, dynamic>{
        ..._params,
        if (widget.spec.sceneMode != null) 'scene': widget.spec.sceneMode,
      };
      children.add(
        GeomScenePlot(engine: widget.engine, params: params, l10n: l),
      );
    }
    if (widget.spec.profile) {
      final profile = _curvatureProfile(context, r, widget.engine, l);
      if (profile != null) children.add(profile);
    }
    if (widget.spec.solid) {
      children.add(SolidPreview(params: _params, l10n: l));
    }
    final chart = _chart(l);
    if (chart != null) children.add(chart);
    if (children.isEmpty) return null;
    if (children.length == 1) return children.first;
    final stack = Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        for (var i = 0; i < children.length; i++) ...[
          children[i],
          if (i != children.length - 1) const SizedBox(height: 16),
        ],
      ],
    );
    // In the docked desktop plot slot the pane has a fixed height, so a
    // multi-figure topic scrolls inside its own pane instead of overflowing.
    return LayoutBuilder(
      builder: (context, constraints) => constraints.hasBoundedHeight
          ? SingleChildScrollView(child: stack)
          : stack,
    );
  }

  /// The catalogue decides which figure a topic gets; this only hands the
  /// current inputs to the matching chart.
  Widget? _chart(L10n l) {
    final spec = widget.spec;
    final params = _params;
    switch (spec.chart) {
      case 'discrete':
        return DiscreteDistributionChart(
          family: spec.chartFamily ?? 'binomial',
          params: params,
          l10n: l,
        );
      case 'continuous':
        final kind = params['kind']?.toString() ?? 'cdf';
        final raw = params['x'];
        final mark = kind == 'quantile'
            ? null
            : (raw is num
                  ? raw.toDouble()
                  : double.tryParse(raw?.toString() ?? ''));
        return ContinuousPdfCdfChart(
          family: spec.chartFamily ?? 'normal',
          params: params,
          l10n: l,
          markX: mark,
        );
      case 'spline':
        return SplineBasisChart.fromResult(_result, l);
      case 'rejection':
        return _rejectionChart(l);
      case 'regression':
        return RegressionScatterChart(
          xText: params['x']?.toString() ?? '',
          yText: params['y']?.toString() ?? '',
          l10n: l,
        );
      case 'graph':
        final raw = params['n'];
        final count = raw is num
            ? raw.toInt()
            : int.tryParse(raw?.toString() ?? '') ?? 0;
        return GraphTopologyView(
          vertexCount: count,
          edgesText: params['edges']?.toString() ?? '',
          l10n: l,
        );
      case 'linalg':
        return LinalgTopicChart(
          family: spec.chartFamily ?? spec.id,
          params: params,
        );
    }
    return null;
  }

  /// The z/t tests shade the rejection region of the null density and mark
  /// the statistic the engine just computed.
  Widget? _rejectionChart(L10n l) {
    final r = _result;
    if (r == null || !r.ok) return null;
    final match = RegExp(r'^[zt]\s*=\s*(-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?)')
        .firstMatch(r.solution?.plain ?? '');
    final statistic = match == null ? null : double.tryParse(match.group(1)!);
    if (statistic == null) return null;
    double? critical;
    for (final line in r.functions) {
      final found = RegExp(
        r'critical value\s*=\s*(-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?)',
      ).firstMatch(line);
      if (found != null) {
        critical = double.tryParse(found.group(1)!);
        break;
      }
    }
    if (critical == null) return null;
    final alternative = _params['alternative']?.toString() ?? 'two_sided';
    if (widget.spec.id == 'prob_ztest') {
      return RejectionRegionChart(
        density: 'normal',
        statistic: statistic,
        critical: critical,
        alternative: alternative,
        l10n: l,
      );
    }
    final first = _numbers(_controllers['data']?.text ?? '');
    double? df;
    if (widget.spec.id == 'prob_ttest') {
      df = first.length - 1.0;
    } else {
      final second = _numbers(_controllers['data2']?.text ?? '');
      final method = _params['method']?.toString() ?? 'welch';
      if (method == 'paired') {
        df = math.min(first.length, second.length) - 1.0;
      } else if (method == 'pooled') {
        df = first.length + second.length - 2.0;
      } else {
        df = _welchDegreesOfFreedom(first, second);
      }
    }
    if (df == null || !df.isFinite || df < 1) return null;
    return RejectionRegionChart(
      density: 't',
      statistic: statistic,
      critical: critical,
      alternative: alternative,
      df: df,
      l10n: l,
    );
  }

  List<double> _numbers(String text) => [
    for (final token in text.split(RegExp(r'[,;\s]+')))
      if (double.tryParse(token) != null) double.parse(token),
  ];

  double? _welchDegreesOfFreedom(List<double> first, List<double> second) {
    if (first.length < 2 || second.length < 2) return null;
    double variance(List<double> values) {
      final mean = values.reduce((a, b) => a + b) / values.length;
      var sum = 0.0;
      for (final value in values) {
        sum += (value - mean) * (value - mean);
      }
      return sum / (values.length - 1);
    }

    final v1 = variance(first) / first.length;
    final v2 = variance(second) / second.length;
    final denominator =
        v1 * v1 / (first.length - 1) + v2 * v2 / (second.length - 1);
    if (denominator <= 0) return null;
    return (v1 + v2) * (v1 + v2) / denominator;
  }

  static const _seedKeys = <String>{
    'f',
    'F',
    'g',
    'system',
    'matrix',
    'matrix_a',
    'expr',
    'expression',
    'equation',
    'input',
    'vectors',
  };

  /// The expression a reader would most likely want to keep exploring in the
  /// notebook.  Numeric parameters and method choices are skipped because
  /// they mean nothing on their own outside the workbench.
  String? _notebookSeed() {
    for (final field in widget.spec.fields) {
      if (field.numeric || field.choices.isNotEmpty) continue;
      if (!_seedKeys.contains(field.key)) continue;
      final text = _controllers[field.key]?.text.trim() ?? '';
      if (text.isNotEmpty) return text;
    }
    return null;
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final spec = widget.spec;
    final r = _result;
    // Labels such as "Matrix $A$" carry inline mathematics, so they are
    // typeset above the field instead of passed to InputDecoration as text.
    Widget fieldLabel(String key) => Padding(
      padding: const EdgeInsets.only(bottom: 6),
      child: MathText(l.t(key), style: Theme.of(context).textTheme.bodySmall),
    );
    Widget sampleSizeLine(TopicField field) {
      final count = _sampleSize(_controllers[field.key]?.text ?? '');
      if (count == 0) return const SizedBox.shrink();
      return Padding(
        padding: const EdgeInsets.only(top: 4),
        child: Text(
          'n = $count',
          style: Theme.of(context).textTheme.bodySmall
              ?.copyWith(color: c.muted, fontFamily: 'Vazirmatn'),
        ),
      );
    }

    Widget mathField(TopicField field) => Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        fieldLabel(field.labelKey),
        if (field.matrix)
          MatrixInput(
            controller: _controllers[field.key]!,
            l10n: l,
            focusNode: spec.fields.first == field ? _inputFocus : null,
          )
        else ...[
          LabelledField(
            controller: _controllers[field.key]!,
            label: '',
            hint: field.hintKey.isEmpty ? null : l.t(field.hintKey),
            scan: _scanWorthy(field),
            focusNode: spec.fields.first == field ? _inputFocus : null,
            onSubmitted: _run,
          ),
          if (_sliderRange(field) != null) _dimensionSlider(field),
          if (field.sample) sampleSizeLine(field),
        ],
      ],
    );

    final input = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                tone: c.accent,
                icon: spec.icon,
                title: l.t(spec.titleKey),
                subtitle: l.t(spec.blurbKey),
              ),
              const SizedBox(height: 18),
              ResponsiveFormGrid(
                fields: [
                  for (final field in spec.fields)
                    if (field.choices.isNotEmpty)
                      // The task picker can carry eight or nine localized
                      // labels, so it always takes a full row and lets the
                      // chips wrap.
                      ResponsiveFormField(
                        Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            fieldLabel(field.labelKey),
                            ChoicePicker(
                              options: [
                                for (final choice in field.choices)
                                  (choice.value, l.t(choice.labelKey)),
                              ],
                              selected:
                                  field.choices.any(
                                    (choice) =>
                                        choice.value ==
                                        _controllers[field.key]!.text,
                                  )
                                  ? _controllers[field.key]!.text
                                  : field.initial,
                              onSelected: (value) {
                                setState(() {
                                  _controllers[field.key]!.text = value;
                                });
                              },
                            ),
                          ],
                        ),
                        fullWidth: true,
                      )
                    else
                      ResponsiveFormField(
                        mathField(field),
                        fullWidth: _wideField(field),
                      ),
                ],
              ),
              const SizedBox(height: 16),
              FilledButton.icon(
                onPressed: _busy ? null : _run,
                icon: _busy
                    ? SizedBox(
                        width: 17,
                        height: 17,
                        child: CircularProgressIndicator(
                          strokeWidth: 2,
                          color: Theme.of(context).colorScheme.onPrimary,
                        ),
                      )
                    : const Icon(Icons.play_arrow_rounded, size: 19),
                label: Text(
                  _busy
                      ? l.t(I18nKeys.ui_computing)
                      : l.t(I18nKeys.ui_show_the_answer_and_steps),
                ),
              ),
            ],
          ),
        ),
      ],
    );
    final plot = r == null ? null : _visual(r, l);
    final resultPane = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (r == null && _error == null)
          EmptyState(
            icon: spec.icon,
            title: l.t(I18nKeys.ui_answer_appears_here),
            message: l.t(I18nKeys.ui_type_a_problem_and_solve),
          ),
        if (_error != null) ...[
          const SizedBox(height: 16),
          ErrorCard(message: _error!),
        ],
        if (r != null) ...[
          const SizedBox(height: 18),
          Container(
            key: _resultKey,
            child: ResultView(
              result: r,
              l10n: l,
              problem: _notebookSeed(),
              visual: plot,
            ),
          ),
        ],
      ],
    );
    return TwoPaneWorkbench(
      onSolve: _run,
      onFocusInput: () => _inputFocus.requestFocus(),
      input: input,
      result: resultPane,
      plot: plot,
    );
  }
}

/// Draws the curvature/torsion profile the engine exposes as
/// `kappa(t) = ...` and `tau(t) = ...`.  Sampling stays in the native
/// `sample` mode, so the chart never re-derives the mathematics in Dart.
Widget? _curvatureProfile(
  BuildContext context,
  SolveResult r,
  NativeEngine? engine,
  L10n l,
) {
  final colors = context.colors;
  final curves = <PlotCurveSpec>[];
  var variable = r.variable.isEmpty ? 't' : r.variable;
  final pattern = RegExp(r'^(kappa|tau)\(([^)]+)\) = (.+)$');
  for (final entry in r.functions) {
    final match = pattern.firstMatch(entry);
    if (match == null) continue;
    final name = match.group(1)!;
    variable = match.group(2)!;
    curves.add(
      PlotCurveSpec(
        expression: match.group(3)!,
        color: name == 'kappa' ? colors.accent : colors.accentAlt,
        label: name == 'kappa' ? 'κ' : 'τ',
      ),
    );
  }
  if (curves.isEmpty) return null;
  final isX = variable == 'x';
  return MultiCurvePlot(
    engine: engine,
    l10n: l,
    curves: curves,
    xmin: isX ? -3 : -2 * math.pi,
    xmax: isX ? 3 : 2 * math.pi,
    variable: variable,
    title: l.t(I18nKeys.ui_geometry_curvature_profile),
    height: 260,
  );
}
