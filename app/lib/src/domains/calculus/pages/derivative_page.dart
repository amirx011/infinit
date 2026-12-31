import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/charts/charts.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/ux/math_editor_field.dart';
import '../../../shared/ux/two_pane.dart';
import '../../../shared/widgets/calc_widgets.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Derivative workspace: orders 1–3 are revealed progressively, with a picker
/// for orders 4–10. Equations such as `x^2+y^2=4` are differentiated implicitly.
class DerivativePage extends StatefulWidget {
  const DerivativePage({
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
  State<DerivativePage> createState() => _DerivativePageState();
}

class _DerivativePageState extends State<DerivativePage> {
  late final _input = TextEditingController(
    text: widget.initial ?? 'x^3*sin(x)',
  );
  final _xv = TextEditingController(text: 'x');
  final _inputFocus = FocusNode();
  final _firstKey = GlobalKey();
  final _secondKey = GlobalKey();
  final _thirdKey = GlobalKey();
  final _higherKey = GlobalKey();
  SolveResult? _first;
  SolveResult? _second;
  SolveResult? _third;
  SolveResult? _higher;
  int _higherOrder = 4;
  String? _error;
  String? _solvedInput;
  bool _busy = false;

  static const _examples = <String>[
    'x^3*sin(x)',
    'e^x*cos(x)',
    'ln(x)/x',
    'x*sin(x)',
    'tan(x)',
    'x^2+y^2=4',
  ];

  @override
  void didUpdateWidget(covariant DerivativePage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      _first = null;
      _second = null;
      _third = null;
      _higher = null;
      _error = null;
    }
  }

  @override
  void dispose() {
    _input.dispose();
    _xv.dispose();
    _inputFocus.dispose();
    super.dispose();
  }

  GlobalKey _keyFor(int order) => order == 1
      ? _firstKey
      : order == 2
      ? _secondKey
      : order == 3
      ? _thirdKey
      : _higherKey;

  Future<void> _compute(int order) async {
    if (_busy) return;
    final engine = widget.engine;
    final l = widget.l10n;
    final text = _input.text.trim();
    final xVar = _xv.text.trim().isEmpty ? 'x' : _xv.text.trim();
    final inputKey = '$text\n$xVar';
    // A new computation invalidates the requested order and the higher orders
    // below it; changing the expression or variable invalidates every order so
    // no stale answer can survive a failed run.
    final sameInput = _solvedInput == inputKey && text.isNotEmpty;
    setState(() {
      if (!sameInput) {
        _first = null;
        _second = null;
        _third = null;
        _higher = null;
        _solvedInput = null;
      } else if (order == 1) {
        _first = null;
        _second = null;
        _third = null;
        _higher = null;
      } else if (order == 2) {
        _second = null;
        _third = null;
        _higher = null;
      } else if (order == 3) {
        _third = null;
        _higher = null;
      } else {
        _higher = null;
      }
    });
    if (engine == null) {
      setState(
        () => _error =
            widget.engineError ??
            l.t(I18nKeys.ui_the_computation_engine_is_unavailable),
      );
      return;
    }
    if (text.isEmpty) {
      setState(() => _error = l.t(I18nKeys.ui_enter_an_expression));
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
      _solvedInput = inputKey;
    });
    try {
      final r = await engine.derivativeAsync(
        text,
        x: xVar,
        order: order,
        lang: l.isFa ? 'fa' : 'en',
      );
      if (!mounted) return;
      setState(() {
        if (order == 1) {
          _first = r;
        } else if (order == 2) {
          _second = r;
        } else if (order == 3) {
          _third = r;
        } else {
          _higher = r;
          _higherOrder = order;
        }
        _busy = false;
      });
      revealWidget(_keyFor(order));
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
                icon: Icons.drive_file_rename_outline_rounded,
                title: l.t(I18nKeys.ui_derivatives),
                subtitle: l.t(
                  I18nKeys.ui_derivatives_of_order_1_10_explicit_ast_walk_chai,
                ),
              ),
              const SizedBox(height: 18),
              MathEditorField(
                plainController: _input,
                focusNode: _inputFocus,
                l10n: l,
                engine: widget.engine,
                hint: l.t(I18nKeys.ui_e_g_x_3_sin_x_or_x_2_y_2_4),
                compact: true,
                initialMode2D: false,
                onSubmitted: () => _compute(1),
              ),
              const SizedBox(height: 12),
              ResponsiveFieldRow(
                children: [
                  TextField(
                    controller: _xv,
                    textDirection: TextDirection.ltr,
                    textAlign: TextAlign.left,
                    style: const TextStyle(
                      fontFamily: 'monospace',
                      fontSize: OdeType.body,
                    ),
                    decoration: InputDecoration(
                      labelText: l.t(I18nKeys.ui_variable),
                      isDense: true,
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 14),
              ExampleList(
                label: l.t(I18nKeys.ui_examples),
                entries: [
                  for (final ex in _examples)
                    ExampleEntry(ex, () {
                      if (_busy) return;
                      _input.text = ex;
                      _compute(1);
                    }),
                ],
              ),
              const SizedBox(height: 16),
              FilledButton.icon(
                onPressed: _busy ? null : () => _compute(1),
                icon: _busy
                    ? SizedBox(
                        width: 17,
                        height: 17,
                        child: CircularProgressIndicator(
                          strokeWidth: 2,
                          color: Theme.of(context).colorScheme.onPrimary,
                        ),
                      )
                    : const Icon(
                        Icons.drive_file_rename_outline_rounded,
                        size: 19,
                      ),
                label: Text(
                  _busy
                      ? l.t(I18nKeys.ui_differentiating)
                      : l.t(I18nKeys.ui_compute_first_derivative),
                ),
              ),
            ],
          ),
        ),
      ],
    );
    final plot =
        showGraphs &&
            _first != null &&
            _first!.ok &&
            !_first!.implicit &&
            _first!.normalized != null &&
            _first!.solution != null
        ? MultiCurvePlot(
            engine: widget.engine,
            l10n: l,
            variable: _first!.variable.isEmpty ? 'x' : _first!.variable,
            curves: [
              PlotCurveSpec(
                expression: _first!.normalized!.plain,
                color: c.accent,
                label: 'f(x)',
              ),
              PlotCurveSpec(
                expression: _first!.solution!.plain,
                color: c.accentAlt,
                label: 'f′(x)',
              ),
            ],
            xmin: -8,
            xmax: 8,
            title: l.t(I18nKeys.ui_function_and_derivative),
            caption: l.t(I18nKeys.ui_the_derivative_is_the_slope_of_the_original_curv),
          )
        : null;
    final result = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (_first == null && _error == null)
          EmptyState(
            icon: Icons.drive_file_rename_outline_rounded,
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
        if (_first != null) ...[
          const SizedBox(height: 18),
          Container(
            key: _firstKey,
            child: ResultView(result: _first!, l10n: l, visual: plot),
          ),
          const SizedBox(height: 14),
          Align(
            alignment: AlignmentDirectional.centerStart,
            child: OutlinedButton.icon(
              onPressed: _busy ? null : () => _compute(2),
              icon: const Icon(Icons.exposure_plus_2_rounded, size: 18),
              label: Text(l.t(I18nKeys.ui_compute_second_derivative)),
            ),
          ),
        ],
        if (_second != null) ...[
          const SizedBox(height: 18),
          SectionLabel(
            l.t(I18nKeys.ui_second_derivative),
            icon: Icons.exposure_plus_2_rounded,
          ),
          const SizedBox(height: 10),
          Container(
            key: _secondKey,
            child: ResultView(result: _second!, l10n: l),
          ),
          const SizedBox(height: 14),
          Align(
            alignment: AlignmentDirectional.centerStart,
            child: OutlinedButton.icon(
              onPressed: _busy ? null : () => _compute(3),
              icon: const Icon(Icons.looks_3_rounded, size: 18),
              label: Text(l.t(I18nKeys.ui_compute_third_derivative)),
            ),
          ),
        ],
        if (_third != null) ...[
          const SizedBox(height: 18),
          SectionLabel(l.t(I18nKeys.ui_third_derivative), icon: Icons.looks_3_rounded),
          const SizedBox(height: 10),
          Container(
            key: _thirdKey,
            child: ResultView(result: _third!, l10n: l),
          ),
        ],
        if (_third != null && _higher == null) ...[
          const SizedBox(height: 14),
          Align(
            alignment: AlignmentDirectional.centerStart,
            child: Text(
              l.t(I18nKeys.ui_higher_order_4_10),
              style: Theme.of(context).textTheme.bodySmall,
            ),
          ),
          const SizedBox(height: 8),
          Wrap(
            spacing: 7,
            runSpacing: 7,
            children: [
              for (var order = 4; order <= 10; order++)
                OutlinedButton(
                  onPressed: _busy ? null : () => _compute(order),
                  child: Text('$order'),
                ),
            ],
          ),
        ],
        if (_higher != null) ...[
          const SizedBox(height: 18),
          SectionLabel(
            l.t(I18nKeys.ui_derivative_order_label, {'order': _higherOrder}),
            icon: Icons.functions_rounded,
          ),
          const SizedBox(height: 10),
          Container(
            key: _higherKey,
            child: ResultView(result: _higher!, l10n: l),
          ),
          const SizedBox(height: 14),
          Wrap(
            spacing: 7,
            runSpacing: 7,
            children: [
              for (var order = 4; order <= 10; order++)
                OutlinedButton(
                  onPressed: _busy || order == _higherOrder
                      ? null
                      : () => _compute(order),
                  child: Text('$order'),
                ),
            ],
          ),
        ],
      ],
    );
    return TwoPaneWorkbench(
      onSolve: () => _compute(1),
      onFocusInput: () => _inputFocus.requestFocus(),
      input: input,
      result: result,
      plot: plot,
    );
  }
}
