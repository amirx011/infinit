// Function behaviour analysis: where f rises, falls, bends and turns.
//
// The page pairs the native analysis with one picture that carries the whole
// story: the curve, the critical points as markers, the inflection points, and
// dashed guides at every special x.
import 'package:flutter/material.dart';

import '../../../shared/widgets/calc_widgets.dart';
import '../../../shared/charts/charts.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/ux/two_pane.dart';
import '../../../shared/widgets/widgets.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class BehaviourPage extends StatefulWidget {
  const BehaviourPage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
  });

  final NativeEngine? engine;
  final String? engineError;

  /// Prefilled expression from the scanner or a home card.
  final String? initial;
  final L10n l10n;

  @override
  State<BehaviourPage> createState() => _BehaviourPageState();
}

class _BehaviourPageState extends State<BehaviourPage> {
  late final _input = TextEditingController(
    text: widget.initial ?? 'x^3 - 3*x',
  );
  final _xv = TextEditingController(text: 'x');
  final _xmin = TextEditingController(text: '-3');
  final _xmax = TextEditingController(text: '3');
  final _inputFocus = FocusNode();
  final _resultKey = GlobalKey();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  String? _fieldExpression;
  String _fieldVariable = 'x';
  double _fieldMin = -3;
  double _fieldMax = 3;

  static const _examples = <String>[
    'x^3 - 3*x',
    'x^4 - 2*x^2',
    'x/(1+x^2)',
    'e^(-x^2)',
    'x*e^(-x)',
    'x^3',
  ];

  @override
  void didUpdateWidget(covariant BehaviourPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      _result = null;
      _error = null;
    }
  }

  @override
  void dispose() {
    _input.dispose();
    _xv.dispose();
    _xmin.dispose();
    _xmax.dispose();
    _inputFocus.dispose();
    super.dispose();
  }

  double _bound(TextEditingController c, double fallback) =>
      double.tryParse(c.text.trim().replaceAll('−', '-')) ?? fallback;

  Future<void> _run() async {
    if (_busy) return;
    final engine = widget.engine;
    // A previous answer must not stay on screen once a new run starts.
    if (_result != null) setState(() => _result = null);
    final l = widget.l10n;
    if (engine == null) {
      setState(
        () => _error =
            widget.engineError ??
            l.t(I18nKeys.ui_the_computation_engine_is_unavailable),
      );
      return;
    }
    final text = _input.text.trim();
    if (text.isEmpty) {
      setState(() => _error = l.t(I18nKeys.ui_enter_an_expression));
      return;
    }
    final xVar = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    final lo = _bound(_xmin, -3);
    final hi = _bound(_xmax, 3);
    if (!lo.isFinite || !hi.isFinite || !(lo < hi)) {
      setState(() => _error = l.t(I18nKeys.ui_the_interval_must_satisfy_a_b));
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
      _fieldExpression = text;
      _fieldVariable = xVar;
      _fieldMin = lo;
      _fieldMax = hi;
    });
    try {
      final r = await engine.behaviourAsync(
        text,
        x: xVar,
        xmin: lo,
        xmax: hi,
        lang: l.isFa ? 'fa' : 'en',
      );
      if (!mounted) return;
      setState(() {
        _result = r;
        _busy = false;
      });
      revealWidget(_resultKey);
    } on EngineCancelled {
      if (mounted) setState(() => _busy = false);
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _error = engineFailureMessage(e, l);
        _busy = false;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final r = _result;
    final input = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                icon: Icons.insights_rounded,
                title: l.t(I18nKeys.ui_function_behaviour),
                subtitle: l.t(
                  I18nKeys.ui_first_and_second_derivative_tests_monotonicity_i,
                ),
              ),
              const SizedBox(height: 18),
              ExpressionField(
                controller: _input,
                focusNode: _inputFocus,
                hint: l.t(I18nKeys.ui_e_g_x_3_3_x),
                onSubmitted: _run,
              ),
              const SizedBox(height: 12),
              ResponsiveFieldRow(
                children: [
                  LabelledField(
                    controller: _xv,
                    label: l.t(I18nKeys.ui_variable),
                  ),
                  LabelledField(
                    controller: _xmin,
                    label: l.t(I18nKeys.ui_from_a),
                  ),
                  LabelledField(
                    controller: _xmax,
                    label: l.t(I18nKeys.ui_to_b),
                  ),
                ],
              ),
              const SizedBox(height: 14),
              ExampleRow(
                examples: _examples,
                l10n: l,
                onPick: (ex) {
                  if (_busy) return;
                  _input.text = ex;
                  _run();
                },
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
                    : const Icon(Icons.insights_rounded, size: 19),
                label: Text(
                  _busy ? l.t(I18nKeys.ui_analysing) : l.t(I18nKeys.ui_analyse_the_function),
                ),
              ),
            ],
          ),
        ),
      ],
    );
    final plot = r == null || !r.ok || _fieldExpression == null
        ? null
        : _plot(r);
    final result = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (r == null && _error == null)
          EmptyState(
            icon: Icons.insights_rounded,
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
            child: ResultView(result: r, l10n: l, visual: plot),
          ),
        ],
      ],
    );
    return TwoPaneWorkbench(
      onSolve: _run,
      onFocusInput: () => _inputFocus.requestFocus(),
      input: input,
      result: result,
      plot: plot,
    );
  }

  Widget _plot(SolveResult r) {
    final l = widget.l10n;
    final c = context.colors;
    final criticalX = [
      for (final p in r.critical)
        if (exToDouble(p.x) != null) exToDouble(p.x)!,
    ];
    final inflectionX = [
      for (final p in r.inflections)
        if (exToDouble(p.x) != null) exToDouble(p.x)!,
    ];
    return CurvePlot(
      engine: widget.engine,
      expression: _fieldExpression!,
      variable: _fieldVariable,
      l10n: l,
      xmin: _fieldMin,
      xmax: _fieldMax,
      height: 320,
      title: l.t(I18nKeys.ui_curve_extrema_and_inflections),
      guides: [...criticalX, ...inflectionX],
      markers: [
        for (final p in r.critical)
          if (exToDouble(p.x) != null && exToDouble(p.value) != null)
            PlotMarker(
              x: exToDouble(p.x)!,
              y: exToDouble(p.value)!,
              color: p.kind == 'maximum' ? c.success : c.warning,
              kind: PlotMarkerKind.point,
            ),
        for (final p in r.inflections)
          if (exToDouble(p.x) != null && exToDouble(p.value) != null)
            PlotMarker(
              x: exToDouble(p.x)!,
              y: exToDouble(p.value)!,
              color: c.info,
              kind: PlotMarkerKind.hole,
            ),
      ],
      caption: l.t(I18nKeys.ui_dashed_guides_mark_the_critical_points_and_infle),
    );
  }
}
