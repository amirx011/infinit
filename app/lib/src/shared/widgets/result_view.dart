part of 'widgets.dart';

class ResultView extends StatelessWidget {
  const ResultView({
    super.key,
    required this.result,
    required this.l10n,
    this.visual,
    this.problem,
    this.problemFields = const {},
    this.onEditInput,
  });

  final SolveResult result;
  final L10n l10n;

  /// The graph of the current problem.  It sits between the teaching note and
  /// the answer, so a reader sees the picture before reading the solution.
  final Widget? visual;

  /// The expression the reader solved. Supplying it enables "save" (the
  /// library keys an entry by workbench and input). A result shown without it
  /// keeps copy of the answer.
  final String? problem;

  /// The other text fields of the workbench, restored when the problem is
  /// reopened from the library.
  final Map<String, String> problemFields;

  /// Focuses the input field again. Null on a result the reader cannot edit.
  final VoidCallback? onEditInput;

  /// The one formula the copy actions should read, whatever the workbench
  /// stored it in. Roots are a set, so they stay a special case.
  ExView? get _primaryMath {
    for (final math in [
      result.solution,
      result.explicitY,
      result.polynomial,
      result.wronskian,
      result.seriesSum,
      result.trajectorySolution,
      result.tangent,
      if (result.envelope.isNotEmpty) result.envelope.first,
      result.value,
    ]) {
      if (math != null && (math.plain.isNotEmpty || math.latex.isNotEmpty)) {
        return math;
      }
    }
    return null;
  }

  String get _answerText {
    if (result.mode == 'solve' && result.roots.isNotEmpty) {
      return result.roots.map((root) => root.plain).join(', ');
    }
    final math = _primaryMath;
    if (math == null) return result.error;
    if (math.plain.isNotEmpty) return math.plain;
    return math.pretty.isNotEmpty ? math.pretty : math.latex;
  }

  String get _answerLatex {
    if (result.mode == 'solve' && result.roots.isNotEmpty) {
      return result.roots.map((root) => root.latex).join(r',\;');
    }
    return _primaryMath?.latex ?? '';
  }

  Future<void> _copyMath(BuildContext context, ExView? math) async {
    if (math == null) return;
    // Plain notation by default; LaTeX only when the reader asks for it.
    final asLatex = SettingsScope.maybeOf(context)?.copyLatex ?? false;
    final text = asLatex
        ? math.latex
        : (math.plain.isNotEmpty ? math.plain : math.pretty);
    await Clipboard.setData(ClipboardData(text: text));
    if (!context.mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t('ui.copied'))));
  }

  @override
  Widget build(BuildContext context) {
    AssistantPageReadingScope.maybeOf(context)?.reportResult({
      'problem': problem ?? '',
      'answer': result.ok ? _answerText : '',
      'workbench': result.mode,
      'verified': result.verified,
      if (result.typeId.isNotEmpty) 'type_id': result.typeId,
      if (result.mode.isNotEmpty && result.ok) 'result_type': _typeName(),
      if (!result.ok && result.error.isNotEmpty) 'error': result.error,
      if (result.steps.isNotEmpty)
        'steps': [for (final step in result.steps) _seedStep(step)],
      if (problemFields.isNotEmpty) 'fields': problemFields,
    });
    if (!result.ok) {
      final tried = _whatWeTried(context);
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          ErrorBanner(
            title: l10n.t('ui.not_solved'),
            message: _errorMessage(),
            hint: _errorHint(),
            onRetry: onEditInput,
            retryLabel: onEditInput == null ? null : l10n.t('ui.edit_input'),
          ),
          if (tried != null) ...[const SizedBox(height: 12), tried],
        ],
      );
    }

    final settings = SettingsScope.maybeOf(context);
    final showSteps = settings?.showSteps ?? true;
    final showChecks = settings?.showChecks ?? true;

    final methodLabel = result.method.isEmpty
        ? ''
        : _methodName(result.method, l10n);
    final methodReason = result.method.isEmpty
        ? ''
        : _methodReason(result.method, l10n);
    final typeLabel = _typeName();
    final c = context.colors;

    final stepsBody = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (showSteps && result.steps.isNotEmpty) _stepsCard(context),
        if (showChecks && result.checks.isNotEmpty) ...[
          if (showSteps && result.steps.isNotEmpty) const SizedBox(height: 18),
          _verificationNode(context),
        ],
        if (showChecks &&
            (result.warnings.isNotEmpty || result.assumptions.isNotEmpty)) ...[
          const SizedBox(height: 18),
          _checksCard(context, includeChecks: false),
        ],
      ],
    );
    final familiesBody = _familiesCard(context);

    // The picture used to sit above the answer on every page. On a phone that
    // pushed the answer below the fold; the tabs keep the answer first and
    // still make the graph one tap away.
    // A tab only exists when it has something to show: switching Steps off in
    // settings must not leave an empty first tab in front of the graph.
    final hasPath =
        (showSteps && result.steps.isNotEmpty) ||
        (showChecks && result.checks.isNotEmpty) ||
        (showChecks &&
            (result.warnings.isNotEmpty || result.assumptions.isNotEmpty));
    final tabs = <_ResultTab>[
      if (hasPath)
        _ResultTab(
          icon: Icons.route_outlined,
          label: l10n.t('ui.steps'),
          child: stepsBody,
        ),
      if (visual != null)
        _ResultTab(
          icon: Icons.show_chart_rounded,
          label: l10n.t('ui.graph'),
          child: result.numericOnly && result.mode != 'topic'
              ? Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    _NoteRow(
                      icon: Icons.straighten_rounded,
                      text: l10n.t('ui.numeric_graph_note'),
                      color: c.warning,
                    ),
                    const SizedBox(height: 10),
                    visual!,
                  ],
                )
              : visual!,
        ),
      if (familiesBody != null)
        _ResultTab(
          icon: Icons.layers_outlined,
          label: l10n.t('ui.families'),
          child: familiesBody,
        ),
    ];

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (result.interpretedAs.isNotEmpty) ...[
          _interpretationCard(context),
          const SizedBox(height: 18),
        ],
        _answerCard(context),
        if (methodLabel.isNotEmpty) ...[
          const SizedBox(height: 14),
          Padding(
            padding: const EdgeInsets.symmetric(horizontal: 2),
            child: MethodBadge(
              label: methodLabel,
              typeLabel: typeLabel.isEmpty || typeLabel == methodLabel
                  ? null
                  : typeLabel,
              detail: methodReason.isEmpty ? null : methodReason,
            ),
          ),
        ],
        const SizedBox(height: 12),
        _actions(context),
        if (tabs.length == 1) ...[
          const SizedBox(height: 18),
          tabs.single.child,
        ] else if (tabs.length > 1) ...[
          const SizedBox(height: 18),
          _ResultTabs(tabs: tabs),
        ],
      ],
    );
  }

  /// Every family the result belongs to: the alternative forms the engine
  /// named, the branches of a family, and any singular solutions. Null when
  /// the engine reported nothing to list.
  Widget? _familiesCard(BuildContext context) {
    final c = context.colors;
    final items = <Widget>[];
    final alternates = <String>[];
    for (final id in result.alsoForms) {
      if (id == result.typeId) continue;
      final key = 'ui.type.$id';
      if (l10n.has(key)) alternates.add(l10n.t(key));
    }
    if (alternates.isNotEmpty) {
      items.add(
        Wrap(
          spacing: 8,
          runSpacing: 8,
          children: [
            for (final name in alternates)
              TypeBadge(name, icon: Icons.layers_outlined),
          ],
        ),
      );
    }
    for (final branch in result.familyBranches) {
      items.add(
        Padding(
          padding: const EdgeInsets.only(top: 10),
          child: MathBlock(math: branch, size: 16),
        ),
      );
    }
    if (result.singular.isNotEmpty) {
      items.add(
        Padding(
          padding: const EdgeInsets.only(top: 14),
          child: SectionLabel(l10n.t('ui.singular_solutions')),
        ),
      );
      for (final single in result.singular) {
        items.add(
          Padding(
            padding: const EdgeInsets.only(top: 8),
            child: MathBlock(math: single, size: 16),
          ),
        );
      }
    }
    if (items.isEmpty) return null;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(l10n.t('ui.families'), icon: Icons.layers_outlined),
          const SizedBox(height: 12),
          ...items,
          if (result.family.isNotEmpty) ...[
            const SizedBox(height: 12),
            _NoteRow(
              icon: Icons.info_outline_rounded,
              text: l10n.has('ui.type.${result.family}')
                  ? l10n.t('ui.type.${result.family}')
                  : result.family,
              color: c.muted,
            ),
          ],
        ],
      ),
    );
  }


  /// The forms the engine checked before it gave up.
  ///
  /// The failure message names them in one sentence; this card repeats the
  /// list as badges, collapsed, so the reader can see what was actually tried
  /// instead of guessing whether their type was considered.
  Widget? _whatWeTried(BuildContext context) {
    final List<String> forms;
    final String intro;
    if (result.errorCode == 'ode.f16') {
      forms = const [
        'separable',
        'exact',
        'linear',
        'bernoulli',
        'homogeneous',
        'riccati',
        'clairaut',
        'lagrange',
        'linear_sub',
      ];
      intro = l10n.t('ui.first_order_not_matched');
    } else if (result.errorCode == 'ode.f14') {
      forms = const [
        'linear_cc',
        'quadrature',
        'reduction_missing_x',
        'reduction_missing_y',
      ];
      intro = l10n.t('ui.higher_order_not_matched');
    } else {
      return null;
    }
    final c = context.colors;
    final theme = Theme.of(context);
    return SoftCard(
      padding: EdgeInsets.zero,
      elevated: false,
      child: Theme(
        data: theme.copyWith(dividerColor: Colors.transparent),
        child: ExpansionTile(
          tilePadding: const EdgeInsets.symmetric(
            horizontal: OdeSpace.lg,
            vertical: OdeSpace.xs,
          ),
          childrenPadding: const EdgeInsets.fromLTRB(
            OdeSpace.lg,
            0,
            OdeSpace.lg,
            OdeSpace.lg,
          ),
          leading: Icon(Icons.fact_check_outlined, size: 18, color: c.muted),
          title: Text(
            l10n.t('ui.what_we_tried'),
            style: theme.textTheme.bodyMedium?.copyWith(
              fontWeight: FontWeight.w600,
            ),
          ),
          children: [
            Align(
              alignment: AlignmentDirectional.centerStart,
              child: Text(
                intro,
                style: theme.textTheme.bodySmall?.copyWith(color: c.muted),
              ),
            ),
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                for (final id in forms)
                  TypeBadge(
                    l10n.has('ui.type.$id') ? l10n.t('ui.type.$id') : id,
                    icon: Icons.check_circle_outline_rounded,
                    tone: c.muted,
                  ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  /// The next action for a failure, chosen by what kind of failure it is.
  ///
  /// The engine's message says what went wrong; this line says what to change,
  /// which is the part a reader cannot infer from "integration failed".
  String? _errorHint() {
    final code = result.errorCode;
    const simplify = {
      'not_integrable',
      'integration_failed',
      'too_complex',
      'too_long',
      'too_many_steps',
    };
    const unsupported = {
      'unsupported',
      'unsupported_form',
      'unsupported_characteristic_polynomial',
      'unknown_family',
      'unknown_topic',
      'unknown_case',
      'complex_repeated_eigenvalue_not_supported',
    };
    const syntax = {
      'bad_expression',
      'invalid_expression',
      'unexpected_token',
      'trailing_input',
      'bad_characters',
      'unknown_function',
      'bad_bounds',
      'bounds_missing',
    };
    if (simplify.contains(code)) return l10n.t('ui.hint_simplify_or_numeric');
    if (unsupported.contains(code)) return l10n.t('ui.hint_unsupported_family');
    if (syntax.contains(code)) return l10n.t('ui.hint_check_syntax');
    return null;
  }

  String _errorMessage() {
    final code = result.errorCode;
    if (code.isNotEmpty) {
      final params = <String, Object?>{...result.errorParams};
      if (result.hasErrorPoint && result.errorPoint != null) {
        params['point'] = _formatNumber(result.errorPoint!);
      }
      final key = 'error.$code';
      final text = l10n.t(key, params);
      if (text != key) return text;
    }
    if (result.error.isNotEmpty) return result.error;
    return l10n.t('error.unavailable');
  }


  String _typeName() {
    if (result.mode == 'derivative') {
      if (result.implicit) return l10n.t('ui.implicit_derivative');
      if (result.order > 3) {
        return l10n.t('ui.derivative_of_order', {'order': result.order});
      }
      switch (result.order) {
        case 3:
          return l10n.t('ui.third_derivative');
        case 2:
          return l10n.t('ui.second_derivative');
        default:
          return l10n.t('ui.first_derivative');
      }
    }
    if (result.mode == 'limit') {
      if (result.side == 'left') return l10n.t('ui.left_hand_limit');
      if (result.side == 'right') {
        return l10n.t('ui.right_hand_limit');
      }
      return l10n.t('ui.limit');
    }
    if (result.mode == 'continuity') {
      return l10n.t('ui.continuity');
    }
    if (result.mode == 'integral') {
      final def = result.definite;
      switch (result.dimension) {
        case 3:
          return def
              ? l10n.t('ui.triple_integral_definite')
              : l10n.t('ui.triple_integral');
        case 2:
          return def
              ? l10n.t('ui.double_integral_definite')
              : l10n.t('ui.double_integral');
        default:
          return def
              ? l10n.t('ui.definite_integral')
              : l10n.t('ui.indefinite_integral');
      }
    }
    final typeKey = 'ui.type.${result.typeId}';
    if (l10n.has(typeKey)) return l10n.t(typeKey);
    return l10n.isFa ? result.typeFa : result.typeEn;
  }


  int _decimals(BuildContext context) =>
      SettingsScope.maybeOf(context)?.decimalPlaces ?? 0;

  String _formatNumber(double v, {int decimals = 0}) {
    if (v.isNaN) return '?';
    if (!v.isFinite) return v.sign < 0 ? '−∞' : '∞';
    if (v.abs() < 1e-12) return '0';
    if (decimals > 0) {
      var fixed = v.toStringAsFixed(decimals);
      if (fixed.contains('.')) {
        fixed = fixed.replaceFirst(RegExp(r'0+$'), '');
        if (fixed.endsWith('.')) fixed = fixed.substring(0, fixed.length - 1);
      }
      return fixed;
    }
    var s = v.toStringAsPrecision(10);
    if (s.contains('e')) return s;
    if (s.contains('.')) s = s.replaceFirst(RegExp(r'0+$'), '');
    if (s.endsWith('.')) s = s.substring(0, s.length - 1);
    return s;
  }


  String _seedStep(StepView step) {
    String resolve(String raw, String key) {
      if (raw.trim().isNotEmpty) return raw.trim();
      if (key.isNotEmpty && l10n.has(key)) return l10n.t(key, step.params);
      return '';
    }

    final title = resolve(step.title, step.titleKey);
    final note = resolve(step.note, step.noteKey);
    final math = step.math?.plain ?? '';
    final noteMath = step.noteMath?.plain ?? '';
    final parts = <String>[
      if (title.isNotEmpty) title,
      if (note.isNotEmpty) note,
      if (math.isNotEmpty) math,
      if (noteMath.isNotEmpty) noteMath,
    ];
    return parts.join(' — ');
  }

  /// Copy, save and edit, the three things a reader wants next.
  ///
  /// Save needs the workbench index, which only the surrounding journal knows,
  /// and an input string. Without either, the button is omitted rather than
  /// saving an entry that cannot be reopened.
  Widget _actions(BuildContext context) {
    final trimmed = problem?.trim() ?? '';
    final journal = SolveJournal.maybeOf(context);
    final settings = SettingsScope.maybeOf(context);
    final notebook = NotebookActionsScope.maybeOf(context);
    final entry = (trimmed.isNotEmpty && journal != null)
        ? LibraryEntry(
            page: journal.page,
            input: trimmed,
            answer: _answerText,
            at: DateTime.now().millisecondsSinceEpoch,
            fields: problemFields,
          )
        : null;
    final saved = entry != null && settings?.isFavorite(entry) == true;

    Widget button(IconData icon, String label, VoidCallback onPressed) {
      return OutlinedButton.icon(
        onPressed: onPressed,
        icon: Icon(icon, size: 17),
        label: Text(label),
        style: OutlinedButton.styleFrom(
          minimumSize: const Size(0, OdeTarget.min),
          padding: const EdgeInsets.symmetric(horizontal: OdeSpace.md),
          textStyle: const TextStyle(
            fontFamily: 'Vazirmatn',
            fontSize: 12.5,
            fontWeight: FontWeight.w600,
          ),
        ),
      );
    }

    final answer = _answerText;
    final actions = <Widget>[
      if (answer.isNotEmpty)
        button(Icons.copy_rounded, l10n.t('ui.copy_answer'), () async {
          await Clipboard.setData(ClipboardData(text: answer));
          if (!context.mounted) return;
          ScaffoldMessenger.of(context)
              .showSnackBar(SnackBar(content: Text(l10n.t('ui.copied'))));
        }),
      if (_answerLatex.isNotEmpty)
        button(Icons.code_rounded, l10n.t('ui.copy_latex'), () async {
          await Clipboard.setData(ClipboardData(text: _answerLatex));
          if (!context.mounted) return;
          ScaffoldMessenger.of(context)
              .showSnackBar(SnackBar(content: Text(l10n.t('ui.copied'))));
        }),
      if (entry != null && settings != null)
        button(
          saved ? Icons.bookmark_rounded : Icons.bookmark_add_outlined,
          l10n.t(saved ? 'ui.saved_problem' : 'ui.save_problem'),
          () => settings.toggleFavorite(entry),
        ),
      if (onEditInput != null)
        button(Icons.edit_outlined, l10n.t('ui.edit_input'), onEditInput!),
      if (notebook != null && trimmed.isNotEmpty)
        button(
          Icons.menu_book_outlined,
          l10n.t('ui.notebook_send_to_notebook'),
          () => notebook.onSend(trimmed),
        ),
      if (AssistantActionsScope.maybeOf(context) case final assistant?
          when trimmed.isNotEmpty)
        button(
          Icons.psychology_alt_rounded,
          l10n.t('assistant.explain_with'),
          () => assistant.onExplain(
            AssistantExplainRequest(
              problem: trimmed,
              steps: [for (final step in result.steps) _seedStep(step)],
              result: _answerText,
              fields: problemFields,
              workbench: result.mode,
              typeLabel: _typeName(),
            ),
          ),
        ),
    ];
    // On a phone the four actions used to break into a row of three and a
    // lonely fourth. Equal halves keep the block square; the narrowest phones
    // and very large text keep the free-flowing wrap so a label never has to
    // squeeze into a half-width button.
    return LayoutBuilder(
      builder: (context, constraints) {
        final canPair =
            constraints.maxWidth >= 330 &&
            constraints.maxWidth < 560 &&
            MediaQuery.textScalerOf(context).scale(1) <= 1.3 &&
            actions.length.isEven;
        if (!canPair) {
          return Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: actions,
          );
        }
        final half = (constraints.maxWidth - OdeSpace.sm) / 2;
        return Wrap(
          spacing: OdeSpace.sm,
          runSpacing: OdeSpace.sm,
          children: [
            for (final action in actions) SizedBox(width: half, child: action),
          ],
        );
      },
    );
  }

  Widget _answerCard(BuildContext context) {
    final c = context.colors;
    final badges = <Widget>[];
    if (result.ok && result.verified && !result.numericOnly) {
      badges.add(VerifiedBadge(label: l10n.t('ui.verified')));
    }
    // A numeric answer must never read like a closed form. The badge and the
    // warning border are the two signals a reader sees before the formula.
    if (result.numericOnly && result.mode != 'topic') {
      badges.add(
        TypeBadge(
          l10n.t('ui.approximate_rk4'),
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
      badges.add(TypeBadge(l10n.t('ui.order', {'order': result.order})));
    }
    if (result.mode == 'oblique') {
      final angle = result.trajectoryAngle;
      final text = angle == angle.roundToDouble()
          ? r'$\alpha = ' + angle.toStringAsFixed(0) + r'^\circ$'
          : r'$\alpha = ' + angle.toStringAsFixed(1) + r'^\circ$';
      badges.add(TypeBadge(text, icon: Icons.straighten_rounded));
    }
    if (!result.closedForm) {
      badges.add(
        TypeBadge(
          l10n.t('ui.quadrature_answer'),
          icon: Icons.functions_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.divergent) {
      badges.add(
        TypeBadge(
          l10n.t('ui.divergent'),
          icon: Icons.trending_up_rounded,
          tone: c.warning,
        ),
      );
    } else if (result.improper) {
      badges.add(
        TypeBadge(
          l10n.t('ui.improper_integral'),
          icon: Icons.warning_amber_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.ok && !result.verified) {
      badges.add(
        TypeBadge(
          l10n.t('ui.not_verified'),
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
    children.add(Wrap(spacing: 8, runSpacing: 8, children: badges));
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
          text: l10n.t('ui.also_forms', {'forms': _joinFormNames(alternates)}),
          color: c.muted,
        ),
      );
    }
    children.add(const SizedBox(height: 16));

    if (result.numericOnly && result.mode != 'topic') {
      children.add(SectionLabel(l10n.t('ui.numerical_solution')));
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
          size: 22,
          tooltip: l10n.t('ui.copy'),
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
              ? l10n.t('ui.no_closed_form_was_found_the_curves_below_are_ap')
              : _numericNoteText(),
          style: Theme.of(context).textTheme.bodyMedium,
        ),
      );
      children.add(const SizedBox(height: 10));
      children.add(
        TypeBadge(
          l10n.t('ui.approximate'),
          icon: Icons.straighten_rounded,
          tone: c.warning,
        ),
      );
    } else if (result.mode == 'wronskian') {
      children.add(SectionLabel(l10n.t('ui.wronskian_determinant')));
      children.add(const SizedBox(height: 10));
      if (result.wronskian != null) {
        children.add(
          MathBlock(
            math: result.wronskian!,
            accent: true,
            size: 22,
            tooltip: l10n.t('ui.copy'),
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
              ? l10n.t('ui.definite_integral')
              : l10n.t('ui.indefinite_integral'),
        ),
      );
      children.add(const SizedBox(height: 10));
      final formula = _integralFormula(_decimals(context));
      if (formula != null) {
        children.add(
          MathBlock(
            math: formula,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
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
            text: l10n.t('ui.the_integral_diverges_the_integrand_is_singular'),
            color: c.warning,
          ),
        );
      } else if (result.improper && result.singularities.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          _NoteRow(
            icon: Icons.warning_amber_rounded,
            text: l10n.t('ui.improper_integral_points', {
              'points': result.singularities.join(', '),
            }),
            color: c.muted,
          ),
        );
      }
    } else if (result.mode == 'limit') {
      children.add(SectionLabel(l10n.t('ui.limit')));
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
        rhsPretty = l10n.t('ui.does_not_exist');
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
          size: 21,
          tooltip: l10n.t('ui.copy'),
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
                '${l10n.t('ui.left_2')}: ${_limitSideBadge(result.leftValue, result.leftInfinite, result.leftSign)}',
                icon: Icons.west_rounded,
                tone: c.muted,
              ),
              TypeBadge(
                '${l10n.t('ui.right_2')}: ${_limitSideBadge(result.rightValue, result.rightInfinite, result.rightSign)}',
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
            '${l10n.t('ui.rules')}: ${result.laws.map((e) => _lawName(e)).join(' · ')}',
            style: Theme.of(context).textTheme.bodySmall,
          ),
        );
      }
    } else if (result.mode == 'continuity') {
      final v = result.variable.isEmpty ? 'x' : result.variable;
      final a = result.point.isEmpty ? '0' : result.point;
      final aTex = result.pointLatex.isEmpty ? a : result.pointLatex;
      final verdict = result.continuous
          ? l10n.t('ui.continuous_at_this_point')
          : _discontinuityName(result.discontinuity);
      children.add(SectionLabel(l10n.t('ui.continuity')));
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
          pretty: 'f($a) = ${result.valueAt?.pretty ?? l10n.t('ui.undefined')}',
          latex: 'f($aTex) = ${result.valueAt?.latex ?? '\\text{undefined}'}',
        ),
      ];
      for (final line in lines) {
        children.add(
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: MathBlock(math: line, size: 18),
          ),
        );
      }
    } else if (result.mode == 'derivative') {
      children.add(SectionLabel(l10n.t('ui.derivative')));
      children.add(const SizedBox(height: 10));
      final formula = _derivativeFormula();
      if (formula != null) {
        children.add(
          MathBlock(
            math: formula,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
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
      children.add(SectionLabel(l10n.t('ui.envelope_of_the_family')));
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
            child: Text(l10n.t('ui.this_family_has_no_envelope')),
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
                size: 21,
                tooltip: l10n.t('ui.copy'),
                onCopy: () => _copyMath(context, curve),
              ),
            ),
          );
        }
      }
      if (result.parametricAvailable) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.parametric_solution')));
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
        children.add(SectionLabel(l10n.t('ui.orthogonal_trajectories')));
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
            size: 20,
            tooltip: l10n.t('ui.copy'),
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
                ? l10n.t('ui.oblique_trajectories')
                : l10n.t('ui.orthogonal_trajectories'),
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
            size: 21,
            tooltip: l10n.t('ui.copy'),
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
              text: l10n.t('ui.oblique_angle', {
                'angle': _angleText(result.trajectoryAngle),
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
              ? l10n.t('ui.maclaurin_polynomial')
              : l10n.t('ui.taylor_polynomial'),
        ),
      );
      children.add(const SizedBox(height: 10));
      if (result.polynomial != null) {
        children.add(
          MathBlock(
            math: result.polynomial!,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, result.polynomial),
          ),
        );
      }
      if (result.coefficients.isNotEmpty) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.coefficients')));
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
        children.add(SectionLabel(l10n.t('ui.lagrange_remainder')));
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.remainder!, size: 17));
      }
    } else if (result.mode == 'integral_apps') {
      final label = switch (result.application) {
        'volume' => l10n.t('ui.volume_of_revolution'),
        'arc_length' => l10n.t('ui.arc_length'),
        _ => l10n.t('ui.area_between_curves'),
      };
      children.add(SectionLabel(label));
      children.add(const SizedBox(height: 10));
      final answer = result.value ?? result.solution;
      if (answer != null) {
        children.add(
          MathBlock(
            math: answer,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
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
        children.add(SectionLabel(l10n.t('ui.integrand')));
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.integrand!, size: 17));
      }
    } else if (result.mode == 'partial') {
      if (result.functionValue != null) {
        children.add(
          SectionLabel(
            l10n.t('ui.value_at_the_point') +
                (result.pointLabel.isEmpty ? '' : ' ${result.pointLabel}'),
          ),
        );
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.functionValue!, size: 18));
        children.add(const SizedBox(height: 14));
      }
      if (result.gradient.isNotEmpty) {
        children.add(SectionLabel(l10n.t('ui.gradient')));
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
        children.add(SectionLabel(l10n.t('ui.partial_derivatives')));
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
                  Expanded(child: MathBlock(math: p.value!, size: 17)),
                ],
              ),
            ),
          );
        }
      }
      if (result.laplacian != null) {
        children.add(const SizedBox(height: 8));
        children.add(SectionLabel(l10n.t('ui.laplacian')));
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.laplacian!, size: 17));
      }
      if (result.directional != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.directional_derivative')));
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(math: result.directional!, accent: true, size: 19),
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
                  ? l10n.t('ui.inconclusive')
                  : converges
                  ? l10n.t('ui.converges')
                  : l10n.t('ui.diverges_2'),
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
        children.add(SectionLabel(l10n.t('ui.exact_sum')));
        children.add(const SizedBox(height: 10));
        children.add(
          MathBlock(
            math: result.seriesSum!,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, result.seriesSum),
          ),
        );
      } else {
        children.add(SectionLabel(l10n.t('ui.numeric_partial_sum')));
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
          l10n.t(hasRoots ? 'ui.roots' : 'ui.simplified'),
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
                size: 22,
                tooltip: l10n.t('ui.copy'),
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
            size: 22,
            tooltip: l10n.t('ui.copy'),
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
          l10n.t('ui.simplest_answer'),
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
            size: 22,
            tooltip: l10n.t('ui.copy'),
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
            size: 22,
            tooltip: l10n.t('ui.copy'),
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
                    '${l10n.t('ui.at')} \$${result.pointLatex.isEmpty ? result.point : result.pointLatex}\$: $numericText',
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
            l10n.t('ui.numeric_evidence'),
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
            l10n.t('ui.computed_results'),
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
                ? l10n.t('ui.explicit_solution')
                : l10n.t('ui.general_solution'),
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
            size: 22,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(
              context,
              ExView(plain: plain, pretty: expression, latex: latex),
            ),
          ),
        );
      }
      if (result.parametricAvailable) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.parametric_solution')));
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
        children.add(SectionLabel(l10n.t('ui.singular_solutions')));
        for (final s in result.singular) {
          children.add(
            Padding(
              padding: const EdgeInsets.only(top: 8),
              child: MathBlock(math: s, size: 16),
            ),
          );
        }
      }
    }

    return SoftCard(
      borderColor: result.numericOnly && result.mode != 'topic'
          ? c.warning.withValues(alpha: 0.45)
          : null,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: children,
      ),
    );
  }


}

// ------------------------------------------------------------ design system
//
// The reusable pieces named in docs/ui_design_system.md. They read the spacing
// and radius tokens from design.dart and the colour roles from OdeColors, so a
// screen can compose them without inventing sizes of its own.
