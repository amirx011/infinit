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
}
