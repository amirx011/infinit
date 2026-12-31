part of '../../main.dart';

/// Direct workbench routes whose body is a [TwoPaneWorkbench] (topic pages
/// are detected through `kTopicPages` separately).
const Set<int> _twoPaneDirectPages = <int>{
  2,
  3,
  4,
  5,
  6,
  7,
  8,
  10,
  11,
  12,
  13,
  14,
  15,
  16,
  17,
  18,
  20,
  21,
  23,
  24,
  25,
  26,
};

/// Whether the page for [index] is a workbench that owns its pane scrolling
/// when the shell gives it a bounded height at wide desktop widths.
bool _usesTwoPaneWorkbench(int index) =>
    kTopicPages.containsKey(index) || _twoPaneDirectPages.contains(index);

/// Stable value hash for a field map, used in page keys.
///
/// `Object.hashAll(fields.entries)` hashes the `MapEntry` objects themselves,
/// and those compare by identity, so the key would change on every rebuild and
/// reset the page under the reader.  Hashing the sorted key/value pairs keeps
/// the key stable while still changing when a scanner reading reseeds a field.
int _fieldsKey(Map<String, String>? fields) {
  if (fields == null || fields.isEmpty) return 0;
  final keys = fields.keys.toList()..sort();
  return Object.hashAll([
    for (final key in keys) Object.hash(key, fields[key]),
  ]);
}

extension _MainPageFactory on HomeScreenState {
  _DrawerEntry? _findNavGroup(List<_DrawerEntry> entries, String label) {
    for (final entry in entries) {
      if (!entry.isGroup) continue;
      if (entry.label == label) return entry;
      final nested = _findNavGroup(entry.children, label);
      if (nested != null) return nested;
    }
    return null;
  }

  /// A section overview: every module in the area is one tap away, so a quick
  /// access row never drops the reader into a single tool by accident.
  Widget _sectionHome(int index, L10n l10n) {
    final sections = _navSections(l10n);
    final de = _findNavGroup(sections, l10n.t(I18nKeys.ui_differential_equations));
    final calculus = _findNavGroup(
      sections,
      l10n.t(I18nKeys.ui_differential_integral),
    );
    final applications =
        _findNavGroup(sections, l10n.t(I18nKeys.ui_applications)) ??
        _findNavGroup(sections, l10n.t(I18nKeys.ui_area_applications));
    final series = _findNavGroup(sections, l10n.t(I18nKeys.nav_group_calculus_series));
    final fourier = _findNavGroup(sections, l10n.t(I18nKeys.nav_group_ch10));

    _DrawerEntry link(int page, IconData icon, String labelKey) =>
        _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

    final group = switch (index) {
      kDeHomePage => de,
      kCalculusHomePage => calculus,
      kApplicationsHomePage => _DrawerEntry.group(
        icon: Icons.timeline_rounded,
        label: l10n.t(I18nKeys.ui_area_applications),
        hint: l10n.t(I18nKeys.ui_area_applications_blurb),
        children: [
          ?applications,
          ?series,
          link(24, Icons.architecture_rounded, I18nKeys.ui_integral_applications),
          link(
            97,
            Icons.integration_instructions_rounded,
            I18nKeys.topic_integration_techniques_title,
          ),
        ],
      ),
      kSeriesHomePage => _DrawerEntry.group(
        icon: Icons.multiline_chart_rounded,
        label: l10n.t(I18nKeys.ui_series_convergence),
        hint: l10n.t(I18nKeys.ui_area_applications_blurb),
        children: [
          ?series,
          ?fourier,
          link(96, Icons.show_chart_rounded, I18nKeys.topic_transcendental_title),
        ],
      ),
      kGeometryHomePage => _geometryGroup(l10n),
      kDiscreteHomePage => _discreteGroup(l10n),
      kProbabilityHomePage => _probabilityGroup(l10n),
      kVisual3dHomePage => _DrawerEntry.group(
        icon: Icons.view_in_ar_rounded,
        label: l10n.t(I18nKeys.ui_home_visual3d),
        hint: l10n.t(I18nKeys.ui_home_visual3d_blurb),
        children: _toolsBranches(l10n)
            .firstWhere((branch) => branch.id == 'visual3d')
            .children,
      ),
      _ => null,
    };
    if (group == null) {
      return _solveHome(l10n);
    }
    return _SectionHomePage(
      key: ValueKey('section-home-$index'),
      l10n: l10n,
      group: group,
      onOpen: (page) => _open(page),
    );
  }

  /// The Quick Solve entry page (`_index == 0`) with inline solving wired to
  /// the native engine, a conditional continuity strip and the seven domain
  /// cards generated from the Tools branches.
  Widget _solveHome(L10n l10n) => SolveHomePage(
    l10n: l10n,
    scrollController: _scroll,
    engine: _engine,
    engineError: _engineError,
    onOpen: _open,
    onOpenNotebook: (source) => unawaited(_sendToNotebook(source)),
    onScan: _scanFromHome,
    onSaved: () => _open(kSavedPage),
    onKeyboardVisibilityChanged: _setMathKeyboardVisible,
  );

  /// Notebook workspace shared by the Notebook destination and the Universal
  /// Solver route.
  Widget _homeNotebook(L10n l10n) {
    return NotebookPage(
      key: const ValueKey('notebook'),
      engine: _engine,
      engineError: _engineError,
      l10n: l10n,
      initial: _odeSeed,
      store: widget.notebookStore,
      workspace: _notebookWorkspace,
      scrollController: _scroll,
      scrollKey: const ValueKey('home-scroll'),
      onScan: () => _scanIntoNotebook(ScanSource.camera),
      onHandwrite: () => _scanIntoNotebook(ScanSource.ink),
    );
  }

  /// Expression to prefill into a workbench opened from the scanner or a home
  /// card.  The scanner map uses different keys per tool; the first non-empty
  /// one is the best general answer.
  String? get _seedExpression {
    final seed = _odeSeed?.trim();
    if (seed != null && seed.isNotEmpty) return seed;
    final fields = _scanFields;
    if (fields == null) return null;
    for (final key in const [
      'input',
      'expression',
      'equation',
      'integrand',
      'relation',
      'f',
    ]) {
      final value = fields[key]?.trim();
      if (value != null && value.isNotEmpty) return value;
    }
    return null;
  }

  Widget _page(L10n l10n) {
    if (_index == 0) {
      return _solveHome(l10n);
    }
    if (_index == kToolsPage) {
      return _ToolsPage(
        key: const ValueKey('tools-page'),
        l10n: l10n,
        initialBranchId: _toolsBranchId,
        onBranchChanged: (id) => _toolsBranchId = id,
        onOpen: (page, {seed, fields}) =>
            _open(page, seed: seed, fields: fields),
      );
    }
    final topicId = kTopicPages[_index];
    if (topicId != null) {
      return TopicWorkbenchPage(
        key: ValueKey('topic-$topicId-$_index-${_fieldsKey(_scanFields)}'),
        spec: kTopicCatalog[topicId]!,
        engine: _engine,
        l10n: l10n,
        engineError: _engineError,
        initial: _scanFields,
      );
    }
    final article = _curriculumArticles[_index];
    if (article != null) {
      return CurriculumArticlePage(
        key: ValueKey('curriculum-${article.index}'),
        article: article,
        l10n: l10n,
        engine: _engine,
        onSolve: (input) => _open(2, seed: input),
        onOpen: (page, seed) => _open(page, seed: seed),
      );
    }
    if (kComingSoonIndices.contains(_index)) {
      return ComingSoonPage(key: ValueKey('coming-soon-$_index'), l10n: l10n);
    }
    if (_index == kImplicitSurfacePage) {
      return ImplicitSurfacePage(
        key: ValueKey('implicit-surface-${_seedExpression ?? ''}'),
        engine: _engine,
        engineError: _engineError,
        l10n: l10n,
        initial: _seedExpression,
      );
    }
    if (_index == kCurve3DPage) {
      return Curve3DPage(
        key: ValueKey('curve3d-${_seedExpression ?? ''}'),
        engine: _engine,
        engineError: _engineError,
        l10n: l10n,
        initial: _seedExpression,
      );
    }
    if (_index == kParamSurfacePage) {
      return ParamSurfacePage(
        key: ValueKey('param-surface-${_seedExpression ?? ''}'),
        engine: _engine,
        engineError: _engineError,
        l10n: l10n,
        initial: _seedExpression,
      );
    }
    if (_index == kSavedPage) {
      return SavedPage(
        key: const ValueKey('saved'),
        l10n: l10n,
        onOpen: (entry) =>
            _open(entry.page, seed: entry.input, fields: entry.fields),
        onOpenModule: (page) => _open(page),
        destinationFor: (page) {
          final entry = _navEntryFor(page);
          if (entry == null) return null;
          return (label: entry.label, icon: entry.icon);
        },
        areaFor: _areaFor,
        onOpenAssistant: () => _open(kAssistantPage),
        onStudySite: _openStudySite,
      );
    }
    if (_index == kAboutPage) {
      return AboutPage(
        key: const ValueKey('about'),
        l10n: l10n,
        engineVersion: _version,
      );
    }
    if (_index == kAssistantPage) {
      return AssistantPage(
        key: ValueKey('assistant-$_assistantSeedVersion'),
        l10n: l10n,
        controller: _assistantController,
        activeModelId: widget.settings.activeModelId,
        llmThreads: widget.settings.llmThreads,
        llmMaxCtx: widget.settings.llmMaxCtx,
        hfHost: widget.settings.hfHost,
        hfToken: widget.settings.hfToken,
        seed: _assistantSeed,
        storage: widget.assistantStorage,
        onActiveModelChanged: widget.settings.setActiveModelId,
        onHfHostChanged: widget.settings.setHfHost,
        onHfTokenChanged: widget.settings.setHfToken,
        notebookEnvProvider: () =>
            _notebookWorkspace.controller.session.snapshot().toJson(),
        autoIdleUnload: true,
      );
    }
    if (_index == kUniversalSolverPage || _index == kNotebookPage) {
      return _homeNotebook(l10n);
    }
    if (_index == kVisual3dHomePage ||
        (_index >= kDeHomePage && _index <= kProbabilityHomePage)) {
      return _sectionHome(_index, l10n);
    }
    switch (_index) {
      case 1:
        return LinearAlgebraPage(
          key: const ValueKey('linear-algebra'),
          l10n: l10n,
          onOpen: (page) => _open(page),
        );
      case 2:
        return OdePage(
          key: ValueKey('ode-${_odeSeed ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initialEquation: _odeSeed,
        );
      case 3:
        return WronskianPage(
          key: ValueKey('wronskian-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 4:
        return EnvelopePage(
          key: ValueKey('envelope-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 5:
        return DerivativePage(
          key: ValueKey('derivative-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 6:
        {
          final fields = <String, String>{
            'integrand': ?_seedExpression,
            ...?_scanFields,
          };
          return IntegralPage(
            key: ValueKey('integral-${_fieldsKey(fields)}'),
            engine: _engine,
            engineError: _engineError,
            l10n: l10n,
            initial: fields.isEmpty ? null : fields,
          );
        }
      case 7:
        {
          final fields = <String, String>{
            'expression': ?_seedExpression,
            ...?_scanFields,
          };
          return LimitPage(
            key: ValueKey('limit-${_fieldsKey(fields)}'),
            engine: _engine,
            engineError: _engineError,
            l10n: l10n,
            initial: fields.isEmpty ? null : fields,
          );
        }
      case 8:
        return ContinuityPage(
          key: ValueKey('continuity-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 9:
        return DomainRangePage(
          key: ValueKey('domain-range-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 10:
        return BehaviourPage(
          key: ValueKey('behaviour-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 11:
        return TangentPage(
          key: ValueKey('tangent-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 12:
        return OptimizePage(
          key: ValueKey('optimize-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 13:
        return RelatedRatesPage(
          key: ValueKey('related-rates-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 14:
        return TheoremsPage(
          key: ValueKey('lhopital-${_seedExpression ?? ''}'),
          mode: TheoremMode.lhopital,
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 15:
        return TheoremsPage(
          key: ValueKey('mvt-${_seedExpression ?? ''}'),
          mode: TheoremMode.mvt,
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          onOpenCauchy: () => _open(17),
          initial: _seedExpression,
        );
      case 16:
        return TheoremsPage(
          key: ValueKey('rolle-${_seedExpression ?? ''}'),
          mode: TheoremMode.rolle,
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 17:
        return TheoremsPage(
          key: ValueKey('cauchy-${_seedExpression ?? ''}'),
          mode: TheoremMode.cauchy,
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 18:
        return TheoremsPage(
          key: ValueKey('theorem-catalogue-${_seedExpression ?? ''}'),
          mode: TheoremMode.catalogue,
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 20:
        return EnvelopePage(
          key: ValueKey('orthogonal-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          orthogonalOnly: true,
          initial: _seedExpression,
        );
      case 21:
        return EnvelopePage(
          key: ValueKey('oblique-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          obliqueOnly: true,
          initial: _seedExpression,
        );
      case 22:
        return SettingsPage(
          key: const ValueKey('settings'),
          settings: widget.settings,
          l10n: l10n,
        );
      case 23:
        return TaylorPage(
          key: ValueKey('taylor-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 24:
        return IntegralAppsPage(
          key: ValueKey('integral-apps-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 25:
        return PartialPage(
          key: ValueKey('partial-${_seedExpression ?? ''}'),
          engine: _engine,
          engineError: _engineError,
          l10n: l10n,
          initial: _seedExpression,
        );
      case 26:
        {
          final fields = <String, String>{
            'term': ?_seedExpression,
            ...?_scanFields,
          };
          return SeriesPage(
            key: ValueKey('series-${_fieldsKey(fields)}'),
            engine: _engine,
            engineError: _engineError,
            l10n: l10n,
            initial: fields.isEmpty ? null : fields,
          );
        }
      default:
        return _homeNotebook(l10n);
    }
  }
}
