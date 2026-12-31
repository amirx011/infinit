// The important theorems of the derivative.
//
// One page serves every theorem: each mode states the theorem in full, verifies
// its hypotheses on the supplied interval, finds the point the theorem promises,
// and draws the picture. The catalogue mode renders the complete reference.
import 'package:flutter/material.dart';

import '../../../shared/widgets/calc_widgets.dart';
import '../../../shared/charts/charts.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../data/theorems.dart';
import '../../../shared/ux/two_pane.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Which theorem the page presents.
enum TheoremMode { mvt, rolle, cauchy, lhopital, catalogue }

class TheoremsPage extends StatefulWidget {
  const TheoremsPage({
    super.key,
    required this.mode,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
    this.onOpenCauchy,
  });

  final TheoremMode mode;
  final NativeEngine? engine;
  final String? engineError;

  /// Prefilled first function from the scanner or a home card.
  final String? initial;
  final L10n l10n;

  /// Secondary route from the mean value theorem to Cauchy's theorem. The
  /// drawer keeps only the general theorem, so this is the way in.
  final VoidCallback? onOpenCauchy;

  @override
  State<TheoremsPage> createState() => _TheoremsPageState();
}

class _TheoremsPageState extends State<TheoremsPage> {
  late final _f = TextEditingController(text: widget.initial ?? '');
  final _g = TextEditingController();
  final _xv = TextEditingController(text: 'x');
  final _a = TextEditingController(text: '0');
  final _b = TextEditingController(text: '1');
  final _point = TextEditingController(text: '0');
  final _resultKey = GlobalKey();
  final _inputFocus = FocusNode();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  String? _fieldF;
  String? _fieldG;
  double _fieldA = 0;
  double _fieldB = 1;
  String? _fieldPoint;
  String _fieldX = 'x';

  @override
  void initState() {
    super.initState();
    _applyDefaults();
    // An entry opened from the library or the scanner carries its own
    // function; the theorem's built-in example must not overwrite it.
    final initial = widget.initial?.trim() ?? '';
    if (initial.isNotEmpty) _f.text = initial;
  }

  @override
  void didUpdateWidget(covariant TheoremsPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.mode != widget.mode) {
      _applyDefaults();
      _result = null;
      _error = null;
    }
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      _result = null;
      _error = null;
    }
  }

  void _applyDefaults() {
    switch (widget.mode) {
      case TheoremMode.mvt:
        _f.text = 'x^2';
        _a.text = '0';
        _b.text = '2';
      case TheoremMode.rolle:
        _f.text = 'x^2 - 4*x + 3';
        _a.text = '1';
        _b.text = '3';
      case TheoremMode.cauchy:
        _f.text = 'x^2';
        _g.text = 'x^3';
        _a.text = '0';
        _b.text = '1';
      case TheoremMode.lhopital:
        _f.text = 'sin(x)';
        _g.text = 'x';
        _point.text = '0';
      case TheoremMode.catalogue:
        break;
    }
  }

  @override
  void dispose() {
    _f.dispose();
    _g.dispose();
    _xv.dispose();
    _a.dispose();
    _b.dispose();
    _point.dispose();
    _inputFocus.dispose();
    super.dispose();
  }

  String get _theoremId => switch (widget.mode) {
    TheoremMode.mvt => 'mvt',
    TheoremMode.rolle => 'rolle',
    TheoremMode.cauchy => 'cauchy',
    TheoremMode.lhopital => 'lhopital',
    TheoremMode.catalogue => 'mvt',
  };

  TheoremEntry get _entry =>
      theoremCatalog.firstWhere((t) => t.id == _theoremId);

  double _bound(TextEditingController c, double fallback) =>
      double.tryParse(c.text.trim().replaceAll('−', '-')) ?? fallback;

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
    final f = _f.text.trim();
    if (f.isEmpty) {
      setState(() => _error = l.t(I18nKeys.ui_enter_a_function));
      return;
    }
    final xVar = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    final a = _bound(_a, 0);
    final b = _bound(_b, 1);
    if (widget.mode != TheoremMode.lhopital &&
        (!a.isFinite || !b.isFinite)) {
      setState(() => _error = l.t(I18nKeys.error_bad_bounds));
      return;
    }
    if (widget.mode == TheoremMode.cauchy && a >= b) {
      setState(() => _error = l.t(I18nKeys.error_bad_interval));
      return;
    }
    if (widget.mode == TheoremMode.lhopital) {
      final rawPoint = _point.text.trim().replaceAll('−', '-');
      final parsedPoint = double.tryParse(rawPoint);
      if (parsedPoint != null && !parsedPoint.isFinite) {
        setState(() => _error = l.t(I18nKeys.error_invalid_number));
        return;
      }
    }
    setState(() {
      _busy = true;
      _error = null;
      _fieldF = f;
      _fieldG = _g.text.trim().isEmpty ? null : _g.text.trim();
      _fieldA = a;
      _fieldB = b;
      _fieldPoint = _point.text.trim();
      _fieldX = xVar;
    });
    try {
      final lang = l.isFa ? 'fa' : 'en';
      final SolveResult r;
      switch (widget.mode) {
        case TheoremMode.cauchy:
          final g = _g.text.trim();
          if (g.isEmpty) {
            setState(() {
              _busy = false;
              _error = l.t(I18nKeys.ui_cauchy_needs_a_second_function_g);
            });
            return;
          }
          r = await engine.cauchyAsync(f, g, x: xVar, a: a, b: b, lang: lang);
        case TheoremMode.lhopital:
          final g = _g.text.trim();
          if (g.isEmpty) {
            setState(() {
              _busy = false;
              _error = l.t(I18nKeys.ui_l_h_pital_needs_a_denominator_g);
            });
            return;
          }
          r = await engine.lhopitalAsync(
            f,
            g,
            x: xVar,
            point: _point.text.trim(),
            lang: lang,
          );
        case TheoremMode.mvt:
        case TheoremMode.rolle:
          if (!(a < b)) {
            setState(() {
              _busy = false;
              _error = l.t(I18nKeys.ui_the_interval_must_satisfy_a_b);
            });
            return;
          }
          r = await engine.meanValueAsync(f, x: xVar, a: a, b: b, lang: lang);
        case TheoremMode.catalogue:
          return;
      }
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
    if (widget.mode == TheoremMode.catalogue) return _catalogue();
    return _interactive();
  }

  // ------------------------------------------------------------- interactive
  Widget _interactive() {
    final l = widget.l10n;
    final entry = _entry;
    final result = _result;
    final isLhopital = widget.mode == TheoremMode.lhopital;
    final input = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                icon: isLhopital
                    ? Icons.compare_arrows_rounded
                    : Icons.rule_rounded,
                title: entry.title(l),
                subtitle: l.t(
                  I18nKeys.ui_state_the_theorem_verify_its_hypotheses_then_fin,
                ),
              ),
              const SizedBox(height: 18),
              _statementBlock(entry),
              const SizedBox(height: 16),
              _hypothesesBlock(entry),
              const SizedBox(height: 20),
              if (!isLhopital)
                ExpressionField(
                  controller: _f,
                  focusNode: _inputFocus,
                  hint: l.t(I18nKeys.ui_e_g_x_2),
                  onSubmitted: _run,
                )
              else
                Row(
                  children: [
                    Expanded(
                      child: ExpressionField(
                        controller: _f,
                        focusNode: _inputFocus,
                        hint: l.t(I18nKeys.ui_numerator_f),
                        onSubmitted: _run,
                      ),
                    ),
                    const SizedBox(width: 10),
                    Expanded(
                      child: ExpressionField(
                        controller: _g,
                        hint: l.t(I18nKeys.ui_denominator_g),
                        onSubmitted: _run,
                      ),
                    ),
                  ],
                ),
              const SizedBox(height: 12),
              ResponsiveFieldRow(
                children: [
                  LabelledField(
                    controller: _xv,
                    label: l.t(I18nKeys.ui_variable),
                  ),
                  if (isLhopital)
                    LabelledField(
                      controller: _point,
                      label: l.isRtl ? 'x ←' : 'x →',
                    )
                  else ...[
                    LabelledField(
                      controller: _a,
                      label: l.t(I18nKeys.ui_from_a),
                    ),
                    LabelledField(
                      controller: _b,
                      label: l.t(I18nKeys.ui_to_b),
                    ),
                  ],
                ],
              ),
              if (widget.mode == TheoremMode.cauchy) ...[
                const SizedBox(height: 12),
                ExpressionField(
                  controller: _g,
                  hint: l.t(I18nKeys.ui_second_function_g),
                  onSubmitted: _run,
                ),
              ],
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
                    : const Icon(Icons.verified_outlined, size: 19),
                label: Text(
                  _busy ? l.t(I18nKeys.ui_checking) : l.t(I18nKeys.ui_check_the_theorem),
                ),
              ),
              if (widget.mode == TheoremMode.mvt &&
                  widget.onOpenCauchy != null) ...[
                const SizedBox(height: 6),
                Align(
                  alignment: l.isRtl
                      ? Alignment.centerRight
                      : Alignment.centerLeft,
                  child: TextButton.icon(
                    onPressed: widget.onOpenCauchy,
                    icon: const Icon(Icons.swap_horiz_rounded, size: 18),
                    label: Text(l.t(I18nKeys.ui_cauchy_s_theorem)),
                  ),
                ),
              ],
            ],
          ),
        ),
      ],
    );
    final plot = result == null || !result.ok || _fieldF == null
        ? null
        : _plot(result);
    final resultPane = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (result == null && _error == null)
          EmptyState(
            icon: Icons.rule_rounded,
            title: l.t(I18nKeys.ui_answer_appears_here),
            message: l.t(I18nKeys.ui_type_a_problem_and_solve),
          ),
        if (_error != null) ...[
          const SizedBox(height: 16),
          ErrorCard(message: _error!),
        ],
        if (result != null) ...[
          const SizedBox(height: 16),
          _verificationCard(result),
        ],
        if (result != null) ...[
          const SizedBox(height: 18),
          Container(
            key: _resultKey,
            child: ResultView(result: result, l10n: l, visual: plot),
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

  Widget _statementBlock(TheoremEntry entry) {
    final c = context.colors;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.fromLTRB(16, 14, 16, 14),
      decoration: BoxDecoration(
        color: c.accentAltSoft,
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: c.accentAlt.withValues(alpha: 0.25)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          MathText(
            entry.statement(widget.l10n),
            style: Theme.of(context).textTheme.bodyMedium
                ?.copyWith(height: 1.85),
          ),
          const SizedBox(height: 12),
          MathBlock(
            math: ExView(
              plain: entry.latex,
              pretty: entry.latex,
              latex: entry.latex,
            ),
            size: OdeType.titleLarge,
          ),
        ],
      ),
    );
  }

  Widget _hypothesesBlock(TheoremEntry entry) {
    final c = context.colors;
    final items = entry.hypotheses(widget.l10n);
    if (items.isEmpty) return const SizedBox.shrink();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Text(
          widget.l10n.t(I18nKeys.ui_hypotheses_to_check),
          style: Theme.of(context).textTheme.bodySmall,
        ),
        const SizedBox(height: 8),
        for (final item in items)
          Padding(
            padding: const EdgeInsets.only(bottom: 6),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(
                  Icons.circle,
                  size: 6,
                  color: c.accent.withValues(alpha: 0.7),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    item,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
              ],
            ),
          ),
      ],
    );
  }

  Widget _verificationCard(SolveResult r) {
    final l = widget.l10n;
    final c = context.colors;
    final checks = r.checks;
    final points = r.points;
    final isLhopital = widget.mode == TheoremMode.lhopital;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(
            l.t(I18nKeys.ui_theorem_check),
            icon: Icons.fact_check_outlined,
          ),
          const SizedBox(height: 14),
          for (final check in checks) HypothesisRow(check: check, l10n: l),
          if (!isLhopital && r.rolleApplies && widget.mode != TheoremMode.rolle)
            Padding(
              padding: const EdgeInsets.only(bottom: 10),
              child: Row(
                children: [
                  Icon(Icons.info_outline_rounded, size: 18, color: c.info),
                  const SizedBox(width: 9),
                  Expanded(
                    child: MathText(
                      l.t(I18nKeys.ui_since_f_a_f_b_rolle_s_theorem_applies_here_as_a),
                      style: Theme.of(context).textTheme.bodySmall,
                    ),
                  ),
                ],
              ),
            ),
          if (!isLhopital) ...[
            const SizedBox(height: 6),
            _valueRow(
              l.t(I18nKeys.ui_secant_slope),
              r.slope ?? const ExView(plain: '?', pretty: '?', latex: '?'),
            ),
          ],
          if (!isLhopital && points.isNotEmpty) ...[
            const SizedBox(height: 6),
            _valueRow(
              l.t(I18nKeys.ui_promised_point_c),
              ExView(
                plain: points.map((p) => 'c = ${p.plain}').join(', '),
                pretty: points.map((p) => 'c = ${p.pretty}').join(', '),
                latex: points
                    .asMap()
                    .entries
                    .map(
                      (e) => points.length == 1
                          ? 'c = ${e.value.latex}'
                          : 'c_{${e.key + 1}} = ${e.value.latex}',
                    )
                    .join(r',\quad '),
              ),
            ),
          ],
          if (isLhopital && r.solution != null) ...[
            const SizedBox(height: 6),
            _valueRow(l.t(I18nKeys.ui_limit), r.solution!),
          ],
          if (isLhopital && r.limitInfinite) ...[
            const SizedBox(height: 6),
            _valueRow(
              l.t(I18nKeys.ui_limit),
              ExView(
                plain: r.limitSign < 0 ? '-∞' : '∞',
                pretty: r.limitSign < 0 ? '−∞' : '∞',
                latex: r.limitSign < 0 ? r'-\infty' : r'\infty',
              ),
            ),
          ],
          if (isLhopital && !r.limitExists && !r.limitInfinite) ...[
            const SizedBox(height: 6),
            _textValueRow(l.t(I18nKeys.ui_limit), l.t(I18nKeys.ui_does_not_exist)),
          ],
          if (points.isEmpty && !isLhopital && r.warnings.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final w in r.warnings)
              Padding(
                padding: const EdgeInsets.only(bottom: 6),
                child: MathText(
                  l.t(w),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.warning),
                ),
              ),
          ],
        ],
      ),
    );
  }

  Widget _valueRow(String label, ExView math) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 7),
      child: Row(
        children: [
          SizedBox(
            width: 150,
            child: Text(label, style: Theme.of(context).textTheme.bodySmall),
          ),
          Expanded(
            child: MathInline(math: math, size: OdeType.title),
          ),
        ],
      ),
    );
  }

  Widget _textValueRow(String label, String value) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.only(bottom: 7),
      child: Row(
        children: [
          SizedBox(
            width: 150,
            child: Text(label, style: Theme.of(context).textTheme.bodySmall),
          ),
          Expanded(
            child: Text(
              value,
              textAlign: TextAlign.start,
              style: TextStyle(
                fontFamily: 'DejaVu Sans Mono',
                fontFamilyFallback: const ['monospace', 'Vazirmatn'],
                fontSize: OdeType.body,
                color: c.text,
              ),
            ),
          ),
        ],
      ),
    );
  }

  Widget _plot(SolveResult r) {
    final l = widget.l10n;
    final c = context.colors;
    final f = _fieldF!;
    final xVar = _fieldX;

    if (widget.mode == TheoremMode.lhopital) {
      final parsedPoint = double.tryParse(
        (_fieldPoint ?? '0').replaceAll('−', '-'),
      );
      final point = parsedPoint != null && parsedPoint.isFinite
          ? parsedPoint
          : null;
      final window = point == null ? (-3.0, 3.0) : (point - 3, point + 3);
      return MultiCurvePlot(
        engine: widget.engine,
        l10n: l,
        xmin: window.$1,
        xmax: window.$2,
        variable: xVar,
        height: 320,
        title: l.t(I18nKeys.ui_numerator_and_denominator_near_the_point),
        curves: [
          PlotCurveSpec(expression: f, color: c.accent, label: 'f($xVar)'),
          PlotCurveSpec(
            expression: _fieldG ?? 'x',
            color: c.creative,
            label: 'g($xVar)',
            dashed: true,
          ),
        ],
        guides: [?point],
        caption: l.t(I18nKeys.ui_the_dashed_guide_is_the_point_being_approached_w),
      );
    }

    final a = _fieldA;
    final b = _fieldB;
    final fa = exToDouble(r.valueA);
    final fb = exToDouble(r.valueB);
    final secant = exToDouble(r.slope);
    final window = plotWindowAround([a, b], fallback: 4);

    final series = <PlotSeries>[];
    if (secant != null && fa != null) {
      series.add(
        sampleLine(
          slope: secant,
          intercept: fa - secant * a,
          xmin: window.$1,
          xmax: window.$2,
          color: c.warning,
          label: l.t(I18nKeys.ui_secant),
          dashed: true,
        ),
      );
    }

    final markers = <PlotMarker>[
      if (fa != null)
        PlotMarker(x: a, y: fa, color: c.muted, kind: PlotMarkerKind.point),
      if (fb != null)
        PlotMarker(x: b, y: fb, color: c.muted, kind: PlotMarkerKind.point),
    ];
    final curves = <PlotCurveSpec>[
      PlotCurveSpec(expression: f, color: c.accent, label: 'f($xVar)'),
    ];

    if (widget.mode == TheoremMode.cauchy) {
      curves.add(
        PlotCurveSpec(
          expression: _fieldG ?? 'x',
          color: c.creative,
          label: 'g($xVar)',
          dashed: true,
        ),
      );
    }

    // A tangent at each promised point makes the conclusion visible: the whole
    // claim is that this tangent is parallel to the secant.
    final tangents = <PlotSeries>[];
    for (var i = 0; i < r.points.length; i++) {
      final cv = exToDouble(r.points[i]);
      final fv = i < r.pointValues.length ? exToDouble(r.pointValues[i]) : null;
      if (cv == null) continue;
      if (fv != null) {
        markers.add(
          PlotMarker(
            x: cv,
            y: fv,
            color: c.success,
            kind: PlotMarkerKind.point,
          ),
        );
      }
      if (fv != null && secant != null) {
        tangents.add(
          sampleLine(
            slope: secant,
            intercept: fv - secant * cv,
            xmin: window.$1,
            xmax: window.$2,
            color: c.success,
            label: l.t(I18nKeys.ui_tangent_at_c),
          ),
        );
      }
    }

    return MultiCurvePlot(
      engine: widget.engine,
      l10n: l,
      xmin: window.$1,
      xmax: window.$2,
      variable: xVar,
      height: 330,
      title: l.t(I18nKeys.ui_curve_secant_and_the_promised_point),
      curves: curves,
      extraSeries: [...series, ...tangents],
      markers: markers,
      guides: [a, b],
      caption: l.t(I18nKeys.ui_the_dashed_line_joins_the_two_endpoints_the_poin),
    );
  }

  // --------------------------------------------------------------- catalogue
  Widget _catalogue() {
    final l = widget.l10n;
    final c = context.colors;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                icon: Icons.menu_book_rounded,
                title: l.t(I18nKeys.ui_theorems_of_the_derivative),
                subtitle: l.t(
                  I18nKeys.ui_every_theorem_stated_in_full_hypotheses_conclusi,
                ),
              ),
              const SizedBox(height: 14),
              MathText(
                l.t(I18nKeys.ui_these_are_the_results_the_rest_of_the_calculus_r),
                style: Theme.of(context).textTheme.bodySmall
                    ?.copyWith(height: 1.8),
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        for (var i = 0; i < theoremCatalog.length; i++) ...[
          if (i > 0) const SizedBox(height: 12),
          _catalogueCard(theoremCatalog[i], i + 1),
        ],
        const SizedBox(height: 16),
        SoftCard(
          color: c.accentAltSoft,
          borderColor: c.accentAlt.withValues(alpha: 0.25),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  Icon(
                    Icons.lightbulb_outline_rounded,
                    size: 19,
                    color: c.accentAlt,
                  ),
                  const SizedBox(width: 9),
                  Expanded(
                    child: Text(
                      l.t(I18nKeys.ui_the_mistakes_that_cost_marks),
                      style: Theme.of(context).textTheme.titleMedium,
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              for (final pitfall in _commonPitfalls(l))
                Padding(
                  padding: const EdgeInsets.only(bottom: 7),
                  child: Row(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Icon(Icons.remove_rounded, size: 14, color: c.warning),
                      const SizedBox(width: 8),
                      Expanded(
                        child: MathText(
                          pitfall,
                          style: Theme.of(context).textTheme.bodySmall,
                        ),
                      ),
                    ],
                  ),
                ),
            ],
          ),
        ),
      ],
    );
  }

  List<String> _commonPitfalls(L10n l) => [
    l.t(I18nKeys.ui_rolle_and_the_mvt_need_continuity_on_the_closed),
    l.t(I18nKeys.ui_f_c_0_never_proves_an_extremum_on_its_own_the_si),
    l.t(I18nKeys.ui_l_h_pital_requires_a_genuinely_indeterminate_for),
    l.t(I18nKeys.ui_cauchy_needs_g_x_0_on_the_open_interval_which_is),
    l.t(I18nKeys.ui_the_promised_point_c_is_guaranteed_to_exist_not),
  ];

  Widget _catalogueCard(TheoremEntry entry, int index) {
    final l = widget.l10n;
    final c = context.colors;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 26,
                height: 26,
                alignment: Alignment.center,
                decoration: BoxDecoration(
                  color: c.accentSoft,
                  shape: BoxShape.circle,
                  border: Border.all(color: c.accent.withValues(alpha: 0.35)),
                ),
                child: Text(
                  '$index',
                  style: TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: OdeType.caption,
                    fontWeight: FontWeight.w700,
                    color: c.accent,
                  ),
                ),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Text(
                  entry.title(l),
                  style: Theme.of(context).textTheme.titleMedium
                      ?.copyWith(fontSize: OdeType.title),
                ),
              ),
            ],
          ),
          const SizedBox(height: 10),
          MathText(
            entry.statement(l),
            style: Theme.of(context).textTheme.bodyMedium
                ?.copyWith(height: 1.85),
          ),
          const SizedBox(height: 12),
          MathBlock(
            math: ExView(
              plain: entry.latex,
              pretty: entry.latex,
              latex: entry.latex,
            ),
            size: OdeType.title,
          ),
          const SizedBox(height: 12),
          MathText(
            entry.why(l),
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(height: 1.75),
          ),
          if (entry.hypotheses(l).isNotEmpty) ...[
            const SizedBox(height: 12),
            Text(
              l.t(I18nKeys.ui_hypotheses),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(fontWeight: FontWeight.w700, color: c.text),
            ),
            const SizedBox(height: 6),
            for (final h in entry.hypotheses(l))
              Padding(
                padding: const EdgeInsets.only(bottom: 4),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Icon(Icons.circle, size: 5, color: c.accent),
                    const SizedBox(width: 8),
                    Expanded(
                      child: MathText(
                        h,
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ),
                  ],
                ),
              ),
          ],
          if (entry.pitfalls(l).isNotEmpty) ...[
            const SizedBox(height: 10),
            for (final p in entry.pitfalls(l))
              Padding(
                padding: const EdgeInsets.only(bottom: 5),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Icon(
                      Icons.error_outline_rounded,
                      size: 14,
                      color: c.warning,
                    ),
                    const SizedBox(width: 8),
                    Expanded(
                      child: MathText(
                        p,
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ),
                  ],
                ),
              ),
          ],
        ],
      ),
    );
  }
}
