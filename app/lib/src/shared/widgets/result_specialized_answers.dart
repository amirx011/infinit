part of 'widgets.dart';

extension _ResultSpecializedAnswers on ResultView {
  String _joinFormNames(List<String> names) =>
      names.join(l10n.t(I18nKeys.ui_list_separator));

  String _seriesTestLabel(String test) => switch (test) {
    'geometric' => l10n.t(I18nKeys.ui_geometric_series),
    'p-series' => l10n.t(I18nKeys.ui_p_series),
    'ratio' => l10n.t(I18nKeys.ui_ratio_test),
    'root' => l10n.t(I18nKeys.ui_root_test),
    'alternating' => l10n.t(I18nKeys.ui_alternating_series),
    'nth-term' => l10n.t(I18nKeys.ui_nth_term_test),
    _ => l10n.t(I18nKeys.ui_numeric_evidence),
  };

  String _limitSideText(ExView? value, bool infinite, int sign) {
    if (value != null) return value.pretty;
    if (infinite) return sign < 0 ? '−∞' : '∞';
    return l10n.t(I18nKeys.ui_does_not_exist);
  }

  /// Badge-ready LaTeX for the two one-sided limits.
  String _limitSideBadge(ExView? value, bool infinite, int sign) {
    if (value != null) return '\$${value.latex}\$';
    if (infinite) return sign < 0 ? r'$-\infty$' : r'$\infty$';
    return l10n.t(I18nKeys.ui_does_not_exist);
  }

  String _limitSideLatex(ExView? value, bool infinite, int sign) {
    if (value != null) return value.latex;
    if (infinite) return sign < 0 ? '-\\infty' : '\\infty';
    return '\\text{DNE}';
  }

  /// Badge-ready LaTeX for one gradient component.
  String _gradientLatex(int index, ExView component) {
    final vars = result.vars;
    final variable = index < vars.length && vars[index].isNotEmpty
        ? vars[index]
        : 'x_{${index + 1}}';
    return '\$\\frac{\\partial f}{\\partial $variable} = ${component.latex}\$';
  }

  /// `f_xx` -> `f_{xx}`, so a partial-derivative label keeps its subscript.
  String _partialLabel(String label) {
    final underscore = label.indexOf('_');
    if (underscore < 0) return label;
    return '${label.substring(0, underscore)}_{${label.substring(underscore + 1)}}';
  }

  /// Resolve the engine's numeric-note key with its parameters.  Printing the
  /// raw key showed `ode.n.numeric_second_order` to the reader.
  String _numericNoteText() {
    final note = result.numericNote;
    if (note.isEmpty) return '';
    return l10n.has(note) ? l10n.t(note, result.numericNoteParams) : note;
  }

  String _lawName(String id) {
    switch (id) {
      case 'constant':
        return l10n.t(I18nKeys.ui_constant_law);
      case 'identity':
        return l10n.t(I18nKeys.ui_identity_law);
      case 'sum':
        return l10n.t(I18nKeys.ui_sum_law);
      case 'product':
        return l10n.t(I18nKeys.ui_product_law);
      case 'quotient':
        return l10n.t(I18nKeys.ui_quotient_law);
      case 'power':
        return l10n.t(I18nKeys.ui_power_law);
      case 'composite':
        return l10n.t(I18nKeys.ui_composition);
      case 'lhopital':
        return l10n.t(I18nKeys.ui_l_h_pital);
      case 'algebraic_simplification':
        return l10n.t(I18nKeys.ui_algebraic_simplification);
      case 'exponential_rewrite':
        return l10n.t(I18nKeys.ui_exponential_rewrite);
      case 'squeeze':
        return l10n.t(I18nKeys.ui_squeeze_law);
      case 'two_sided':
        return l10n.t(I18nKeys.ui_two_sided_check);
      default:
        return id;
    }
  }

  String _discontinuityName(String kind) {
    switch (kind) {
      case 'removable':
        return l10n.t(I18nKeys.ui_removable_discontinuity);
      case 'jump':
        return l10n.t(I18nKeys.ui_jump_discontinuity);
      case 'infinite':
        return l10n.t(I18nKeys.ui_infinite_discontinuity);
      case 'oscillatory':
        return l10n.t(I18nKeys.ui_the_limit_does_not_exist);
      default:
        return l10n.t(I18nKeys.ui_not_continuous);
    }
  }

  List<String> get _integralVars =>
      result.vars.isEmpty ? <String>[result.variable] : result.vars;

  ExView? _integralFormula(int decimals) {
    final f = result.normalized;
    if (f == null) return null;
    final vars = _integralVars;
    final latexSigns = vars.length >= 3
        ? '\\iiint'
        : (vars.length == 2 ? '\\iint' : '\\int');
    final prettySigns = vars.length >= 3
        ? '∫∫∫'
        : (vars.length == 2 ? '∫∫' : '∫');
    final diffs = vars.map((v) => '\\,d$v').join();
    final prettyDiffs = vars.map((v) => ' d$v').join();
    final solutionLatex = result.solution?.latex;
    final solutionPretty = result.solution?.pretty;
    final valueText = _formatNumber(result.numericValue, decimals: decimals);
    final rhsLatex = result.divergent
        ? '\\text{diverges}'
        : (solutionLatex ?? (result.hasNumeric ? valueText : '\\text{?}'));
    final rhsPretty = result.divergent
        ? l10n.t(I18nKeys.ui_diverges)
        : (solutionPretty ?? (result.hasNumeric ? valueText : '?'));

    String latex;
    String pretty;
    if (result.definite) {
      final buffer = StringBuffer();
      for (var i = vars.length - 1; i >= 0; i--) {
        final lo = i < result.lower.length ? result.lower[i] : '0';
        final hi = i < result.upper.length ? result.upper[i] : '1';
        buffer.write('\\int_{$lo}^{$hi}');
      }
      latex = '$buffer ${f.latex}$diffs';
      latex += ' = $rhsLatex';
      pretty =
          '$prettySigns${result.lower.isEmpty ? '' : ' '}${f.pretty}$prettyDiffs';
      if (result.lower.length == vars.length &&
          result.upper.length == vars.length) {
        final bounds = <String>[];
        for (var i = 0; i < vars.length; i++) {
          bounds.add('${vars[i]}: ${result.lower[i]} → ${result.upper[i]}');
        }
        pretty = '${bounds.join(', ')}:  $pretty';
      }
      pretty += ' = $rhsPretty';
    } else {
      latex = '$latexSigns ${f.latex}$diffs = ${solutionLatex ?? ''} + C';
      pretty =
          '$prettySigns ${f.pretty}$prettyDiffs = ${solutionPretty ?? ''} + C';
    }
    return ExView(plain: pretty, pretty: pretty, latex: latex);
  }

  ExView? _derivativeFormula() {
    final d = result.solution;
    if (d == null) return null;
    final v = result.variable.isEmpty ? 'x' : result.variable;
    final order = result.order <= 0 ? 1 : result.order;
    if (result.implicit) {
      final y = result.vars.isNotEmpty ? result.vars.first : 'y';
      final symbol = order == 1 ? 'd$y/d$v' : 'd^$order$y/d$v^$order';
      final latex = order == 1
          ? '\\frac{d$y}{d$v}'
          : '\\frac{d^{$order}$y}{d$v^{$order}}';
      return ExView(
        plain: '$symbol = ${d.plain}',
        pretty: '$symbol = ${d.pretty}',
        latex: '$latex = ${d.latex}',
      );
    }
    final f = result.normalized;
    if (f == null) return null;
    final operator = order == 1 ? 'd/d$v' : 'd^$order/d$v^$order';
    final latexOp = order == 1
        ? '\\frac{d}{d$v}'
        : '\\frac{d^{$order}}{d$v^{$order}}';
    return ExView(
      plain: '$operator [${f.plain}] = ${d.plain}',
      pretty: '$operator [${f.pretty}] = ${d.pretty}',
      latex: '$latexOp\\left(${f.latex}\\right) = ${d.latex}',
    );
  }

  /// Engine-computed tables and label/value lines.
  ///
  /// The strings arrive as raw text with `\t`-separated columns and `\n`
  /// rows, so they stay left-to-right and monospace even in an RTL locale.
  Widget _functionsBlock(BuildContext context) {
    final c = context.colors;
    final style = Theme.of(context).textTheme.bodySmall?.copyWith(
      fontFamily: 'DejaVu Sans Mono',
      fontSize: OdeType.caption,
      height: 1.55,
      color: c.text,
    );
    final rows = <Widget>[];
    for (var i = 0; i < result.functions.length; i++) {
      final entry = result.functions[i];
      final latex = i < result.functionsLatex.length
          ? result.functionsLatex[i]
          : '';
      if (rows.isNotEmpty) rows.add(const SizedBox(height: 8));
      final isMath = latex.isNotEmpty;
      rows.add(
        Container(
          width: double.infinity,
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(12),
            border: Border.all(color: c.line),
          ),
          child: isMath
              ? MathInline(
                  math: ExView(plain: entry, pretty: entry, latex: latex),
                  size: OdeType.title,
                )
              : SingleChildScrollView(
                  scrollDirection: Axis.horizontal,
                  child: Text(
                    entry.replaceAll('\t', '    '),
                    textDirection: TextDirection.ltr,
                    textAlign: TextAlign.left,
                    style: style,
                  ),
                ),
        ),
      );
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: rows,
    );
  }

  /// Behaviour analysis: the two derivatives plus the point tables.
  List<Widget> _behaviourAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.derivative != null) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_first_derivative_f)));
      out.add(const SizedBox(height: 10));
      out.add(
        MathBlock(
          math: result.derivative!,
          accent: true,
          size: OdeType.headline,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(context, result.derivative),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.secondDerivative != null) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_second_derivative_f)));
      out.add(const SizedBox(height: 10));
      out.add(
        MathBlock(
          math: result.secondDerivative!,
          size: OdeType.titleLarge,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(context, result.secondDerivative),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.critical.isNotEmpty) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_critical_points)));
      out.add(const SizedBox(height: 10));
      out.add(
        PointTable(
          points: result.critical,
          l10n: l10n,
          kindLabels: {
            'maximum': l10n.t(I18nKeys.ui_maximum),
            'minimum': l10n.t(I18nKeys.ui_minimum),
            'inflection': l10n.t(I18nKeys.ui_flat_point),
            'singular': l10n.t(I18nKeys.ui_undefined),
            'undecided': l10n.t(I18nKeys.ui_undecided),
          },
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.inflections.isNotEmpty) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_inflection_points)));
      out.add(const SizedBox(height: 10));
      out.add(
        PointTable(
          points: result.inflections,
          l10n: l10n,
          kindLabels: {'inflection': l10n.t(I18nKeys.ui_inflection)},
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.pieces.isNotEmpty) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_monotonicity)));
      out.add(const SizedBox(height: 10));
      out.add(MonotoneStrip(pieces: result.pieces, l10n: l10n));
    }
    return out;
  }

  /// Tangent and normal: both line equations, side by side with the slopes.
  List<Widget> _tangentAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.value != null) {
      out.add(
        _valueLine(context, l10n.t(I18nKeys.ui_value_at_the_point_f_a), result.value!),
      );
      out.add(const SizedBox(height: 8));
    }
    if (result.slope != null) {
      out.add(
        _valueLine(context, l10n.t(I18nKeys.ui_tangent_slope_f_a), result.slope!),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.tangent != null) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_tangent_line)));
      out.add(const SizedBox(height: 10));
      final formula = ExView(
        plain: 'y = ${result.tangent!.plain}',
        pretty: 'y = ${result.tangent!.pretty}',
        latex: 'y = ${result.tangent!.latex}',
      );
      out.add(
        MathBlock(
          math: formula,
          accent: true,
          size: OdeType.headline,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(context, formula),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.normal != null) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_normal_line)));
      out.add(const SizedBox(height: 10));
      final vertical = result.normalSlope == null;
      final latex = vertical
          ? 'x = ${result.normal!.latex}'
          : 'y = ${result.normal!.latex}';
      final pretty = vertical
          ? 'x = ${result.normal!.pretty}'
          : 'y = ${result.normal!.pretty}';
      final plain = vertical
          ? 'x = ${result.normal!.plain}'
          : 'y = ${result.normal!.plain}';
      final formula = ExView(plain: plain, pretty: pretty, latex: latex);
      out.add(
        MathBlock(
          math: formula,
          accent: true,
          size: OdeType.headline,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(context, formula),
        ),
      );
    }
    return out;
  }

  /// Optimisation: the extreme values and where they occur.
  List<Widget> _optimiseAnswer(BuildContext context) {
    final out = <Widget>[];
    out.add(SectionLabel(l10n.t(I18nKeys.ui_extreme_values)));
    out.add(const SizedBox(height: 12));
    if (result.maximum != null && result.maximumAt != null) {
      out.add(
        _labelledMath(
          l10n.t(I18nKeys.ui_maximum_2),
          ExView(
            plain: 'f(${result.maximumAt!.plain}) = ${result.maximum!.plain}',
            pretty:
                'f(${result.maximumAt!.pretty}) = ${result.maximum!.pretty}',
            latex: 'f(${result.maximumAt!.latex}) = ${result.maximum!.latex}',
          ),
          context,
        ),
      );
      out.add(const SizedBox(height: 8));
    }
    if (result.minimum != null && result.minimumAt != null) {
      out.add(
        _labelledMath(
          l10n.t(I18nKeys.ui_minimum_2),
          ExView(
            plain: 'f(${result.minimumAt!.plain}) = ${result.minimum!.plain}',
            pretty:
                'f(${result.minimumAt!.pretty}) = ${result.minimum!.pretty}',
            latex: 'f(${result.minimumAt!.latex}) = ${result.minimum!.latex}',
          ),
          context,
        ),
      );
      out.add(const SizedBox(height: 8));
    }
    if (result.candidates.isNotEmpty) {
      out.add(const SizedBox(height: 8));
      out.add(SectionLabel(l10n.t(I18nKeys.ui_candidates_compared)));
      out.add(const SizedBox(height: 10));
      out.add(
        PointTable(
          points: result.candidates,
          l10n: l10n,
          kindLabels: {
            'stationary': l10n.t(I18nKeys.ui_stationary),
            'endpoint': l10n.t(I18nKeys.ui_endpoint),
          },
        ),
      );
    }
    return out;
  }

  /// Related rates: the isolated rate and, when known, its numeric value.
  List<Widget> _relatedRatesAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.solution != null) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_isolated_rate)));
      out.add(const SizedBox(height: 10));
      out.add(
        MathBlock(
          math: result.solution!,
          accent: true,
          size: OdeType.headline,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(context, result.solution),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.hasNumeric) {
      out.add(
        _valueLine(
          context,
          l10n.t(I18nKeys.ui_at_this_instant),
          ExView(
            plain: _formatNumber(
              result.numericValue,
              decimals: _decimals(context),
            ),
            pretty: _formatNumber(
              result.numericValue,
              decimals: _decimals(context),
            ),
            latex:
                '\\approx ${_formatNumber(result.numericValue, decimals: _decimals(context)).replaceAll('−', '-')}',
          ),
        ),
      );
    }
    return out;
  }

  /// Mean value and L'Hôpital: the promised point or the limit.
  List<Widget> _theoremAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.mode == 'lhopital') {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_limit)));
      out.add(const SizedBox(height: 10));
      String latex;
      String pretty;
      if (result.solution != null) {
        latex = result.solution!.latex;
        pretty = result.solution!.pretty;
      } else if (result.limitInfinite) {
        latex = result.limitSign < 0 ? '-\\infty' : '\\infty';
        pretty = result.limitSign < 0 ? '−∞' : '∞';
      } else {
        latex = '\\text{does not exist}';
        pretty = l10n.t(I18nKeys.ui_does_not_exist);
      }
      out.add(
        MathBlock(
          math: ExView(plain: pretty, pretty: pretty, latex: latex),
          accent: true,
          size: OdeType.headline,
        ),
      );
      return out;
    }
    if (result.slope != null) {
      out.add(_valueLine(context, l10n.t(I18nKeys.ui_secant_slope), result.slope!));
      out.add(const SizedBox(height: 10));
    }
    if (result.points.isNotEmpty) {
      out.add(SectionLabel(l10n.t(I18nKeys.ui_point_guaranteed_by_the_theorem)));
      out.add(const SizedBox(height: 10));
      for (var i = 0; i < result.points.length; i++) {
        final point = result.points[i];
        final value = i < result.pointValues.length
            ? result.pointValues[i]
            : null;
        final pretty = value == null
            ? 'c = ${point.pretty}'
            : 'c = ${point.pretty},  f(c) = ${value.pretty}';
        final latex = value == null
            ? 'c = ${point.latex}'
            : 'c = ${point.latex}, \\quad f(c) = ${value.latex}';
        out.add(
          Padding(
            padding: EdgeInsets.only(
              bottom: i == result.points.length - 1 ? 0 : 8,
            ),
            child: MathBlock(
              math: ExView(plain: pretty, pretty: pretty, latex: latex),
              accent: true,
              size: OdeType.headline,
            ),
          ),
        );
      }
    }
    return out;
  }

  Widget _valueLine(BuildContext context, String label, ExView math) {
    return Row(
      crossAxisAlignment: CrossAxisAlignment.center,
      children: [
        SizedBox(
          width: 160,
          child: MathText(label, style: Theme.of(context).textTheme.bodySmall),
        ),
        Expanded(
          child: MathInline(math: math, size: OdeType.title),
        ),
      ],
    );
  }

  Widget _labelledMath(String label, ExView math, BuildContext context) {
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        SizedBox(
          width: 74,
          child: Padding(
            padding: const EdgeInsets.only(top: 12),
            child: MathText(
              label,
              style: Theme.of(context).textTheme.bodySmall,
            ),
          ),
        ),
        Expanded(
          child: MathBlock(math: math, size: OdeType.titleLarge),
        ),
      ],
    );
  }

  Widget _independenceBanner(BuildContext context) {
    final c = context.colors;
    final ok = result.independent;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
      decoration: BoxDecoration(
        color: ok ? c.accentSoft : c.warningSoft,
        borderRadius: BorderRadius.circular(14),
        border: Border.all(
          color: (ok ? c.accent : c.warning).withValues(alpha: 0.25),
        ),
      ),
      child: Row(
        children: [
          Icon(
            ok ? Icons.check_circle_rounded : Icons.info_rounded,
            size: 19,
            color: ok ? c.success : c.warning,
          ),
          const SizedBox(width: 9),
          Expanded(
            child: MathText(
              ok
                  ? l10n.t(
                      I18nKeys.ui_the_functions_are_linearly_independent_on_the_in,
                    )
                  : l10n.t(
                      I18nKeys.ui_the_wronskian_is_zero_the_functions_are_linearly,
                    ),
              style: Theme.of(context).textTheme.bodyMedium,
            ),
          ),
        ],
      ),
    );
  }
}
