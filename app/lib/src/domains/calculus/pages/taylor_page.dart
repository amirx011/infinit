// Taylor and Maclaurin polynomials with the Lagrange remainder.
import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/widgets/calc_widgets.dart';
import '../../../shared/charts/charts.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/ux/math_editor_field.dart';
import '../../../shared/ux/two_pane.dart';
import '../../../shared/widgets/widgets.dart';

class TaylorPage extends StatefulWidget {
  const TaylorPage({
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
  State<TaylorPage> createState() => _TaylorPageState();
}

class _TaylorPageState extends State<TaylorPage> {
  late final _input = TextEditingController(text: widget.initial ?? 'e^x');
  final _xv = TextEditingController(text: 'x');
  final _center = TextEditingController(text: '0');
  final _resultKey = GlobalKey();
  final _inputFocus = FocusNode();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  int _order = 4;

  // The centre actually solved, frozen for the plot window.
  double _plotCenter = 0;

  static const _examples = <String>[
    'e^x',
    'sin(x)',
    'ln(1+x)',
    '1/(1-x)',
    'sqrt(1+x)',
    'tan(x)',
  ];

  @override
  void didUpdateWidget(covariant TaylorPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      _result = null;
      _error = null;
    }
  }

  @override
  void dispose() {
    _inputFocus.dispose();
    _input.dispose();
    _xv.dispose();
    _center.dispose();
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
            l.t('ui.the_computation_engine_is_unavailable'),
      );
      return;
    }
    final text = _input.text.trim();
    final center = double.tryParse(_center.text.trim().replaceAll('−', '-'));
    if (text.isEmpty || center == null) {
      setState(
        () => _error = l.t('ui.enter_a_function_and_a_numeric_centre_a'),
      );
      return;
    }
    final xVar = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final r = await engine.taylorAsync(
        text,
        x: xVar,
        a: center,
        order: _order,
        lang: l.isFa ? 'fa' : 'en',
      );
      if (!mounted) return;
      setState(() {
        _result = r;
        _plotCenter = center;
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
    final c = context.colors;
    final showGraphs = SettingsScope.maybeOf(context)?.showGraphs ?? true;
    final input = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                icon: Icons.polyline_rounded,
                title: l.t('ui.taylor_maclaurin'),
                subtitle: l.t(
                  'ui.approximate_a_function_by_a_polynomial_built_fro',
                ),
              ),
              const SizedBox(height: 18),
              MathEditorField(
                plainController: _input,
                focusNode: _inputFocus,
                l10n: l,
                engine: widget.engine,
                hint: l.t('ui.e_g_exp_x'),
                compact: true,
                initialMode2D: false,
                onSubmitted: () => _run(),
              ),
              const SizedBox(height: 12),
              Wrap(
                spacing: 12,
                runSpacing: 12,
                children: [
                  LabelledField(
                    controller: _xv,
                    label: l.t('ui.variable'),
                    width: 100,
                  ),
                  LabelledField(
                    controller: _center,
                    label: l.t('ui.centre_a_0_maclaurin'),
                    width: 180,
                  ),
                  SizedBox(
                    width: 150,
                    child: InputDecorator(
                      decoration: InputDecoration(labelText: l.t('ui.order_n')),
                      child: DropdownButtonHideUnderline(
                        child: DropdownButton<int>(
                          value: _order,
                          isDense: true,
                          items: [
                            for (var i = 0; i <= 12; i++)
                              DropdownMenuItem(value: i, child: Text('$i')),
                          ],
                          onChanged: (v) => setState(() => _order = v ?? 4),
                        ),
                      ),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 14),
              ExampleRow(
                examples: _examples,
                l10n: l,
                onPick: (ex) {
                  _input.text = ex;
                  _run();
                },
              ),
              const SizedBox(height: 16),
              FilledButton.icon(
                onPressed: _busy ? null : _run,
                icon: _busy
                    ? const SizedBox(
                        width: 17,
                        height: 17,
                        child: CircularProgressIndicator(
                          strokeWidth: 2,
                          color: Colors.white,
                        ),
                      )
                    : const Icon(Icons.polyline_rounded, size: 19),
                label: Text(
                  _busy ? l.t('ui.computing') : l.t('ui.build_the_polynomial'),
                ),
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        LearningCard(
          l10n: l,
          title: l.t('ui.derivatives_at_one_point_reused'),
          idea: l.t('ui.the_taylor_polynomial_matches_the_value_and_the'),
          points: [
            l.t('ui.maclaurin_is_taylor_with_a_0'),
            l.t('ui.the_lagrange_remainder_bounds_the_error_the_next'),
            l.t('ui.higher_order_is_not_always_better_the_series_mus'),
          ],
          pitfall: l.t('ui.do_not_forget_the_factorial_in_every_coefficient'),
        ),
        if (_error != null) ...[
          const SizedBox(height: 16),
          ErrorCard(message: _error!),
        ],
      ],
    );
    final result = r == null
        ? EmptyState(
            icon: Icons.insights_outlined,
            title: l.t('ui.answer_appears_here'),
            message: l.t('ui.type_a_function_and_a_centre_and_solve'),
          )
        : Container(
            key: _resultKey,
            child: ResultView(
              result: r,
              l10n: l,
              problem: _input.text,
              onEditInput: () => _inputFocus.requestFocus(),
              visual:
                  showGraphs &&
                      r.ok &&
                      r.normalized != null &&
                      r.polynomial != null
                  ? MultiCurvePlot(
                      engine: widget.engine,
                      l10n: l,
                      variable: r.variable.isEmpty ? 'x' : r.variable,
                      curves: [
                        PlotCurveSpec(
                          expression: r.normalized!.plain,
                          color: c.accent,
                          label: 'f(x)',
                        ),
                        PlotCurveSpec(
                          expression: r.polynomial!.plain,
                          color: c.accentAlt,
                          dashed: true,
                          label: l.t('ui.taylor_polynomial'),
                        ),
                      ],
                      xmin: _plotCenter - 5,
                      xmax: _plotCenter + 5,
                      title: l.t('ui.function_and_taylor_polynomial'),
                      caption: l.t(
                        'ui.the_polynomial_agrees_with_f_at_the_centre_and_m',
                      ),
                    )
                  : null,
            ),
          );
    return TwoPaneWorkbench(
      onSolve: _run,
      onFocusInput: () => _inputFocus.requestFocus(),
      onClear: _clear,
      input: input,
      result: result,
    );
  }

  void _clear() {
    if (_busy) return;
    setState(() {
      _input.clear();
      _result = null;
      _error = null;
    });
    _inputFocus.requestFocus();
  }
}
