part of '../../main.dart';

// ---------------------------------------------------------------- home

/// Width of the Quick Solve column. The hero fills the available content area
/// on phones and tablets, and grows with the window on wide/fullscreen
/// desktops instead of staying at a fixed laptop-width column.
double _quickSolveMaxWidth(double viewportWidth) {
  if (viewportWidth <= OdeBreakpoints.medium) return 900;
  return (viewportWidth * 0.8).clamp(900.0, 1560.0);
}

/// The centerpiece Home page (`_index == 0`): a focused Quick Solve hero,
/// a conditional continuity strip for pinned and saved work, and the seven
/// mathematical domain cards generated from the Tools branches.
class SolveHomePage extends StatefulWidget {
  const SolveHomePage({
    super.key,
    required this.l10n,
    required this.onOpen,
    required this.onScan,
    required this.onSaved,
    required this.onOpenNotebook,
    this.engine,
    this.engineError,
    this.scrollController,
    this.onKeyboardVisibilityChanged,
  });

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;
  final ValueChanged<ScanSource> onScan;
  final VoidCallback onSaved;

  /// Sends the current expression to the notebook workspace.
  final ValueChanged<String> onOpenNotebook;

  /// Native engine used for the inline Quick Solve answer. Null while the
  /// engine is unavailable; [engineError] explains why.
  final NativeEngine? engine;
  final String? engineError;
  final ScrollController? scrollController;

  /// Reports whether the compact docked MathKeyboard is currently covering the
  /// bottom of the page so the shell can step the assistant FAB aside.
  final ValueChanged<bool>? onKeyboardVisibilityChanged;

  @override
  State<SolveHomePage> createState() => _SolveHomePageState();
}

class _SolveHomePageState extends State<SolveHomePage> {
  final _plainController = TextEditingController();
  final _editorController = MathEditorController();
  final _textFocus = FocusNode();
  final _editorFocus = FocusNode();

  /// Shared hit-test group for the 2D editor and its docked keyboard so taps
  /// on keys count as inside and taps anywhere else dismiss it.
  final Object _inputTapGroup = Object();

  bool _is2D = false;
  bool _modeInitialized = false;
  bool _syncing = false;
  final _resultSectionKey = GlobalKey();
  bool _solving = false;
  bool _reportedKeyboard = false;
  SolveResult? _result;
  String? _resultProblem;
  String? _solveError;
  int _solveGeneration = 0;

  @override
  void initState() {
    super.initState();
    _editorController.addListener(_syncToPlain);
    _plainController.addListener(_syncFromPlain);
    _editorFocus.addListener(_onFocusChanged);
    _textFocus.addListener(_onFocusChanged);
  }

  void _onFocusChanged() {
    if (mounted) setState(() {});
  }

  void _reportKeyboard(bool visible) {
    if (_reportedKeyboard == visible) return;
    _reportedKeyboard = visible;
    final callback = widget.onKeyboardVisibilityChanged;
    if (callback == null) return;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted) return;
      callback(visible);
    });
  }

  @override
  void didChangeDependencies() {
    super.didChangeDependencies();
    if (_modeInitialized) return;
    _modeInitialized = true;
    final width = MediaQuery.sizeOf(context).width;
    final settings = SettingsScope.of(context);
    _is2D =
        settings.inputModeFor(compact: OdeBreakpoints.isCompact(width)) == '2d';
    // On desktop the Home page opens directly into the Quick Solve input so a
    // reader can start typing without clicking first. Phones and tablets keep
    // the focus-gated keyboard; no software keyboard should pop up on launch.
    if (!_isMobilePlatform) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (!mounted) return;
        if (_editorFocus.hasFocus || _textFocus.hasFocus) return;
        final route = ModalRoute.of(context);
        if (route != null && !route.isCurrent) return;
        _focusInput();
      });
    }
  }

  @override
  void dispose() {
    if (_reportedKeyboard) {
      _reportedKeyboard = false;
      final callback = widget.onKeyboardVisibilityChanged;
      if (callback != null) {
        WidgetsBinding.instance.addPostFrameCallback((_) => callback(false));
      }
    }
    _editorController.removeListener(_syncToPlain);
    _plainController.removeListener(_syncFromPlain);
    _editorFocus.removeListener(_onFocusChanged);
    _textFocus.removeListener(_onFocusChanged);
    _plainController.dispose();
    _editorController.dispose();
    _textFocus.dispose();
    _editorFocus.dispose();
    super.dispose();
  }

  void _syncToPlain() {
    if (!_is2D) return;
    final canonical = _editorController.canonicalText;
    if (_plainController.text == canonical) return;
    _syncing = true;
    _plainController.value = TextEditingValue(
      text: canonical,
      selection: TextSelection.collapsed(offset: canonical.length),
    );
    _syncing = false;
  }

  void _syncFromPlain() {
    if (_syncing || !_is2D) return;
    final text = _plainController.text;
    if (text.trim().isEmpty) {
      if (!_editorController.root.isEmpty) _editorController.clear();
      return;
    }
    if (text == _editorController.canonicalText) return;
    _editorController.loadFromCanonical(text);
  }

  void _applyMode(bool twoD, {bool persist = true}) {
    if (_is2D == twoD) return;
    setState(() => _is2D = twoD);
    if (twoD) {
      final text = _plainController.text.trim();
      if (text.isEmpty) {
        if (!_editorController.root.isEmpty) _editorController.clear();
      } else if (text != _editorController.canonicalText) {
        _editorController.loadFromCanonical(text);
      }
    } else {
      final canonical = _editorController.canonicalText;
      if (canonical != _plainController.text) {
        _syncing = true;
        _plainController.text = canonical;
        _syncing = false;
      }
    }
    if (persist) {
      final settings = SettingsScope.of(context);
      unawaited(settings.setInputMode(twoD ? '2d' : 'text'));
    }
  }

  Future<void> _submit() async {
    final raw = _is2D ? _editorController.canonicalText : _plainController.text;
    final text = raw.trim();
    if (text.isEmpty) {
      _focusInput();
      return;
    }
    final l = widget.l10n;
    final engine = widget.engine;
    final generation = ++_solveGeneration;
    // Collapse the custom keyboard so the inline answer has room to appear.
    _editorFocus.unfocus();
    _textFocus.unfocus();
    if (engine == null) {
      setState(() {
        _solving = false;
        _result = null;
        _resultProblem = text;
        _solveError = widget.engineError ?? l.t(I18nKeys.ui_engine_error);
      });
      return;
    }
    setState(() {
      _solving = true;
      _result = null;
      _resultProblem = text;
      _solveError = null;
    });
    SolveResult? result;
    String? error;
    var cancelled = false;
    try {
      final lang = l.isFa ? 'fa' : 'en';
      // Share the notebook's differential-equation routing: the universal
      // kernel treats bare y' / y'' notation as an algebraic unknown.
      final differential = NativeKernelClient.differentialRoute(text);
      // A bare matrix literal is a matrix value, not a scalar expression; the
      // notebook routes it through the determinant/matrix topic and Quick
      // Solve keeps the same answer inline.
      final matrix = NativeKernelClient.matrixLiteralPayload(text);
      if (differential?.mode == 'ode') {
        result = await engine.solveOdeAsync(differential!.input, lang: lang);
      } else if (differential?.mode == 'pde') {
        result = await engine.solveAsync({
          'mode': 'pde',
          'input': differential!.input,
          'lang': lang,
        });
      } else if (matrix != null) {
        result = await engine.topicAsync(
          'linalg_det',
          params: {'matrix': matrix},
          lang: lang,
        );
      } else {
        result = await engine.solveAnythingAsync(text, lang: lang);
      }
    } catch (e) {
      final failure = engineFailureMessage(e, l);
      if (failure == null) {
        cancelled = true;
      } else {
        error = failure;
      }
    }
    if (!mounted || generation != _solveGeneration) return;
    if (cancelled) {
      setState(() {
        _solving = false;
        _result = null;
        _resultProblem = null;
        _solveError = null;
      });
      return;
    }
    setState(() {
      _solving = false;
      _result = error == null ? result : null;
      _solveError = error;
    });
    if (OdeBreakpoints.isCompact(MediaQuery.sizeOf(context).width)) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (!mounted) return;
        final resultContext = _resultSectionKey.currentContext;
        if (resultContext == null) return;
        unawaited(
          Scrollable.ensureVisible(
            resultContext,
            alignment: 0.06,
            duration: OdeMotion.of(context, OdeMotion.base),
            curve: Curves.easeOutCubic,
          ),
        );
      });
    }
  }

  void _focusInput() {
    if (_is2D) {
      _editorFocus.requestFocus();
    } else {
      _textFocus.requestFocus();
    }
  }

  void _useSystemKeyboard() {
    if (_is2D) _applyMode(false);
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _textFocus.requestFocus();
    });
  }

  /// Runs a keyboard edit and keeps the 2D editor focused so the docked
  /// keyboard stays open across taps.
  void _withEditor(VoidCallback action) {
    action();
    _editorFocus.requestFocus();
  }

  /// Fills the active input with [input] and solves immediately.
  void _runExample(String input) {
    _syncing = true;
    _plainController.value = TextEditingValue(
      text: input,
      selection: TextSelection.collapsed(offset: input.length),
    );
    _syncing = false;
    if (_is2D && _editorController.canonicalText != input) {
      _editorController.loadFromCanonical(input);
    }
    unawaited(_submit());
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final settings = SettingsScope.of(context);
    final width = MediaQuery.sizeOf(context).width;
    final compact = OdeBreakpoints.isCompact(width);
    final desktop = !_isMobilePlatform;
    final preferred = settings.inputModeFor(compact: compact) == '2d';
    if (preferred != _is2D) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted && preferred != _is2D) {
          _applyMode(preferred, persist: false);
        }
      });
    }
    final gutter = OdeBreakpoints.horizontalGutter(width);
    final contentMaxWidth = _quickSolveMaxWidth(width);
    final wide = !compact && width >= OdeBreakpoints.expanded;
    final focused = _editorFocus.hasFocus || _textFocus.hasFocus;
    final keyboardShown = compact && _is2D && _editorFocus.hasFocus;
    _reportKeyboard(keyboardShown);
    final fabVisible =
        settings.showAssistantFloatingButton && width < OdeBreakpoints.medium;
    final examples = <({String labelKey, String input, IconData icon})>[
      (
        labelKey: I18nKeys.ui_example_ode,
        input: "y' = y",
        icon: Icons.functions_rounded,
      ),
      (
        labelKey: I18nKeys.ui_example_integral,
        input: 'integral(x^2, x)',
        icon: Icons.integration_instructions_rounded,
      ),
      (
        labelKey: I18nKeys.ui_example_determinant,
        input: '[[1, 2], [3, 4]]',
        icon: Icons.grid_on_rounded,
      ),
      (
        labelKey: I18nKeys.ui_example_limit,
        input: 'lim(sin(x)/x, x->0)',
        icon: Icons.show_chart_rounded,
      ),
    ];
    return Column(
      key: const ValueKey('solve-home'),
      children: [
        Expanded(
          child: ListView(
            key: const ValueKey('home-scroll'),
            controller: widget.scrollController,
            keyboardDismissBehavior: ScrollViewKeyboardDismissBehavior.onDrag,
            padding: EdgeInsetsDirectional.fromSTEB(
              gutter,
              compact ? 14 : 22,
              gutter,
              fabVisible ? 88 : 48,
            ),
            children: [
              Center(
                child: ConstrainedBox(
                  constraints: BoxConstraints(maxWidth: contentMaxWidth),
                  child: CallbackShortcuts(
                    bindings: <ShortcutActivator, VoidCallback>{
                      const SingleActivator(
                        LogicalKeyboardKey.enter,
                        control: true,
                      ): () =>
                          unawaited(_submit()),
                    },
                    child: Focus(
                      canRequestFocus: false,
                      skipTraversal: true,
                      child: _SolveHero(
                        l10n: l,
                        compact: compact,
                        wide: wide,
                        desktop: desktop,
                        is2D: _is2D,
                        focused: focused,
                        plainController: _plainController,
                        editorController: _editorController,
                        textFocus: _textFocus,
                        editorFocus: _editorFocus,
                        onModeChanged: _applyMode,
                        onSubmit: _submit,
                        tapRegionGroup: _inputTapGroup,
                        onScan: () => widget.onScan(ScanSource.camera),
                        onHandwrite: () => widget.onScan(ScanSource.ink),
                        onOpenNotebook: () => widget.onOpen(kNotebookPage),
                        examples: examples,
                        onExample: _runExample,
                      ),
                    ),
                  ),
                ),
              ),
              if (_solving || _solveError != null || _result != null) ...[
                const SizedBox(height: 16),
                KeyedSubtree(
                  key: _resultSectionKey,
                  child: _HomeResultSection(
                    l10n: l,
                    maxWidth: contentMaxWidth,
                    solving: _solving,
                    error: _solveError,
                    result: _result,
                    problem: _resultProblem,
                    onEditInput: _focusInput,
                    onOpenNotebook: _resultProblem == null
                        ? null
                        : () => widget.onOpenNotebook(_resultProblem!),
                  ),
                ),
              ],
              const SizedBox(height: OdeSpace.xxl),
              _ContinuityStrip(
                l10n: l,
                onSeeAll: widget.onSaved,
                onOpenPage: (page) => widget.onOpen(page),
                onOpenFavorite: (entry) => widget.onOpen(
                  entry.page,
                  seed: entry.input,
                  fields: entry.fields,
                ),
              ),
              const SizedBox(height: OdeSpace.xxxl),
              SectionLabel(l.t(I18nKeys.ui_areas), icon: Icons.grid_view_rounded),
              const SizedBox(height: OdeSpace.md),
              _Areas(l10n: l, onOpen: widget.onOpen),
            ],
          ),
        ),
        if (keyboardShown)
          TapRegion(
            groupId: _inputTapGroup,
            onTapOutside: (_) => _editorFocus.unfocus(),
            child: MathKeyboard(
              l10n: l,
              onInsert: (text) =>
                  _withEditor(() => _editorController.insertText(text)),
              onFraction: () => _withEditor(_editorController.insertFraction),
              onPower: () => _withEditor(_editorController.insertPower),
              onRoot: () => _withEditor(_editorController.insertRoot),
              onBigOp: (op) =>
                  _withEditor(() => _editorController.insertBigOp(op)),
              onBackspace: () => _withEditor(_editorController.backspace),
              onMoveLeft: () => _withEditor(_editorController.moveLeft),
              onMoveRight: () => _withEditor(_editorController.moveRight),
              onToggleSystemKeyboard: _useSystemKeyboard,
              onDismiss: _editorFocus.unfocus,
            ),
          ),
      ],
    );
  }
}

/// The focused Quick Solve hero card: prompt, 2D/Text toggle, input, primary
/// Solve action, input path bar, and one-tap example chips.
class _SolveHero extends StatelessWidget {
  const _SolveHero({
    required this.l10n,
    required this.compact,
    required this.wide,
    required this.desktop,
    required this.is2D,
    required this.focused,
    required this.plainController,
    required this.editorController,
    required this.textFocus,
    required this.editorFocus,
    required this.onModeChanged,
    required this.onSubmit,
    required this.tapRegionGroup,
    required this.onScan,
    required this.onHandwrite,
    required this.onOpenNotebook,
    required this.examples,
    required this.onExample,
  });

  final L10n l10n;
  final bool compact;
  final bool wide;
  final bool desktop;
  final bool is2D;
  final bool focused;
  final TextEditingController plainController;
  final MathEditorController editorController;
  final FocusNode textFocus;
  final FocusNode editorFocus;
  final ValueChanged<bool> onModeChanged;
  final VoidCallback onSubmit;
  final Object tapRegionGroup;
  final VoidCallback onScan;
  final VoidCallback onHandwrite;
  final VoidCallback onOpenNotebook;
  final List<({String labelKey, String input, IconData icon})> examples;
  final ValueChanged<String> onExample;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = l10n;
    final body = Theme.of(context).textTheme;
    return AnimatedContainer(
      key: const ValueKey('solve-hero'),
      duration: OdeMotion.of(context, OdeMotion.fast),
      curve: Curves.easeOutCubic,
      decoration: BoxDecoration(
        borderRadius: BorderRadius.circular(OdeRadius.xl),
        boxShadow: [
          BoxShadow(
            color: c.accent.withValues(alpha: focused ? 0.12 : 0.04),
            blurRadius: focused ? 18 : 10,
            offset: const Offset(0, 4),
          ),
        ],
      ),
      child: SoftCard(
        padding: EdgeInsets.all(
          compact
              ? 14
              : wide
              ? 32
              : 24,
        ),
        color: c.card,
        borderColor: focused ? c.accent.withValues(alpha: 0.62) : c.line,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Container(
                  width: compact
                      ? 36
                      : wide
                      ? 48
                      : 42,
                  height: compact
                      ? 36
                      : wide
                      ? 48
                      : 42,
                  decoration: BoxDecoration(
                    color: c.accentSoft,
                    borderRadius: BorderRadius.circular(12),
                    border: Border.all(color: c.accent.withValues(alpha: 0.35)),
                  ),
                  child: Icon(
                    Icons.auto_awesome_rounded,
                    size: compact
                        ? 18
                        : wide
                        ? 24
                        : 21,
                    color: c.accent,
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        l.t(I18nKeys.ui_solve),
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: body.titleLarge?.copyWith(
                          fontWeight: FontWeight.w800,
                          height: 1.2,
                        ),
                      ),
                      const SizedBox(height: 3),
                      Text(
                        l.t(I18nKeys.ui_solve_subtitle),
                        maxLines: compact ? 3 : 2,
                        overflow: TextOverflow.ellipsis,
                        style: body.bodySmall?.copyWith(
                          color: c.muted,
                          height: 1.4,
                        ),
                      ),
                    ],
                  ),
                ),
                const SizedBox(width: 8),
                _InputModeToggle(l10n: l, is2D: is2D, onChanged: onModeChanged),
              ],
            ),
            SizedBox(
              height: compact
                  ? 14
                  : wide
                  ? 20
                  : 18,
            ),
            if (is2D)
              TapRegion(
                groupId: tapRegionGroup,
                child: KeyedSubtree(
                  key: const ValueKey('solve-2d-input'),
                  child: MathEditorView(
                    controller: editorController,
                    focusNode: editorFocus,
                    fontSize: compact
                        ? 21
                        : wide
                        ? 28
                        : 24,
                    onSubmitted: onSubmit,
                    showPalette: !compact,
                    semanticsLabel: l.t(I18nKeys.ui_editor_2d),
                  ),
                ),
              )
            else
              KeyedSubtree(
                key: const ValueKey('solve-text-input'),
                child: MathInputField(
                  controller: plainController,
                  l10n: l,
                  hint: l.t(I18nKeys.ui_solve_hint),
                  focusNode: textFocus,
                  compact: true,
                  fontSize: wide ? 20 : OdeType.title,
                  onSubmitted: (_) => onSubmit(),
                ),
              ),
            const SizedBox(height: 8),
            _SyntaxHint(
              l10n: l,
              ode: examples[0].input,
              integral: examples[1].input,
              limit: examples[3].input,
            ),
            const SizedBox(height: 12),
            if (compact)
              FilledButton.icon(
                key: const ValueKey('solve-submit'),
                onPressed: onSubmit,
                style: FilledButton.styleFrom(
                  minimumSize: const Size.fromHeight(48),
                ),
                icon: const Icon(Icons.auto_awesome_rounded, size: 18),
                label: Text(
                  l.t(I18nKeys.ui_solve),
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                ),
              )
            else
              Row(
                children: [
                  Expanded(
                    child: FilledButton.icon(
                      key: const ValueKey('solve-submit'),
                      onPressed: onSubmit,
                      style: FilledButton.styleFrom(
                        minimumSize: const Size.fromHeight(48),
                      ),
                      icon: const Icon(Icons.auto_awesome_rounded, size: 18),
                      label: Text(
                        l.t(I18nKeys.ui_solve),
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                      ),
                    ),
                  ),
                  const SizedBox(width: 10),
                  Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 8,
                      vertical: 5,
                    ),
                    decoration: BoxDecoration(
                      color: c.cardAlt,
                      borderRadius: BorderRadius.circular(OdeRadius.sm),
                      border: Border.all(
                        color: c.line,
                        width: OdeBorder.hairline,
                      ),
                    ),
                    child: Row(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Text(
                          'Ctrl',
                          textDirection: TextDirection.ltr,
                          style: TextStyle(
                            fontFamily: 'SpaceGrotesk',
                            fontSize: OdeType.micro,
                            fontWeight: FontWeight.w600,
                            color: c.muted,
                          ),
                        ),
                        Padding(
                          padding: const EdgeInsets.symmetric(horizontal: 4),
                          child: Text(
                            '+',
                            textDirection: TextDirection.ltr,
                            style: TextStyle(
                              fontFamily: 'SpaceGrotesk',
                              fontSize: OdeType.micro,
                              color: c.muted,
                            ),
                          ),
                        ),
                        Text(
                          '↵',
                          textDirection: TextDirection.ltr,
                          style: TextStyle(
                            fontFamily: 'SpaceGrotesk',
                            fontSize: OdeType.micro,
                            fontWeight: FontWeight.w600,
                            color: c.muted,
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            const SizedBox(height: 12),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                _PathAction(
                  key: const ValueKey('solve-action-scan'),
                  icon: Icons.photo_camera_outlined,
                  label: l.t(I18nKeys.ui_action_scan),
                  onTap: onScan,
                ),
                _PathAction(
                  key: const ValueKey('solve-action-handwrite'),
                  icon: Icons.draw_outlined,
                  label: l.t(I18nKeys.ui_action_handwrite),
                  onTap: onHandwrite,
                ),
                _PathAction(
                  key: const ValueKey('solve-action-notebook'),
                  icon: Icons.menu_book_outlined,
                  label: l.t(I18nKeys.ui_open_full_notebook),
                  onTap: onOpenNotebook,
                ),
              ],
            ),
            const SizedBox(height: 14),
            Divider(color: c.line, height: 1),
            const SizedBox(height: 12),
            Text(
              l.t(I18nKeys.ui_quick_examples),
              style: body.bodySmall?.copyWith(
                color: c.muted,
                fontWeight: FontWeight.w700,
              ),
            ),
            const SizedBox(height: 8),
            Wrap(
              key: const ValueKey('solve-examples'),
              spacing: 6,
              runSpacing: 6,
              children: [
                for (var i = 0; i < examples.length; i++)
                  _ExampleChip(
                    key: ValueKey('solve-example-$i'),
                    icon: examples[i].icon,
                    label: l.t(examples[i].labelKey),
                    preview: examples[i].input,
                    onTap: () => onExample(examples[i].input),
                  ),
              ],
            ),
          ],
        ),
      ),
    );
  }
}

/// Inline Quick Solve answer shown directly under the hero card, with the two
/// next steps a reader usually wants: open in the notebook or explain it.
class _HomeResultSection extends StatelessWidget {
  const _HomeResultSection({
    required this.l10n,
    required this.maxWidth,
    required this.solving,
    required this.error,
    required this.result,
    required this.problem,
    required this.onEditInput,
    required this.onOpenNotebook,
  });

  final L10n l10n;
  final double maxWidth;
  final bool solving;
  final String? error;
  final SolveResult? result;
  final String? problem;
  final VoidCallback onEditInput;
  final VoidCallback? onOpenNotebook;

  List<String> _seedSteps(StepView step) {
    String resolve(String raw, String key) {
      if (raw.trim().isNotEmpty) return raw.trim();
      if (key.isNotEmpty && l10n.has(key)) return l10n.t(key, step.params);
      return '';
    }

    final parts = <String>[
      resolve(step.title, step.titleKey),
      resolve(step.note, step.noteKey),
      step.math?.plain ?? '',
      step.noteMath?.plain ?? '',
    ].where((part) => part.trim().isNotEmpty).toList();
    return parts.map((part) => part.trim()).toList();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = l10n;
    final assistant = AssistantActionsScope.maybeOf(context);
    final solved = result;
    final canExplain = assistant != null && solved != null && solved.ok;
    return Center(
      child: ConstrainedBox(
        constraints: BoxConstraints(maxWidth: maxWidth),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            if (solving)
              Container(
                key: const ValueKey('home-solving'),
                padding: const EdgeInsets.symmetric(
                  horizontal: 16,
                  vertical: 14,
                ),
                decoration: BoxDecoration(
                  color: c.card,
                  borderRadius: BorderRadius.circular(OdeRadius.lg),
                  border: Border.all(color: c.line, width: OdeBorder.hairline),
                ),
                child: Row(
                  children: [
                    const SizedBox(
                      width: 18,
                      height: 18,
                      child: CircularProgressIndicator(strokeWidth: 2),
                    ),
                    const SizedBox(width: 12),
                    Expanded(
                      child: Text(
                        l.t(I18nKeys.ui_solving),
                        style: Theme.of(context).textTheme.bodyMedium
                            ?.copyWith(color: c.muted),
                      ),
                    ),
                  ],
                ),
              ),
            if (error != null)
              ErrorBanner(
                key: const ValueKey('home-solve-error'),
                title: l.t(I18nKeys.ui_not_solved),
                message: error!,
                onRetry: onEditInput,
                retryLabel: l.t(I18nKeys.ui_edit_input),
              ),
            if (solved != null)
              Column(
                key: const ValueKey('home-result'),
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Wrap(
                    alignment: WrapAlignment.spaceBetween,
                    crossAxisAlignment: WrapCrossAlignment.center,
                    spacing: 10,
                    runSpacing: 8,
                    children: [
                      SectionLabel(
                        l.t(I18nKeys.ui_answer),
                        icon: Icons.auto_awesome_rounded,
                      ),
                      Wrap(
                        spacing: 8,
                        runSpacing: 6,
                        children: [
                          if (onOpenNotebook != null)
                            OutlinedButton.icon(
                              key: const ValueKey('home-open-notebook'),
                              onPressed: onOpenNotebook,
                              icon: const Icon(
                                Icons.note_add_outlined,
                                size: 18,
                              ),
                              label: Text(l.t(I18nKeys.ui_open_in_notebook)),
                              style: OutlinedButton.styleFrom(
                                minimumSize: const Size(0, OdeTarget.min),
                                padding: const EdgeInsets.symmetric(
                                  horizontal: OdeSpace.md,
                                ),
                              ),
                            ),
                          if (canExplain)
                            OutlinedButton.icon(
                              key: const ValueKey('home-explain-assistant'),
                              onPressed: () {
                                assistant.onExplain(
                                  AssistantExplainRequest(
                                    problem: (problem ?? '').trim(),
                                    steps: [
                                      for (final step in solved.steps)
                                        ..._seedSteps(step),
                                    ],
                                    result:
                                        solved.solution?.plain ?? solved.error,
                                    workbench: solved.mode,
                                    typeLabel: l.isFa
                                        ? solved.typeFa
                                        : solved.typeEn,
                                  ),
                                );
                              },
                              icon: const Icon(
                                Icons.psychology_alt_rounded,
                                size: 18,
                              ),
                              label: Text(l.t(I18nKeys.assistant_explain_with)),
                              style: OutlinedButton.styleFrom(
                                minimumSize: const Size(0, OdeTarget.min),
                                padding: const EdgeInsets.symmetric(
                                  horizontal: OdeSpace.md,
                                ),
                              ),
                            ),
                        ],
                      ),
                    ],
                  ),
                  const SizedBox(height: 10),
                  ResultView(
                    result: solved,
                    l10n: l,
                    problem: problem,
                    onEditInput: onEditInput,
                    showScopeActions: false,
                  ),
                ],
              ),
          ],
        ),
      ),
    );
  }
}

class _InputModeToggle extends StatelessWidget {
  const _InputModeToggle({
    required this.l10n,
    required this.is2D,
    required this.onChanged,
  });

  final L10n l10n;
  final bool is2D;
  final ValueChanged<bool> onChanged;

  @override
  Widget build(BuildContext context) {
    return SegmentedButton<bool>(
      showSelectedIcon: false,
      style: const ButtonStyle(
        minimumSize: WidgetStatePropertyAll(Size(48, 48)),
        tapTargetSize: MaterialTapTargetSize.padded,
        visualDensity: VisualDensity.standard,
      ),
      segments: [
        ButtonSegment(
          value: true,
          label: Tooltip(
            message: l10n.t(I18nKeys.ui_editor_2d),
            child: Icon(
              Icons.functions_rounded,
              size: 18,
              key: const ValueKey('solve-mode-2d'),
            ),
          ),
        ),
        ButtonSegment(
          value: false,
          label: Tooltip(
            message: l10n.t(I18nKeys.ui_editor_text),
            child: Icon(
              Icons.keyboard_alt_outlined,
              size: 18,
              key: const ValueKey('solve-mode-text'),
            ),
          ),
        ),
      ],
      selected: {is2D},
      onSelectionChanged: (value) => onChanged(value.first),
    );
  }
}

/// Quiet inline syntax hint: shows a few tested inputs without blocking the
/// editor or opening a dialog.
class _SyntaxHint extends StatelessWidget {
  const _SyntaxHint({
    required this.l10n,
    required this.ode,
    required this.integral,
    required this.limit,
  });

  final L10n l10n;
  final String ode;
  final String integral;
  final String limit;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      key: const ValueKey('solve-syntax-hint'),
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Padding(
          padding: const EdgeInsets.only(top: 2),
          child: Icon(
            Icons.lightbulb_outline_rounded,
            size: 15,
            color: c.muted,
          ),
        ),
        const SizedBox(width: 6),
        Expanded(
          child: Text(
            l10n.t(I18nKeys.ui_solve_syntax_hint, {
              'ode': ode,
              'integral': integral,
              'limit': limit,
            }),
            style: Theme.of(context).textTheme.bodySmall?.copyWith(
              color: c.muted,
              height: 1.35,
            ),
          ),
        ),
      ],
    );
  }
}

/// One tonal pill action inside the Quick Solve hero.
class _PathAction extends StatelessWidget {
  const _PathAction({
    super.key,
    required this.icon,
    required this.label,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      button: true,
      label: label,
      child: OdeTapSurface(
        onTap: onTap,
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        color: c.cardAlt,
        hoverColor: c.accentSoft,
        childBuilder: (context, hovered, focused) => Container(
          constraints: const BoxConstraints(minHeight: 48),
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(OdeRadius.pill),
            border: Border.all(
              color: (hovered || focused)
                  ? c.accent.withValues(alpha: 0.42)
                  : c.line,
              width: OdeBorder.hairline,
            ),
          ),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(
                icon,
                size: 17,
                color: (hovered || focused) ? c.accent : c.muted,
              ),
              const SizedBox(width: 7),
              Flexible(
                child: Text(
                  label,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: Theme.of(context).textTheme.bodySmall?.copyWith(
                    color: (hovered || focused) ? c.accent : c.text,
                    fontWeight: FontWeight.w600,
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

/// One compact clickable math example. Tapping fills the hero input and solves.
class _ExampleChip extends StatelessWidget {
  const _ExampleChip({
    super.key,
    required this.icon,
    required this.label,
    required this.preview,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final String preview;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Tooltip(
      message: preview,
      child: Semantics(
        button: true,
        label: label,
        child: OdeTapSurface(
          onTap: onTap,
          borderRadius: BorderRadius.circular(OdeRadius.pill),
          color: Colors.transparent,
          hoverColor: Colors.transparent,
          focusColor: Colors.transparent,
          splashColor: Colors.transparent,
          childBuilder: (context, hovered, focused) {
            final active = hovered || focused;
            return SizedBox(
              height: OdeTarget.min,
              child: Center(
                widthFactor: 1,
                child: Container(
                  key: const ValueKey('solve-example-visual'),
                  padding: const EdgeInsets.symmetric(
                    horizontal: 9,
                    vertical: 5,
                  ),
                  decoration: BoxDecoration(
                    color: active ? c.accentSoft : c.card,
                    borderRadius: BorderRadius.circular(OdeRadius.pill),
                    border: Border.all(
                      color: active ? c.accent.withValues(alpha: 0.42) : c.line,
                      width: OdeBorder.hairline,
                    ),
                  ),
                  child: Row(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Icon(icon, size: 13, color: active ? c.accent : c.muted),
                      const SizedBox(width: 5),
                      Flexible(
                        child: Text(
                          label,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(
                                color: active ? c.accent : c.text,
                                fontWeight: FontWeight.w600,
                                fontSize: OdeType.caption,
                                height: 1.2,
                              ),
                        ),
                      ),
                    ],
                  ),
                ),
              ),
            );
          },
        ),
      ),
    );
  }
}

/// Conditional resume strip: pinned tools and recent saved problems. Hidden
/// completely when there is nothing to resume, so an empty Home stays calm.
class _ContinuityStrip extends StatelessWidget {
  const _ContinuityStrip({
    required this.l10n,
    required this.onSeeAll,
    required this.onOpenPage,
    required this.onOpenFavorite,
  });

  final L10n l10n;
  final VoidCallback onSeeAll;
  final ValueChanged<int> onOpenPage;
  final ValueChanged<LibraryEntry> onOpenFavorite;

  @override
  Widget build(BuildContext context) {
    final settings = SettingsScope.of(context);
    final nav = _flattenNav(_navSections(l10n));
    final byPage = <int, _DrawerEntry>{
      for (final entry in nav)
        if (entry.index != null) entry.index!: entry,
    };
    final pinned = <int>[];
    for (final page in settings.moduleFavorites) {
      if (byPage.containsKey(page) && !pinned.contains(page)) pinned.add(page);
      if (pinned.length >= 6) break;
    }
    final saved = settings.favorites.take(6).toList();
    if (pinned.isEmpty && saved.isEmpty) return const SizedBox.shrink();

    final c = context.colors;
    final width = MediaQuery.sizeOf(context).width;
    final compact = OdeBreakpoints.isCompact(width);
    final cards = <Widget>[
      for (final page in pinned)
        _ContinuityCard(
          key: ValueKey('home-pin-$page'),
          icon: byPage[page]!.icon,
          title: byPage[page]!.label,
          subtitle: byPage[page]!.hint ?? l10n.t(I18nKeys.ui_pinned),
          meta: l10n.t(I18nKeys.ui_pinned),
          tint: c.accentSoft,
          onTap: () => onOpenPage(page),
        ),
      for (final entry in saved)
        _ContinuityCard(
          key: ValueKey('home-saved-${entry.page}-${entry.at}'),
          icon: byPage[entry.page]?.icon ?? Icons.functions_rounded,
          title: entry.input.trim().isEmpty
              ? l10n.t(I18nKeys.ui_saved_problem)
              : entry.input,
          subtitle: entry.answer,
          meta: l10n.t(I18nKeys.ui_saved_problem),
          tint: c.accentAltSoft,
          onTap: () => onOpenFavorite(entry),
        ),
    ];
    final body = compact
        ? SizedBox(
            height: 104,
            child: ListView.separated(
              scrollDirection: Axis.horizontal,
              padding: EdgeInsets.zero,
              itemCount: cards.length,
              separatorBuilder: (_, _) => const SizedBox(width: 10),
              itemBuilder: (_, index) =>
                  SizedBox(width: 230, child: cards[index]),
            ),
          )
        : LayoutBuilder(
            builder: (context, constraints) {
              const gap = 14.0;
              final columns = (constraints.maxWidth / 300).floor().clamp(1, 4);
              final itemWidth =
                  (constraints.maxWidth - gap * (columns - 1)) / columns;
              return Wrap(
                spacing: gap,
                runSpacing: gap,
                children: [
                  for (final card in cards)
                    SizedBox(width: itemWidth, child: card),
                ],
              );
            },
          );
    return Column(
      key: const ValueKey('home-continuity'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Expanded(
              child: SectionLabel(
                l10n.t(I18nKeys.ui_continuity_title),
                icon: Icons.history_rounded,
              ),
            ),
            if (saved.isNotEmpty || pinned.isNotEmpty)
              TextButton(
                onPressed: onSeeAll,
                child: Text(l10n.t(I18nKeys.ui_see_all)),
              ),
          ],
        ),
        const SizedBox(height: OdeSpace.md),
        body,
      ],
    );
  }
}

class _ContinuityCard extends StatelessWidget {
  const _ContinuityCard({
    super.key,
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.meta,
    required this.tint,
    required this.onTap,
  });

  final IconData icon;
  final String title;
  final String subtitle;
  final String meta;
  final Color tint;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.lg);
    return OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      color: c.card,
      hoverColor: c.accent.withValues(alpha: 0.04),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return Container(
          padding: const EdgeInsets.all(12),
          decoration: BoxDecoration(
            borderRadius: radius,
            border: Border.all(
              color: active ? c.accent.withValues(alpha: 0.42) : c.line,
              width: OdeBorder.hairline,
            ),
          ),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 32,
                height: 32,
                decoration: BoxDecoration(
                  color: tint,
                  borderRadius: BorderRadius.circular(10),
                  border: Border.all(
                    color: c.accent.withValues(alpha: 0.22),
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(icon, size: 17, color: c.accent),
              ),
              const SizedBox(width: 10),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Text(
                      title,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodySmall?.copyWith(
                        color: active ? c.accent : c.text,
                        fontWeight: FontWeight.w700,
                        height: 1.25,
                      ),
                    ),
                    if (subtitle.trim().isNotEmpty) ...[
                      const SizedBox(height: 3),
                      Text(
                        subtitle,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.muted,
                          fontSize: OdeType.micro,
                          height: 1.3,
                        ),
                      ),
                    ],
                    const SizedBox(height: 4),
                    Text(
                      meta,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodySmall?.copyWith(
                        color: c.muted,
                        fontSize: OdeType.micro,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
        );
      },
    );
  }
}

/// Seven mathematical domains, generated 1:1 from the Tools branches so the
/// two surfaces never drift apart. Responsive: 1 column under 400 dp, 2 on
/// phones/tablets, 3 on expanded desktop and 4 on ultrawide.
class _Areas extends StatelessWidget {
  const _Areas({required this.l10n, required this.onOpen});

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final destinations = <String, int>{
      'calculus': kCalculusHomePage,
      'de': kDeHomePage,
      'linalg': 1,
      'geometry': kGeometryHomePage,
      'discrete': kDiscreteHomePage,
      'probability': kProbabilityHomePage,
      'visual3d': kVisual3dHomePage,
    };
    Color toneFor(String id) => switch (id) {
      'calculus' => c.warning,
      'de' => c.accent,
      'linalg' => c.success,
      'geometry' => c.creative,
      'discrete' => c.accentAlt,
      'probability' => c.info,
      _ => c.accentAlt,
    };
    final branches = _toolsBranches(l10n);
    final areas = <_Area>[
      for (final branch in branches)
        _Area(
          icon: branch.icon,
          title: branch.title,
          blurb: branch.blurb ?? '',
          tone: toneFor(branch.id),
          toolCount: _flattenNav(branch.children)
              .where((entry) => entry.index != null)
              .length,
          onTap: () => onOpen(destinations[branch.id] ?? 0),
        ),
    ];
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        const gap = 14.0;
        final columns = width < 400
            ? 1
            : width < 700
            ? 2
            : width < 1200
            ? 3
            : 4;
        final itemWidth = (width - gap * (columns - 1)) / columns;
        return Wrap(
          key: const ValueKey('home-areas'),
          spacing: gap,
          runSpacing: gap,
          children: [
            for (var i = 0; i < areas.length; i++)
              SizedBox(
                key: ValueKey('home-area-$i'),
                width: itemWidth,
                child: _AreaCard(
                  area: areas[i],
                  l10n: l10n,
                  compact: width < 400,
                ),
              ),
          ],
        );
      },
    );
  }
}

class _Area {
  const _Area({
    required this.icon,
    required this.title,
    required this.blurb,
    required this.tone,
    required this.toolCount,
    required this.onTap,
  });

  final IconData icon;
  final String title;
  final String blurb;
  final Color tone;
  final int toolCount;
  final VoidCallback onTap;
}

class _AreaCard extends StatelessWidget {
  const _AreaCard({
    required this.area,
    required this.l10n,
    this.compact = false,
  });

  final _Area area;
  final L10n l10n;
  final bool compact;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.lg);
    final body = Theme.of(context).textTheme;
    final scale = MediaQuery.textScalerOf(context).scale(1);
    final blurbLines = scale >= 1.8 ? 4 : (scale >= 1.3 ? 3 : 2);
    final blurbStyle = body.bodySmall?.copyWith(color: c.muted, height: 1.45);
    return OdeTapSurface(
      onTap: area.onTap,
      borderRadius: radius,
      color: c.card,
      hoverColor: c.accent.withValues(alpha: 0.03),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return AnimatedContainer(
          duration: OdeMotion.of(context, OdeMotion.fast),
          curve: Curves.easeOutCubic,
          constraints: const BoxConstraints(minHeight: 132),
          padding: EdgeInsets.all(compact ? 14 : 16),
          decoration: BoxDecoration(
            color: active ? c.cardAlt : Colors.transparent,
            borderRadius: radius,
            border: Border.all(
              color: active ? c.accent.withValues(alpha: 0.42) : c.line,
              width: OdeBorder.hairline,
            ),
          ),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Container(
                    width: 38,
                    height: 38,
                    decoration: BoxDecoration(
                      color: c.accentSoft,
                      borderRadius: BorderRadius.circular(11),
                      border: Border.all(
                        color: area.tone.withValues(alpha: 0.3),
                        width: OdeBorder.hairline,
                      ),
                    ),
                    child: Icon(area.icon, size: 20, color: area.tone),
                  ),
                  const SizedBox(width: 10),
                  Expanded(
                    child: Padding(
                      padding: const EdgeInsets.only(top: 2),
                      child: Text(
                        area.title,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                        style: body.titleSmall?.copyWith(
                          fontWeight: FontWeight.w700,
                          letterSpacing: -0.1,
                          height: 1.2,
                          color: active ? c.accent : c.text,
                        ),
                      ),
                    ),
                  ),
                  const SizedBox(width: 6),
                  AnimatedSlide(
                    offset: active ? const Offset(0.12, 0) : Offset.zero,
                    duration: OdeMotion.of(context, OdeMotion.fast),
                    curve: Curves.easeOutCubic,
                    child: Icon(
                      Icons.arrow_forward_rounded,
                      size: 17,
                      color: active ? c.accent : c.muted,
                    ),
                  ),
                ],
              ),
              if (area.blurb.trim().isNotEmpty) ...[
                const SizedBox(height: 10),
                Stack(
                  children: [
                    Text(
                      area.blurb,
                      maxLines: blurbLines,
                      overflow: TextOverflow.ellipsis,
                      style: blurbStyle,
                    ),
                    Visibility(
                      visible: false,
                      maintainSize: true,
                      maintainAnimation: true,
                      maintainState: true,
                      child: Text(
                        List.filled(blurbLines, 'M').join('\n'),
                        maxLines: blurbLines,
                        style: blurbStyle,
                      ),
                    ),
                  ],
                ),
              ],
              const SizedBox(height: 10),
              Container(
                padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
                decoration: BoxDecoration(
                  color: c.cardAlt,
                  borderRadius: BorderRadius.circular(OdeRadius.pill),
                  border: Border.all(color: c.line, width: OdeBorder.hairline),
                ),
                child: Text(
                  l10n.t(I18nKeys.ui_tool_count, {'count': '${area.toolCount}'}),
                  style: body.bodySmall?.copyWith(
                    fontSize: OdeType.micro,
                    fontWeight: FontWeight.w600,
                    color: c.muted,
                  ),
                ),
              ),
            ],
          ),
        );
      },
    );
  }
}

/// A wide tool row used by the Tools hub link grid.
class _WideCard extends StatelessWidget {
  const _WideCard({
    required this.page,
    required this.l10n,
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.onTap,
  });

  final int page;
  final L10n l10n;
  final IconData icon;
  final String title;
  final String subtitle;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    final saved = settings.isModuleFavorite(page);
    return _HoverSurface(
      onTap: onTap,
      radius: 16,
      childBuilder: (context, hovered) => ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 86),
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(14, 14, 8, 14),
          child: Row(
            children: [
              Container(
                width: 40,
                height: 40,
                decoration: BoxDecoration(
                  color: hovered ? c.accentSoft : c.cardAlt,
                  borderRadius: BorderRadius.circular(11),
                  border: Border.all(
                    color: hovered
                        ? c.accent.withValues(alpha: 0.45)
                        : c.accent.withValues(alpha: 0.16),
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(icon, color: c.accent, size: 20),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Text(
                      title,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.titleMedium?.copyWith(
                        fontSize: OdeType.title,
                        fontWeight: FontWeight.w700,
                        color: hovered ? c.accent : c.text,
                      ),
                    ),
                    const SizedBox(height: 4),
                    MathText(
                      subtitle,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodySmall?.copyWith(
                        fontSize: OdeType.caption,
                        color: c.muted,
                        height: 1.35,
                      ),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 4),
              IconButton(
                tooltip: saved
                    ? l10n.t(I18nKeys.ui_remove_from_favorites)
                    : l10n.t(I18nKeys.ui_add_to_favorites),
                onPressed: () => settings.toggleModuleFavorite(page),
                icon: Icon(
                  saved
                      ? Icons.bookmark_rounded
                      : Icons.bookmark_border_rounded,
                  size: 18,
                  color: saved ? c.accent : c.muted,
                ),
                padding: EdgeInsets.zero,
                constraints: const BoxConstraints.tightFor(
                  width: 40,
                  height: 40,
                ),
              ),
              Container(
                width: 28,
                height: 28,
                decoration: BoxDecoration(
                  color: hovered ? c.accentSoft : Colors.transparent,
                  shape: BoxShape.circle,
                ),
                child: Icon(
                  Icons.arrow_forward_rounded,
                  size: 16,
                  color: hovered ? c.accent : c.muted,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

/// A card that lifts and glows slightly on pointer hover, and shows the same
/// accent treatment plus a focus ring for keyboard users.
class _HoverSurface extends StatefulWidget {
  const _HoverSurface({
    required this.onTap,
    required this.radius,
    required this.childBuilder,
  });

  final VoidCallback onTap;
  final double radius;
  final Widget Function(BuildContext context, bool hovered) childBuilder;

  @override
  State<_HoverSurface> createState() => _HoverSurfaceState();
}

class _HoverSurfaceState extends State<_HoverSurface> {
  bool _hovered = false;
  bool _focused = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final reduceMotion = OdeMotion.of(context, OdeMotion.fast) == Duration.zero;
    final active = _hovered || _focused;
    final radius = BorderRadius.circular(widget.radius);
    return MouseRegion(
      cursor: SystemMouseCursors.click,
      onEnter: (_) => setState(() => _hovered = true),
      onExit: (_) => setState(() => _hovered = false),
      child: AnimatedContainer(
        duration: OdeMotion.of(context, OdeMotion.fast),
        curve: Curves.easeOutCubic,
        transform: Matrix4.translationValues(
          0,
          _hovered && !reduceMotion ? -1 : 0,
          0,
        ),
        decoration: BoxDecoration(
          color: active ? c.cardAlt : c.card,
          borderRadius: radius,
          border: Border.all(
            color: active ? c.accent.withValues(alpha: 0.42) : c.line,
            width: OdeBorder.hairline,
          ),
        ),
        child: Stack(
          fit: StackFit.passthrough,
          children: [
            Material(
              color: Colors.transparent,
              child: InkWell(
                onTap: widget.onTap,
                borderRadius: radius,
                mouseCursor: SystemMouseCursors.click,
                hoverColor: c.accent.withValues(alpha: 0.04),
                focusColor: c.accent.withValues(alpha: 0.10),
                splashColor: c.accent.withValues(alpha: 0.10),
                onFocusChange: (value) {
                  if (mounted && value != _focused) {
                    setState(() => _focused = value);
                  }
                },
                child: widget.childBuilder(context, active),
              ),
            ),
            if (_focused)
              Positioned.fill(
                child: IgnorePointer(
                  child: DecoratedBox(
                    key: const ValueKey('ode-focus-ring'),
                    decoration: BoxDecoration(
                      borderRadius: radius,
                      border: Border.all(
                        color: c.accent,
                        width: OdeBorder.focusRing,
                      ),
                    ),
                  ),
                ),
              ),
          ],
        ),
      ),
    );
  }
}
