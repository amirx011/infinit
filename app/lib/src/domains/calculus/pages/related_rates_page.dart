// Related rates.
//
// Two quantities tied by a relation move together. Differentiating the relation
// with respect to time turns that tie into a statement about their rates, and
// the page lets the student supply the instant so the answer becomes a number.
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

class RelatedRatesPage extends StatefulWidget {
  const RelatedRatesPage({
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
  State<RelatedRatesPage> createState() => _RelatedRatesPageState();
}

class _RelatedRatesPageState extends State<RelatedRatesPage> {
  late final _relation = TextEditingController(
    text: widget.initial ?? 'x^2 + y^2 = 25',
  );
  final _varQ = TextEditingController(text: 'x');
  final _varW = TextEditingController(text: 'y');
  final _time = TextEditingController(text: 't');
  final _qValue = TextEditingController();
  final _wValue = TextEditingController();
  final _givenRate = TextEditingController();
  final _resultKey = GlobalKey();
  final _inputFocus = FocusNode();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  String? _fieldRelation;
  String _fieldQ = 'x';
  String _fieldW = 'y';
  double? _fieldQValue;
  double? _fieldWValue;

  @override
  void initState() {
    super.initState();
    // The axis labels read the variable fields live, so a rename repaints the
    // plot headers without waiting for the next run.
    _varQ.addListener(_onVariableChanged);
    _varW.addListener(_onVariableChanged);
  }

  void _onVariableChanged() {
    if (mounted) setState(() {});
  }

  static const _examples = <String>[
    'x^2 + y^2 = 25',
    'x^2 + y^2 = z^2',
    'x*y = 12',
    'x^3 + y^3 = 9',
    'y = x^2',
  ];

  @override
  void didUpdateWidget(covariant RelatedRatesPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      _result = null;
      _error = null;
    }
  }

  @override
  void dispose() {
    _relation.dispose();
    _varQ.dispose();
    _varW.dispose();
    _time.dispose();
    _qValue.dispose();
    _wValue.dispose();
    _givenRate.dispose();
    _inputFocus.dispose();
    super.dispose();
  }

  double? _number(TextEditingController c) {
    final text = c.text.trim().replaceAll('−', '-');
    if (text.isEmpty) return null;
    final value = double.tryParse(text);
    return value != null && value.isFinite ? value : null;
  }

  bool _hasNonFiniteNumber(TextEditingController c) {
    final text = c.text.trim().replaceAll('−', '-');
    if (text.isEmpty) return false;
    final value = double.tryParse(text);
    return value != null && !value.isFinite;
  }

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
    final text = _relation.text.trim();
    if (text.isEmpty) {
      setState(
        () => _error = l.t(I18nKeys.ui_enter_the_relation_between_the_quantities),
      );
      return;
    }
    if (_hasNonFiniteNumber(_qValue) ||
        _hasNonFiniteNumber(_wValue) ||
        _hasNonFiniteNumber(_givenRate)) {
      setState(() => _error = l.t(I18nKeys.error_invalid_number));
      return;
    }
    final q = _varQ.text.trim().isEmpty ? 'x' : _varQ.text.trim();
    final w = _varW.text.trim().isEmpty ? 'y' : _varW.text.trim();
    final t = _time.text.trim().isEmpty ? 't' : _time.text.trim();
    final qValue = _number(_qValue);
    final wValue = _number(_wValue);
    final givenRate = _number(_givenRate);
    setState(() {
      _busy = true;
      _error = null;
      _fieldRelation = text;
      _fieldQ = q;
      _fieldW = w;
      _fieldQValue = qValue;
      _fieldWValue = wValue;
    });
    try {
      final r = await engine.relatedRatesAsync(
        text,
        variable: q,
        rateVariable: w,
        time: t,
        lang: l.isFa ? 'fa' : 'en',
        qValue: qValue,
        wValue: wValue,
        givenRate: givenRate,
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
                icon: Icons.speed_rounded,
                title: l.t(I18nKeys.ui_related_rates),
                subtitle: l.t(
                  I18nKeys.ui_differentiate_a_relation_with_respect_to_time_to,
                ),
              ),
              const SizedBox(height: 18),
              ExpressionField(
                controller: _relation,
                focusNode: _inputFocus,
                hint: l.t(I18nKeys.ui_e_g_x_2_y_2_25),
                onSubmitted: _run,
              ),
              const SizedBox(height: 12),
              ResponsiveFieldRow(
                children: [
                  LabelledField(
                    controller: _varQ,
                    label: l.t(I18nKeys.ui_requested),
                  ),
                  LabelledField(
                    controller: _varW,
                    label: l.t(I18nKeys.ui_known_rate_of),
                  ),
                  LabelledField(
                    controller: _time,
                    label: l.t(I18nKeys.ui_time_variable),
                  ),
                ],
              ),
              const SizedBox(height: 14),
              Text(
                l.t(I18nKeys.ui_optional_the_instant_and_the_known_rate),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 8),
              ResponsiveFieldRow(
                children: [
                  LabelledField(
                    controller: _qValue,
                    label: _varQ.text.trim().isEmpty
                        ? 'x ='
                        : '${_varQ.text.trim()} =',
                  ),
                  LabelledField(
                    controller: _wValue,
                    label: _varW.text.trim().isEmpty
                        ? 'y ='
                        : '${_varW.text.trim()} =',
                  ),
                  LabelledField(
                    controller: _givenRate,
                    label: l.t(I18nKeys.ui_known_rate),
                  ),
                ],
              ),
              const SizedBox(height: 14),
              ExampleRow(
                examples: _examples,
                l10n: l,
                onPick: (ex) {
                  if (_busy) return;
                  _relation.text = ex;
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
                    : const Icon(Icons.speed_rounded, size: 19),
                label: Text(
                  _busy
                      ? l.t(I18nKeys.ui_differentiating)
                      : l.t(I18nKeys.ui_relate_the_rates),
                ),
              ),
            ],
          ),
        ),
      ],
    );
    final plot = r == null || !r.ok || _fieldRelation == null ? null : _plot(r);
    final result = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (r == null && _error == null)
          EmptyState(
            icon: Icons.link_rounded,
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
    final q = _fieldQ;
    final w = _fieldW;
    final qv = _fieldQValue;
    final wv = _fieldWValue;
    final coefficient = exToDouble(r.slope);

    // The engine reports dq/dw. The plot puts q on the x-axis and w on the
    // y-axis, so the level curve's slope there is dw/dq = 1 / (dq/dw).
    final plotSlope = coefficient == null || coefficient == 0
        ? null
        : 1 / coefficient;

    // When the instant is known the relation becomes a local straight-line
    // model: the tangent to the level curve at that point.
    if (plotSlope == null || qv == null || wv == null) {
      return SoftCard(
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Icon(Icons.insights_outlined, size: 19, color: c.muted),
            const SizedBox(width: 10),
            Expanded(
              child: Text(
                l.t(I18nKeys.ui_fill_in_the_two_values_and_the_known_rate_to_see),
                style: Theme.of(context).textTheme.bodySmall,
              ),
            ),
          ],
        ),
      );
    }

    final window = plotWindowAround([qv], fallback: 5);
    final localLine = sampleLine(
      slope: plotSlope,
      intercept: wv - plotSlope * qv,
      xmin: window.$1,
      xmax: window.$2,
      color: c.accent,
      label: l.t(I18nKeys.ui_slope_label, {'slope': formatReal(plotSlope)}),
    );

    return MathPlot(
      height: 300,
      legend: true,
      spec: PlotSpec(
        series: [localLine],
        xMin: window.$1,
        xMax: window.$2,
        markers: [
          PlotMarker(
            x: qv,
            y: wv,
            color: c.success,
            kind: PlotMarkerKind.point,
          ),
        ],
        xLabel: q,
        yLabel: w,
      ),
      caption: l.t(I18nKeys.ui_at_the_chosen_instant_the_relation_behaves_local),
    );
  }
}
