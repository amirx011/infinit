part of 'widgets.dart';

extension _ResultAnswerCard on ResultView {
  Widget _answerCard(BuildContext context) {
    final c = context.colors;
    final badges = <Widget>[];
    if (result.ok && result.verified && !result.numericOnly) {
      badges.add(VerifiedBadge(label: l10n.t(I18nKeys.ui_verified)));
    }
    // A numeric answer must never read like a closed form. The badge and the
    // warning border are the two signals a reader sees before the formula.
    if (result.numericOnly && result.mode != 'topic') {
      badges.add(
        TypeBadge(
          l10n.t(I18nKeys.ui_approximate_rk4),
          icon: Icons.straighten_rounded,
          tone: c.warning,
        ),
      );
    }
    // When the engine named a method, the MethodBadge under this card already
    // carries the problem family; repeating it here would say the same thing
    // twice on one screen.
    if (result.method.isEmpty && _typeName().isNotEmpty) {
      badges.add(TypeBadge(_typeName(), icon: Icons.category_outlined));
    }
    if (result.order > 0) {
      badges.add(TypeBadge(l10n.t(I18nKeys.ui_order, {'order': result.order})));
    }
    if (result.mode == 'oblique') {
      final angle = result.trajectoryAngle;
      final text =
          r'$\alpha = ' +
          _formatAngle(context, angle).replaceAll('°', r'^\circ') +
          r'$';
      badges.add(TypeBadge(text, icon: Icons.straighten_rounded));
    }
    if (!result.closedForm) {
      badges.add(
        TypeBadge(
          l10n.t(I18nKeys.ui_quadrature_answer),
          icon: Icons.functions_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.divergent) {
      badges.add(
        TypeBadge(
          l10n.t(I18nKeys.ui_divergent),
          icon: Icons.trending_up_rounded,
          tone: c.warning,
        ),
      );
    } else if (result.improper) {
      badges.add(
        TypeBadge(
          l10n.t(I18nKeys.ui_improper_integral),
          icon: Icons.warning_amber_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.ok && !result.verified) {
      badges.add(
        TypeBadge(
          l10n.t(I18nKeys.ui_not_verified),
          icon: Icons.help_outline_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.timeMs > 0) {
      // The badge sits in an RTL row, so isolate the number and unit as one
      // left-to-right run; otherwise Persian layout prints "ms 1".
      badges.add(
        TypeBadge(
          '\u2066${result.timeMs} ms\u2069',
          icon: Icons.bolt_rounded,
          tone: c.muted,
        ),
      );
    }

    final children = <Widget>[];
    final entry = _libraryEntry(context);
    final settings = SettingsScope.maybeOf(context);
    final saved = entry != null && settings?.isFavorite(entry) == true;
    final answer = _answerText;
    final quick = <Widget>[
      if (answer.isNotEmpty)
        IconButton(
          key: const ValueKey('result-copy-answer'),
          tooltip: l10n.t(I18nKeys.ui_copy_answer),
          onPressed: () => _copyText(context, answer),
          icon: const Icon(Icons.copy_rounded, size: 18),
          visualDensity: VisualDensity.compact,
          constraints: const BoxConstraints(minWidth: 36, minHeight: 36),
          padding: EdgeInsets.zero,
        ),
      if (entry != null && settings != null)
        IconButton(
          key: const ValueKey('result-bookmark'),
          tooltip: l10n.t(saved ? I18nKeys.ui_saved_problem : I18nKeys.ui_save_problem),
          onPressed: () => settings.toggleFavorite(entry),
          icon: Icon(
            saved ? Icons.bookmark_rounded : Icons.bookmark_add_outlined,
            size: 18,
          ),
          visualDensity: VisualDensity.compact,
          constraints: const BoxConstraints(minWidth: 36, minHeight: 36),
          padding: EdgeInsets.zero,
        ),
    ];
    final Widget? header;
    if (quick.isEmpty) {
      header = badges.isEmpty
          ? null
          : Wrap(spacing: 8, runSpacing: 8, children: badges);
    } else {
      header = Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Expanded(child: Wrap(spacing: 8, runSpacing: 8, children: badges)),
          const SizedBox(width: 8),
          Row(mainAxisSize: MainAxisSize.min, children: quick),
        ],
      );
    }
    final alternates = <String>[];
    for (final id in result.alsoForms) {
      if (id == result.typeId) continue;
      final key = 'ui.type.$id';
      if (l10n.has(key)) alternates.add(l10n.t(key));
    }
    if (alternates.isNotEmpty) {
      children.add(const SizedBox(height: 10));
      children.add(
        _NoteRow(
          icon: Icons.layers_outlined,
          text: l10n.t(I18nKeys.ui_also_forms, {'forms': _joinFormNames(alternates)}),
          color: c.muted,
        ),
      );
    }
    children.add(const SizedBox(height: 4));

    if (result.numericOnly && result.mode != 'topic') {
      children.add(SectionLabel(l10n.t(I18nKeys.ui_numerical_solution)));
      children.add(const SizedBox(height: 10));
      final rhs = result.numericRhs.isEmpty ? 'f(x, y, y′)' : result.numericRhs;
      final rhsLatex = result.numericRhsLatex.isEmpty
          ? rhs.replaceAll('−', '-')
          : result.numericRhsLatex;
      final order = result.order < 1 ? 1 : result.order;
      final asciiPrime = List.filled(order, "'").join();
      const prettyPrimes = ['', '′', '″', '‴', '⁗'];
      final prettyPrime = order < prettyPrimes.length
          ? prettyPrimes[order]
          : '($order)';
      children.add(
        MathBlock(
          math: ExView(
            plain: "y$asciiPrime = $rhs",
            pretty: "y$prettyPrime = $rhs",
            latex: "y$asciiPrime = $rhsLatex",
          ),
          accent: true,
          size: OdeType.headline,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(
            context,
            ExView(
              plain: "y$asciiPrime = $rhs",
              pretty: "y$prettyPrime = $rhs",
              latex: "y$asciiPrime = $rhsLatex",
            ),
          ),
        ),
      );
      children.add(const SizedBox(height: 12));
      children.add(
        MathText(
          _numericNoteText().isEmpty
              ? l10n.t(I18nKeys.ui_no_closed_form_was_found_the_curves_below_are_ap)
              : _numericNoteText(),
          style: Theme.of(context).textTheme.bodyMedium,
        ),
      );
      children.add(const SizedBox(height: 10));
      children.add(
        TypeBadge(
          l10n.t(I18nKeys.ui_approximate),
          icon: Icons.straighten_rounded,
          tone: c.warning,
        ),
      );
    } else if (result.mode == 'wronskian') {
      children.add(SectionLabel(l10n.t(I18nKeys.ui_wronskian_determinant)));
      children.add(const SizedBox(height: 10));
      if (result.wronskian != null) {
        children.add(
          MathBlock(
            math: result.wronskian!,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, result.wronskian),
          ),
        );
      }
      children.add(const SizedBox(height: 12));
      children.add(_independenceBanner(context));
    } else if (result.mode == 'integral') {
      final isDefinite = result.definite;
      children.add(
        SectionLabel(
          isDefinite
              ? l10n.t(I18nKeys.ui_definite_integral)
              : l10n.t(I18nKeys.ui_indefinite_integral),
        ),
      );
      children.add(const SizedBox(height: 10));
      final formula = _integralFormula(_decimals(context));
      if (formula != null) {
        children.add(
          MathBlock(
            math: formula,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, formula),
          ),
        );
      }
      if (isDefinite && result.solution != null && result.hasNumeric) {
        children.add(const SizedBox(height: 10));
        children.add(
          Text(
            '≈ ${_formatNumber(result.numericValue, decimals: _decimals(context))}',
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(fontFamily: 'DejaVu Sans Mono', letterSpacing: 0.2),
          ),
        );
      }
      if (result.divergent) {
        children.add(const SizedBox(height: 12));
        children.add(
          _NoteRow(
            icon: Icons.trending_up_rounded,
            text: l10n.t(I18nKeys.ui_the_integral_diverges_the_integrand_is_singular),
            color: c.warning,
          ),
        );
      } else if (result.improper && result.singularities.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          _NoteRow(
            icon: Icons.warning_amber_rounded,
            text: l10n.t(I18nKeys.ui_improper_integral_points, {
              'points': result.singularities.join(', '),
            }),
            color: c.muted,
          ),
        );
      }
    } else if (result.mode == 'limit') {
      children.add(SectionLabel(l10n.t(I18nKeys.ui_limit)));
      children.add(const SizedBox(height: 10));
      final f = result.normalized;
      final v = result.variable.isEmpty ? 'x' : result.variable;
      final a = result.point.isEmpty ? '0' : result.point;
      final aTex = result.pointLatex.isEmpty ? a : result.pointLatex;
      final sub = result.side == 'left'
          ? '$a^-'
          : (result.side == 'right' ? '$a^+' : a);
      String rhsLatex;
      String rhsPretty;
      if (result.solution != null) {
        rhsLatex = result.solution!.latex;
        rhsPretty = result.solution!.pretty;
      } else if (result.limitInfinite) {
        rhsLatex = result.limitSign < 0 ? '-\\infty' : '\\infty';
        rhsPretty = result.limitSign < 0 ? '−∞' : '∞';
      } else if (result.hasNumeric) {
        rhsLatex =
            '\\approx ${_formatNumber(result.numericValue, decimals: _decimals(context))}';
        rhsPretty =
            '≈ ${_formatNumber(result.numericValue, decimals: _decimals(context))}';
      } else {
        rhsLatex = '\\text{does not exist}';
        rhsPretty = l10n.t(I18nKeys.ui_does_not_exist);
      }
      final bodyLatex = f == null ? '' : f.latex;
      final bodyPretty = f == null ? '' : f.pretty;
      final subTex = result.side == 'left'
          ? '$aTex^-'
          : (result.side == 'right' ? '$aTex^+' : aTex);
      final formula = ExView(
        plain: 'lim $v -> $sub  $bodyPretty  = $rhsPretty',
        pretty: 'lim $v → $sub  ($bodyPretty) = $rhsPretty',
        latex: '\\lim_{$v \\to $subTex} $bodyLatex = $rhsLatex',
      );
      children.add(
        MathBlock(
          math: formula,
          accent: true,
          size: OdeType.headline,
          tooltip: l10n.t(I18nKeys.ui_copy),
          onCopy: () => _copyMath(context, formula),
        ),
      );
      if (result.side == 'both' &&
          (result.leftExists ||
              result.rightExists ||
              result.leftInfinite ||
              result.rightInfinite)) {
        children.add(const SizedBox(height: 12));
        children.add(
          Wrap(
            spacing: 10,
            runSpacing: 8,
            children: [
              TypeBadge(
                '${l10n.t(I18nKeys.ui_left_2)}: ${_limitSideBadge(result.leftValue, result.leftInfinite, result.leftSign)}',
                icon: Icons.west_rounded,
                tone: c.muted,
              ),
              TypeBadge(
                '${l10n.t(I18nKeys.ui_right_2)}: ${_limitSideBadge(result.rightValue, result.rightInfinite, result.rightSign)}',
                icon: Icons.east_rounded,
                tone: c.muted,
              ),
            ],
          ),
        );
      }
      if (result.laws.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          MathText(
            '${l10n.t(I18nKeys.ui_rules)}: ${result.laws.map((e) => _lawName(e)).join(' · ')}',
            style: Theme.of(context).textTheme.bodySmall,
          ),
        );
      }
    } else if (result.mode == 'continuity') {
      final v = result.variable.isEmpty ? 'x' : result.variable;
      final a = result.point.isEmpty ? '0' : result.point;
      final aTex = result.pointLatex.isEmpty ? a : result.pointLatex;
      final verdict = result.continuous
          ? l10n.t(I18nKeys.ui_continuous_at_this_point)
          : _discontinuityName(result.discontinuity);
      children.add(SectionLabel(l10n.t(I18nKeys.ui_continuity)));
      children.add(const SizedBox(height: 10));
      children.add(
        Container(
          padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 13),
          decoration: BoxDecoration(
            color: result.continuous ? c.accentSoft : c.warningSoft,
            borderRadius: BorderRadius.circular(14),
            border: Border.all(
              color: (result.continuous ? c.accent : c.warning).withValues(
                alpha: 0.3,
              ),
            ),
          ),
          child: Row(
            children: [
              Icon(
                result.continuous
                    ? Icons.check_circle_rounded
                    : Icons.info_rounded,
                size: 19,
                color: result.continuous ? c.success : c.warning,
              ),
              const SizedBox(width: 9),
              Expanded(
                child: Text(
                  verdict,
                  style: Theme.of(context).textTheme.bodyMedium,
                ),
              ),
            ],
          ),
        ),
      );
      children.add(const SizedBox(height: 12));
      final lines = <ExView>[
        ExView(
          plain:
              'lim $v -> $a-  f = ${_limitSideText(result.leftValue, result.leftInfinite, result.leftSign)}',
          pretty:
              'lim $v → $a⁻  f($v) = ${_limitSideText(result.leftValue, result.leftInfinite, result.leftSign)}',
          latex:
              '\\lim_{$v \\to $aTex^-} f($v) = ${_limitSideLatex(result.leftValue, result.leftInfinite, result.leftSign)}',
        ),
        ExView(
          plain:
              'lim $v -> $a+  f = ${_limitSideText(result.rightValue, result.rightInfinite, result.rightSign)}',
          pretty:
              'lim $v → $a⁺  f($v) = ${_limitSideText(result.rightValue, result.rightInfinite, result.rightSign)}',
          latex:
              '\\lim_{$v \\to $aTex^+} f($v) = ${_limitSideLatex(result.rightValue, result.rightInfinite, result.rightSign)}',
        ),
        ExView(
          plain: 'f($a) = ${result.valueAt?.plain ?? 'undefined'}',
          pretty: 'f($a) = ${result.valueAt?.pretty ?? l10n.t(I18nKeys.ui_undefined)}',
          latex: 'f($aTex) = ${result.valueAt?.latex ?? '\\text{undefined}'}',
        ),
      ];
      for (final line in lines) {
        children.add(
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: MathBlock(math: line, size: OdeType.titleLarge),
          ),
        );
      }
    } else if (result.mode == 'derivative') {
      children.add(SectionLabel(l10n.t(I18nKeys.ui_derivative)));
      children.add(const SizedBox(height: 10));
      final formula = _derivativeFormula();
      if (formula != null) {
        children.add(
          MathBlock(
            math: formula,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, formula),
          ),
        );
      }
    } else if (result.mode == 'behaviour') {
      children.addAll(_behaviourAnswer(context));
    } else if (result.mode == 'tangent') {
      children.addAll(_tangentAnswer(context));
    } else if (result.mode == 'optimize') {
      children.addAll(_optimiseAnswer(context));
    } else if (result.mode == 'related_rates') {
      children.addAll(_relatedRatesAnswer(context));
    } else if (result.mode == 'mvt' ||
        result.mode == 'cauchy' ||
        result.mode == 'lhopital') {
      children.addAll(_theoremAnswer(context));
    } else if (result.mode == 'envelope') {
      children.add(SectionLabel(l10n.t(I18nKeys.ui_envelope_of_the_family)));
      children.add(const SizedBox(height: 10));
      if (result.envelope.isEmpty) {
        children.add(
          Container(
            padding: const EdgeInsets.all(16),
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(14),
              border: Border.all(color: c.line),
            ),
            child: Text(l10n.t(I18nKeys.ui_this_family_has_no_envelope)),
          ),
        );
      } else {
        for (var i = 0; i < result.envelope.length; i++) {
          final curve = result.envelope[i];
          children.add(
            Padding(
              padding: EdgeInsets.only(
                bottom: i == result.envelope.length - 1 ? 0 : 8,
              ),
              child: MathBlock(
                math: ExView(
                  plain: '${curve.plain} = 0',
                  pretty: '${curve.pretty} = 0',
                  latex: '${curve.latex} = 0',
                ),
                accent: true,
                size: OdeType.headline,
                tooltip: l10n.t(I18nKeys.ui_copy),
                onCopy: () => _copyMath(context, curve),
              ),
            ),
          );
        }
      }
      if (result.parametricAvailable) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_parametric_solution)));
        if (result.paramX != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('x(${result.paramName})', result.paramX!, context),
          );
        }
        if (result.paramY != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('y(${result.paramName})', result.paramY!, context),
          );
        }
      }
      if (result.orthogonal != null) {
        final o = result.orthogonal!;
        final expression = result.orthogonalExplicit
            ? 'y = ${o.pretty}'
            : '${o.pretty} = C';
        children.add(const SizedBox(height: 16));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_orthogonal_trajectories)));
        children.add(const SizedBox(height: 10));
        children.add(
          MathBlock(
            math: ExView(
              plain: result.orthogonalExplicit
                  ? 'y = ${o.plain}'
                  : '${o.plain} = C',
              pretty: expression,
              latex: result.orthogonalExplicit
                  ? 'y = ${o.latex}'
                  : '${o.latex} = C',
            ),
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, o),
          ),
        );
      }
    } else if (result.mode == 'orthogonal' || result.mode == 'oblique') {
      final t = result.trajectorySolution;
      if (t != null) {
        final explicit = result.trajectoryIsExplicit;
        final oblique = result.mode == 'oblique';
        children.add(
          SectionLabel(
            oblique
                ? l10n.t(I18nKeys.ui_oblique_trajectories)
                : l10n.t(I18nKeys.ui_orthogonal_trajectories),
          ),
        );
        children.add(const SizedBox(height: 10));
        final latex = explicit ? 'y = ${t.latex}' : '${t.latex} = C';
        final pretty = explicit ? 'y = ${t.pretty}' : '${t.pretty} = C';
        final plain = explicit ? 'y = ${t.plain}' : '${t.plain} = C';
        children.add(
          MathBlock(
            math: ExView(plain: plain, pretty: pretty, latex: latex),
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(
              context,
              ExView(plain: plain, pretty: pretty, latex: latex),
            ),
          ),
        );
        if (oblique) {
          children.add(const SizedBox(height: 12));
          children.add(
            _NoteRow(
              icon: Icons.straighten_rounded,
              text: l10n.t(I18nKeys.ui_oblique_angle, {
                'angle': _formatAngle(context, result.trajectoryAngle),
              }),
              color: c.muted,
            ),
          );
        }
      }
    } else if (result.mode == 'taylor') {
      children.add(
        SectionLabel(
          result.application == 'maclaurin'
              ? l10n.t(I18nKeys.ui_maclaurin_polynomial)
              : l10n.t(I18nKeys.ui_taylor_polynomial),
        ),
      );
      children.add(const SizedBox(height: 10));
      if (result.polynomial != null) {
        children.add(
          MathBlock(
            math: result.polynomial!,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, result.polynomial),
          ),
        );
      }
      if (result.coefficients.isNotEmpty) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_coefficients)));
        children.add(const SizedBox(height: 8));
        children.add(
          Wrap(
            spacing: 8,
            runSpacing: 8,
            children: [
              for (var i = 0; i < result.coefficients.length; i++)
                TypeBadge(
                  '\$c_{$i} = ${result.coefficients[i].latex}\$',
                  icon: Icons.tag_rounded,
                ),
            ],
          ),
        );
      }
      if (result.remainder != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_lagrange_remainder)));
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(math: result.remainder!, size: OdeType.titleLarge),
        );
      }
    } else if (result.mode == 'integral_apps') {
      final label = switch (result.application) {
        'volume' => l10n.t(I18nKeys.ui_volume_of_revolution),
        'arc_length' => l10n.t(I18nKeys.ui_arc_length),
        _ => l10n.t(I18nKeys.ui_area_between_curves),
      };
      children.add(SectionLabel(label));
      children.add(const SizedBox(height: 10));
      final answer = result.value ?? result.solution;
      if (answer != null) {
        children.add(
          MathBlock(
            math: answer,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, answer),
          ),
        );
      }
      if (result.hasNumeric) {
        children.add(const SizedBox(height: 10));
        children.add(
          Text(
            '≈ ${_formatNumber(result.numericValue, decimals: _decimals(context))}',
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(fontFamily: 'DejaVu Sans Mono', letterSpacing: 0.2),
          ),
        );
      }
      if (result.integrand != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_integrand)));
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(math: result.integrand!, size: OdeType.titleLarge),
        );
      }
    } else if (result.mode == 'partial') {
      if (result.functionValue != null) {
        children.add(
          SectionLabel(
            l10n.t(I18nKeys.ui_value_at_the_point) +
                (result.pointLabel.isEmpty ? '' : ' ${result.pointLabel}'),
          ),
        );
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(math: result.functionValue!, size: OdeType.titleLarge),
        );
        children.add(const SizedBox(height: 14));
      }
      if (result.gradient.isNotEmpty) {
        children.add(SectionLabel(l10n.t(I18nKeys.ui_gradient)));
        children.add(const SizedBox(height: 10));
        children.add(
          Wrap(
            spacing: 8,
            runSpacing: 8,
            children: [
              for (var i = 0; i < result.gradient.length; i++)
                TypeBadge(
                  _gradientLatex(i, result.gradient[i]),
                  icon: Icons.north_east_rounded,
                ),
            ],
          ),
        );
        children.add(const SizedBox(height: 14));
      }
      if (result.partials.isNotEmpty) {
        children.add(SectionLabel(l10n.t(I18nKeys.ui_partial_derivatives)));
        children.add(const SizedBox(height: 8));
        for (final p in result.partials) {
          if (p.value == null) continue;
          children.add(
            Padding(
              padding: const EdgeInsets.only(bottom: 8),
              child: Row(
                children: [
                  SizedBox(
                    width: 64,
                    child: MathText(
                      '\$${_partialLabel(p.label)}\$',
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(color: c.muted),
                    ),
                  ),
                  Expanded(
                    child: MathBlock(math: p.value!, size: OdeType.titleLarge),
                  ),
                ],
              ),
            ),
          );
        }
      }
      if (result.laplacian != null) {
        children.add(const SizedBox(height: 8));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_laplacian)));
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(math: result.laplacian!, size: OdeType.titleLarge),
        );
      }
      if (result.directional != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_directional_derivative)));
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(
            math: result.directional!,
            accent: true,
            size: OdeType.titleLarge,
          ),
        );
      }
    } else if (result.mode == 'series') {
      final converges = result.seriesVerdict == 'converges';
      final inconclusive = result.seriesVerdict == 'inconclusive';
      children.add(
        Wrap(
          spacing: 8,
          runSpacing: 8,
          children: [
            TypeBadge(
              inconclusive
                  ? l10n.t(I18nKeys.ui_inconclusive)
                  : converges
                  ? l10n.t(I18nKeys.ui_converges)
                  : l10n.t(I18nKeys.ui_diverges_2),
              icon: inconclusive
                  ? Icons.help_outline_rounded
                  : converges
                  ? Icons.check_circle_outline_rounded
                  : Icons.cancel_outlined,
              tone: inconclusive
                  ? c.warning
                  : converges
                  ? c.success
                  : Theme.of(context).colorScheme.error,
            ),
            if (result.seriesTest.isNotEmpty)
              TypeBadge(
                _seriesTestLabel(result.seriesTest),
                icon: Icons.rule_rounded,
              ),
          ],
        ),
      );
      children.add(const SizedBox(height: 14));
      if (result.seriesSum != null) {
        children.add(SectionLabel(l10n.t(I18nKeys.ui_exact_sum)));
        children.add(const SizedBox(height: 10));
        children.add(
          MathBlock(
            math: result.seriesSum!,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, result.seriesSum),
          ),
        );
      } else {
        children.add(SectionLabel(l10n.t(I18nKeys.ui_numeric_partial_sum)));
        children.add(const SizedBox(height: 8));
        children.add(
          Text(
            _formatNumber(result.partialSum, decimals: _decimals(context)),
            style: Theme.of(context).textTheme.titleMedium
                ?.copyWith(fontFamily: 'DejaVu Sans Mono'),
          ),
        );
      }
    } else if (result.mode == 'solve') {
      // General solve: an equation reports every root it found, while a
      // bare expression reports its simplified form.
      final roots = result.roots;
      final answer = result.solution;
      final hasRoots = roots.isNotEmpty;
      children.add(
        SectionLabel(
          l10n.t(hasRoots ? I18nKeys.ui_roots : I18nKeys.ui_simplified),
          icon: hasRoots ? Icons.checklist_rounded : Icons.short_text_rounded,
        ),
      );
      children.add(const SizedBox(height: 10));
      if (hasRoots) {
        for (var i = 0; i < roots.length; i++) {
          children.add(
            Padding(
              padding: EdgeInsets.only(top: i == 0 ? 0 : 8),
              child: MathBlock(
                math: roots[i],
                accent: true,
                size: OdeType.headline,
                tooltip: l10n.t(I18nKeys.ui_copy),
                onCopy: () => _copyMath(context, roots[i]),
              ),
            ),
          );
        }
      } else if (answer != null) {
        children.add(
          MathBlock(
            math: answer,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, answer),
          ),
        );
      }
    } else if (result.mode == 'topic') {
      // Curriculum topics already contain the finished answer.  They are not
      // ODE families, so never append the implicit `= C` suffix here.
      final primary = result.primary;
      children.add(
        SectionLabel(
          l10n.t(I18nKeys.ui_simplest_answer),
          icon: Icons.short_text_rounded,
        ),
      );
      if (result.typeEn.isNotEmpty && result.typeEn != 'topic') {
        final typeKey = 'ui.type.${result.typeId}';
        final typeLabel = l10n.has(typeKey)
            ? l10n.t(typeKey)
            : (l10n.isFa ? result.typeFa : result.typeEn);
        children.add(const SizedBox(height: 8));
        children.add(TypeBadge(typeLabel, icon: Icons.sell_outlined));
      }
      children.add(const SizedBox(height: 10));
      final numericText = _formatNumber(
        result.numericValue,
        decimals: _decimals(context),
      );
      if (primary != null) {
        children.add(
          MathBlock(
            math: primary,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, primary),
          ),
        );
      } else if (result.hasNumeric) {
        final numericFormula = ExView(
          plain: '≈ $numericText',
          pretty: '≈ $numericText',
          latex: '\\approx $numericText',
        );
        children.add(
          MathBlock(
            math: numericFormula,
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(context, numericFormula),
          ),
        );
      }
      final answerIsNumeric =
          primary != null &&
          double.tryParse(primary.plain.replaceAll('−', '-')) != null;
      if (result.hasNumeric && result.point.isNotEmpty && !answerIsNumeric) {
        children.add(const SizedBox(height: 12));
        children.add(
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 11),
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(12),
              border: Border.all(color: c.line),
            ),
            child: Row(
              children: [
                Icon(Icons.pin_rounded, size: 17, color: c.accent),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    '${l10n.t(I18nKeys.ui_at)} \$${result.pointLatex.isEmpty ? result.point : result.pointLatex}\$: $numericText',
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                ),
              ],
            ),
          ),
        );
      }
      if (result.numericOnly || result.numericNote.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          TypeBadge(
            l10n.t(I18nKeys.ui_numeric_evidence),
            icon: Icons.straighten_rounded,
            tone: c.warning,
          ),
        );
        if (result.numericNote.isNotEmpty) {
          children.add(const SizedBox(height: 8));
          children.add(
            MathText(
              _numericNoteText(),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(height: 1.6, color: c.muted),
            ),
          );
        }
      }
      if (result.functions.isNotEmpty) {
        children.add(const SizedBox(height: 16));
        children.add(
          SectionLabel(
            l10n.t(I18nKeys.ui_computed_results),
            icon: Icons.table_chart_outlined,
          ),
        );
        children.add(const SizedBox(height: 8));
        children.add(_functionsBlock(context));
      }
    } else {
      final primary = result.primary;
      if (primary != null) {
        children.add(
          SectionLabel(
            result.isExplicit
                ? l10n.t(I18nKeys.ui_explicit_solution)
                : l10n.t(I18nKeys.ui_general_solution),
          ),
        );
        children.add(const SizedBox(height: 10));
        final expression = result.isExplicit
            ? 'y = ${primary.pretty}'
            : '${primary.pretty} = C';
        final plain = result.isExplicit
            ? 'y = ${primary.plain}'
            : '${primary.plain} = C';
        final latex = result.isExplicit
            ? 'y = ${primary.latex}'
            : '${primary.latex} = C';
        children.add(
          MathBlock(
            math: ExView(plain: plain, pretty: expression, latex: latex),
            accent: true,
            size: OdeType.headline,
            tooltip: l10n.t(I18nKeys.ui_copy),
            onCopy: () => _copyMath(
              context,
              ExView(plain: plain, pretty: expression, latex: latex),
            ),
          ),
        );
      }
      if (result.parametricAvailable) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_parametric_solution)));
        if (result.paramX != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('x(${result.paramName})', result.paramX!, context),
          );
        }
        if (result.paramY != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('y(${result.paramName})', result.paramY!, context),
          );
        }
      }
      if (result.singular.isNotEmpty) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t(I18nKeys.ui_singular_solutions)));
        for (final s in result.singular) {
          children.add(
            Padding(
              padding: const EdgeInsets.only(top: 8),
              child: MathBlock(math: s, size: OdeType.title),
            ),
          );
        }
      }
    }

    final numericWarning = result.numericOnly && result.mode != 'topic';
    final accent = numericWarning ? c.warning : c.accent;
    return SoftCard(
      padding: EdgeInsets.zero,
      borderColor: numericWarning
          ? c.warning.withValues(alpha: 0.48)
          : c.accent.withValues(alpha: 0.22),
      child: ClipRRect(
        borderRadius: BorderRadius.circular(OdeRadius.xl - 1),
        child: Stack(
          children: [
            PositionedDirectional(
              start: 0,
              top: 0,
              bottom: 0,
              child: Container(width: 4, color: accent),
            ),
            Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                if (header != null)
                  Container(
                    key: const ValueKey('result-answer-header'),
                    padding: const EdgeInsetsDirectional.fromSTEB(20, 13, 16, 13),
                    decoration: BoxDecoration(
                      color: accent.withValues(alpha: 0.07),
                      border: Border(
                        bottom: BorderSide(
                          color: accent.withValues(alpha: 0.16),
                        ),
                      ),
                    ),
                    child: header,
                  ),
                Padding(
                  padding: EdgeInsetsDirectional.fromSTEB(
                    20,
                    header == null ? 20 : 16,
                    16,
                    20,
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: children,
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }
}
