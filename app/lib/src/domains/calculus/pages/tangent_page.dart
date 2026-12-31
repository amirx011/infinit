// Tangent and normal lines at a point.
//
// The plot draws the curve, the tangent and the normal together, which is the
// only way the perpendicularity claim becomes believable at a glance. The line
// slopes come from the exact symbolic values the engine returned.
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

class TangentPage extends StatefulWidget {
  const TangentPage({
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
  State<TangentPage> createState() => _TangentPageState();
}

class _TangentPageState extends State<TangentPage> {
  late final _input = TextEditingController(text: widget.initial ?? 'x^2');
  final _xv = TextEditingController(text: 'x');
  final _at = TextEditingController(text: '1');
  final _resultKey = GlobalKey();
  final _inputFocus = FocusNode();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  String? _fieldExpression;
  String _fieldVariable = 'x';
  double? _fieldAt = 1;

  static const _examples = <String>[
    'x^2',
    'x^3 - 3*x',
    'sin(x)',
    'e^x',
    'ln(x)',
    '1/x',
  ];

  @override
  void didUpdateWidget(covariant TangentPage oldWidget) {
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
    _at.dispose();
    _inputFocus.dispose();
    super.dispose();
  }

  Future<void> _run() async {
    if (_busy) return;
    if (_result != null) setState(() => _result = null);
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
    final text = _input.text.trim();
    final at = _at.text.trim();
    if (text.isEmpty || at.isEmpty) {
      setState(() => _error = l.t(I18nKeys.ui_enter_a_function_and_a_point));
      return;
    }
    final xVar = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    setState(() {
      _busy = true;
      _error = null;
      _fieldExpression = text;
      _fieldVariable = xVar;
      _fieldAt = parseScalar(at);
    });
    try {
      final r = await engine.tangentAsync(
        text,
        x: xVar,
        at: at,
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
                icon: Icons.show_chart_rounded,
                title: l.t(I18nKeys.ui_tangent_and_normal),
                subtitle: l.t(
                  I18nKeys.ui_the_tangent_line_and_the_perpendicular_normal_at,
                ),
              ),
              const SizedBox(height: 18),
              ExpressionField(
                controller: _input,
                focusNode: _inputFocus,
                hint: l.t(I18nKeys.ui_e_g_x_2),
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
                    controller: _at,
                    label: l.t(I18nKeys.ui_at_x_a),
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
                    : const Icon(Icons.show_chart_rounded, size: 19),
                label: Text(
                  _busy ? l.t(I18nKeys.ui_computing) : l.t(I18nKeys.ui_find_the_two_lines),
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
            icon: Icons.timeline_rounded,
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
    final fA = exToDouble(r.value);
    final m = exToDouble(r.tangentSlope);
    final n = exToDouble(r.normalSlope);
    final at = _fieldAt;
    final window = plotWindowAround([?at, ?fA], fallback: 4);

    final series = <PlotSeries>[];
    if (at != null && m != null && fA != null) {
      series.add(
        sampleLine(
          slope: m,
          intercept: fA - m * at,
          xmin: window.$1,
          xmax: window.$2,
          color: c.success,
          label: l.t(I18nKeys.ui_tangent),
        ),
      );
    }
    if (at != null && n != null && fA != null) {
      series.add(
        sampleLine(
          slope: n,
          intercept: fA - n * at,
          xmin: window.$1,
          xmax: window.$2,
          color: c.creative,
          label: l.t(I18nKeys.ui_normal_2),
          dashed: true,
        ),
      );
    }

    return CurvePlot(
      engine: widget.engine,
      expression: _fieldExpression!,
      variable: _fieldVariable,
      l10n: l,
      xmin: window.$1,
      xmax: window.$2,
      height: 340,
      title: l.t(I18nKeys.ui_curve_tangent_and_normal),
      extraSeries: series,
      guides: [?at],
      markers: at == null || fA == null
          ? const []
          : [
              PlotMarker(
                x: at,
                y: fA,
                color: c.accent,
                kind: PlotMarkerKind.point,
              ),
            ],
      caption: n == null
          ? l.t(I18nKeys.ui_the_tangent_is_horizontal_here_so_the_normal_is)
          : l.t(I18nKeys.ui_the_solid_line_is_the_tangent_and_the_dashed_lin),
    );
  }
}
