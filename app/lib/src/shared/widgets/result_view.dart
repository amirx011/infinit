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
    this.showScopeActions = true,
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

  /// When false, the surrounding page already renders its own Notebook and
  /// Assistant actions, so this widget keeps only its overflow actions.
  final bool showScopeActions;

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

  /// The library key for this result, when the workbench and input are known.
  LibraryEntry? _libraryEntry(BuildContext context) {
    final trimmed = problem?.trim() ?? '';
    final journal = SolveJournal.maybeOf(context);
    if (trimmed.isEmpty || journal == null) return null;
    return LibraryEntry(
      page: journal.page,
      input: trimmed,
      answer: _answerText,
      at: DateTime.now().millisecondsSinceEpoch,
      fields: problemFields,
    );
  }

  /// Presents a trajectory angle in the reader's preferred unit. The engine
  /// always computes degrees; radians are a presentation choice only.
  String _formatAngle(BuildContext context, double degrees) {
    final unit = SettingsScope.maybeOf(context)?.angleUnit ?? 'deg';
    if (unit == 'rad') {
      final radians = degrees * 3.141592653589793 / 180;
      final fixed = radians.toStringAsFixed(3).replaceFirst(RegExp(r'0+$'), '');
      final text = fixed.endsWith('.')
          ? fixed.substring(0, fixed.length - 1)
          : fixed;
      return '$text rad';
    }
    return degrees == degrees.roundToDouble()
        ? '${degrees.toStringAsFixed(0)}°'
        : '${degrees.toStringAsFixed(1)}°';
  }

  Future<void> _copyText(BuildContext context, String text) async {
    if (text.isEmpty) return;
    await Clipboard.setData(ClipboardData(text: text));
    if (!context.mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t(I18nKeys.ui_copied))));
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
        .showSnackBar(SnackBar(content: Text(l10n.t(I18nKeys.ui_copied))));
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
            title: l10n.t(I18nKeys.ui_not_solved),
            message: _errorMessage(),
            hint: _errorHint(),
            onRetry: onEditInput,
            retryLabel: onEditInput == null ? null : l10n.t(I18nKeys.ui_edit_input),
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

    final hasSteps = showSteps && result.steps.isNotEmpty;
    final hasNotes =
        result.warnings.isNotEmpty || result.assumptions.isNotEmpty;
    final hasChecks = showChecks && result.checks.isNotEmpty;
    final hasNotesVisible = showChecks && hasNotes;
    final stepsBody = _stepsCard(context);
    final verificationBody = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (hasChecks) _verificationNode(context),
        if (hasChecks && hasNotesVisible) const SizedBox(height: 18),
        if (hasNotesVisible) _checksCard(context, includeChecks: false),
      ],
    );
    final familiesBody = _familiesCard(context);
    final plotDocked = ResultPlotPaneScope.dockedOf(context);

    // The picture used to sit above the answer on every page. On a phone that
    // pushed the answer below the fold; the tabs keep the answer first and
    // still make the plot one tap away. On a wide monitor the workbench docks
    // the plot in the right pane, so the tab is not repeated here.
    // A tab only exists when it has something to show: switching Steps off in
    // settings must not leave an empty first tab in front of the plot.
    final hasVerification = hasChecks || hasNotesVisible;
    final tabs = <_ResultTab>[
      if (hasSteps)
        _ResultTab(
          icon: Icons.route_outlined,
          label: l10n.t(I18nKeys.ui_steps),
          child: stepsBody,
        ),
      if (visual != null && !plotDocked)
        _ResultTab(
          icon: Icons.show_chart_rounded,
          label: l10n.t(I18nKeys.ui_plot),
          child: result.numericOnly && result.mode != 'topic'
              ? Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    _NoteRow(
                      icon: Icons.straighten_rounded,
                      text: l10n.t(I18nKeys.ui_numeric_graph_note),
                      color: c.warning,
                    ),
                    const SizedBox(height: 10),
                    visual!,
                  ],
                )
              : visual!,
        ),
      if (hasVerification)
        _ResultTab(
          icon: Icons.fact_check_outlined,
          label: l10n.t(I18nKeys.ui_verification),
          child: verificationBody,
        ),
      if (familiesBody != null)
        _ResultTab(
          icon: Icons.layers_outlined,
          label: l10n.t(I18nKeys.ui_families),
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
          child: MathBlock(math: branch, size: OdeType.title),
        ),
      );
    }
    if (result.singular.isNotEmpty) {
      items.add(
        Padding(
          padding: const EdgeInsets.only(top: 14),
          child: SectionLabel(l10n.t(I18nKeys.ui_singular_solutions)),
        ),
      );
      for (final single in result.singular) {
        items.add(
          Padding(
            padding: const EdgeInsets.only(top: 8),
            child: MathBlock(math: single, size: OdeType.title),
          ),
        );
      }
    }
    if (items.isEmpty) return null;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(l10n.t(I18nKeys.ui_families), icon: Icons.layers_outlined),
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
      intro = l10n.t(I18nKeys.ui_first_order_not_matched);
    } else if (result.errorCode == 'ode.f14') {
      forms = const [
        'linear_cc',
        'quadrature',
        'reduction_missing_x',
        'reduction_missing_y',
      ];
      intro = l10n.t(I18nKeys.ui_higher_order_not_matched);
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
          childrenPadding: const EdgeInsetsDirectional.fromSTEB(
            OdeSpace.lg,
            0,
            OdeSpace.lg,
            OdeSpace.lg,
          ),
          leading: Icon(Icons.fact_check_outlined, size: 18, color: c.muted),
          title: Text(
            l10n.t(I18nKeys.ui_what_we_tried),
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

  /// Maps kernel diagnostic codes such as `calc.unsupported_form` onto the
  /// catalogue's `error.*` vocabulary.  The kernel namespaces its codes, but
  /// the catalogue keeps one shared sentence per failure.
  String _catalogErrorCode(String code) {
    if (!code.startsWith('calc.')) return code;
    final suffix = code.substring(5);
    const aliases = {
      'bad_ir': 'bad_expression',
      'human_parse_failed': 'bad_expression',
      'action_list_failed': 'unavailable',
      'internal_limit': 'max_steps_exceeded',
      'protocol': 'unavailable',
    };
    return aliases[suffix] ?? suffix;
  }

  /// The next action for a failure, chosen by what kind of failure it is.
  ///
  /// The engine's message says what went wrong; this line says what to change,
  /// which is the part a reader cannot infer from "integration failed".
  String? _errorHint() {
    final code = _catalogErrorCode(result.errorCode);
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
    if (simplify.contains(code)) return l10n.t(I18nKeys.ui_hint_simplify_or_numeric);
    if (unsupported.contains(code)) return l10n.t(I18nKeys.ui_hint_unsupported_family);
    if (syntax.contains(code)) return l10n.t(I18nKeys.ui_hint_check_syntax);
    return null;
  }

  String _errorMessage() {
    final code = result.errorCode;
    if (code.isNotEmpty) {
      final params = <String, Object?>{...result.errorParams};
      if (result.hasErrorPoint && result.errorPoint != null) {
        params['point'] = _formatNumber(result.errorPoint!);
      }
      final key = 'error.${_catalogErrorCode(code)}';
      if (l10n.has(key)) return l10n.t(key, params);
    }
    if (result.error.isNotEmpty) return result.error;
    return l10n.t(I18nKeys.error_unavailable);
  }

  String _typeName() {
    if (result.mode == 'derivative') {
      if (result.implicit) return l10n.t(I18nKeys.ui_implicit_derivative);
      if (result.order > 3) {
        return l10n.t(I18nKeys.ui_derivative_of_order, {'order': result.order});
      }
      switch (result.order) {
        case 3:
          return l10n.t(I18nKeys.ui_third_derivative);
        case 2:
          return l10n.t(I18nKeys.ui_second_derivative);
        default:
          return l10n.t(I18nKeys.ui_first_derivative);
      }
    }
    if (result.mode == 'limit') {
      if (result.side == 'left') return l10n.t(I18nKeys.ui_left_hand_limit);
      if (result.side == 'right') {
        return l10n.t(I18nKeys.ui_right_hand_limit);
      }
      return l10n.t(I18nKeys.ui_limit);
    }
    if (result.mode == 'continuity') {
      return l10n.t(I18nKeys.ui_continuity);
    }
    if (result.mode == 'integral') {
      final def = result.definite;
      switch (result.dimension) {
        case 3:
          return def
              ? l10n.t(I18nKeys.ui_triple_integral_definite)
              : l10n.t(I18nKeys.ui_triple_integral);
        case 2:
          return def
              ? l10n.t(I18nKeys.ui_double_integral_definite)
              : l10n.t(I18nKeys.ui_double_integral);
        default:
          return def
              ? l10n.t(I18nKeys.ui_definite_integral)
              : l10n.t(I18nKeys.ui_indefinite_integral);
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

  /// The two things a reader usually wants next stay on the surface; the rest
  /// (copy, bookmark, edit) live in a compact overflow menu.
  ///
  /// Save needs the workbench index, which only the surrounding journal knows,
  /// and an input string. Without either, the item is omitted rather than
  /// saving an entry that cannot be reopened.
  Widget _actions(BuildContext context) {
    final trimmed = problem?.trim() ?? '';
    final settings = SettingsScope.maybeOf(context);
    final notebook = NotebookActionsScope.maybeOf(context);
    final entry = _libraryEntry(context);
    final saved = entry != null && settings?.isFavorite(entry) == true;
    final answer = _answerText;

    Widget primary(IconData icon, String label, VoidCallback onPressed) {
      return OutlinedButton.icon(
        onPressed: onPressed,
        icon: Icon(icon, size: 17),
        label: Text(label),
        style: OutlinedButton.styleFrom(
          minimumSize: const Size(0, OdeTarget.min),
          padding: const EdgeInsets.symmetric(horizontal: OdeSpace.md),
          textStyle: const TextStyle(
            fontFamily: 'Vazirmatn',
            fontSize: OdeType.caption,
            fontWeight: FontWeight.w600,
          ),
        ),
      );
    }

    final actions = <Widget>[
      if (showScopeActions && trimmed.isNotEmpty)
        if (AssistantActionsScope.maybeOf(context) case final assistant?)
          primary(
            Icons.psychology_alt_rounded,
            l10n.t(I18nKeys.assistant_explain_with),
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
      if (showScopeActions && notebook != null && trimmed.isNotEmpty)
        primary(
          Icons.menu_book_outlined,
          l10n.t(I18nKeys.ui_notebook_send_to_notebook),
          () => notebook.onSend(trimmed),
        ),
    ];

    final overflow = <PopupMenuEntry<String>>[
      if (answer.isNotEmpty)
        PopupMenuItem<String>(
          value: 'copy',
          child: ListTile(
            dense: true,
            contentPadding: EdgeInsets.zero,
            leading: const Icon(Icons.copy_rounded, size: 18),
            title: Text(l10n.t(I18nKeys.ui_copy_answer)),
          ),
        ),
      if (_answerLatex.isNotEmpty)
        PopupMenuItem<String>(
          value: 'latex',
          child: ListTile(
            dense: true,
            contentPadding: EdgeInsets.zero,
            leading: const Icon(Icons.code_rounded, size: 18),
            title: Text(l10n.t(I18nKeys.ui_copy_latex)),
          ),
        ),
      if (entry != null && settings != null)
        PopupMenuItem<String>(
          value: 'save',
          child: ListTile(
            dense: true,
            contentPadding: EdgeInsets.zero,
            leading: Icon(
              saved ? Icons.bookmark_rounded : Icons.bookmark_add_outlined,
              size: 18,
            ),
            title: Text(l10n.t(saved ? I18nKeys.ui_saved_problem : I18nKeys.ui_save_problem)),
          ),
        ),
      if (onEditInput != null)
        PopupMenuItem<String>(
          value: 'edit',
          child: ListTile(
            dense: true,
            contentPadding: EdgeInsets.zero,
            leading: const Icon(Icons.edit_outlined, size: 18),
            title: Text(l10n.t(I18nKeys.ui_edit_input)),
          ),
        ),
    ];

    if (overflow.isNotEmpty) {
      actions.add(
        PopupMenuButton<String>(
          key: const ValueKey('result-more-actions'),
          tooltip: l10n.t(I18nKeys.ui_more_actions),
          icon: const Icon(Icons.more_horiz_rounded, size: 20),
          onSelected: (value) async {
            switch (value) {
              case 'copy':
                await _copyText(context, answer);
              case 'latex':
                await _copyText(context, _answerLatex);
              case 'save':
                if (entry != null && settings != null) {
                  await settings.toggleFavorite(entry);
                }
              case 'edit':
                onEditInput?.call();
            }
          },
          itemBuilder: (_) => overflow,
        ),
      );
    }

    if (actions.isEmpty) return const SizedBox.shrink();
    return Wrap(
      spacing: OdeSpace.sm,
      runSpacing: OdeSpace.sm,
      crossAxisAlignment: WrapCrossAlignment.center,
      children: actions,
    );
  }
}
