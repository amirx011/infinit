part of '../../main.dart';

// --------------------------------------------------------------------- home

/// Saved problems kept in the local library, as a fluid card grid.
class _RecentCalculationsSection extends StatelessWidget {
  const _RecentCalculationsSection({
    required this.l10n,
    required this.onOpen,
    this.onSeeAll,
  });

  final L10n l10n;
  final ValueChanged<LibraryEntry> onOpen;
  final VoidCallback? onSeeAll;

  @override
  Widget build(BuildContext context) {
    final settings = SettingsScope.of(context);
    final favorites = settings.favorites.take(6).toList();
    final nav = _flattenNav(_navSections(l10n));

    _DrawerEntry? entryFor(int page) {
      if (page == kUniversalSolverPage || page == kNotebookPage) {
        return _DrawerEntry.link(
          index: kNotebookPage,
          icon: Icons.menu_book_outlined,
          label: l10n.t('ui.notebook'),
        );
      }
      for (final entry in nav) {
        if (entry.index == page) return entry;
      }
      return null;
    }

    final c = context.colors;
    return Column(
      key: const ValueKey('home-recent'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Expanded(
              child: SectionLabel(
                l10n.t('ui.saved_problems'),
                icon: Icons.bookmark_rounded,
              ),
            ),
            if (favorites.isNotEmpty && onSeeAll != null)
              TextButton(
                onPressed: onSeeAll,
                child: Text(l10n.t('ui.see_all')),
              ),
          ],
        ),
        const SizedBox(height: 10),
        if (favorites.isEmpty)
          SoftCard(
            padding: const EdgeInsets.all(14),
            child: Row(
              children: [
                Icon(Icons.bookmark_border_rounded, size: 18, color: c.muted),
                const SizedBox(width: 10),
                Expanded(
                  child: Text(
                    l10n.t('ui.recent_empty'),
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(color: c.muted, height: 1.4),
                  ),
                ),
              ],
            ),
          )
        else
          _HomeCardGrid(
            key: const ValueKey('home-recent-grid'),
            children: [
              for (final entry in favorites)
                _LibraryCard(
                  entry: entry,
                  title:
                      entryFor(entry.page)?.label ??
                      l10n.t('ui.unknown_workbench'),
                  icon: entryFor(entry.page)?.icon ?? Icons.functions_rounded,
                  isFavorite: settings.isFavorite(entry),
                  onOpen: () => onOpen(entry),
                  onToggleFavorite: () => settings.toggleFavorite(entry),
                ),
            ],
          ),
      ],
    );
  }
}

/// Pinned tools: the reader's pinned modules, or a sensible starter shelf.
class _PinnedToolsSection extends StatelessWidget {
  const _PinnedToolsSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final settings = SettingsScope.of(context);
    final nav = _flattenNav(_navSections(l10n));
    final byPage = <int, _DrawerEntry>{
      for (final entry in nav)
        if (entry.index != null) entry.index!: entry,
    };
    final pinned =
        <
          ({int page, IconData icon, String title, String? blurb, bool fixed})
        >[];
    for (final page in settings.moduleFavorites.take(6)) {
      final entry = byPage[page];
      if (entry == null) continue;
      pinned.add((
        page: page,
        icon: entry.icon,
        title: entry.label,
        blurb: entry.hint,
        fixed: true,
      ));
    }
    if (pinned.isEmpty) {
      for (final tool in _mathTools.take(6)) {
        pinned.add((
          page: tool.page,
          icon: tool.icon,
          title: l10n.t(tool.titleKey),
          blurb: l10n.t(tool.blurbKey),
          fixed: false,
        ));
      }
    }
    return Column(
      key: const ValueKey('home-pinned'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(l10n.t('ui.pinned_tools'), icon: Icons.push_pin_outlined),
        const SizedBox(height: 10),
        _HomeCardGrid(
          key: const ValueKey('home-pinned-grid'),
          children: [
            for (final tool in pinned)
              _PinnedToolCard(
                icon: tool.icon,
                title: tool.title,
                blurb: tool.blurb,
                pinned: tool.fixed,
                onTap: () => onOpen(tool.page),
                onTogglePin: () => settings.toggleModuleFavorite(tool.page),
                pinTooltip: tool.fixed
                    ? l10n.t('ui.remove_from_favorites')
                    : l10n.t('ui.add_to_favorites'),
              ),
          ],
        ),
      ],
    );
  }
}

class _PinnedToolCard extends StatelessWidget {
  const _PinnedToolCard({
    required this.icon,
    required this.title,
    required this.blurb,
    required this.pinned,
    required this.onTap,
    required this.onTogglePin,
    required this.pinTooltip,
  });

  final IconData icon;
  final String title;
  final String? blurb;
  final bool pinned;
  final VoidCallback onTap;
  final VoidCallback onTogglePin;
  final String pinTooltip;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    return _HoverSurface(
      onTap: onTap,
      radius: 16,
      childBuilder: (context, hovered) => ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 64),
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(14, 12, 6, 12),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 36,
                height: 36,
                decoration: BoxDecoration(
                  color: c.accent.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(10),
                  border: Border.all(color: c.accent.withValues(alpha: 0.3)),
                ),
                child: Icon(icon, size: 19, color: c.accent),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      style: body.titleSmall?.copyWith(
                        fontSize: 13.5,
                        fontWeight: FontWeight.w700,
                        height: 1.25,
                        color: hovered ? c.accent : c.text,
                      ),
                    ),
                    if (blurb != null && blurb!.isNotEmpty) ...[
                      const SizedBox(height: 3),
                      Text(
                        blurb!,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                        style: body.bodySmall?.copyWith(
                          color: c.muted,
                          height: 1.4,
                        ),
                      ),
                    ],
                  ],
                ),
              ),
              IconButton(
                tooltip: pinTooltip,
                onPressed: onTogglePin,
                icon: Icon(
                  pinned ? Icons.push_pin_rounded : Icons.push_pin_outlined,
                  size: 17,
                  color: pinned ? c.accent : c.muted,
                ),
                visualDensity: VisualDensity.compact,
                padding: EdgeInsets.zero,
                constraints: const BoxConstraints.tightFor(
                  width: 36,
                  height: 36,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _LibraryCard extends StatelessWidget {
  const _LibraryCard({
    required this.entry,
    required this.title,
    required this.icon,
    required this.isFavorite,
    required this.onOpen,
    required this.onToggleFavorite,
  });

  final LibraryEntry entry;
  final String title;
  final IconData icon;
  final bool isFavorite;
  final VoidCallback onOpen;
  final VoidCallback onToggleFavorite;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme.bodySmall;
    return SoftCard(
      padding: EdgeInsets.zero,
      child: InkWell(
        borderRadius: BorderRadius.circular(20),
        onTap: onOpen,
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(14, 12, 8, 12),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  Icon(icon, size: 17, color: c.accent),
                  const SizedBox(width: 8),
                  Expanded(
                    child: Text(
                      title,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: body?.copyWith(
                        fontWeight: FontWeight.w600,
                        color: c.text,
                      ),
                    ),
                  ),
                  IconButton(
                    visualDensity: VisualDensity.compact,
                    icon: Icon(
                      isFavorite
                          ? Icons.bookmark_rounded
                          : Icons.bookmark_border_rounded,
                      size: 18,
                      color: isFavorite ? c.accent : c.muted,
                    ),
                    onPressed: onToggleFavorite,
                  ),
                ],
              ),
              const SizedBox(height: 4),
              Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  entry.input,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: 12.5,
                    height: 1.35,
                  ),
                ),
              ),
              const SizedBox(height: 6),
              Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  entry.answer.isEmpty ? '—' : entry.answer,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: body?.copyWith(
                    fontSize: 12,
                    height: 1.35,
                    color: c.muted,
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

/// The decoupled Quick Solve home: a smart hero input, recent calculations
/// and pinned tools above the general area cards.
class SolveHomePage extends StatefulWidget {
  const SolveHomePage({
    super.key,
    required this.l10n,
    required this.onOpen,
    required this.onSolve,
    required this.onScan,
    required this.onSaved,
    this.scrollController,
    this.onStudySite,
  });

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;
  final ValueChanged<String> onSolve;
  final ValueChanged<ScanSource> onScan;
  final VoidCallback onSaved;
  final ScrollController? scrollController;
  final VoidCallback? onStudySite;

  @override
  State<SolveHomePage> createState() => _SolveHomePageState();
}

class _SolveHomePageState extends State<SolveHomePage> {
  final _plainController = TextEditingController();
  final _editorController = MathEditorController();
  final _textFocus = FocusNode();
  final _editorFocus = FocusNode();
  bool _is2D = false;
  bool _modeInitialized = false;
  bool _syncing = false;

  @override
  void initState() {
    super.initState();
    _editorController.addListener(_syncToPlain);
    _plainController.addListener(_syncFromPlain);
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
  }

  @override
  void dispose() {
    _editorController.removeListener(_syncToPlain);
    _plainController.removeListener(_syncFromPlain);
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
      if (text.isNotEmpty && text != _editorController.canonicalText) {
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

  void _submit() {
    final raw = _is2D ? _editorController.canonicalText : _plainController.text;
    final text = raw.trim();
    if (text.isEmpty) {
      if (_is2D) {
        _editorFocus.requestFocus();
      } else {
        _textFocus.requestFocus();
      }
      return;
    }
    widget.onSolve(text);
    if (_is2D) {
      _editorController.clear();
    }
    _plainController.clear();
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
              compact ? 12 : 20,
              gutter,
              48,
            ),
            children: [
              _SolveHero(
                l10n: l,
                compact: compact,
                is2D: _is2D,
                plainController: _plainController,
                editorController: _editorController,
                textFocus: _textFocus,
                editorFocus: _editorFocus,
                onModeChanged: _applyMode,
                onSubmit: _submit,
                onFocusInput: _focusInput,
                onScan: () => widget.onScan(ScanSource.camera),
                onHandwrite: () => widget.onScan(ScanSource.ink),
              ),
              const SizedBox(height: 24),
              _RecentCalculationsSection(
                l10n: l,
                onOpen: (entry) => widget.onOpen(
                  entry.page,
                  seed: entry.input,
                  fields: entry.fields,
                ),
                onSeeAll: widget.onSaved,
              ),
              const SizedBox(height: 24),
              _PinnedToolsSection(
                l10n: l,
                onOpen: (page) => widget.onOpen(page),
              ),
              const SizedBox(height: 28),
              SectionLabel(l.t('ui.areas'), icon: Icons.grid_view_rounded),
              const SizedBox(height: 12),
              _Areas(l10n: l, onOpen: widget.onOpen),
              if (desktop) ...[
                const SizedBox(height: 28),
                _HomeToolsSection(
                  l10n: l,
                  onOpen: (page) => widget.onOpen(page),
                ),
                const SizedBox(height: 28),
                _HomeNumericalSection(
                  l10n: l,
                  onOpen: (page) => widget.onOpen(page),
                ),
                const SizedBox(height: 28),
                _HomeVisual3dSection(
                  l10n: l,
                  onOpen: (page) => widget.onOpen(page),
                ),
                if (widget.onStudySite != null) ...[
                  const SizedBox(height: 28),
                  _HomeStudyCard(l10n: l, onTap: widget.onStudySite!),
                ],
              ],
            ],
          ),
        ),
        if (compact && _is2D)
          MathKeyboard(
            l10n: l,
            onInsert: _editorController.insertText,
            onFraction: _editorController.insertFraction,
            onPower: _editorController.insertPower,
            onRoot: _editorController.insertRoot,
            onBigOp: _editorController.insertBigOp,
            onBackspace: _editorController.backspace,
            onMoveLeft: _editorController.moveLeft,
            onMoveRight: _editorController.moveRight,
            onToggleSystemKeyboard: _useSystemKeyboard,
          ),
      ],
    );
  }
}

class _SolveHero extends StatelessWidget {
  const _SolveHero({
    required this.l10n,
    required this.compact,
    required this.is2D,
    required this.plainController,
    required this.editorController,
    required this.textFocus,
    required this.editorFocus,
    required this.onModeChanged,
    required this.onSubmit,
    required this.onFocusInput,
    required this.onScan,
    required this.onHandwrite,
  });

  final L10n l10n;
  final bool compact;
  final bool is2D;
  final TextEditingController plainController;
  final MathEditorController editorController;
  final FocusNode textFocus;
  final FocusNode editorFocus;
  final ValueChanged<bool> onModeChanged;
  final VoidCallback onSubmit;
  final VoidCallback onFocusInput;
  final VoidCallback onScan;
  final VoidCallback onHandwrite;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = l10n;
    final body = Theme.of(context).textTheme;
    return Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 860),
        child: Container(
          key: const ValueKey('solve-hero'),
          padding: EdgeInsets.all(compact ? 14 : 22),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            border: Border.all(color: c.line),
          ),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Container(
                    width: 40,
                    height: 40,
                    decoration: BoxDecoration(
                      color: c.accentSoft,
                      borderRadius: BorderRadius.circular(12),
                      border: Border.all(
                        color: c.accent.withValues(alpha: 0.35),
                      ),
                    ),
                    child: Icon(
                      Icons.auto_awesome_rounded,
                      size: 20,
                      color: c.accent,
                    ),
                  ),
                  const SizedBox(width: 10),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          l.t('ui.solve'),
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: body.titleLarge?.copyWith(
                            fontWeight: FontWeight.w800,
                            height: 1.2,
                          ),
                        ),
                        const SizedBox(height: 3),
                        Text(
                          l.t('ui.solve_subtitle'),
                          maxLines: compact ? 2 : 3,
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
                  _InputModeToggle(
                    l10n: l,
                    is2D: is2D,
                    onChanged: onModeChanged,
                  ),
                ],
              ),
              const SizedBox(height: 14),
              if (is2D)
                KeyedSubtree(
                  key: const ValueKey('solve-2d-input'),
                  child: MathEditorView(
                    controller: editorController,
                    focusNode: editorFocus,
                    fontSize: 22,
                    onSubmitted: onSubmit,
                    showPalette: !compact,
                    semanticsLabel: l.t('ui.editor_2d'),
                  ),
                )
              else
                KeyedSubtree(
                  key: const ValueKey('solve-text-input'),
                  child: MathInputField(
                    controller: plainController,
                    l10n: l,
                    hint: l.t('ui.solve_hint'),
                    focusNode: textFocus,
                    compact: true,
                    onSubmitted: (_) => onSubmit(),
                  ),
                ),
              const SizedBox(height: 12),
              FilledButton.icon(
                key: const ValueKey('solve-submit'),
                onPressed: onSubmit,
                icon: const Icon(Icons.auto_awesome_rounded, size: 18),
                label: Text(
                  l.t('ui.solve'),
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                ),
              ),
              const SizedBox(height: 10),
              Container(
                decoration: BoxDecoration(
                  color: c.cardAlt,
                  borderRadius: BorderRadius.circular(OdeRadius.md),
                  border: Border.all(color: c.line),
                ),
                clipBehavior: Clip.antiAlias,
                child: IntrinsicHeight(
                  child: Row(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: [
                      Expanded(
                        child: _PathAction(
                          key: const ValueKey('solve-action-type'),
                          icon: Icons.keyboard_alt_outlined,
                          label: l.t('ui.action_type'),
                          onTap: onFocusInput,
                        ),
                      ),
                      VerticalDivider(color: c.line, width: 1),
                      Expanded(
                        child: _PathAction(
                          key: const ValueKey('solve-action-scan'),
                          icon: Icons.photo_camera_outlined,
                          label: l.t('ui.action_scan'),
                          onTap: onScan,
                        ),
                      ),
                      VerticalDivider(color: c.line, width: 1),
                      Expanded(
                        child: _PathAction(
                          key: const ValueKey('solve-action-handwrite'),
                          icon: Icons.draw_outlined,
                          label: l.t('ui.action_handwrite'),
                          onTap: onHandwrite,
                        ),
                      ),
                    ],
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
      ),
      segments: [
        ButtonSegment(
          value: true,
          label: Tooltip(
            message: l10n.t('ui.editor_2d'),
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
            message: l10n.t('ui.editor_text'),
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

/// A focused advanced tool that opens one real workbench.  The same catalog
/// feeds the desktop home list and the mobile drawer menu.
class _MathTool {
  const _MathTool(this.icon, this.page, this.titleKey, this.blurbKey);

  final IconData icon;
  final int page;
  final String titleKey;
  final String blurbKey;
}

const _mathTools = <_MathTool>[
  _MathTool(
    Icons.swap_horiz_rounded,
    37,
    'ui.tool.laplace.title',
    'ui.tool.laplace.blurb',
  ),
  _MathTool(
    Icons.timeline_rounded,
    29,
    'ui.tool.systems.title',
    'ui.tool.systems.blurb',
  ),
  _MathTool(
    Icons.show_chart_rounded,
    43,
    'ui.tool.numerical.title',
    'ui.tool.numerical.blurb',
  ),
  _MathTool(
    Icons.grid_on_rounded,
    149,
    'ui.tool.svd.title',
    'ui.tool.svd.blurb',
  ),
  _MathTool(
    Icons.account_tree_rounded,
    291,
    'ui.tool.sparse.title',
    'ui.tool.sparse.blurb',
  ),
  _MathTool(
    Icons.graphic_eq_rounded,
    40,
    'ui.tool.fourier.title',
    'ui.tool.fourier.blurb',
  ),
  _MathTool(
    Icons.thermostat_rounded,
    58,
    'ui.tool.pde.title',
    'ui.tool.pde.blurb',
  ),
  _MathTool(
    Icons.calculate_rounded,
    259,
    'ui.tool.number.title',
    'ui.tool.number.blurb',
  ),
  _MathTool(
    Icons.insights_rounded,
    241,
    'ui.tool.stats.title',
    'ui.tool.stats.blurb',
  ),
];

/// Desktop-only home list of advanced tools, presented as plugin rows so the
/// tools read as one installable toolset rather than another menu tree.
class _HomeToolsSection extends StatelessWidget {
  const _HomeToolsSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final tones = <Color>[
      c.accent,
      c.success,
      c.warning,
      c.creative,
      c.accentAlt,
      c.info,
    ];
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(l10n.t('ui.home.tools'), icon: Icons.extension_rounded),
        const SizedBox(height: 12),
        Container(
          key: const ValueKey('home-tools'),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            border: Border.all(color: c.line),
          ),
          clipBehavior: Clip.antiAlias,
          child: Column(
            children: [
              for (var i = 0; i < _mathTools.length; i++) ...[
                if (i > 0) Divider(height: 1, color: c.line),
                _HomeToolRow(
                  tool: _mathTools[i],
                  tone: tones[i % tones.length],
                  title: l10n.t(_mathTools[i].titleKey),
                  blurb: l10n.t(_mathTools[i].blurbKey),
                  onTap: () => onOpen(_mathTools[i].page),
                ),
              ],
            ],
          ),
        ),
      ],
    );
  }
}

class _HomeToolRow extends StatelessWidget {
  const _HomeToolRow({
    required this.tool,
    required this.tone,
    required this.title,
    required this.blurb,
    required this.onTap,
  });

  final _MathTool tool;
  final Color tone;
  final String title;
  final String blurb;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    return InkWell(
      onTap: onTap,
      child: ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 64),
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(14, 12, 12, 12),
          child: Row(
            children: [
              Container(
                width: 42,
                height: 42,
                decoration: BoxDecoration(
                  color: tone.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(12),
                  border: Border.all(color: tone.withValues(alpha: 0.32)),
                ),
                child: Icon(tool.icon, size: 21, color: tone),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      style: body.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        height: 1.25,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      blurb,
                      maxLines: 2,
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
              Icon(Icons.arrow_forward_rounded, size: 17, color: c.muted),
            ],
          ),
        ),
      ),
    );
  }
}

class _HomeCardGrid extends StatelessWidget {
  const _HomeCardGrid({super.key, required this.children});

  final List<Widget> children;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        const gap = 16.0;
        final columns = (width / (340 + gap)).ceil().clamp(1, 6);
        final itemWidth = (width - gap * (columns - 1)) / columns;
        return Wrap(
          spacing: gap,
          runSpacing: gap,
          children: [
            for (final child in children)
              SizedBox(width: itemWidth, child: child),
          ],
        );
      },
    );
  }
}

class _HomeMiniCard extends StatelessWidget {
  const _HomeMiniCard({
    required this.icon,
    required this.tone,
    required this.title,
    required this.onTap,
    this.blurb,
  });

  final IconData icon;
  final Color tone;
  final String title;
  final String? blurb;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    return _HoverSurface(
      onTap: onTap,
      radius: 16,
      childBuilder: (context, hovered) => ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 64),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 36,
                height: 36,
                decoration: BoxDecoration(
                  color: tone.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(10),
                  border: Border.all(color: tone.withValues(alpha: 0.3)),
                ),
                child: Icon(icon, size: 19, color: tone),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      style: body.titleSmall?.copyWith(
                        fontSize: 13.5,
                        fontWeight: FontWeight.w700,
                        height: 1.25,
                        color: hovered ? c.accent : c.text,
                      ),
                    ),
                    if (blurb != null) ...[
                      const SizedBox(height: 3),
                      Text(
                        blurb!,
                        maxLines: 3,
                        overflow: TextOverflow.ellipsis,
                        style: body.bodySmall?.copyWith(
                          color: c.muted,
                          height: 1.4,
                        ),
                      ),
                    ],
                  ],
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _HomeNumericalSection extends StatelessWidget {
  const _HomeNumericalSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final methods = <(IconData, Color, int, String)>[
      (Icons.show_chart_rounded, c.accent, 42, 'topic.euler.title'),
      (Icons.trending_up_rounded, c.success, 65, 'topic.heun.title'),
      (Icons.timeline_rounded, c.info, 43, 'topic.rk4.title'),
      (
        Icons.stacked_line_chart_rounded,
        c.creative,
        44,
        'topic.multistep.title',
      ),
      (Icons.speed_rounded, c.warning, 45, 'topic.error_convergence.title'),
    ];
    return Column(
      key: const ValueKey('home-numerical'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(
          l10n.t('ui.home.numerical'),
          icon: Icons.functions_rounded,
        ),
        const SizedBox(height: 12),
        _HomeCardGrid(
          key: const ValueKey('home-numerical-grid'),
          children: [
            for (final method in methods)
              _HomeMiniCard(
                icon: method.$1,
                tone: method.$2,
                title: l10n.t(method.$4),
                onTap: () => onOpen(method.$3),
              ),
          ],
        ),
      ],
    );
  }
}

class _HomeVisual3dSection extends StatelessWidget {
  const _HomeVisual3dSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final cards = <(IconData, Color, int, String, String)>[
      (
        Icons.grid_3x3_rounded,
        c.accent,
        kParamSurfacePage,
        'ui.home.visual3d.param.title',
        'ui.home.visual3d.param.blurb',
      ),
      (
        Icons.blur_on_rounded,
        c.accentAlt,
        kImplicitSurfacePage,
        'ui.home.visual3d.implicit.title',
        'ui.home.visual3d.implicit.blurb',
      ),
      (
        Icons.timeline_rounded,
        c.creative,
        kCurve3DPage,
        'ui.home.visual3d.curve.title',
        'ui.home.visual3d.curve.blurb',
      ),
    ];
    return Column(
      key: const ValueKey('home-visual3d'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(
          l10n.t('ui.home.visual3d'),
          icon: Icons.view_in_ar_rounded,
        ),
        const SizedBox(height: 12),
        _HomeCardGrid(
          key: const ValueKey('home-visual3d-grid'),
          children: [
            for (final card in cards)
              _HomeMiniCard(
                icon: card.$1,
                tone: card.$2,
                title: l10n.t(card.$4),
                blurb: l10n.t(card.$5),
                onTap: () => onOpen(card.$3),
              ),
          ],
        ),
      ],
    );
  }
}

class _HomeStudyCard extends StatelessWidget {
  const _HomeStudyCard({required this.l10n, required this.onTap});

  final L10n l10n;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    return _HoverSurface(
      onTap: onTap,
      radius: 18,
      childBuilder: (context, hovered) => ConstrainedBox(
        key: const ValueKey('home-study'),
        constraints: const BoxConstraints(minHeight: 72),
        child: Padding(
          padding: const EdgeInsets.all(16),
          child: Row(
            children: [
              Container(
                width: 44,
                height: 44,
                decoration: BoxDecoration(
                  color: c.accentAltSoft,
                  borderRadius: BorderRadius.circular(13),
                  border: Border.all(color: c.accentAlt.withValues(alpha: 0.3)),
                ),
                child: Icon(
                  Icons.auto_stories_outlined,
                  size: 22,
                  color: c.accentAlt,
                ),
              ),
              const SizedBox(width: 13),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      l10n.t('ui.home.study'),
                      style: body.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        color: hovered ? c.accent : c.text,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      l10n.t('ui.home.study.blurb'),
                      maxLines: 3,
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
              Icon(
                Icons.arrow_forward_rounded,
                size: 18,
                color: hovered ? c.accent : c.muted,
              ),
            ],
          ),
        ),
      ),
    );
  }
}

/// One labeled input path inside the Quick Solve hero.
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
      child: Material(
        color: Colors.transparent,
        child: InkWell(
          onTap: onTap,
          hoverColor: c.accentSoft,
          child: ConstrainedBox(
            constraints: const BoxConstraints(minHeight: 48),
            child: Padding(
              padding: const EdgeInsets.symmetric(vertical: 8, horizontal: 6),
              child: Row(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  Icon(icon, size: 18, color: c.accent),
                  const SizedBox(width: OdeSpace.sm),
                  Flexible(
                    child: Text(
                      label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                        color: c.text,
                        fontWeight: FontWeight.w600,
                        fontSize: 13,
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Seven areas, each with the plain-language one-liner the plan asks for.
///
/// The entry page is the subject map, not a directory: every area in the Tools
/// hub has a card here, including Calculus.
class _Areas extends StatelessWidget {
  const _Areas({required this.l10n, required this.onOpen});

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final areas = <_Area>[
      _Area(
        Icons.functions_rounded,
        l10n.t('ui.area.de'),
        l10n.t('ui.area.de.blurb'),
        c.accent,
        () => onOpen(kDeHomePage),
      ),
      _Area(
        Icons.grid_on_rounded,
        l10n.t('ui.area.linalg'),
        l10n.t('ui.area.linalg.blurb'),
        c.success,
        () => onOpen(1),
      ),
      _Area(
        Icons.timeline_rounded,
        l10n.t('ui.area.applications'),
        l10n.t('ui.area.applications.blurb'),
        c.warning,
        () => onOpen(kApplicationsHomePage),
      ),
      _Area(
        Icons.join_inner_rounded,
        l10n.t('ui.area.geometry'),
        l10n.t('ui.area.geometry.blurb'),
        c.creative,
        () => onOpen(kGeometryHomePage),
      ),
      _Area(
        Icons.architecture_rounded,
        l10n.t('ui.area.calculus'),
        l10n.t('ui.area.calculus.blurb'),
        c.warning,
        () => onOpen(kCalculusHomePage),
      ),
      _Area(
        Icons.calculate_rounded,
        l10n.t('ui.area.discrete'),
        l10n.t('ui.area.discrete.blurb'),
        c.accentAlt,
        () => onOpen(kDiscreteHomePage),
      ),
      _Area(
        Icons.insights_rounded,
        l10n.t('ui.area.probability'),
        l10n.t('ui.area.probability.blurb'),
        c.info,
        () => onOpen(kProbabilityHomePage),
      ),
    ];
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        const gap = 16.0;
        final columns = (width / (340 + gap)).ceil().clamp(1, 6);
        // On a phone the area blurbs were extra lines of prose between the
        // reader and the thing they tapped. The icon and the name survive; the
        // sentence is still on the section home behind each card.
        final compact = width < 600;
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
                child: _AreaCard(area: areas[i], compact: compact),
              ),
          ],
        );
      },
    );
  }
}

class _Area {
  const _Area(this.icon, this.title, this.blurb, this.tone, this.onTap);

  final IconData icon;
  final String title;
  final String blurb;
  final Color tone;
  final VoidCallback onTap;
}

class _AreaCard extends StatelessWidget {
  const _AreaCard({required this.area, this.compact = false});

  final _Area area;
  final bool compact;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final blurbStyle = Theme.of(context).textTheme.bodySmall
        ?.copyWith(color: c.muted, height: 1.5);
    // Two lines hold every blurb at the normal size; larger text needs more
    // room, and the hidden ruler below keeps the row even in that case too.
    final scale = MediaQuery.textScalerOf(context).scale(1);
    final blurbLines = scale >= 1.8 ? 4 : (scale >= 1.3 ? 3 : 2);
    if (compact) {
      return SizedBox(
        height: 86,
        child: Material(
          color: c.card,
          borderRadius: BorderRadius.circular(OdeRadius.lg),
          child: InkWell(
            onTap: area.onTap,
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            child: Container(
              padding: const EdgeInsets.all(OdeSpace.md),
              decoration: BoxDecoration(
                borderRadius: BorderRadius.circular(OdeRadius.lg),
                border: Border.all(color: c.line),
              ),
              child: Row(
                children: [
                  Container(
                    width: 34,
                    height: 34,
                    decoration: BoxDecoration(
                      color: area.tone.withValues(alpha: 0.13),
                      borderRadius: BorderRadius.circular(10),
                      border: Border.all(
                        color: area.tone.withValues(alpha: 0.3),
                      ),
                    ),
                    child: Icon(area.icon, size: 18, color: area.tone),
                  ),
                  const SizedBox(width: OdeSpace.sm),
                  Expanded(
                    child: Text(
                      area.title,
                      maxLines: 3,
                      overflow: TextOverflow.ellipsis,
                      textAlign: TextAlign.start,
                      style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        letterSpacing: -0.1,
                        fontSize: 12.5,
                        height: 1.2,
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      );
    }
    return Material(
      color: c.card,
      borderRadius: BorderRadius.circular(OdeRadius.lg),
      child: InkWell(
        onTap: area.onTap,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        child: Container(
          padding: const EdgeInsets.all(OdeSpace.lg),
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            border: Border.all(color: c.line),
          ),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 38,
                height: 38,
                decoration: BoxDecoration(
                  color: area.tone.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(11),
                  border: Border.all(color: area.tone.withValues(alpha: 0.3)),
                ),
                child: Icon(area.icon, size: 20, color: area.tone),
              ),
              const SizedBox(width: OdeSpace.md),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      area.title,
                      style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        letterSpacing: -0.1,
                      ),
                    ),
                    const SizedBox(height: 3),
                    // Reserve the same number of lines for every blurb so the
                    // six cards keep one height in every locale.  A one-line
                    // blurb used to leave its row shorter than the rest.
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
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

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
      childBuilder: (context, hovered) => Padding(
        padding: const EdgeInsetsDirectional.fromSTEB(16, 16, 10, 16),
        child: Row(
          children: [
            Container(
              width: 38,
              height: 38,
              decoration: BoxDecoration(
                color: hovered ? c.accentSoft : c.cardAlt,
                borderRadius: BorderRadius.circular(12),
                border: Border.all(
                  color: hovered
                      ? c.accent.withValues(alpha: 0.4)
                      : c.accent.withValues(alpha: 0.18),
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
                    style: Theme.of(context).textTheme.titleMedium?.copyWith(
                      fontSize: 14.5,
                      fontWeight: FontWeight.w700,
                      color: hovered ? c.accent : c.text,
                    ),
                  ),
                  const SizedBox(height: 4),
                  MathText(
                    subtitle,
                    maxLines: 2,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(fontSize: 12),
                  ),
                ],
              ),
            ),
            IconButton(
              tooltip: saved
                  ? l10n.t('ui.remove_from_favorites')
                  : l10n.t('ui.add_to_favorites'),
              onPressed: () => settings.toggleModuleFavorite(page),
              icon: Icon(
                saved ? Icons.bookmark_rounded : Icons.bookmark_border_rounded,
                size: 18,
                color: saved ? c.accent : c.muted,
              ),
              visualDensity: VisualDensity.compact,
              padding: EdgeInsets.zero,
              constraints: const BoxConstraints.tightFor(width: 34, height: 34),
            ),
            Icon(
              Icons.arrow_forward_rounded,
              size: 16,
              color: hovered ? c.accent : c.muted,
            ),
          ],
        ),
      ),
    );
  }
}

/// A card that lifts and glows slightly on pointer hover. Pointer hover is a
/// desktop affordance, so touch devices simply get the resting state.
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

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final reduceMotion =
        MediaQuery.maybeOf(context)?.disableAnimations ?? false;
    return MouseRegion(
      cursor: SystemMouseCursors.click,
      onEnter: (_) => setState(() => _hovered = true),
      onExit: (_) => setState(() => _hovered = false),
      child: AnimatedContainer(
        duration: reduceMotion
            ? Duration.zero
            : const Duration(milliseconds: 150),
        curve: Curves.easeOutCubic,
        transform: Matrix4.translationValues(
          0,
          _hovered && !reduceMotion ? -1 : 0,
          0,
        ),
        decoration: BoxDecoration(
          color: _hovered ? c.cardAlt : c.card,
          borderRadius: BorderRadius.circular(widget.radius),
          border: Border.all(
            color: _hovered ? c.accent.withValues(alpha: 0.42) : c.line,
          ),
        ),
        child: Material(
          color: Colors.transparent,
          child: InkWell(
            onTap: widget.onTap,
            borderRadius: BorderRadius.circular(widget.radius),
            child: widget.childBuilder(context, _hovered),
          ),
        ),
      ),
    );
  }
}
