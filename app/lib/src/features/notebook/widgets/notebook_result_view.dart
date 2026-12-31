import 'package:flutter/foundation.dart' show listEquals;
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../../shared/charts/charts.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/i18n/sentence.dart';
import '../../../shared/models/models.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../controller/notebook_controller.dart';
import '../model/kernel_result.dart';
import '../model/notebook_session.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Samples y = f(x) over an explicit domain for the inline plot.
typedef SampleCallback = Future<SampleResult?> Function(
  String expression, {
  double xmin,
  double xmax,
});

/// Renders the kernel response itself, not a [SolveResult] projection.
///
/// The order is deliberate: the answer first, then the set form when it adds
/// information, then the proof, then the actions the kernel suggested.
class NotebookResultView extends StatelessWidget {
  const NotebookResultView({
    super.key,
    required this.result,
    required this.l10n,
    required this.variable,
    required this.source,
    required this.onAction,
    this.onSample,
    this.stamp,
  });

  final KernelResult result;
  final L10n l10n;
  final String variable;
  final String source;
  final ValueChanged<String> onAction;
  final EnvironmentStamp? stamp;

  /// Sampling is available only when a real kernel client is attached.  The
  /// result view asks for it lazily, when the reader opens the plot.
  final SampleCallback? onSample;

  static const _plottable = {
    '',
    'simplify',
    'expand',
    'factor',
    'differentiate',
    'diff',
    'derivative',
    'integrate',
    'integral',
    'limit',
    'taylor',
    'partial',
  };

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    if (!result.ok) {
      return _ErrorBlock(
        result: result,
        l10n: l10n,
        source: source,
        onAction: onAction,
      );
    }

    if (result.action == 'plot') {
      final expressions = NotebookController.plotExpressions(source);
      if (expressions == null || expressions.isEmpty || onSample == null) {
        return const SizedBox.shrink();
      }
      return _ResultPlot(
        expressions: expressions,
        variable: result.variable.isEmpty ? 'x' : result.variable,
        l10n: l10n,
        onSample: onSample!,
        stamp: stamp,
        initiallyOpen: true,
      );
    }

    final answer = result.answerMath;
    final set = result.solutionSetMath;
    final rows = result.matrixRows;
    if (!result.closedForm && answer == null) {
      return _ErrorBlock(
        result: result,
        l10n: l10n,
        source: source,
        onAction: onAction,
      );
    }
    final exact = !result.numericOnly;
    final copyText = _copyText();
    final assistant = AssistantActionsScope.maybeOf(context);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Expanded(
              child: Wrap(
                spacing: 6,
                runSpacing: 4,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  if (result.typeId.isNotEmpty &&
                      l10n.has('ui.type.${result.typeId}'))
                    _ResultBadge(
                      label: l10n.t('ui.type.${result.typeId}'),
                      color: c.accent,
                      background: c.accentSoft,
                    ),
                  _ResultBadge(
                    label: l10n.t(exact ? I18nKeys.ui_method_exact : I18nKeys.ui_approximate),
                    color: exact ? c.success : c.warning,
                    background: exact ? c.successSoft : c.warningSoft,
                  ),
                ],
              ),
            ),
            if (copyText.isNotEmpty || assistant != null) ...[
              const SizedBox(width: 6),
              Wrap(
                spacing: 4,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  if (copyText.isNotEmpty)
                    _QuickAction(
                      key: const ValueKey('notebook-result-copy'),
                      tooltip: l10n.t(I18nKeys.ui_copy),
                      icon: Icons.copy_rounded,
                      onTap: () => _copyAnswer(context, copyText),
                    ),
                  if (assistant != null)
                    _QuickAction(
                      key: const ValueKey('notebook-result-explain'),
                      tooltip: l10n.t(I18nKeys.assistant_explain_with),
                      icon: Icons.psychology_alt_rounded,
                      onTap: () => assistant.onExplain(
                        AssistantExplainRequest(
                          problem: source,
                          result: copyText,
                          steps: [
                            for (final step in result.steps)
                              [step.title, step.latex]
                                  .where((part) => part.trim().isNotEmpty)
                                  .join(': '),
                          ],
                          workbench: 'notebook',
                          typeLabel:
                              result.typeId.isNotEmpty &&
                                  l10n.has('ui.type.${result.typeId}')
                              ? l10n.t('ui.type.${result.typeId}')
                              : '',
                        ),
                      ),
                    ),
                ],
              ),
            ],
          ],
        ),
        const SizedBox(height: 8),
        if (rows != null)
          _MatrixTable(rows: rows)
        else if (result.finiteSolutions.isNotEmpty)
          MathBlock(
            math: ExView(
              plain:
                  '${result.variable} = ${result.finiteSolutions.join(', ')}',
              pretty:
                  '${result.variable} = ${result.finiteSolutions.join(', ')}',
              latex: _rootsLatex(),
            ),
            size: OdeType.headline,
            accent: true,
          )
        else if (answer != null)
          MathBlock(math: answer, size: OdeType.headline, accent: true),
        if (set != null) ...[
          const SizedBox(height: 12),
          Text(
            l10n.t(I18nKeys.ui_notebook_solution_set),
            style: theme.textTheme.bodySmall?.copyWith(
              color: c.muted,
              fontWeight: FontWeight.w600,
            ),
          ),
          const SizedBox(height: 4),
          MathBlock(math: set, size: OdeType.titleLarge),
        ],
        if (result.steps.isNotEmpty) ...[
          const SizedBox(height: 10),
          _KernelSteps(steps: result.steps, l10n: l10n),
        ],
        if (result.nextActions.isNotEmpty) ...[
          const SizedBox(height: 10),
          _Actions(
            result: result,
            variable: variable,
            l10n: l10n,
            source: source,
            onAction: onAction,
          ),
        ],
        if (onSample != null && _plottable.contains(result.action)) ...[
          const SizedBox(height: 8),
          _ResultPlot(
            expressions: [result.resultExpr.trim()],
            variable: result.variable.isEmpty ? variable : result.variable,
            l10n: l10n,
            onSample: onSample!,
            stamp: stamp,
          ),
        ],
      ],
    );
  }

  String _copyText() {
    if (result.resultExpr.trim().isNotEmpty) return result.resultExpr.trim();
    if (result.finiteSolutions.isNotEmpty) {
      return result.finiteSolutions.join(', ');
    }
    if (result.solutionSet.trim().isNotEmpty) {
      return result.solutionSet.trim();
    }
    return '';
  }

  Future<void> _copyAnswer(BuildContext context, String text) async {
    await Clipboard.setData(ClipboardData(text: text));
    if (!context.mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t(I18nKeys.ui_copied))));
  }

  String _rootsLatex() {
    final values = <String>[];
    for (var i = 0; i < result.finiteSolutions.length; i++) {
      values.add(
        i < result.finiteSolutionsLatex.length &&
                result.finiteSolutionsLatex[i].isNotEmpty
            ? result.finiteSolutionsLatex[i]
            : result.finiteSolutions[i],
      );
    }
    if (values.length == 1) {
      return '${result.variable} = ${values.single}';
    }
    return '${result.variable} \\in \\left\\{${values.join(r',\quad ')}\\right\\}';
  }
}

class _ResultBadge extends StatelessWidget {
  const _ResultBadge({
    required this.label,
    required this.color,
    required this.background,
  });

  final String label;
  final Color color;
  final Color background;

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
      decoration: BoxDecoration(
        color: background,
        borderRadius: BorderRadius.circular(OdeRadius.xs),
      ),
      child: Text(
        label,
        style: Theme.of(context).textTheme.bodySmall?.copyWith(
          color: color,
          fontSize: OdeType.micro,
          fontWeight: FontWeight.w700,
        ),
      ),
    );
  }
}

class _ErrorBlock extends StatelessWidget {
  const _ErrorBlock({
    required this.result,
    required this.l10n,
    required this.source,
    required this.onAction,
  });

  final KernelResult result;
  final L10n l10n;
  final String source;
  final ValueChanged<String> onAction;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    final message = result.error.isNotEmpty
        ? result.error
        : result.diagnosticCode.isNotEmpty
        ? result.diagnosticCode
        : l10n.t(I18nKeys.ui_engine_error);
    final example = NotebookController.nearbyExample(source);
    return Container(
      padding: const EdgeInsets.all(OdeSpace.md),
      decoration: BoxDecoration(
        color: c.warningSoft,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: c.warning.withValues(alpha: 0.4)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.error_outline_rounded, size: 18, color: c.warning),
              const SizedBox(width: 8),
              Expanded(
                child: MathText(
                  message,
                  style: theme.textTheme.bodyMedium?.copyWith(height: 1.5),
                ),
              ),
            ],
          ),
          if (result.diagnosticCode.isNotEmpty) ...[
            const SizedBox(height: 4),
            Text(
              result.diagnosticCode,
              textDirection: TextDirection.ltr,
              style: theme.textTheme.bodySmall?.copyWith(
                color: c.muted,
                fontFamily: 'DejaVu Sans Mono',
                fontFamilyFallback: const ['monospace', 'Vazirmatn'],
                fontSize: OdeType.micro,
              ),
            ),
          ],
          if (source.trim().isNotEmpty) ...[
            const SizedBox(height: 8),
            Wrap(
              spacing: 8,
              runSpacing: 6,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: [
                Text(
                  l10n.t(I18nKeys.ui_try_a_nearby_example, {'example': example}),
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: c.warning,
                    height: 1.45,
                  ),
                ),
                ExampleChip(label: example, onTap: () => onAction(example)),
              ],
            ),
          ],
        ],
      ),
    );
  }
}

class _KernelSteps extends StatefulWidget {
  const _KernelSteps({required this.steps, required this.l10n});

  final List<KernelStep> steps;
  final L10n l10n;

  @override
  State<_KernelSteps> createState() => _KernelStepsState();
}

class _KernelStepsState extends State<_KernelSteps> {
  bool _open = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Align(
          alignment: AlignmentDirectional.centerStart,
          child: TextButton.icon(
            onPressed: () => setState(() => _open = !_open),
            icon: Icon(
              _open ? Icons.expand_less_rounded : Icons.expand_more_rounded,
              size: 18,
            ),
            label: Text(
              '${l.t(I18nKeys.ui_notebook_steps)} (${l.n(widget.steps.length)})',
            ),
          ),
        ),
        if (_open)
          for (var i = 0; i < widget.steps.length; i++)
            Padding(
              padding: const EdgeInsets.only(bottom: OdeSpace.sm),
              child: Tooltip(
                message: widget.steps[i].rule,
                child: Container(
                  padding: const EdgeInsets.all(OdeSpace.md),
                  decoration: BoxDecoration(
                    color: c.cardAlt,
                    borderRadius: BorderRadius.circular(OdeRadius.md),
                    border: Border.all(color: c.line),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: [
                      Row(
                        children: [
                          Container(
                            width: 20,
                            height: 20,
                            alignment: Alignment.center,
                            decoration: BoxDecoration(
                              color: c.accentSoft,
                              borderRadius: BorderRadius.circular(6),
                            ),
                            child: Text(
                              l.n(i + 1),
                              style: Theme.of(context).textTheme.bodySmall
                                  ?.copyWith(
                                    fontSize: OdeType.micro,
                                    fontWeight: FontWeight.w700,
                                    color: c.accent,
                                  ),
                            ),
                          ),
                          const SizedBox(width: 8),
                          Expanded(
                            child: widget.steps[i].titleKey.isNotEmpty
                                ? LocalizedSentence(
                                    l10n: l,
                                    messageKey: widget.steps[i].titleKey,
                                    params: widget.steps[i].params,
                                    style: Theme.of(context)
                                        .textTheme
                                        .bodyMedium
                                        ?.copyWith(fontWeight: FontWeight.w700),
                                  )
                                : MathText(
                                    widget.steps[i].title,
                                    style: Theme.of(context)
                                        .textTheme
                                        .bodyMedium
                                        ?.copyWith(fontWeight: FontWeight.w700),
                                  ),
                          ),
                        ],
                      ),
                      if (widget.steps[i].latex.isNotEmpty) ...[
                        const SizedBox(height: 6),
                        MathBlock(
                          math: ExView(
                            plain: widget.steps[i].latex,
                            pretty: widget.steps[i].latex,
                            latex: widget.steps[i].latex,
                          ),
                          size: OdeType.titleLarge,
                        ),
                      ],
                      if (widget.steps[i].noteKey.isNotEmpty) ...[
                        const SizedBox(height: 4),
                        LocalizedSentence(
                          l10n: l,
                          messageKey: widget.steps[i].noteKey,
                          params: widget.steps[i].params,
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(height: 1.55, color: c.muted),
                        ),
                      ] else if (widget.steps[i].note.isNotEmpty) ...[
                        const SizedBox(height: 4),
                        MathText(
                          widget.steps[i].note,
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(height: 1.55, color: c.muted),
                        ),
                      ],
                      if (widget.steps[i].noteMath.isNotEmpty) ...[
                        const SizedBox(height: 6),
                        MathBlock(
                          math: ExView(
                            plain: widget.steps[i].noteMath,
                            pretty: widget.steps[i].noteMath,
                            latex: widget.steps[i].noteMath,
                          ),
                          size: OdeType.title,
                        ),
                      ],
                    ],
                  ),
                ),
              ),
            ),
      ],
    );
  }
}

class _MatrixTable extends StatelessWidget {
  const _MatrixTable({required this.rows});

  final List<List<String>> rows;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final columns = rows.fold<int>(
      1,
      (max, row) => row.length > max ? row.length : max,
    );
    return Align(
      alignment: AlignmentDirectional.centerStart,
      child: Container(
        padding: const EdgeInsets.all(2),
        decoration: BoxDecoration(
          color: c.accentSoft,
          borderRadius: BorderRadius.circular(OdeRadius.sm),
          border: Border.all(color: c.accent.withValues(alpha: 0.35)),
        ),
        child: SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Directionality(
            textDirection: TextDirection.ltr,
            child: Table(
              defaultColumnWidth: const IntrinsicColumnWidth(),
              border: TableBorder.all(
                color: c.line,
                borderRadius: BorderRadius.circular(OdeRadius.xs),
              ),
              children: [
                for (final row in rows)
                  TableRow(
                    children: [
                      for (var column = 0; column < columns; column++)
                        Padding(
                          padding: const EdgeInsets.symmetric(
                            horizontal: 12,
                            vertical: 7,
                          ),
                          child: MathText(
                            column < row.length ? row[column] : '',
                            interactive: false,
                            style: Theme.of(context).textTheme.bodyMedium,
                          ),
                        ),
                    ],
                  ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

class _ResultPlot extends StatefulWidget {
  const _ResultPlot({
    required this.expressions,
    required this.variable,
    required this.l10n,
    required this.onSample,
    this.stamp,
    this.initiallyOpen = false,
  });

  final List<String> expressions;
  final String variable;
  final L10n l10n;
  final SampleCallback onSample;
  final EnvironmentStamp? stamp;
  final bool initiallyOpen;

  @override
  State<_ResultPlot> createState() => _ResultPlotState();
}

class _ResultPlotState extends State<_ResultPlot> {
  static const double _defaultMin = -10;
  static const double _defaultMax = 10;

  bool _open = false;
  bool _loading = false;
  bool _failed = false;
  String? _domainError;
  double _xmin = _defaultMin;
  double _xmax = _defaultMax;
  List<({String expression, SampleResult samples})>? _curves;
  late final TextEditingController _xminInput;
  late final TextEditingController _xmaxInput;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _xminInput = TextEditingController(text: '$_defaultMin');
    _xmaxInput = TextEditingController(text: '$_defaultMax');
    if (widget.initiallyOpen) _scheduleLoad();
  }

  @override
  void dispose() {
    _xminInput.dispose();
    _xmaxInput.dispose();
    super.dispose();
  }

  @override
  void didUpdateWidget(covariant _ResultPlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (listEquals(oldWidget.expressions, widget.expressions) &&
        oldWidget.variable == widget.variable &&
        oldWidget.stamp == widget.stamp) {
      return;
    }
    // A new answer, variable or session environment must not reuse the
    // previous samples, including an in-flight request from the old one.
    _generation++;
    _open = false;
    _loading = false;
    _failed = false;
    _domainError = null;
    _curves = null;
    if (widget.initiallyOpen) _scheduleLoad();
  }

  void _scheduleLoad() {
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted && !_open) _load();
    });
  }

  double? _parseNumber(String raw) {
    final text = raw.trim();
    if (text.isEmpty) return null;
    final normalized = StringBuffer();
    for (final rune in text.runes) {
      if (rune >= 0x06F0 && rune <= 0x06F9) {
        normalized.writeCharCode(0x30 + rune - 0x06F0);
      } else if (rune >= 0x0660 && rune <= 0x0669) {
        normalized.writeCharCode(0x30 + rune - 0x0660);
      } else if (rune == 0x066B) {
        normalized.write('.');
      } else if (rune == 0x066C) {
        // Arabic thousands separator is not part of a numeric literal.
      } else if (rune == 0x2212) {
        normalized.write('-');
      } else {
        normalized.writeCharCode(rune);
      }
    }
    return double.tryParse(normalized.toString());
  }

  ({double xmin, double xmax})? _readDomain() {
    final xmin = _parseNumber(_xminInput.text);
    final xmax = _parseNumber(_xmaxInput.text);
    if (xmin == null ||
        xmax == null ||
        !xmin.isFinite ||
        !xmax.isFinite ||
        xmin >= xmax) {
      setState(() {
        _open = true;
        _domainError = widget.l10n.t(I18nKeys.error_bad_bounds);
      });
      return null;
    }
    return (xmin: xmin, xmax: xmax);
  }

  Future<void> _load() async {
    final domain = _readDomain();
    if (domain == null) return;
    final expressions = [
      for (final expression in widget.expressions)
        if (expression.trim().isNotEmpty) expression.trim(),
    ];
    if (expressions.isEmpty) return;
    final generation = ++_generation;
    setState(() {
      _open = true;
      _xmin = domain.xmin;
      _xmax = domain.xmax;
      _domainError = null;
      _failed = false;
      _loading = true;
      _curves = null;
    });
    final samples = await Future.wait([
      for (final expression in expressions)
        widget.onSample(expression, xmin: domain.xmin, xmax: domain.xmax),
    ]);
    if (!mounted || generation != _generation) return;
    final curves = <({String expression, SampleResult samples})>[];
    for (var i = 0; i < samples.length; i++) {
      final sample = samples[i];
      if (sample != null && sample.xs.length >= 2) {
        curves.add((expression: expressions[i], samples: sample));
      }
    }
    setState(() {
      _loading = false;
      _curves = curves;
      _failed = curves.isEmpty;
    });
  }

  Future<void> _toggle() async {
    if (_open) {
      setState(() {
        _open = false;
        _loading = false;
        _generation++;
      });
      return;
    }
    if (_curves != null && _curves!.isNotEmpty) {
      final domain = _readDomain();
      if (domain == null) return;
      // The domain fields stay editable while open. If the reader changed
      // them, then closed and reopened the plot, the cached curves belong to
      // the old window; resample instead of drawing them against new axes.
      if (domain.xmin != _xmin || domain.xmax != _xmax) {
        await _load();
        return;
      }
      setState(() {
        _open = true;
        _xmin = domain.xmin;
        _xmax = domain.xmax;
        _failed = false;
        _domainError = null;
      });
      return;
    }
    await _load();
  }

  Widget _domainField(TextEditingController controller, String label) {
    final theme = Theme.of(context);
    return TextField(
      controller: controller,
      keyboardType: const TextInputType.numberWithOptions(
        decimal: true,
        signed: true,
      ),
      textInputAction: TextInputAction.done,
      onSubmitted: (_) {
        _load();
      },
      style: theme.textTheme.bodySmall,
      decoration: InputDecoration(
        labelText: label,
        isDense: true,
        border: const OutlineInputBorder(),
        contentPadding: const EdgeInsets.symmetric(horizontal: 10, vertical: 8),
      ),
    );
  }

  Color _curveColor(OdeColors c, int index) {
    switch (index % 6) {
      case 0:
        return c.accent;
      case 1:
        return c.success;
      case 2:
        return c.warning;
      case 3:
        return c.info;
      case 4:
        return c.creative;
      default:
        return c.accentAlt;
    }
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    final l = widget.l10n;
    final expressions = [
      for (final expression in widget.expressions)
        if (expression.trim().isNotEmpty) expression.trim(),
    ];
    if (expressions.isEmpty) return const SizedBox.shrink();
    final curves = _curves;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Align(
          alignment: AlignmentDirectional.centerStart,
          child: TextButton.icon(
            onPressed: _toggle,
            icon: Icon(
              _open
                  ? Icons.keyboard_arrow_up_rounded
                  : Icons.show_chart_rounded,
              size: 18,
            ),
            label: Text(
              l.t(_open ? I18nKeys.ui_notebook_hide_plot : I18nKeys.ui_notebook_plot),
            ),
          ),
        ),
        if (_open) ...[
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Expanded(
                child: _domainField(
                  _xminInput,
                  l.t(I18nKeys.topic_critical_points_field_xmin_label),
                ),
              ),
              const SizedBox(width: 8),
              Expanded(
                child: _domainField(
                  _xmaxInput,
                  l.t(I18nKeys.topic_critical_points_field_xmax_label),
                ),
              ),
              const SizedBox(width: 4),
              IconButton(
                onPressed: _loading ? null : _load,
                tooltip: l.t(I18nKeys.ui_notebook_plot),
                icon: const Icon(Icons.refresh_rounded, size: 20),
              ),
            ],
          ),
          if (_domainError != null)
            Padding(
              padding: const EdgeInsets.only(top: 6),
              child: Text(
                _domainError!,
                style: theme.textTheme.bodySmall?.copyWith(color: c.warning),
              ),
            ),
          const SizedBox(height: 8),
        ],
        if (_open && _loading)
          const Padding(
            padding: EdgeInsets.symmetric(vertical: 12),
            child: Center(
              child: SizedBox(
                width: 20,
                height: 20,
                child: CircularProgressIndicator(strokeWidth: 2),
              ),
            ),
          )
        else if (_open && _failed)
          Text(
            l.t(I18nKeys.ui_notebook_plot_unavailable),
            style: theme.textTheme.bodySmall?.copyWith(color: c.muted),
          )
        else if (_open && curves != null && curves.isNotEmpty)
          MathPlot(
            height: 260,
            spec: PlotSpec(
              series: [
                for (var i = 0; i < curves.length; i++)
                  PlotSeries(
                    xs: curves[i].samples.xs,
                    ys: curves[i].samples.ys,
                    color: _curveColor(c, i),
                    label: curves.length == 1
                        ? 'f(${widget.variable})'
                        : curves[i].expression,
                  ),
              ],
              xMin: _xmin,
              xMax: _xmax,
              xLabel: widget.variable,
              yLabel: curves.length == 1
                  ? 'f(${widget.variable})'
                  : widget.variable,
            ),
          ),
      ],
    );
  }
}

class _QuickAction extends StatelessWidget {
  const _QuickAction({
    super.key,
    required this.tooltip,
    required this.icon,
    required this.onTap,
  });

  final String tooltip;
  final IconData icon;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Tooltip(
      message: tooltip,
      child: OdeTapSurface(
        onTap: onTap,
        borderRadius: BorderRadius.circular(OdeRadius.xs),
        hoverColor: c.accent.withValues(alpha: 0.10),
        childBuilder: (context, hovered, focused) {
          final active = hovered || focused;
          return Container(
            width: 32,
            height: 32,
            decoration: BoxDecoration(
              color: active ? c.accentSoft : c.card,
              borderRadius: BorderRadius.circular(OdeRadius.xs),
              border: Border.all(
                color: active ? c.accent.withValues(alpha: 0.45) : c.line,
              ),
            ),
            child: Icon(icon, size: 16, color: active ? c.accent : c.muted),
          );
        },
      ),
    );
  }
}

class _Actions extends StatelessWidget {
  const _Actions({
    required this.result,
    required this.variable,
    required this.l10n,
    required this.source,
    required this.onAction,
  });

  final KernelResult result;
  final String variable;
  final L10n l10n;
  final String source;
  final ValueChanged<String> onAction;

  @override
  Widget build(BuildContext context) {
    final expression = _actionExpression();
    if (expression.isEmpty) return const SizedBox.shrink();
    final actions = <String>[...result.nextActions];
    const expressions = {
      'simplify',
      'expand',
      'factor',
      'integrate',
      'diff',
      'derivative',
      'differentiate',
    };
    if (!actions.contains('solve') && expressions.contains(result.action)) {
      // The reader can always ask the exact engine where this expression is
      // zero; the kernel does not list that as a follow-up on its own.
      actions.add('solve');
    }
    final chips = <Widget>[];
    for (final action in actions) {
      final mapped = _mapped(action, expression);
      if (mapped == null) continue;
      chips.add(
        ExampleChip(label: mapped.$1, onTap: () => onAction(mapped.$2)),
      );
    }
    if (chips.isEmpty) return const SizedBox.shrink();
    return Wrap(spacing: 8, runSpacing: 8, children: chips);
  }

  /// A plain expression keeps its typed form as the subject of a follow-up;
  /// the kernel's simplified result would turn "expand (x+1)^2" into
  /// "expand x^2+2x+1".  Equations and document calls act on the answer.
  String _actionExpression() {
    final raw = source.trim();
    if (result.action == 'simplify' && raw.isNotEmpty && !raw.contains('=')) {
      return raw;
    }
    return result.actionExpression;
  }

  (String, String)? _mapped(String action, String expression) {
    switch (action) {
      case 'simplify':
        return (l10n.t(I18nKeys.ui_simplified), 'simplify($expression)');
      case 'expand':
        return (l10n.t(I18nKeys.ui_expand), 'expand($expression)');
      case 'factor':
        return (l10n.t(I18nKeys.ui_factor), 'factor($expression)');
      case 'differentiate':
        return (l10n.t(I18nKeys.ui_derivative), 'diff($expression, $variable)');
      case 'integrate':
        return (l10n.t(I18nKeys.ui_integral), 'integral($expression, $variable)');
      case 'solve':
        return (l10n.t(I18nKeys.ui_solve_for_zero), '$expression = 0');
      default:
        return null;
    }
  }
}
