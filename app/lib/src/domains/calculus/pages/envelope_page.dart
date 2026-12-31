import 'package:flutter/material.dart';

import '../../../shared/charts/charts.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/ux/two_pane.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

enum _TrajectoryMode { envelope, orthogonal, oblique }

class EnvelopePage extends StatefulWidget {
  const EnvelopePage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
    this.orthogonalOnly = false,
    this.obliqueOnly = false,
  });

  final NativeEngine? engine;
  final String? engineError;

  /// Prefilled family from the scanner or a home card.
  final String? initial;
  final L10n l10n;

  /// Dedicated orthogonal-trajectory entry: the family still has a parameter,
  /// but the page only asks for the perpendicular family and hides the envelope
  /// switch so the two workflows do not blur together.
  final bool orthogonalOnly;

  /// Dedicated oblique-trajectory entry: the crossing angle is a first-class
  /// input and the envelope switch is hidden.
  final bool obliqueOnly;

  @override
  State<EnvelopePage> createState() => _EnvelopePageState();
}

class _EnvelopePageState extends State<EnvelopePage> {
  late final _input = TextEditingController(
    text: widget.initial ?? 'y = c*x + c^2',
  );
  final _cv = TextEditingController(text: 'c');
  final _xv = TextEditingController(text: 'x');
  final _yv = TextEditingController(text: 'y');
  final _angle = TextEditingController(text: '45');
  final _inputFocus = FocusNode();
  final _resultKey = GlobalKey();
  bool _orthogonal = false;
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  int _runToken = 0;

  /// Inputs of the last run, frozen for the plots.
  _TrajectoryMode _solvedMode = _TrajectoryMode.orthogonal;
  String _solvedC = 'c';
  String _solvedX = 'x';
  String _solvedY = 'y';

  static const _envelopeExamples = <String>[
    'y = c*x + c^2',
    'y = c*x - c^2',
    'x^2 + y^2 = c^2',
    'y = c/x',
    '(y - c)^2 = x',
  ];

  static const _orthogonalExamples = <String>[
    'x^2 + y^2 = c^2',
    'y = c*x',
    'y = c/x',
    'x = c',
    'y = c',
  ];

  static const _obliqueExamples = <String>[
    'y = c*x',
    'x^2 + y^2 = c^2',
    'y = c/x',
    'y = c',
    'x = c',
  ];

  _TrajectoryMode get _mode {
    if (widget.obliqueOnly) return _TrajectoryMode.oblique;
    if (widget.orthogonalOnly) return _TrajectoryMode.orthogonal;
    return _orthogonal ? _TrajectoryMode.orthogonal : _TrajectoryMode.envelope;
  }

  List<String> get _examples {
    switch (_mode) {
      case _TrajectoryMode.oblique:
        return _obliqueExamples;
      case _TrajectoryMode.orthogonal:
        return _orthogonalExamples;
      case _TrajectoryMode.envelope:
        return _envelopeExamples;
    }
  }

  @override
  void initState() {
    super.initState();
    _orthogonal = widget.orthogonalOnly;
    // Only seed a mode example when the caller did not supply its own family.
    final initial = widget.initial?.trim() ?? '';
    if (initial.isEmpty) {
      if (widget.orthogonalOnly) _input.text = 'x^2 + y^2 = c^2';
      if (widget.obliqueOnly) _input.text = 'y = c*x';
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
    _input.dispose();
    _cv.dispose();
    _xv.dispose();
    _yv.dispose();
    _angle.dispose();
    _inputFocus.dispose();
    super.dispose();
  }

  double? _angleValue() {
    final raw = _angle.text.trim().replaceAll('°', '').replaceAll('−', '-');
    final value = double.tryParse(raw);
    if (value == null || !value.isFinite || value <= 0 || value > 90) {
      return null;
    }
    return value;
  }

  Future<void> _solve() async {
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
      setState(() => _error = l.t(I18nKeys.ui_enter_a_family_of_curves));
      return;
    }
    final mode = _mode;
    final angle = _angleValue();
    if (mode == _TrajectoryMode.oblique && angle == null) {
      setState(
        () =>
            _error = l.t(I18nKeys.ui_the_crossing_angle_must_be_a_number_between_0_an),
      );
      return;
    }
    final c = _cv.text.trim().isEmpty ? 'c' : _cv.text.trim();
    final x = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    final y = _yv.text.trim().isEmpty ? 'y' : _yv.text.trim();
    final token = ++_runToken;
    setState(() {
      _busy = true;
      _error = null;
      _solvedMode = mode;
      _solvedC = c;
      _solvedX = x;
      _solvedY = y;
    });
    try {
      final lang = l.isFa ? 'fa' : 'en';
      final r = mode == _TrajectoryMode.oblique
          ? await engine.obliqueAsync(
              text,
              c: c,
              angle: angle!,
              x: x,
              y: y,
              lang: lang,
            )
          : await engine.envelopeAsync(
              text,
              c: c,
              orthogonal: mode == _TrajectoryMode.orthogonal,
              x: x,
              y: y,
              lang: lang,
            );
      if (!mounted || token != _runToken || _mode != mode) return;
      setState(() {
        _result = r;
        _busy = false;
      });
      revealWidget(_resultKey);
    } on EngineCancelled {
      if (mounted && token == _runToken) setState(() => _busy = false);
    } catch (e) {
      if (!mounted || token != _runToken || _mode != mode) return;
      setState(() {
        _error = engineFailureMessage(e, l);
        _busy = false;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final mode = _mode;
    final oblique = mode == _TrajectoryMode.oblique;
    final orthogonal = mode == _TrajectoryMode.orthogonal;
    final input = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                tone: c.creative,
                icon: oblique
                    ? Icons.straighten_rounded
                    : orthogonal
                    ? Icons.swap_calls_rounded
                    : Icons.join_inner_rounded,
                title: oblique
                    ? l.t(I18nKeys.ui_oblique_trajectories)
                    : orthogonal
                    ? l.t(I18nKeys.ui_orthogonal_trajectories)
                    : l.t(I18nKeys.ui_envelope_orthogonal_trajectories),
                subtitle: oblique
                    ? l.t(I18nKeys.ui_differentiate_the_family_eliminate_its_parameter)
                    : orthogonal
                    ? l.t(
                        I18nKeys.ui_differentiate_the_family_eliminate_its_parameter_2,
                      )
                    : l.t(
                        I18nKeys.ui_eliminate_the_parameter_to_find_the_envelope_and,
                      ),
              ),
              const SizedBox(height: 18),
              TextField(
                controller: _input,
                focusNode: _inputFocus,
                textDirection: TextDirection.ltr,
                textAlign: TextAlign.left,
                style: const TextStyle(
                  fontFamily: 'DejaVu Sans Mono',
                  fontFamilyFallback: ['monospace', 'Vazirmatn'],
                  fontSize: OdeType.title,
                  height: 1.5,
                ),
                decoration: InputDecoration(
                  hintText: l.t(I18nKeys.ui_e_g_y_c_x_c_2),
                  prefixIcon: Icon(
                    Icons.timeline_rounded,
                    size: 20,
                    color: c.muted,
                  ),
                ),
                onSubmitted: (_) => _solve(),
              ),
              const SizedBox(height: 14),
              ExampleList(
                label: l.t(I18nKeys.ui_examples),
                entries: [
                  for (final ex in _examples)
                    ExampleEntry(ex, () {
                      if (_busy) return;
                      _input.text = ex;
                      _solve();
                    }),
                ],
              ),
              if (oblique) ...[
                const SizedBox(height: 14),
                Row(
                  crossAxisAlignment: CrossAxisAlignment.center,
                  children: [
                    Expanded(
                      flex: 2,
                      child: _smallField(
                        _angle,
                        l.t(I18nKeys.ui_crossing_angle_degrees),
                        '45',
                      ),
                    ),
                    const SizedBox(width: 12),
                    Expanded(
                      flex: 3,
                      child: Text(
                        l.t(
                          I18nKeys.ui_the_trajectories_meet_every_family_member_at_thi,
                        ),
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ),
                  ],
                ),
              ],
              const SizedBox(height: 10),
              if (!widget.orthogonalOnly && !widget.obliqueOnly)
                SwitchListTile(
                  value: _orthogonal,
                  onChanged: (v) {
                    _runToken++;
                    setState(() {
                      _orthogonal = v;
                      _result = null;
                      _error = null;
                      _busy = false;
                    });
                  },
                  contentPadding: EdgeInsets.zero,
                  activeThumbColor: c.accent,
                  title: Text(
                    l.t(I18nKeys.ui_orthogonal_trajectories),
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                  subtitle: Text(
                    l.t(I18nKeys.ui_curves_that_intersect_the_family_at_right_angles),
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
              Theme(
                data: Theme.of(context)
                    .copyWith(dividerColor: Colors.transparent),
                child: ExpansionTile(
                  tilePadding: EdgeInsets.zero,
                  childrenPadding: const EdgeInsets.only(top: 4, bottom: 4),
                  leading: Icon(Icons.tune_rounded, size: 20, color: c.muted),
                  title: Text(
                    l.t(I18nKeys.ui_advanced_options),
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                  children: [
                    Row(
                      children: [
                        Expanded(
                          child: _smallField(_cv, l.t(I18nKeys.ui_parameter), 'c'),
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: _smallField(_xv, l.t(I18nKeys.ui_variable_x), 'x'),
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: _smallField(_yv, l.t(I18nKeys.ui_variable_y), 'y'),
                        ),
                      ],
                    ),
                  ],
                ),
              ),
              const SizedBox(height: 10),
              FilledButton.icon(
                onPressed: _busy ? null : _solve,
                icon: _busy
                    ? SizedBox(
                        width: 17,
                        height: 17,
                        child: CircularProgressIndicator(
                          strokeWidth: 2,
                          color: Theme.of(context).colorScheme.onPrimary,
                        ),
                      )
                    : const Icon(Icons.alt_route_rounded, size: 19),
                label: Text(
                  _busy
                      ? l.t(I18nKeys.ui_analysing)
                      : oblique
                      ? l.t(I18nKeys.ui_find_oblique_trajectories)
                      : orthogonal
                      ? l.t(I18nKeys.ui_find_orthogonal_trajectories)
                      : l.t(I18nKeys.ui_analyse_family),
                ),
              ),
            ],
          ),
        ),
      ],
    );
    final plot = _fieldPlot(l, c);
    final result = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (_result == null && _error == null)
          EmptyState(
            icon: Icons.join_inner_rounded,
            title: l.t(I18nKeys.ui_answer_appears_here),
            message: l.t(I18nKeys.ui_type_a_problem_and_solve),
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
        if (_result != null) ...[
          const SizedBox(height: 18),
          Container(
            key: _resultKey,
            child: ResultView(result: _result!, l10n: l, visual: plot),
          ),
        ],
      ],
    );
    return TwoPaneWorkbench(
      onSolve: _solve,
      onFocusInput: () => _inputFocus.requestFocus(),
      input: input,
      result: result,
      plot: plot,
    );
  }

  Widget? _fieldPlot(L10n l, OdeColors c) {
    final result = _result;
    if (result == null || !result.ok) return null;
    final slope = result.trajectorySlope ?? result.orthogonalSlope;
    if (slope == null) return null;
    final oblique = _solvedMode == _TrajectoryMode.oblique;
    return FieldPlot(
      engine: widget.engine,
      // The field reader expects an equation, not a bare right-hand side, so
      // build y' = f(x, y) from the solved slope.
      expression:
          "$_solvedY' = "
          '${slope.plain}',
      l10n: l,
      xVariable: _solvedX,
      yVariable: _solvedY,
      xmin: -5,
      xmax: 5,
      ymin: -5,
      ymax: 5,
      title: oblique
          ? l.t(I18nKeys.ui_oblique_trajectories_direction_field)
          : l.t(I18nKeys.ui_orthogonal_trajectories_direction_field),
      caption: oblique
          ? l.t(I18nKeys.ui_the_arrows_are_the_slope_m_t_m_tan_1_m_tan_after)
          : l.t(I18nKeys.ui_the_arrows_are_the_slope_y_1_f_x_y_after_elimina),
      extraCurves: _familyOverlay(c),
    );
  }

  /// Overlays a few members of the original family on the trajectory field.
  /// The native sampler substitutes c, so each branch keeps its own constant.
  List<PlotCurveSpec> _familyOverlay(OdeColors c) {
    final result = _result;
    if (result == null || !result.ok || result.familyBranches.isEmpty) {
      return const [];
    }
    final param = _solvedC;
    const values = <double>[-2, -1, 1, 2];
    final palette = <Color>[c.info, c.success, c.warning, c.accentAlt];
    final curves = <PlotCurveSpec>[];
    for (final branch in result.familyBranches) {
      for (var i = 0; i < values.length; i++) {
        curves.add(
          PlotCurveSpec(
            expression: branch.plain,
            constants: {param: values[i]},
            color: palette[i % palette.length].withValues(alpha: 0.55),
            label: '$param = ${values[i].toStringAsFixed(0)}',
            dashed: true,
            width: 1.5,
          ),
        );
      }
    }
    return curves;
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
      style: const TextStyle(fontFamily: 'monospace', fontSize: OdeType.body),
      decoration: InputDecoration(
        labelText: label,
        hintText: hint,
        isDense: true,
      ),
    );
  }
}
