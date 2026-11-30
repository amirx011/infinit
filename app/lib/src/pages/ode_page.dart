import 'package:flutter/material.dart';

import '../charts.dart';
import '../input_ambiguity.dart';
import '../l10n.dart';
import '../models.dart';
import '../native_engine.dart';
import '../scanner/scan_button.dart';
import '../theme.dart';
import '../ux/math_input.dart';
import '../ux/solve_journal.dart';
import '../ux/two_pane.dart';
import '../widgets.dart';

class OdePage extends StatefulWidget {
  const OdePage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initialEquation,
  });

  final NativeEngine? engine;
  final String? engineError;
  final L10n l10n;

  /// Pre-filled equation (used when a form card on the home screen is tapped).
  final String? initialEquation;

  @override
  State<OdePage> createState() => _OdePageState();
}

class _OdePageState extends State<OdePage> {
  late final TextEditingController _input = TextEditingController(
    text: widget.initialEquation ?? "y' = y",
  );
  final _xv = TextEditingController(text: 'x');
  final _yv = TextEditingController(text: 'y');
  final _particular = TextEditingController();
  final _resultKey = GlobalKey();
  final _inputFocus = FocusNode();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  String? _fieldEquation;
  String? _ambiguitySuggestion;
  String _fieldX = 'x';
  String _fieldY = 'y';

  static const _examples = <String>[
    "y' = y",
    "y' + y/x = x^2",
    "y' = x/y",
    "y' = y^2",
    "y' = 1 + y^2",
    "y' = (x+y)^2",
    "y' = x*y + y^2",
    "y' = y^2 - 2/x^2",
    "y = x*y' + (y')^2",
    "y = 2*x*y' + (y')^2",
    "(2x+y) + (x+2y)y' = 0",
    "(x+y)dx + (x+2y)dy = 0",
    "y'' - 3y' + 2y = 0",
    "y'' + y = 0",
    "y'' = 6x",
    "y'' = y'^2",
    "y'' + y' = x",
    "y''' = y''",
    "y'' = y*y'",
    "y'' + y*y' = 0",
    "y'' = y^2",
  ];

  @override
  void initState() {
    super.initState();
    if (const bool.fromEnvironment('INFINIT_DEMO')) {
      WidgetsBinding.instance.addPostFrameCallback((_) => _solve());
    }
  }

  @override
  void didUpdateWidget(covariant dynamic oldWidget) {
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
    _yv.dispose();
    _particular.dispose();
    super.dispose();
  }

  Future<void> _solve() async {
    final engine = widget.engine;
    // A previous answer must not stay on screen once a new run starts.
    if (_result != null) setState(() => _result = null);
    if (engine == null) {
      setState(
        () => _error =
            widget.engineError ??
            widget.l10n.t('ui.the_computation_engine_is_unavailable'),
      );
      return;
    }
    final text = _input.text.trim();
    if (text.isEmpty) {
      setState(
        () => _error = widget.l10n.t('ui.enter_an_equation_example_y_y'),
      );
      return;
    }
    final xVar = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    final yVar = _yv.text.trim().isEmpty ? 'y' : _yv.text.trim();
    final suggestion = ambiguousDenominatorSuggestion(text);
    setState(() {
      _busy = true;
      _error = null;
      _fieldEquation = text;
      _fieldX = xVar;
      _fieldY = yVar;
      _ambiguitySuggestion = suggestion == text ? null : suggestion;
    });
    try {
      final result = await engine.solveOdeAsync(
        text,
        x: xVar,
        y: yVar,
        particular: _particular.text.trim(),
        lang: widget.l10n.isFa ? 'fa' : 'en',
      );
      if (!mounted) return;
      setState(() {
        _result = result;
        _busy = false;
      });
      context.recordSolve(text, result);
      revealWidget(_resultKey);
    } on EngineCancelled {
      if (mounted) setState(() => _busy = false);
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _error = engineFailureMessage(e, widget.l10n);
        _busy = false;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final input = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                icon: Icons.functions_rounded,
                title: l.t('ui.differential_equation'),
                subtitle: l.t(
                  'ui.enter_an_equation_the_exact_solution_and_step_by',
                ),
              ),
              const SizedBox(height: 18),
              MathInputField(
                controller: _input,
                focusNode: _inputFocus,
                l10n: l,
                engine: widget.engine,
                hint: "y' = y    •    y'' - 3y' + 2y = 0",
                trailing: ScanFieldButton(controller: _input),
                onSubmitted: (_) => _solve(),
              ),
              const SizedBox(height: 14),
              Text(
                l.t('ui.examples'),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 8),
              Wrap(
                spacing: 7,
                runSpacing: 7,
                children: [
                  for (final ex in _examples)
                    ExampleChip(
                      label: ex,
                      onTap: () {
                        _input.text = ex;
                        _solve();
                      },
                    ),
                ],
              ),
              const SizedBox(height: 14),
              Theme(
                data: Theme.of(context)
                    .copyWith(dividerColor: Colors.transparent),
                child: ExpansionTile(
                  tilePadding: EdgeInsets.zero,
                  childrenPadding: const EdgeInsets.only(top: 4, bottom: 4),
                  leading: Icon(Icons.tune_rounded, size: 20, color: c.muted),
                  title: Text(
                    l.t('ui.advanced_options'),
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                  children: [
                    Row(
                      children: [
                        Expanded(
                          child: _smallField(
                            _xv,
                            l.t('ui.independent_variable'),
                            'x',
                          ),
                        ),
                        const SizedBox(width: 12),
                        Expanded(
                          child: _smallField(
                            _yv,
                            l.t('ui.dependent_variable'),
                            'y',
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 12),
                    _smallField(
                      _particular,
                      l.t('ui.riccati_particular_solution_optional'),
                      l.t('ui.e_g_tan_x'),
                    ),
                  ],
                ),
              ),
              const SizedBox(height: 14),
              LayoutBuilder(
                builder: (context, constraints) {
                  final button = FilledButton.icon(
                    onPressed: _busy ? null : _solve,
                    icon: _busy
                        ? const SizedBox(
                            width: 17,
                            height: 17,
                            child: CircularProgressIndicator(
                              strokeWidth: 2,
                              color: Colors.white,
                            ),
                          )
                        : const Icon(Icons.play_arrow_rounded, size: 19),
                    label: Text(
                      _busy ? l.t('ui.solving') : l.t('ui.solve_equation'),
                    ),
                  );
                  final hint = Text(
                    l.t('ui.exact_symbolic_answers_non_elementary_integrals'),
                    style: Theme.of(context).textTheme.bodySmall,
                  );
                  if (constraints.maxWidth < 520) {
                    return Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [button, const SizedBox(height: 8), hint],
                    );
                  }
                  return Row(
                    children: [
                      button,
                      const SizedBox(width: 12),
                      Expanded(child: hint),
                    ],
                  );
                },
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        LearningCard(
          l10n: l,
          title: l.t('ui.what_a_general_solution_means'),
          idea: l.t('ui.a_first_order_equation_describes_a_whole_family'),
          points: [
            l.t('ui.classify_the_form_first_separable_linear_exact_b'),
            l.t('ui.differentiate_the_answer_and_substitute_it_back'),
            l.t('ui.higher_order_if_y_is_missing_set_p_y_if_x_is_mis'),
          ],
          example: const ExView(
            plain: "y' = y  =>  y = C*e^x",
            pretty: "y′ = y  ⇒  y = C eˣ",
            latex: r"y' = y \quad\Longrightarrow\quad y = C\,e^{x}",
          ),
          exampleCaption: l.t(
            'ui.separable_separate_integrate_both_sides_then_sol',
          ),
          pitfall: l.t('ui.dividing_by_y_loses_the_constant_solution_y_0_ch'),
        ),
        if (_error != null) ...[
          const SizedBox(height: 16),
          SoftCard(
            color: c.warningSoft,
            borderColor: c.warning.withValues(alpha: 0.4),
            padding: const EdgeInsets.all(16),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.error_outline_rounded, color: c.warning, size: 20),
                const SizedBox(width: 10),
                Expanded(
                  child: MathText(
                    _error!,
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                ),
              ],
            ),
          ),
        ],
        if (_ambiguitySuggestion != null) ...[
          const SizedBox(height: 16),
          SoftCard(
            color: c.warningSoft,
            borderColor: c.warning.withValues(alpha: 0.35),
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Row(
                  children: [
                    Icon(
                      Icons.help_outline_rounded,
                      color: c.warning,
                      size: 20,
                    ),
                    const SizedBox(width: 9),
                    Expanded(
                      child: Text(
                        l.t('ui.check_the_grouping'),
                        style: Theme.of(context).textTheme.titleSmall
                            ?.copyWith(fontWeight: FontWeight.w700),
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 8),
                Text(
                  l.t('ui.the_input_can_be_read_in_two_ways'),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(height: 1.6),
                ),
                const SizedBox(height: 12),
                Text(
                  l.t('note.interpreted_as'),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(fontWeight: FontWeight.w600),
                ),
                const SizedBox(height: 4),
                SelectableText(
                  _result?.normalized?.plain ?? _fieldEquation ?? '',
                  textDirection: TextDirection.ltr,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace'],
                    fontSize: 14,
                  ),
                ),
                const SizedBox(height: 10),
                Text(
                  l.t('ui.did_you_mean'),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(fontWeight: FontWeight.w600),
                ),
                const SizedBox(height: 4),
                SelectableText(
                  _ambiguitySuggestion!,
                  textDirection: TextDirection.ltr,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace'],
                    fontSize: 14,
                  ),
                ),
                const SizedBox(height: 12),
                FilledButton.tonalIcon(
                  onPressed: () {
                    _input.text = _ambiguitySuggestion!;
                    _solve();
                  },
                  icon: const Icon(Icons.check_rounded, size: 18),
                  label: Text(l.t('ui.use_the_suggested_form')),
                ),
              ],
            ),
          ),
        ],
      ],
    );
    final result = _result == null
        ? EmptyState(
            icon: Icons.insights_outlined,
            title: l.t('ui.answer_appears_here'),
            message: l.t('ui.type_an_equation_and_solve'),
          )
        : Container(
            key: _resultKey,
            child: ResultView(
              result: _result!,
              l10n: l,
              problem: _input.text,
              onEditInput: () => _inputFocus.requestFocus(),
              visual: _fieldEquation == null
                  ? null
                  : ((_result?.order ?? 1) <= 1
                        ? FieldPlot(
                            engine: widget.engine,
                            expression:
                                _result?.normalized?.plain ?? _fieldEquation!,
                            l10n: l,
                            xVariable: _fieldX,
                            yVariable: _fieldY,
                            title: l.t('ui.direction_field_solution_family'),
                            caption: l.t(
                              'ui.each_arrow_is_the_local_slope_of_a_solution_the',
                            ),
                          )
                        : OdeSolutionPlot(
                            engine: widget.engine,
                            expression:
                                _result?.normalized?.plain ?? _fieldEquation!,
                            l10n: l,
                            xVariable: _fieldX,
                            yVariable: _fieldY,
                            title: l.t('ui.solution_family_numeric_rk4'),
                            caption: l.t(
                              'ui.higher_order_equations_have_no_single_slope_fiel',
                            ),
                          )),
            ),
          );
    return TwoPaneWorkbench(
      storageKey: 'ode',
      dividerLabel: l.t('ui.resize_panes'),
      onSolve: _solve,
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
      _ambiguitySuggestion = null;
    });
    _inputFocus.requestFocus();
  }

  Widget _smallField(
    TextEditingController controller,
    String label,
    String hint,
  ) {
    return TextField(
      controller: controller,
      textDirection: TextDirection.ltr,
      textAlign: TextAlign.left,
      style: const TextStyle(fontFamily: 'monospace', fontSize: 14),
      decoration: InputDecoration(
        labelText: label,
        hintText: hint,
        isDense: true,
      ),
    );
  }
}
