part of '../../main.dart';

class HomeScreen extends StatefulWidget {
  const HomeScreen({
    super.key,
    required this.settings,
    required this.notebookStore,
    this.assistantStorage,
  });

  final AppSettings settings;
  final NotebookStore notebookStore;
  final ModelStorage? assistantStorage;

  @override
  State<HomeScreen> createState() => HomeScreenState();
}

/// Where the reader was before a forward navigation. The shell keeps its own
/// stack instead of pushing Navigator routes, so Back has to restore the page,
/// its seed and its scroll offset by hand.
class _PageLocation {
  const _PageLocation({
    required this.index,
    this.seed,
    this.fields,
    this.assistantSeed,
    this.scrollOffset = 0,
  });

  final int index;
  final String? seed;
  final Map<String, String>? fields;
  final AssistantSeed? assistantSeed;
  final double scrollOffset;
}

class HomeScreenState extends State<HomeScreen> {
  /// Keeps the active page state alive when resizing crosses the workbench
  /// split threshold and the shell swaps its stacked scroll wrapper for the
  /// bounded two-pane body.
  final _pageHostKey = GlobalKey(debugLabel: 'shell-page-host');
  final _desktopImport = DesktopImageImport();
  final _scroll = ScrollController();
  final List<_PageLocation> _history = <_PageLocation>[];
  int _index = 0;
  bool _sidebarCollapsed = false;
  bool _shellHasSidebar = false;
  bool _mathKeyboardVisible = false;
  String? _odeSeed;

  /// The branch selected in the Tools hub, kept across opening a tool and Back.
  String _toolsBranchId = 'calculus';

  /// Fields a scanner reading wants prefilled in the target workbench.
  Map<String, String>? _scanFields;

  /// Seed handed to the assistant when explaining a solved result.
  AssistantSeed? _assistantSeed;
  int _assistantSeedVersion = 0;

  /// Live page reading published by ResultView and other shared widgets.
  final AssistantPageReading _pageReading = AssistantPageReading();
  AssistantEngineController? _assistantController;
  ModelMemoryLifecycle? _assistantMemoryLifecycle;
  bool _assistantWasEnabled = false;
  NativeEngine? _engine;
  String? _engineError;
  String _version = '';

  /// One active notebook shared by Home and the dedicated notebook route.
  late final NotebookWorkspace _notebookWorkspace;

  @override
  void initState() {
    super.initState();
    // The desktop runners deliver OS drops here, outside any scan sheet, so a
    // dropped image still reaches the modern review flow after the standalone
    // scanner page was removed.
    _desktopImport.start(_onDesktopDrop);
    _index = widget.settings.resumePage.clamp(0, kLastPageIndex);
    try {
      _engine = NativeEngine.instance;
      _version = _engine!.version;
    } catch (e) {
      _engineError = e.toString();
    }
    _notebookWorkspace = NotebookWorkspace(
      l10n: L10n(widget.settings.locale),
      engine: _engine,
      engineError: _engineError,
      store: widget.notebookStore,
    );
    unawaited(_notebookWorkspace.ensureLoaded());
    _assistantWasEnabled = widget.settings.assistantEnabled;
    if (_assistantWasEnabled) _ensureAssistantRuntime();
  }

  /// Builds the assistant controller only when the feature is actually on, so
  /// a reader who never enables it pays neither model resolution nor native
  /// resource detection at launch.
  void _ensureAssistantRuntime() {
    var controller = _assistantController;
    if (controller == null) {
      controller = AssistantEngineController(
        storage: widget.assistantStorage,
        idleTimeout: const Duration(minutes: 5),
      );
      _assistantController = controller;
      _configureAssistantController();
      final lifecycle = ModelMemoryLifecycle(controller: controller);
      _assistantMemoryLifecycle = lifecycle;
      unawaited(
        controller.detectResourceProfile().then((profile) {
          if (_assistantController == controller) lifecycle.setProfile(profile);
        }),
      );
    } else {
      _configureAssistantController();
    }
    unawaited(controller.resolveSelection());
  }

  @override
  void didUpdateWidget(covariant HomeScreen oldWidget) {
    super.didUpdateWidget(oldWidget);
    _notebookWorkspace.setL10n(L10n(widget.settings.locale));
    final enabled = widget.settings.assistantEnabled;
    if (_assistantWasEnabled && !enabled) {
      unawaited(_assistantController?.unloadModel());
    } else if (!_assistantWasEnabled && enabled) {
      _ensureAssistantRuntime();
    } else {
      _configureAssistantController();
    }
    _assistantWasEnabled = enabled;
  }

  /// Routes an expression from a worked example into the notebook.
  void _openNotebookWithInitial(String expression) {
    _open(kNotebookPage, seed: expression);
  }

  /// Sends a solved problem from a guided workbench into the active notebook
  /// and brings the reader to the recomputed cell.
  Future<void> _sendToNotebook(String source) async {
    final trimmed = source.trim();
    if (trimmed.isEmpty) return;
    await _notebookWorkspace.appendSeed(trimmed);
    if (!mounted) return;
    _open(kNotebookPage);
  }

  void _open(
    int index, {
    String? seed,
    Map<String, String>? fields,
    AssistantSeed? assistantSeed,
  }) {
    if (index != kToolsPage && index != kVisual3dHomePage) {
      index =
          index < 0 ||
              index > kLastPageIndex ||
              kRetiredStudyPages.contains(index)
          ? 0
          : index;
    }
    final nextAssistantSeed = index == kAssistantPage ? assistantSeed : null;
    final samePage = index == _index;
    if (samePage &&
        seed == _odeSeed &&
        mapEquals(fields, _scanFields) &&
        identical(nextAssistantSeed, _assistantSeed)) {
      return;
    }
    if (widget.settings.haptics && _isMobilePlatform) {
      HapticFeedback.selectionClick();
    }
    final previous = _location();
    if (index != kToolsPage && index != kVisual3dHomePage) {
      widget.settings.notePage(index);
    }
    _pageReading.clearResult();
    setState(() {
      // Home is the root, not another stop on the stack.
      if (index == 0) {
        _history.clear();
      } else {
        _history.add(previous);
      }
      _index = index;
      // A plain navigation must not keep an old scan in the next workbench.
      _odeSeed = seed;
      _scanFields = fields;
      if (!identical(nextAssistantSeed, _assistantSeed)) {
        _assistantSeed = nextAssistantSeed;
        if (nextAssistantSeed != null) _assistantSeedVersion++;
      }
    });
    // A new page must start at its own top, never at the previous offset.
    if (_scroll.hasClients) _scroll.jumpTo(0);
  }

  _PageLocation _location() {
    return _PageLocation(
      index: _index,
      seed: _odeSeed,
      fields: _scanFields,
      assistantSeed: _assistantSeed,
      scrollOffset: _scroll.hasClients ? _scroll.offset : 0,
    );
  }

  /// Back walks the shell's own stack. A page opened at launch (resume/start
  /// page) has an empty stack, so it still lands on Home instead of exiting.
  void _goBack() {
    if (_history.isEmpty) {
      _open(0);
      return;
    }
    final previous = _history.last;
    if (widget.settings.haptics && _isMobilePlatform) {
      HapticFeedback.selectionClick();
    }
    if (previous.index != kToolsPage && previous.index != kVisual3dHomePage) {
      widget.settings.notePage(previous.index);
    }
    _pageReading.clearResult();
    setState(() {
      _history.removeLast();
      _index = previous.index;
      _odeSeed = previous.seed;
      _scanFields = previous.fields;
      if (previous.index == kAssistantPage &&
          previous.assistantSeed != null &&
          !identical(previous.assistantSeed, _assistantSeed)) {
        _assistantSeed = previous.assistantSeed;
        _assistantSeedVersion++;
      } else if (previous.index != kAssistantPage) {
        _assistantSeed = null;
      }
    });
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || _index != previous.index || !_scroll.hasClients) return;
      final max = _scroll.position.maxScrollExtent;
      _scroll.jumpTo(previous.scrollOffset.clamp(0.0, max).toDouble());
    });
  }

  @override
  void dispose() {
    _assistantMemoryLifecycle?.dispose();
    _assistantController?.dispose();
    _desktopImport.stop();
    _notebookWorkspace.dispose();
    _scroll.dispose();
    super.dispose();
  }

  /// Finds the navigation row that owns a page, so History and the shared
  /// cards can show the same label and icon the drawer uses.
  _DrawerEntry? _navEntryFor(int page) {
    final l10n = L10n(widget.settings.locale);
    if (page == kUniversalSolverPage || page == kNotebookPage) {
      return _DrawerEntry.link(
        index: kNotebookPage,
        icon: Icons.menu_book_outlined,
        label: l10n.t(I18nKeys.ui_notebook),
      );
    }
    if (page == kAssistantPage) {
      return _DrawerEntry.link(
        index: kAssistantPage,
        icon: Icons.psychology_alt_rounded,
        label: l10n.t(I18nKeys.ui_assistant),
      );
    }
    if (page == kToolsPage) {
      return _DrawerEntry.link(
        index: kToolsPage,
        icon: Icons.widgets_outlined,
        label: l10n.t(I18nKeys.ui_tools),
      );
    }
    if (page == kVisual3dHomePage) {
      return _DrawerEntry.link(
        index: kVisual3dHomePage,
        icon: Icons.view_in_ar_rounded,
        label: l10n.t(I18nKeys.ui_home_visual3d),
      );
    }
    for (final entry in _flattenNav(_navSections(l10n))) {
      if (entry.index == page) return entry;
    }
    return null;
  }

  /// Title shown in the header. Every destination gets its navigation label,
  /// so the header and the drawer can never name the same screen differently.
  String _screenTitle(L10n l10n) {
    if (_index == 0) return l10n.t(I18nKeys.ui_home);
    if (_index == kToolsPage) return l10n.t(I18nKeys.ui_tools);
    if (_index == kUniversalSolverPage || _index == kNotebookPage) {
      return l10n.t(I18nKeys.ui_notebook);
    }
    if (_index == kAssistantPage) return l10n.t(I18nKeys.ui_assistant);
    if (_index == kDeHomePage) return l10n.t(I18nKeys.ui_differential_equations);
    if (_index == kCalculusHomePage) return l10n.t(I18nKeys.ui_differential_integral);
    if (_index == kApplicationsHomePage) return l10n.t(I18nKeys.ui_area_applications);
    if (_index == kSeriesHomePage) return l10n.t(I18nKeys.ui_series_convergence);
    if (_index == kGeometryHomePage) return l10n.t(I18nKeys.ui_area_geometry);
    if (_index == kDiscreteHomePage) return l10n.t(I18nKeys.ui_area_discrete);
    if (_index == kProbabilityHomePage) return l10n.t(I18nKeys.ui_area_probability);
    if (_index == kVisual3dHomePage) return l10n.t(I18nKeys.ui_home_visual3d);
    if (_index == kGeometryLinePage) {
      return l10n.t(I18nKeys.topic_geom_line_2d_title);
    }
    if (_index >= kGeomTriangleSolverPage &&
        _index <= kGeomVoronoiDelaunayPage) {
      final topic = kTopicPages[_index];
      if (topic != null) return l10n.t('topic.$topic.title');
    }
    if (_index == kGeomGlobalSurfacePage) {
      return l10n.t(I18nKeys.topic_geom_global_surface_title);
    }
    if (_index == kGeomPolygonClipPage) {
      return l10n.t(I18nKeys.topic_geom_polygon_clip_title);
    }
    if (_index == kGeomConvexHullPage) {
      return l10n.t(I18nKeys.topic_geom_convex_hull_title);
    }
    if (_index == kGeomMeshSimplifyPage) {
      return l10n.t(I18nKeys.topic_geom_mesh_simplify_title);
    }
    if (_index >= kLinalgArithmeticPage && _index <= kLinalgLastPage) {
      final topic = kTopicPages[_index];
      if (topic != null) return l10n.t('topic.$topic.title');
    }
    if (_index == 22) return l10n.t(I18nKeys.ui_settings);
    if (_index == kSavedPage) return l10n.t(I18nKeys.ui_library);
    if (_index == kAboutPage) return l10n.t(I18nKeys.ui_about);
    if (_index == kImplicitSurfacePage) return l10n.t(I18nKeys.ui_implicit_surface);
    if (_index == kCurve3DPage) return l10n.t(I18nKeys.ui_curve_3d);
    if (_index == kParamSurfacePage) return l10n.t(I18nKeys.ui_param_surface_3d);
    return _navEntryFor(_index)?.label ?? l10n.t(I18nKeys.ui_modules);
  }

  /// The top-level navigation group an entry belongs to; used as the History
  /// filter and shown as the area in its row.
  String _areaFor(int page) {
    final l10n = L10n(widget.settings.locale);
    if (page == kAssistantPage) return l10n.t(I18nKeys.ui_assistant);
    if (page == kToolsPage) return l10n.t(I18nKeys.ui_tools);
    if (page == kVisual3dHomePage) return l10n.t(I18nKeys.ui_home_visual3d);
    if (page == kSavedPage) return l10n.t(I18nKeys.ui_library);
    for (final section in _navSections(l10n)) {
      for (final entry in _flattenNav([section])) {
        if (entry.index == page) return section.label;
      }
    }
    return '';
  }

  /// Parent area shown as a subtle breadcrumb before nested tool titles.
  String? _breadcrumbFor(L10n l10n) {
    if (_index == 0 ||
        _index == kToolsPage ||
        _index == kNotebookPage ||
        _index == kUniversalSolverPage ||
        _index == kSavedPage ||
        _index == 22 ||
        _index == kAboutPage ||
        _index == kAssistantPage) {
      return null;
    }
    final area = _areaFor(_index);
    if (area.isEmpty || area == _screenTitle(l10n)) return null;
    return area;
  }

  /// The shell destination that owns [page], or null for pages that are not
  /// one of the four shell destinations (Settings, About, Assistant).  Leaf
  /// module pages stay under Tools.
  int? _destinationFor(int page) {
    if (page == 0) return 0;
    if (page == kToolsPage) return 1;
    if (page == kNotebookPage || page == kUniversalSolverPage) return 2;
    if (page == kSavedPage) return 3;
    if (page == 22 || page == kAboutPage || page == kAssistantPage) {
      return null;
    }
    return 1;
  }

  void _selectDestination(int page) => _open(page);

  void _cycleTheme() {
    final palettes = OdePalette.all;
    final current = palettes.indexWhere(
      (palette) => palette.id == widget.settings.palette,
    );
    final next = palettes[(current + 1) % palettes.length];
    unawaited(widget.settings.setPalette(next.id));
  }

  void _toggleSidebar() {
    // The shell tier is decided by the layout constraints; MediaQuery can be
    // stale during a resize or in a test surface override.
    if (!_shellHasSidebar) return;
    setState(() => _sidebarCollapsed = !_sidebarCollapsed);
  }

  Future<void> _openSearch() async {
    final l10n = L10n(widget.settings.locale);
    final settings = widget.settings;
    final tools = _flattenNav(_navSections(l10n));
    final byPage = <int, _DrawerEntry>{
      for (final entry in tools)
        if (entry.index != null) entry.index!: entry,
    };
    final pinned = <_DrawerEntry>[];
    final seen = <int>{};
    for (final page in settings.moduleFavorites) {
      final entry = byPage[page];
      if (entry == null || !seen.add(page)) continue;
      pinned.add(
        _DrawerEntry.link(
          index: page,
          icon: entry.icon,
          label: entry.label,
          hint: l10n.t(I18nKeys.ui_saved_problem),
          category: _PaletteCategory.pinned,
        ),
      );
      if (pinned.length >= 5) break;
    }
    if (pinned.length < 5) {
      for (final favorite in settings.favorites) {
        if (!seen.add(favorite.page)) continue;
        final entry = byPage[favorite.page];
        pinned.add(
          _DrawerEntry.link(
            index: favorite.page,
            icon: entry?.icon ?? Icons.functions_rounded,
            label: favorite.input.trim().isEmpty
                ? (entry?.label ?? l10n.t(I18nKeys.ui_unknown_workbench))
                : favorite.input,
            hint: l10n.t(I18nKeys.ui_saved_problem),
            category: _PaletteCategory.pinned,
            seed: favorite.input,
            fields: favorite.fields,
          ),
        );
        if (pinned.length >= 5) break;
      }
    }
    final choice = await showDialog<_DrawerEntry>(
      context: context,
      builder: (context) => _CommandPalette(
        l10n: l10n,
        entries: [
          _DrawerEntry.link(
            index: kAssistantPage,
            icon: Icons.psychology_alt_rounded,
            label: l10n.t(I18nKeys.ui_assistant),
            hint: l10n.t(I18nKeys.assistant_subtitle),
            category: _PaletteCategory.pages,
          ),
          _DrawerEntry.link(
            index: kSavedPage,
            icon: Icons.collections_bookmark_outlined,
            label: l10n.t(I18nKeys.ui_library),
            hint: l10n.t(I18nKeys.ui_favorite_problems),
            category: _PaletteCategory.pages,
          ),
          _DrawerEntry.link(
            index: kToolsPage,
            icon: Icons.widgets_outlined,
            label: l10n.t(I18nKeys.ui_tools),
            hint: l10n.t(I18nKeys.ui_all_modules),
            category: _PaletteCategory.pages,
          ),
          _DrawerEntry.link(
            index: kAboutPage,
            icon: Icons.info_outline_rounded,
            label: l10n.t(I18nKeys.ui_about),
            category: _PaletteCategory.pages,
          ),
          ...tools,
          ...pinned,
        ],
      ),
    );
    if (choice?.index != null && mounted) {
      _open(choice!.index!, seed: choice.seed, fields: choice.fields);
    }
  }

  /// Search and settings are also reachable from the floating desktop toolbar,
  /// which lives above the navigator and cannot navigate on its own.
  void openSearch() => _openSearch();

  void openSettings() => _open(22);

  /// Shortcut hooks used by the root scope, which is outside this widget.
  void openShortcuts() => _showShortcuts();

  void toggleSidebar() => _toggleSidebar();

  /// Keeps the floating assistant trigger out of the way while the docked
  /// two-dimensional math keyboard covers the bottom of the Quick Solve page.
  void _setMathKeyboardVisible(bool visible) {
    if (!mounted || _mathKeyboardVisible == visible) return;
    setState(() => _mathKeyboardVisible = visible);
  }

  @override
  Widget build(BuildContext context) {
    final l10n = L10n(widget.settings.locale);
    final c = context.colors;
    // The home and notebook routes own a sliver scroll view so the notebook
    // toolbar can pin and cells can virtualize; every other route keeps the
    // shell's padded list.
    final notebookRoute =
        _index == 0 ||
        _index == kNotebookPage ||
        _index == kUniversalSolverPage ||
        _index == kAssistantPage;
    final destination = _destinationFor(_index);
    final title = _screenTitle(l10n);
    final reduceMotion = widget.settings.reduceMotion;
    return LayoutBuilder(
      builder: (context, shellConstraints) {
        final compact = OdeBreakpoints.isCompact(shellConstraints.maxWidth);
        return Directionality(
          textDirection: l10n.isRtl ? TextDirection.rtl : TextDirection.ltr,
          child: PopScope(
            canPop: _index == 0,
            onPopInvokedWithResult: (didPop, _) {
              if (!didPop) _goBack();
            },
            child: Scaffold(
              body: GlobalAssistantHost(
                l10n: l10n,
                enabled: widget.settings.assistantEnabled,
                floatingButton: widget.settings.showAssistantFloatingButton,
                controller: _assistantController,
                hideOnAssistantPage: _index == kAssistantPage,
                hideFloatingButton: _mathKeyboardVisible,
                contextProvider: () => _assistantContext(l10n),
                activeModelId: widget.settings.activeModelId,
                llmThreads: widget.settings.llmThreads,
                llmMaxCtx: widget.settings.llmMaxCtx,
                hfHost: widget.settings.hfHost,
                hfToken: widget.settings.hfToken,
                storage: widget.assistantStorage,
                onActiveModelChanged: widget.settings.setActiveModelId,
                onHfHostChanged: widget.settings.setHfHost,
                onHfTokenChanged: widget.settings.setHfToken,
                notebookEnvProvider: () =>
                    _notebookWorkspace.controller.session.snapshot().toJson(),
                child: AssistantPageReadingScope(
                  reading: _pageReading,
                  child: Stack(
                    children: [
                      Positioned.fill(
                        child: Container(
                          decoration: pageBackground(c),
                          child: SafeArea(
                            child: LayoutBuilder(
                              builder: (context, constraints) {
                                final width = constraints.maxWidth;
                                final hasSidebar = OdeBreakpoints.hasSidebar(
                                  width,
                                );
                                _shellHasSidebar = hasSidebar;
                                final hasRail = OdeBreakpoints.hasRail(width);
                                final gutter = OdeBreakpoints.horizontalGutter(
                                  width,
                                );
                                // Workbench pages own their left/right scroll
                                // containers at wide widths, so the shell stops
                                // wrapping both panes in one outer ListView.
                                final sidebarWidth = hasSidebar
                                    ? OdeBreakpoints.sidebarWidth(width)
                                    : 0.0;
                                final railWidth = hasRail
                                    ? OdeBreakpoints.railWidth
                                    : 0.0;
                                final workbenchWidth =
                                    width -
                                    sidebarWidth -
                                    railWidth -
                                    gutter * 2;
                                final workbenchOwnsScroll =
                                    !notebookRoute &&
                                    _usesTwoPaneWorkbench(_index) &&
                                    OdeBreakpoints.workbenchSplits(
                                      workbenchWidth,
                                    );
                                final routedPage = AssistantActionsScope(
                                  onExplain: _explainWithAssistant,
                                  child: NotebookActionsScope(
                                    onSend: _sendToNotebook,
                                    child: SolveJournal(
                                      key: ValueKey('journal-$_index'),
                                      page: _index,
                                      child: _page(l10n),
                                    ),
                                  ),
                                );
                                final animatedPage = AnimatedSwitcher(
                                  duration: reduceMotion
                                      ? Duration.zero
                                      : const Duration(milliseconds: 240),
                                  switchInCurve: Curves.easeOutCubic,
                                  switchOutCurve: Curves.easeInCubic,
                                  transitionBuilder: (child, animation) =>
                                      FadeTransition(
                                        opacity: animation,
                                        child: SlideTransition(
                                          position: Tween<Offset>(
                                            begin: const Offset(0, 0.02),
                                            end: Offset.zero,
                                          ).animate(animation),
                                          child: child,
                                        ),
                                      ),
                                  child: routedPage,
                                );
                                final content = Column(
                                  children: [
                                    _Header(
                                      l10n: l10n,
                                      title: title,
                                      isHome: _index == 0,
                                      breadcrumb: _breadcrumbFor(l10n),
                                      horizontalPadding: gutter,
                                      onBack: _index == 0 ? null : _goBack,
                                      onSearch: _openSearch,
                                      showSearch: !hasSidebar,
                                      showSettings: !hasSidebar,
                                      showAssistant: true,
                                      onSettings: () => _open(22),
                                      onShortcuts: _isMobilePlatform
                                          ? null
                                          : _showShortcuts,
                                    ),
                                    Expanded(
                                      child: ShellPageTitleScope(
                                        headerTitle: title,
                                        compact: OdeBreakpoints.isCompact(
                                          width,
                                        ),
                                        child: notebookRoute
                                            ? routedPage
                                            : workbenchOwnsScroll
                                            ? Padding(
                                                key: const ValueKey(
                                                  'workbench-wide-body',
                                                ),
                                                padding:
                                                    EdgeInsetsDirectional.fromSTEB(
                                                      gutter,
                                                      20,
                                                      gutter,
                                                      0,
                                                    ),
                                                child: KeyedSubtree(
                                                  key: _pageHostKey,
                                                  child: animatedPage,
                                                ),
                                              )
                                            : ListView(
                                                key: const ValueKey(
                                                  'home-scroll',
                                                ),
                                                controller: _scroll,
                                                keyboardDismissBehavior:
                                                    ScrollViewKeyboardDismissBehavior
                                                        .onDrag,
                                                padding:
                                                    EdgeInsetsDirectional.fromSTEB(
                                                      gutter,
                                                      20,
                                                      gutter,
                                                      widget
                                                                  .settings
                                                                  .showAssistantFloatingButton &&
                                                              shellConstraints
                                                                      .maxWidth <
                                                                  OdeBreakpoints
                                                                      .medium
                                                          ? 88
                                                          : 48,
                                                    ),
                                                children: [
                                                  KeyedSubtree(
                                                    key: _pageHostKey,
                                                    child: animatedPage,
                                                  ),
                                                ],
                                              ),
                                      ),
                                    ),
                                  ],
                                );
                                return Row(
                                  children: [
                                    if (hasSidebar)
                                      _DesktopSidebar(
                                        l10n: l10n,
                                        width: OdeBreakpoints.sidebarWidth(
                                          width,
                                        ),
                                        collapsed: _sidebarCollapsed,
                                        selected: destination,
                                        settingsSelected:
                                            _index == 22 ||
                                            _index == kAboutPage,
                                        onSelect: _selectDestination,
                                        onOpenFavorite:
                                            (page, {seed, fields}) => _open(
                                              page,
                                              seed: seed,
                                              fields: fields,
                                            ),
                                        onSearch: _openSearch,
                                        onSettings: () => _open(22),
                                        onCycleTheme: _cycleTheme,
                                        onToggleCollapsed: _toggleSidebar,
                                      ),
                                    if (hasRail)
                                      _ShellNavigationRail(
                                        l10n: l10n,
                                        selected: destination,
                                        onSelect: _selectDestination,
                                        onSearch: _openSearch,
                                        onSettings: () => _open(22),
                                        onCycleTheme: _cycleTheme,
                                      ),
                                    Expanded(child: content),
                                  ],
                                );
                              },
                            ),
                          ),
                        ),
                      ),
                      PositionedDirectional(
                        start: 0,
                        end: 0,
                        bottom: 16,
                        child: SolveStatusBar(l10n: l10n),
                      ),
                    ],
                  ),
                ),
              ),
              bottomNavigationBar: compact
                  ? _ShellNavigationBar(
                      l10n: l10n,
                      selected: destination ?? 0,
                      onSelect: _selectDestination,
                    )
                  : null,
            ),
          ),
        );
      },
    );
  }
}
