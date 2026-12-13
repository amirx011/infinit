import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';

import 'src/app_state.dart';
import 'src/brand.dart';
import 'src/curriculum_articles.dart';
import 'src/design.dart';
import 'src/desktop_viewport.dart';
import 'src/i18n/catalog.dart';
import 'src/l10n.dart';
import 'src/library.dart';
import 'src/native_engine.dart';
import 'src/navigation/page_ids.dart';
import 'src/scanner/desktop_import.dart';
import 'src/scanner/scan_flow.dart';
import 'src/pages/behaviour_page.dart';
import 'src/pages/about_page.dart';
import 'src/pages/coming_soon_page.dart';
import 'src/pages/continuity_page.dart';
import 'src/pages/curriculum_article_page.dart';
import 'src/pages/optimize_page.dart';
import 'src/pages/related_rates_page.dart';
import 'src/pages/tangent_page.dart';
import 'src/pages/theorems_page.dart';
import 'src/pages/topic_workbench_page.dart';
import 'src/pages/universal_solver_page.dart';
import 'src/topic_catalog.dart';
import 'src/pages/derivative_page.dart';
import 'src/pages/domain_range_page.dart';
import 'src/pages/envelope_page.dart';
import 'src/pages/saved_page.dart';
import 'src/pages/integral_page.dart';
import 'src/pages/limit_page.dart';
import 'src/pages/linear_algebra_page.dart';
import 'src/pages/notebook_page.dart';
import 'src/pages/ode_page.dart';
import 'src/pages/settings_page.dart';
import 'src/pages/study_browser_page.dart';
import 'src/pages/wronskian_page.dart';
import 'src/pages/taylor_page.dart';
import 'src/pages/integral_apps_page.dart';
import 'src/pages/implicit_surface_page.dart';
import 'src/pages/curve3d_page.dart';
import 'src/pages/param_surface_page.dart';
import 'src/pages/partial_page.dart';
import 'src/pages/series_page.dart';
import 'src/study_site.dart';
import 'src/theme.dart';
import 'src/ux/solve_journal.dart';
import 'src/widgets.dart';

export 'src/navigation/page_ids.dart';

/// Reading pages for curriculum slots that are explained but not interactive.
final Map<int, CurriculumArticle> _curriculumArticles = {
  for (final article in kCurriculumArticles) article.index: article,
};

/// The app's own licence must appear in the licence page; Flutter only
/// registers package licences by default.
void registerAppLicence() {
  LicenseRegistry.addLicense(() async* {
    final text = await rootBundle.loadString('assets/legal/LICENSE');
    yield LicenseEntryWithLineBreaks(['Infinit Lab'], text);
  });
}

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  registerAppLicence();
  I18n.instance = await I18n.load();
  final settings = AppSettings();
  await settings.load();
  runApp(InfinitApp(settings: settings));
}

class InfinitApp extends StatefulWidget {
  const InfinitApp({super.key, required this.settings});

  final AppSettings settings;

  @override
  State<InfinitApp> createState() => _InfinitAppState();
}

class _InfinitAppState extends State<InfinitApp> {
  /// Lets the desktop toolbar reach search and settings even though it is
  /// drawn above the navigator.
  final _home = GlobalKey<HomeScreenState>();

  @override
  Widget build(BuildContext context) {
    final settings = widget.settings;
    return ListenableBuilder(
      listenable: settings,
      builder: (context, _) {
        final palette = OdePalette.byId(settings.palette);
        DigitStyle.persian =
            settings.locale.languageCode == 'fa' && settings.persianDigits;
        return MaterialApp(
          title: 'Infinit Lab',
          debugShowCheckedModeBanner: false,
          theme: buildOdeTheme(
            dark: false,
            palette: palette,
            highContrast: settings.highContrast,
            compact: settings.compact,
          ),
          darkTheme: buildOdeTheme(
            dark: true,
            palette: palette,
            highContrast: settings.highContrast,
            compact: settings.compact,
          ),
          themeMode: settings.themeMode,
          locale: settings.locale,
          supportedLocales: [
            for (final language in appLanguages) Locale(language.code),
          ],
          localizationsDelegates: const [
            GlobalMaterialLocalizations.delegate,
            GlobalWidgetsLocalizations.delegate,
            GlobalCupertinoLocalizations.delegate,
          ],
          builder: (context, child) {
            final media = MediaQuery.of(context);
            return SettingsScope(
              settings: settings,
              // Shortcuts live above the virtual desktop window.  The zoom
              // toolbar is drawn outside the page tree, so an inner shortcut
              // scope stopped working as soon as one of its buttons took focus.
              child: CallbackShortcuts(
                bindings: {
                  const SingleActivator(
                    LogicalKeyboardKey.keyK,
                    control: true,
                  ): () =>
                      _home.currentState?.openSearch(),
                  const SingleActivator(
                    LogicalKeyboardKey.keyK,
                    meta: true,
                  ): () =>
                      _home.currentState?.openSearch(),
                  const SingleActivator(
                    LogicalKeyboardKey.comma,
                    control: true,
                  ): () =>
                      _home.currentState?.openSettings(),
                  const SingleActivator(
                    LogicalKeyboardKey.comma,
                    meta: true,
                  ): () =>
                      _home.currentState?.openSettings(),
                  const SingleActivator(LogicalKeyboardKey.f1): () =>
                      _home.currentState?.openShortcuts(),
                  const SingleActivator(
                    LogicalKeyboardKey.keyB,
                    control: true,
                  ): () =>
                      _home.currentState?.toggleSidebar(),
                  const SingleActivator(
                    LogicalKeyboardKey.keyB,
                    meta: true,
                  ): () =>
                      _home.currentState?.toggleSidebar(),
                },
                child: Focus(
                  autofocus: true,
                  child: DesktopViewport(
                    l10n: L10n(settings.locale),
                    enabled: settings.desktopMode && settings.isMobile,
                    onSearch: () => _home.currentState?.openSearch(),
                    onSettings: () => _home.currentState?.openSettings(),
                    child: MediaQuery(
                      data: media.copyWith(
                        textScaler: TextScaler.linear(settings.textScale),
                        disableAnimations: settings.reduceMotion,
                      ),
                      child: child ?? const SizedBox.shrink(),
                    ),
                  ),
                ),
              ),
            );
          },
          home: HomeScreen(key: _home, settings: settings),
        );
      },
    );
  }
}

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

class HomeScreen extends StatefulWidget {
  const HomeScreen({super.key, required this.settings});

  final AppSettings settings;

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
    this.scrollOffset = 0,
  });

  final int index;
  final String? seed;
  final Map<String, String>? fields;
  final double scrollOffset;
}

class HomeScreenState extends State<HomeScreen> {
  final _scaffoldKey = GlobalKey<ScaffoldState>();
  final _desktopImport = DesktopImageImport();
  final _scroll = ScrollController();
  final List<_PageLocation> _history = <_PageLocation>[];
  int _index = 0;
  String? _odeSeed;

  /// Fields a scanner reading wants prefilled in the target workbench.
  Map<String, String>? _scanFields;
  NativeEngine? _engine;
  String? _engineError;
  String _version = '';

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
  }

  /// Opens the bundled study library in the in-app browser, or in the system
  /// browser where no WebView implementation is registered. A failed external
  /// launch is reported without disturbing the current page.
  Future<void> _openStudySite({String? articleId}) async {
    final l10n = L10n(widget.settings.locale);
    final dark =
        widget.settings.themeMode == ThemeMode.dark ||
        (widget.settings.themeMode == ThemeMode.system &&
            MediaQuery.platformBrightnessOf(context) == Brightness.dark);
    if (StudySiteLauncher.supportsInAppWebView) {
      await Navigator.of(context).push(
        MaterialPageRoute<void>(
          builder: (_) => StudyBrowserPage(
            l10n: l10n,
            darkMode: dark,
            articleId: articleId,
            onTryExpression: _openUniversalWithInitial,
          ),
        ),
      );
      return;
    }
    final opened = await StudySiteLauncher.openExternal(
      articleId: articleId,
      darkMode: dark,
    );
    if (opened || !mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t('ui.study_site_failed'))));
  }

  /// Routes an expression from a worked example into the universal solver.
  void _openUniversalWithInitial(String expression) {
    _open(kUniversalSolverPage, seed: expression);
  }

  void _open(int index, {String? seed, Map<String, String>? fields}) {
    final samePage = index == _index;
    if (samePage && seed == _odeSeed && mapEquals(fields, _scanFields)) return;
    if (widget.settings.haptics && _isMobilePlatform) {
      HapticFeedback.selectionClick();
    }
    final previous = _location();
    widget.settings.notePage(index);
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
    });
    // A new page must start at its own top, never at the previous offset.
    if (_scroll.hasClients) _scroll.jumpTo(0);
  }

  _PageLocation _location() {
    return _PageLocation(
      index: _index,
      seed: _odeSeed,
      fields: _scanFields,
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
    widget.settings.notePage(previous.index);
    setState(() {
      _history.removeLast();
      _index = previous.index;
      _odeSeed = previous.seed;
      _scanFields = previous.fields;
    });
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || _index != previous.index || !_scroll.hasClients) return;
      final max = _scroll.position.maxScrollExtent;
      _scroll.jumpTo(previous.scrollOffset.clamp(0.0, max).toDouble());
    });
  }

  Future<void> _scanFromHome(ScanSource source) async {
    final l10n = L10n(widget.settings.locale);
    final outcome = await scanExpression(context, l10n: l10n, source: source);
    if (outcome == null || !mounted) return;
    // Both expressions and matrices go to the universal solver: it classifies
    // the reading and keeps the matrix grid intact instead of opening a
    // section overview with no problem in it.
    _open(kUniversalSolverPage, seed: outcome.text);
  }

  /// A file dropped on the window is an immediate request to read it. Any open
  /// source sheet or dialog is dismissed first so the review page is the only
  /// thing in front of Home.
  Future<void> _onDesktopDrop(String path) async {
    final image = await _desktopImport.readPath(path);
    if (!mounted) return;
    if (image == null) {
      final l10n = L10n(widget.settings.locale);
      ScaffoldMessenger.of(context)
          .showSnackBar(SnackBar(content: Text(l10n.t('scan.error.image'))));
      return;
    }
    Navigator.of(context).popUntil((route) => route.isFirst);
    // The native drop call is fire-and-forget: keep the review route running
    // without holding the platform message open for the whole scan.
    unawaited(_scanImported(image.bytes));
  }

  Future<void> _scanImported(Uint8List bytes) async {
    final l10n = L10n(widget.settings.locale);
    final outcome = await scanExpression(
      context,
      l10n: l10n,
      initialBytes: bytes,
    );
    if (outcome == null || !mounted) return;
    _open(kUniversalSolverPage, seed: outcome.text);
  }

  Future<void> _openModuleDirectory() async {
    final l10n = L10n(widget.settings.locale);
    final choice = await Navigator.of(context).push<int>(
      MaterialPageRoute<int>(
        fullscreenDialog: true,
        builder: (context) => _ModuleDirectoryPage(l10n: l10n),
      ),
    );
    if (choice != null && mounted) _open(choice);
  }

  Future<void> _showShortcuts() {
    final l10n = L10n(widget.settings.locale);
    return showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Row(
          children: [
            const Icon(Icons.keyboard_alt_outlined, size: 20),
            const SizedBox(width: 9),
            Expanded(child: Text(l10n.t('ui.keyboard_shortcuts'))),
          ],
        ),
        content: SizedBox(
          width: 380,
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                l10n.t('ui.shortcuts_helper'),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 16),
              _ShortcutLine(
                keys: const ['Ctrl', 'K'],
                label: l10n.t('ui.search_modules'),
              ),
              const SizedBox(height: 10),
              _ShortcutLine(
                keys: const ['Ctrl', ','],
                label: l10n.t('ui.open_settings'),
              ),
              const SizedBox(height: 10),
              _ShortcutLine(
                keys: const ['Ctrl', 'Enter'],
                label: l10n.t('ui.solve_shortcut'),
              ),
              const SizedBox(height: 10),
              _ShortcutLine(
                keys: const ['Ctrl', 'E'],
                label: l10n.t('ui.focus_input_shortcut'),
              ),
              const SizedBox(height: 10),
              _ShortcutLine(
                keys: const ['Ctrl', 'Shift', '⌫'],
                label: l10n.t('ui.clear_input_shortcut'),
              ),
              const SizedBox(height: 10),
              _ShortcutLine(
                keys: const ['Esc'],
                label: l10n.t('ui.close_dialog'),
              ),
              const SizedBox(height: 10),
              _ShortcutLine(
                keys: const ['F1'],
                label: l10n.t('ui.open_this_sheet'),
              ),
            ],
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(l10n.t('ui.close')),
          ),
        ],
      ),
    );
  }

  @override
  void dispose() {
    _desktopImport.stop();
    _scroll.dispose();
    super.dispose();
  }

  /// Finds the navigation row that owns a page, so History and the shared
  /// cards can show the same label and icon the drawer uses.
  _DrawerEntry? _navEntryFor(int page) {
    final l10n = L10n(widget.settings.locale);
    if (page == kUniversalSolverPage) {
      return _DrawerEntry.link(
        index: kUniversalSolverPage,
        icon: Icons.auto_awesome_rounded,
        label: l10n.t('ui.solve_anything'),
      );
    }
    if (page == kNotebookPage) {
      return _DrawerEntry.link(
        index: kNotebookPage,
        icon: Icons.menu_book_outlined,
        label: l10n.t('ui.notebook'),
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
    if (_index == 0) return 'infinit';
    if (_index == kUniversalSolverPage) return l10n.t('ui.solve_anything');
    if (_index == kNotebookPage) return l10n.t('ui.notebook');
    if (_index == kDeHomePage) return l10n.t('ui.differential_equations');
    if (_index == kCalculusHomePage) return l10n.t('ui.differential_integral');
    if (_index == kApplicationsHomePage) return l10n.t('ui.area.applications');
    if (_index == kSeriesHomePage) return l10n.t('ui.series_convergence');
    if (_index == kGeometryHomePage) return l10n.t('ui.area.geometry');
    if (_index == kDiscreteHomePage) return l10n.t('ui.area.discrete');
    if (_index == kProbabilityHomePage) return l10n.t('ui.area.probability');
    if (_index == kGeometryLinePage) {
      return l10n.t('topic.geom_line_2d.title');
    }
    if (_index >= kGeomTriangleSolverPage &&
        _index <= kGeomVoronoiDelaunayPage) {
      final topic = kTopicPages[_index];
      if (topic != null) return l10n.t('topic.$topic.title');
    }
    if (_index == kGeomGlobalSurfacePage) {
      return l10n.t('topic.geom_global_surface.title');
    }
    if (_index == kGeomPolygonClipPage) {
      return l10n.t('topic.geom_polygon_clip.title');
    }
    if (_index == kGeomConvexHullPage) {
      return l10n.t('topic.geom_convex_hull.title');
    }
    if (_index == kGeomMeshSimplifyPage) {
      return l10n.t('topic.geom_mesh_simplify.title');
    }
    if (_index == 22) return l10n.t('ui.settings');
    if (_index == kSavedPage) return l10n.t('ui.favorite_problems');
    if (_index == kAboutPage) return l10n.t('ui.about');
    if (_index == kImplicitSurfacePage) return l10n.t('ui.implicit_surface');
    if (_index == kCurve3DPage) return l10n.t('ui.curve_3d');
    if (_index == kParamSurfacePage) return l10n.t('ui.param_surface_3d');
    return _navEntryFor(_index)?.label ?? l10n.t('ui.modules');
  }

  /// The top-level navigation group an entry belongs to; used as the History
  /// filter and shown as the area in its row.
  String _areaFor(int page) {
    final l10n = L10n(widget.settings.locale);
    for (final section in _navSections(l10n)) {
      for (final entry in _flattenNav([section])) {
        if (entry.index == page) return section.label;
      }
    }
    return '';
  }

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
    final de = _findNavGroup(sections, l10n.t('ui.differential_equations'));
    final calculus = _findNavGroup(
      sections,
      l10n.t('ui.differential_integral'),
    );
    final applications =
        _findNavGroup(sections, l10n.t('ui.applications')) ??
        _findNavGroup(sections, l10n.t('ui.area.applications'));
    final series = _findNavGroup(sections, l10n.t('nav.group.calculus_series'));
    final fourier = _findNavGroup(sections, l10n.t('nav.group.ch10'));

    _DrawerEntry link(int page, IconData icon, String labelKey) =>
        _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

    final group = switch (index) {
      kDeHomePage => de,
      kCalculusHomePage => calculus,
      kApplicationsHomePage => _DrawerEntry.group(
        icon: Icons.timeline_rounded,
        label: l10n.t('ui.area.applications'),
        hint: l10n.t('ui.area.applications.blurb'),
        children: [
          ?applications,
          ?series,
          link(24, Icons.architecture_rounded, 'ui.integral_applications'),
          link(
            97,
            Icons.integration_instructions_rounded,
            'topic.integration_techniques.title',
          ),
        ],
      ),
      kSeriesHomePage => _DrawerEntry.group(
        icon: Icons.multiline_chart_rounded,
        label: l10n.t('ui.series_convergence'),
        hint: l10n.t('ui.area.applications.blurb'),
        children: [
          ?series,
          ?fourier,
          link(96, Icons.show_chart_rounded, 'topic.transcendental.title'),
        ],
      ),
      kGeometryHomePage => _geometryGroup(l10n),
      kDiscreteHomePage => _discreteGroup(l10n),
      kProbabilityHomePage => _probabilityGroup(l10n),
      _ => null,
    };
    if (group == null) {
      return _HomePage(
        l10n: l10n,
        onOpen: _open,
        onBrowse: _openModuleDirectory,
        onScan: _scanFromHome,
        onSaved: () => _open(kSavedPage),
      );
    }
    return _SectionHomePage(
      key: ValueKey('section-home-$index'),
      l10n: l10n,
      group: group,
      onOpen: (page) => _open(page),
    );
  }

  void _toggleDrawer() {
    final state = _scaffoldKey.currentState;
    if (state == null) return;
    if (state.isDrawerOpen) {
      state.closeDrawer();
    } else {
      state.openDrawer();
    }
  }

  Future<void> _openSearch() async {
    final l10n = L10n(widget.settings.locale);
    final choice = await showDialog<_DrawerEntry>(
      context: context,
      builder: (context) =>
          _CommandPalette(l10n: l10n, entries: _flattenNav(_navSections(l10n))),
    );
    if (choice?.index != null && mounted) {
      _open(choice!.index!);
    }
  }

  /// Search and settings are also reachable from the floating desktop toolbar,
  /// which lives above the navigator and cannot navigate on its own.
  void openSearch() => _openSearch();

  void openSettings() => _open(22);

  /// Shortcut hooks used by the root scope, which is outside this widget.
  void openShortcuts() => _showShortcuts();

  void toggleSidebar() => _toggleDrawer();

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
      );
    }
    if (_index == kAboutPage) {
      return AboutPage(
        key: const ValueKey('about'),
        l10n: l10n,
        engineVersion: _version,
      );
    }
    if (_index == kUniversalSolverPage) {
      return UniversalSolverPage(
        key: ValueKey('universal-solver-${_odeSeed ?? ''}'),
        engine: _engine,
        engineError: _engineError,
        l10n: l10n,
        initial: _odeSeed,
      );
    }
    if (_index == kNotebookPage) {
      return NotebookPage(
        key: const ValueKey('notebook'),
        engine: _engine,
        l10n: l10n,
      );
    }
    if (_index >= kDeHomePage && _index <= kProbabilityHomePage) {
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
            if (_seedExpression != null) 'integrand': _seedExpression!,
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
            if (_seedExpression != null) 'expression': _seedExpression!,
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
            if (_seedExpression != null) 'term': _seedExpression!,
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
        return _HomePage(
          l10n: l10n,
          onOpen: _open,
          onBrowse: _openModuleDirectory,
          onScan: _scanFromHome,
          onSaved: () => _open(kSavedPage),
        );
    }
  }

  @override
  Widget build(BuildContext context) {
    final l10n = L10n(widget.settings.locale);
    final c = context.colors;
    // The virtual desktop window is wide, so an edge swipe must not pull the
    // phone drawer over it.
    final wide =
        MediaQuery.sizeOf(context).width >=
        (widget.settings.desktopMode ? 1000 : 1320);
    return Directionality(
      textDirection: l10n.isRtl ? TextDirection.rtl : TextDirection.ltr,
      child: PopScope(
        canPop: _index == 0,
        onPopInvokedWithResult: (didPop, _) {
          if (!didPop) _goBack();
        },
        child: Scaffold(
          key: _scaffoldKey,
          drawerEnableOpenDragGesture: !wide,
          drawer: _AppDrawer(
            l10n: l10n,
            selected: _index,
            onSelected: (i) {
              _open(i);
              Navigator.of(context).pop();
            },
            onBrowse: () {
              // Close the drawer first: the module directory is a pushed
              // page, and leaving the drawer underneath it looks broken.
              Navigator.of(context).pop();
              _openModuleDirectory();
            },
            onSearch: _openSearch,
            onStudySite: _openStudySite,
          ),
          body: Stack(
            children: [
              Positioned.fill(
                child: Container(
                  decoration: pageBackground(c),
                  child: SafeArea(
                    child: LayoutBuilder(
                      builder: (context, constraints) {
                        // Navigation is drawable on every window class, so
                        // the content column is the only thing that
                        // changes with width.
                        return Center(
                          child: ConstrainedBox(
                            constraints: const BoxConstraints(maxWidth: 1120),
                            // The header stays put while the page scrolls:
                            // on a phone the back button and the menu used
                            // to scroll away behind a long solution, and a
                            // reader at the bottom had no way back except
                            // the hardware key.
                            child: Column(
                              children: [
                                Padding(
                                  padding: const EdgeInsets.fromLTRB(
                                    24,
                                    20,
                                    24,
                                    0,
                                  ),
                                  child: _Header(
                                    l10n: l10n,
                                    title: _screenTitle(l10n),
                                    isHome: _index == 0,
                                    onMenu: () =>
                                        _scaffoldKey.currentState?.openDrawer(),
                                    onBack: _index == 0 ? null : _goBack,
                                    onSearch: _openSearch,
                                    onSettings: () => _open(22),
                                    onShortcuts: _isMobilePlatform
                                        ? null
                                        : _showShortcuts,
                                  ),
                                ),
                                Expanded(
                                  child: ListView(
                                    key: const ValueKey('home-scroll'),
                                    controller: _scroll,
                                    keyboardDismissBehavior:
                                        ScrollViewKeyboardDismissBehavior
                                            .onDrag,
                                    padding: const EdgeInsets.fromLTRB(
                                      24,
                                      20,
                                      24,
                                      48,
                                    ),
                                    children: [
                                      AnimatedSwitcher(
                                        duration: widget.settings.reduceMotion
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
                                        child: SolveJournal(
                                          key: ValueKey('journal-$_index'),
                                          page: _index,
                                          child: _page(l10n),
                                        ),
                                      ),
                                    ],
                                  ),
                                ),
                              ],
                            ),
                          ),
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
    );
  }
}

/// One progress-and-cancel bar for every workbench.
///
/// The solves already run on background isolates; this only makes the wait
/// visible and stoppable in one place, so no page invents its own spinner.
class SolveStatusBar extends StatelessWidget {
  const SolveStatusBar({super.key, required this.l10n, this.running});

  final L10n l10n;

  /// Defaults to the engine's counter; a test can pass its own notifier.
  final ValueListenable<int>? running;

  @override
  Widget build(BuildContext context) {
    return ValueListenableBuilder<int>(
      valueListenable: running ?? NativeEngine.running,
      builder: (context, count, _) {
        if (count <= 0) return const SizedBox.shrink();
        final c = context.colors;
        return Center(
          child: Semantics(
            liveRegion: true,
            label: l10n.t('ui.solving'),
            child: Material(
              elevation: 6,
              borderRadius: BorderRadius.circular(OdeRadius.pill),
              color: c.card,
              child: Container(
                padding: const EdgeInsetsDirectional.only(
                  start: 16,
                  end: 4,
                  top: 4,
                  bottom: 4,
                ),
                decoration: BoxDecoration(
                  borderRadius: BorderRadius.circular(OdeRadius.pill),
                  border: Border.all(color: c.line),
                ),
                child: Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    SizedBox(
                      width: 17,
                      height: 17,
                      child: CircularProgressIndicator(
                        strokeWidth: 2,
                        color: c.accent,
                      ),
                    ),
                    const SizedBox(width: OdeSpace.md),
                    Flexible(
                      child: Text(
                        l10n.t('ui.solving'),
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.text,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                    ),
                    const SizedBox(width: OdeSpace.xs),
                    TextButton(
                      onPressed: NativeEngine.cancelAll,
                      child: Text(l10n.t('ui.cancel')),
                    ),
                  ],
                ),
              ),
            ),
          ),
        );
      },
    );
  }
}

// ---------------------------------------------------------------- navigation

/// One row of the drawer: either a link to a page or a collapsible group.
class _DrawerEntry {
  const _DrawerEntry.link({
    required this.index,
    required this.icon,
    required this.label,
    this.hint,
  }) : children = const [];

  const _DrawerEntry.group({
    required this.icon,
    required this.label,
    required this.children,
    this.hint,
  }) : index = null;

  /// Destination page, null for a group.
  final int? index;
  final IconData icon;
  final String label;
  final String? hint;
  final List<_DrawerEntry> children;

  bool get isGroup => index == null;
}

/// A section overview page.  It renders the same navigation tree the drawer
/// uses, so the quick access rows and the section page can never disagree.
class _SectionHomePage extends StatelessWidget {
  const _SectionHomePage({
    super.key,
    required this.l10n,
    required this.group,
    required this.onOpen,
  });

  final L10n l10n;
  final _DrawerEntry group;
  final void Function(int page) onOpen;

  Widget _row(BuildContext context, _DrawerEntry entry, int depth) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    if (entry.isGroup) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Padding(
            padding: EdgeInsetsDirectional.fromSTEB(
              12 + depth * 10.0,
              depth == 0 ? 4 : 14,
              12,
              6,
            ),
            child: Text(
              entry.label,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                color: c.muted,
                fontWeight: FontWeight.w700,
                letterSpacing: 0.2,
              ),
            ),
          ),
          for (final child in entry.children) _row(context, child, depth + 1),
        ],
      );
    }
    return InkWell(
      onTap: () => onOpen(entry.index!),
      borderRadius: BorderRadius.circular(OdeRadius.sm),
      child: Padding(
        padding: EdgeInsetsDirectional.fromSTEB(12 + depth * 10.0, 11, 12, 11),
        child: Row(
          children: [
            Icon(entry.icon, size: 19, color: c.accent),
            const SizedBox(width: 11),
            Expanded(
              child: Text(
                entry.label,
                style: Theme.of(context).textTheme.bodyMedium
                    ?.copyWith(fontWeight: FontWeight.w600),
              ),
            ),
            if (entry.hint != null && entry.hint!.isNotEmpty)
              Flexible(
                child: Text(
                  entry.hint!,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  textAlign: TextAlign.end,
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.muted),
                ),
              ),
            const SizedBox(width: 4),
            IconButton(
              tooltip: settings.isModuleFavorite(entry.index!)
                  ? l10n.t('ui.remove_from_favorites')
                  : l10n.t('ui.add_to_favorites'),
              onPressed: () => settings.toggleModuleFavorite(entry.index!),
              icon: Icon(
                settings.isModuleFavorite(entry.index!)
                    ? Icons.bookmark_rounded
                    : Icons.bookmark_border_rounded,
                size: 18,
                color: settings.isModuleFavorite(entry.index!)
                    ? c.accent
                    : c.muted,
              ),
              visualDensity: VisualDensity.compact,
              padding: EdgeInsets.zero,
              constraints: const BoxConstraints.tightFor(width: 34, height: 34),
            ),
            Icon(Icons.chevron_right_rounded, size: 18, color: c.muted),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final directLinks = group.children.where((e) => !e.isGroup).toList();
    final groups = group.children.where((e) => e.isGroup).toList();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                tone: c.accent,
                icon: group.icon,
                title: group.label,
                subtitle: group.hint ?? '',
              ),
              if (directLinks.isNotEmpty) ...[
                const SizedBox(height: 12),
                for (final entry in directLinks) _row(context, entry, 0),
              ],
            ],
          ),
        ),
        for (final entry in groups) ...[
          const SizedBox(height: 16),
          SoftCard(
            padding: const EdgeInsets.fromLTRB(8, 10, 8, 12),
            child: _row(context, entry, 0),
          ),
        ],
      ],
    );
  }
}

class _AppDrawer extends StatelessWidget {
  const _AppDrawer({
    required this.l10n,
    required this.selected,
    required this.onSelected,
    required this.onBrowse,
    required this.onSearch,
    required this.onStudySite,
  });

  final L10n l10n;
  final int selected;
  final ValueChanged<int> onSelected;
  final VoidCallback onBrowse;
  final VoidCallback onSearch;
  final VoidCallback onStudySite;

  bool _at(int page) => selected == page;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    // 340 dp is comfortable on a normal phone; a 320 dp screen would have the
    // panel run past its edge, so the drawer yields to the screen width.
    final drawerWidth = (MediaQuery.sizeOf(context).width - 48).clamp(
      280.0,
      340.0,
    );
    return Drawer(
      width: drawerWidth,
      backgroundColor: c.card,
      child: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Padding(
              padding: const EdgeInsetsDirectional.fromSTEB(20, 18, 10, 16),
              child: Row(
                children: [
                  Expanded(
                    child: Align(
                      alignment: AlignmentDirectional.centerStart,
                      child: Directionality(
                        textDirection: TextDirection.ltr,
                        child: Row(
                          mainAxisSize: MainAxisSize.min,
                          children: [
                            const InfinitMark(size: 38),
                            const SizedBox(width: 12),
                            Flexible(
                              child: Text(
                                'Infinit Lab',
                                maxLines: 1,
                                overflow: TextOverflow.ellipsis,
                                style: Theme.of(context).textTheme.titleMedium
                                    ?.copyWith(
                                      fontFamily: 'SpaceGrotesk',
                                      fontSize: 18,
                                      fontWeight: FontWeight.w700,
                                      letterSpacing: -0.3,
                                    ),
                              ),
                            ),
                          ],
                        ),
                      ),
                    ),
                  ),
                  IconButton(
                    tooltip: l10n.t('ui.close_menu'),
                    onPressed: () => Navigator.of(context).pop(),
                    icon: Icon(Icons.close_rounded, size: 20, color: c.muted),
                  ),
                ],
              ),
            ),
            Divider(color: c.line, height: 1),
            Expanded(
              child: SingleChildScrollView(
                padding: const EdgeInsets.fromLTRB(10, 10, 10, 16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    _DrawerTile(
                      icon: Icons.home_outlined,
                      label: l10n.t('ui.home'),
                      selected: _at(0),
                      onTap: () => onSelected(0),
                    ),
                    _DrawerTile(
                      icon: Icons.search_rounded,
                      label: l10n.t('ui.search_modules'),
                      hint: _isMobilePlatform ? null : 'Ctrl K',
                      selected: false,
                      onTap: () {
                        Navigator.of(context).pop();
                        onSearch();
                      },
                    ),
                    _DrawerTile(
                      icon: Icons.calculate_rounded,
                      label: l10n.t('ui.solve_anything'),
                      selected: _at(kUniversalSolverPage),
                      onTap: () => onSelected(kUniversalSolverPage),
                    ),
                    _DrawerTile(
                      icon: Icons.widgets_outlined,
                      label: l10n.t('ui.all_modules'),
                      selected: false,
                      onTap: onBrowse,
                    ),
                    _DrawerTile(
                      icon: Icons.auto_stories_outlined,
                      label: l10n.t('ui.study_library'),
                      hint: l10n.t('ui.study_notes'),
                      selected: false,
                      onTap: () {
                        Navigator.of(context).pop();
                        onStudySite();
                      },
                    ),
                    _DrawerTile(
                      icon: Icons.bookmark_border_rounded,
                      label: l10n.t('ui.favorite_problems'),
                      selected: _at(kSavedPage),
                      onTap: () => onSelected(kSavedPage),
                    ),
                    Padding(
                      padding: const EdgeInsets.fromLTRB(12, 12, 12, 6),
                      child: Divider(color: c.line, height: 1),
                    ),
                    Padding(
                      padding: const EdgeInsetsDirectional.fromSTEB(
                        13,
                        6,
                        13,
                        6,
                      ),
                      child: Text(
                        l10n.t('ui.quick_areas'),
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.muted,
                          fontWeight: FontWeight.w700,
                          letterSpacing: 0.2,
                        ),
                      ),
                    ),
                    _quick(
                      context,
                      kDeHomePage,
                      Icons.functions_rounded,
                      'ui.area.de',
                    ),
                    _quick(
                      context,
                      kCalculusHomePage,
                      Icons.architecture_rounded,
                      'ui.area.calculus',
                    ),
                    _quick(context, 1, Icons.grid_on_rounded, 'ui.area.linalg'),
                    _quick(
                      context,
                      kApplicationsHomePage,
                      Icons.timeline_rounded,
                      'ui.area.applications',
                    ),
                    _quick(
                      context,
                      kSeriesHomePage,
                      Icons.multiline_chart_rounded,
                      'ui.series_convergence',
                    ),
                    _quick(
                      context,
                      kGeometryHomePage,
                      Icons.join_inner_rounded,
                      'ui.area.geometry',
                    ),
                    _quick(
                      context,
                      kDiscreteHomePage,
                      Icons.calculate_rounded,
                      'ui.area.discrete',
                    ),
                    _quick(
                      context,
                      kProbabilityHomePage,
                      Icons.insights_rounded,
                      'ui.area.probability',
                    ),
                    _DrawerTile(
                      icon: Icons.menu_book_outlined,
                      label: l10n.t('ui.notebook'),
                      selected: _at(kNotebookPage),
                      onTap: () => onSelected(kNotebookPage),
                    ),
                    Padding(
                      padding: const EdgeInsets.fromLTRB(12, 12, 12, 6),
                      child: Divider(color: c.line, height: 1),
                    ),
                    _DrawerTile(
                      icon: Icons.settings_outlined,
                      label: l10n.t('ui.settings'),
                      selected: _at(22),
                      onTap: () => onSelected(22),
                    ),
                    _DrawerTile(
                      icon: Icons.info_outline_rounded,
                      label: l10n.t('ui.about'),
                      selected: _at(kAboutPage),
                      onTap: () => onSelected(kAboutPage),
                    ),
                  ],
                ),
              ),
            ),
            Divider(color: c.line, height: 1),
            Padding(
              padding: const EdgeInsets.fromLTRB(14, 10, 14, 12),
              child: Column(
                children: [
                  _ThemeSwitch(l10n: l10n, settings: settings),
                  const SizedBox(height: 8),
                  SizedBox(
                    width: double.infinity,
                    child: OutlinedButton.icon(
                      onPressed: () => _showLanguageDialog(context, l10n),
                      icon: const Icon(Icons.translate_rounded, size: 18),
                      label: Text(
                        '${languageFor(settings.locale.languageCode).nativeName}'
                        '  ·  ${languageFor(settings.locale.languageCode).englishName}',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: 12.5,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      style: OutlinedButton.styleFrom(
                        foregroundColor: c.text,
                        alignment: AlignmentDirectional.centerStart,
                        padding: const EdgeInsets.symmetric(
                          horizontal: 12,
                          vertical: 11,
                        ),
                        side: BorderSide(color: c.line),
                        shape: RoundedRectangleBorder(
                          borderRadius: BorderRadius.circular(10),
                        ),
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }

  Widget _quick(
    BuildContext context,
    int page,
    IconData icon,
    String labelKey,
  ) {
    return _DrawerTile(
      icon: icon,
      label: l10n.t(labelKey),
      selected: _at(page),
      onTap: () => onSelected(page),
    );
  }
}

/// Theme is the setting people change most, so it sits in the drawer footer as
/// three explicit choices instead of a menu that hides the current one.
class _ThemeSwitch extends StatelessWidget {
  const _ThemeSwitch({required this.l10n, required this.settings});

  final L10n l10n;
  final AppSettings settings;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final options = <(ThemeMode, IconData, String)>[
      (ThemeMode.light, Icons.light_mode_outlined, l10n.t('ui.light')),
      (ThemeMode.dark, Icons.dark_mode_outlined, l10n.t('ui.dark')),
      (ThemeMode.system, Icons.brightness_auto_outlined, l10n.t('ui.system')),
    ];
    return Container(
      padding: const EdgeInsets.all(3),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(11),
        border: Border.all(color: c.line),
      ),
      child: Row(
        children: [
          for (final option in options)
            Expanded(
              child: Semantics(
                button: true,
                selected: settings.themeMode == option.$1,
                label: option.$3,
                child: Material(
                  color: settings.themeMode == option.$1
                      ? c.card
                      : Colors.transparent,
                  borderRadius: BorderRadius.circular(8),
                  child: InkWell(
                    onTap: () => settings.setThemeMode(option.$1),
                    borderRadius: BorderRadius.circular(8),
                    child: Padding(
                      padding: const EdgeInsets.symmetric(vertical: 7),
                      child: Row(
                        mainAxisAlignment: MainAxisAlignment.center,
                        children: [
                          Icon(
                            option.$2,
                            size: 16,
                            color: settings.themeMode == option.$1
                                ? c.accent
                                : c.muted,
                          ),
                          const SizedBox(width: 6),
                          Flexible(
                            child: Text(
                              option.$3,
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: TextStyle(
                                fontFamily: 'Vazirmatn',
                                fontSize: 12,
                                fontWeight: settings.themeMode == option.$1
                                    ? FontWeight.w700
                                    : FontWeight.w500,
                                color: settings.themeMode == option.$1
                                    ? c.text
                                    : c.muted,
                              ),
                            ),
                          ),
                        ],
                      ),
                    ),
                  ),
                ),
              ),
            ),
        ],
      ),
    );
  }
}

Future<void> _showLanguageDialog(BuildContext context, L10n l10n) async {
  final settings = SettingsScope.of(context);
  final current = settings.locale.languageCode;
  final chosen = await showDialog<String>(
    context: context,
    builder: (context) => SimpleDialog(
      title: Text(l10n.t('ui.language')),
      children: [
        for (final language in appLanguages)
          SimpleDialogOption(
            onPressed: () => Navigator.of(context).pop(language.code),
            child: Row(
              children: [
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Text(
                        language.nativeName,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontWeight: language.code == current
                              ? FontWeight.w700
                              : FontWeight.w500,
                        ),
                      ),
                      Text(
                        language.englishName,
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ],
                  ),
                ),
                if (language.code == current)
                  Icon(
                    Icons.check_rounded,
                    size: 18,
                    color: context.colors.accent,
                  ),
              ],
            ),
          ),
      ],
    ),
  );
  if (chosen != null) await settings.setLocale(Locale(chosen));
}

/// One top-level section of the module directory.
class _ModuleGroup {
  const _ModuleGroup({this.title, required this.icon, required this.entries});

  final String? title;
  final IconData icon;
  final List<_DrawerEntry> entries;
}

/// Every reachable workbench, grouped the same way as the navigation tree and
/// deduplicated by page index, so the directory and the drawer cannot disagree.
List<_ModuleGroup> _moduleGroups(L10n l10n) {
  final seen = <int>{};
  final groups = <_ModuleGroup>[];
  for (final section in _navSections(l10n)) {
    final entries = <_DrawerEntry>[];
    for (final entry in _flattenNav([section])) {
      final index = entry.index;
      if (index == null || index == 0 || index == 22) continue;
      if (!seen.add(index)) continue;
      entries.add(entry);
    }
    if (entries.isNotEmpty) {
      groups.add(
        _ModuleGroup(
          title: section.isGroup ? section.label : null,
          icon: section.icon,
          entries: entries,
        ),
      );
    }
  }
  return groups;
}

/// Every page index the directory offers, in display order. It must cover the
/// navigation tree exactly once; the navigation test compares the two sets.
@visibleForTesting
List<int> moduleDirectoryIndices(L10n l10n) => [
  for (final group in _moduleGroups(l10n))
    for (final entry in group.entries) entry.index!,
];

/// A searchable, grouped list of every module. It returns the chosen page index
/// to the shell, which owns navigation and the scroll position.
class _ModuleDirectoryPage extends StatefulWidget {
  const _ModuleDirectoryPage({required this.l10n});

  final L10n l10n;

  @override
  State<_ModuleDirectoryPage> createState() => _ModuleDirectoryPageState();
}

class _ModuleDirectoryPageState extends State<_ModuleDirectoryPage> {
  final _search = TextEditingController();
  String _query = '';

  @override
  void dispose() {
    _search.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final query = _query.trim().toLowerCase();
    final groups = <_ModuleGroup>[];
    for (final group in _moduleGroups(l)) {
      final matches = group.entries
          .where(
            (entry) =>
                query.isEmpty ||
                entry.label.toLowerCase().contains(query) ||
                (entry.hint ?? '').toLowerCase().contains(query),
          )
          .toList();
      if (matches.isNotEmpty) {
        groups.add(
          _ModuleGroup(title: group.title, icon: group.icon, entries: matches),
        );
      }
    }

    return Scaffold(
      backgroundColor: c.background,
      appBar: AppBar(
        title: Text(l.t('ui.modules')),
        backgroundColor: c.background,
        surfaceTintColor: Colors.transparent,
      ),
      body: Container(
        decoration: pageBackground(c),
        child: SafeArea(
          top: false,
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 1120),
              child: ListView(
                padding: const EdgeInsets.fromLTRB(20, 8, 20, 40),
                children: [
                  TextField(
                    controller: _search,
                    autofocus: false,
                    decoration: InputDecoration(
                      hintText: l.t('ui.search_modules'),
                      prefixIcon: const Icon(Icons.search_rounded, size: 20),
                      suffixIcon: _query.isEmpty
                          ? null
                          : IconButton(
                              tooltip: l.t('ui.clear'),
                              icon: const Icon(Icons.close_rounded, size: 18),
                              onPressed: () {
                                _search.clear();
                                setState(() => _query = '');
                              },
                            ),
                    ),
                    onChanged: (value) => setState(() => _query = value),
                  ),
                  const SizedBox(height: 18),
                  if (groups.isEmpty)
                    SoftCard(
                      child: Row(
                        children: [
                          Icon(
                            Icons.search_off_rounded,
                            size: 20,
                            color: c.muted,
                          ),
                          const SizedBox(width: 10),
                          Expanded(
                            child: Text(
                              l.t('ui.no_module_matches_that_search'),
                              style: Theme.of(context).textTheme.bodyMedium,
                            ),
                          ),
                        ],
                      ),
                    )
                  else
                    for (final group in groups) ...[
                      if (group.title != null) ...[
                        SectionLabel(group.title!, icon: group.icon),
                        const SizedBox(height: 10),
                      ],
                      LayoutBuilder(
                        builder: (context, constraints) {
                          final width = constraints.maxWidth;
                          final columns = width >= 900
                              ? 3
                              : (width >= 580 ? 2 : 1);
                          const gap = 10.0;
                          final itemWidth =
                              (width - gap * (columns - 1)) / columns;
                          return Wrap(
                            spacing: gap,
                            runSpacing: gap,
                            children: [
                              for (final entry in group.entries)
                                SizedBox(
                                  width: itemWidth,
                                  child: _WideCard(
                                    page: entry.index!,
                                    l10n: l,
                                    icon: entry.icon,
                                    title: entry.label,
                                    subtitle: entry.hint ?? '',
                                    onTap: () =>
                                        Navigator.of(context).pop(entry.index),
                                  ),
                                ),
                            ],
                          );
                        },
                      ),
                      const SizedBox(height: 24),
                    ],
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

List<_DrawerEntry> _flattenNav(List<_DrawerEntry> entries) {
  final result = <_DrawerEntry>[];
  for (final entry in entries) {
    if (entry.isGroup) {
      result.addAll(_flattenNav(entry.children));
    } else {
      result.add(entry);
    }
  }
  return result;
}

/// True on phones and tablets, where keyboard hints do not apply.
bool get _isMobilePlatform =>
    !kIsWeb &&
    (defaultTargetPlatform == TargetPlatform.android ||
        defaultTargetPlatform == TargetPlatform.iOS);

/// Page indices reachable from the drawer and the command palette.
@visibleForTesting
List<int> navReachableIndices(L10n l10n) => [
  for (final entry in _flattenNav(_navSections(l10n)))
    if (entry.index != null) entry.index!,
];

/// Drawer labels after catalogue lookup, in menu order. An unresolved key
/// renders verbatim as `nav.66.label`, so the curriculum guard can reject it.
@visibleForTesting
List<String> navResolvedLabels(L10n l10n) => [
  for (final entry in _flattenNav(_navSections(l10n))) entry.label,
];

/// Labels of groups that still wrap exactly one child. The drawer normalizer
/// must keep this list empty at every depth.
@visibleForTesting
List<String> navSingleChildGroupLabels(L10n l10n) {
  final violations = <String>[];
  void walk(List<_DrawerEntry> entries) {
    for (final entry in entries) {
      if (!entry.isGroup) continue;
      if (entry.children.length == 1) violations.add(entry.label);
      walk(entry.children);
    }
  }

  walk(_navSections(l10n));
  return violations;
}

class _CommandPalette extends StatefulWidget {
  const _CommandPalette({required this.l10n, required this.entries});

  final L10n l10n;
  final List<_DrawerEntry> entries;

  @override
  State<_CommandPalette> createState() => _CommandPaletteState();
}

class _CommandPaletteState extends State<_CommandPalette> {
  final _controller = TextEditingController();
  String _query = '';

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  List<_DrawerEntry> get _matches {
    final query = _query.trim().toLowerCase();
    if (query.isEmpty) return widget.entries.take(10).toList();
    return widget.entries
        .where(
          (e) =>
              e.label.toLowerCase().contains(query) ||
              (e.hint ?? '').toLowerCase().contains(query),
        )
        .take(10)
        .toList();
  }

  void _select(_DrawerEntry entry) => Navigator.of(context).pop(entry);

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final matches = _matches;
    return Dialog(
      backgroundColor: c.card,
      insetPadding: const EdgeInsets.all(24),
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(22)),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 560),
        child: Padding(
          padding: const EdgeInsets.fromLTRB(16, 16, 16, 12),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              TextField(
                controller: _controller,
                autofocus: true,
                onChanged: (value) => setState(() => _query = value),
                onSubmitted: (_) {
                  if (matches.isNotEmpty) _select(matches.first);
                },
                decoration: InputDecoration(
                  hintText: l.t('ui.search_modules_3'),
                  prefixIcon: Icon(Icons.search_rounded, color: c.muted),
                  isDense: true,
                ),
              ),
              const SizedBox(height: 10),
              if (matches.isEmpty)
                Padding(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 12,
                    vertical: 24,
                  ),
                  child: Text(
                    l.t('ui.no_module_matches_that_search_2'),
                    textAlign: TextAlign.center,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                )
              else
                ConstrainedBox(
                  constraints: const BoxConstraints(maxHeight: 360),
                  child: ListView(
                    shrinkWrap: true,
                    children: [
                      for (final entry in matches)
                        Material(
                          color: Colors.transparent,
                          child: InkWell(
                            borderRadius: BorderRadius.circular(12),
                            onTap: () => _select(entry),
                            child: Padding(
                              padding: const EdgeInsets.symmetric(
                                horizontal: 12,
                                vertical: 11,
                              ),
                              child: Row(
                                children: [
                                  Icon(entry.icon, size: 19, color: c.accent),
                                  const SizedBox(width: 12),
                                  Expanded(
                                    flex: 3,
                                    child: Text(
                                      entry.label,
                                      maxLines: 1,
                                      overflow: TextOverflow.ellipsis,
                                      style: TextStyle(
                                        fontFamily: 'Vazirmatn',
                                        fontSize: 13.5,
                                        fontWeight: FontWeight.w600,
                                        color: c.text,
                                      ),
                                    ),
                                  ),
                                  if (entry.hint != null)
                                    Flexible(
                                      child: Text(
                                        entry.hint!,
                                        maxLines: 1,
                                        overflow: TextOverflow.ellipsis,
                                        textAlign: TextAlign.end,
                                        style: TextStyle(
                                          fontFamily: 'Vazirmatn',
                                          fontSize: 11.5,
                                          color: c.muted,
                                        ),
                                      ),
                                    ),
                                  const SizedBox(width: 8),
                                  Icon(
                                    l.isFa
                                        ? Icons.arrow_back_rounded
                                        : Icons.arrow_forward_rounded,
                                    size: 15,
                                    color: c.muted,
                                  ),
                                ],
                              ),
                            ),
                          ),
                        ),
                    ],
                  ),
                ),
              const SizedBox(height: 8),
              Row(
                children: [
                  Icon(Icons.keyboard_rounded, size: 14, color: c.muted),
                  const SizedBox(width: 6),
                  Expanded(
                    child: Text(
                      l.t('ui.enter_to_open_esc_to_close'),
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(fontSize: 11),
                    ),
                  ),
                ],
              ),
            ],
          ),
        ),
      ),
    );
  }
}

/// Collapses groups that only hold a single entry.
///
/// A one-child group makes the user open a folder that repeats the destination
/// underneath. Promoting the child keeps the drawer flat without special-casing
/// any particular index, so future single-entry groups collapse automatically.
List<_DrawerEntry> _collapseSingleChildGroups(List<_DrawerEntry> entries) {
  final result = <_DrawerEntry>[];
  for (final entry in entries) {
    if (!entry.isGroup) {
      result.add(entry);
      continue;
    }
    final children = _collapseSingleChildGroups(entry.children);
    if (children.length == 1) {
      result.add(children.single);
    } else {
      result.add(
        _DrawerEntry.group(
          icon: entry.icon,
          label: entry.label,
          hint: entry.hint,
          children: children,
        ),
      );
    }
  }
  return result;
}

_DrawerEntry _discreteGroup(L10n l10n) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.calculate_rounded,
    label: l10n.t('ui.area.discrete'),
    hint: l10n.t('ui.area.discrete.blurb'),
    children: [
      link(221, Icons.calculate_rounded, 'topic.discrete_combinations.title'),
      link(222, Icons.swap_horiz_rounded, 'topic.discrete_permutations.title'),
      link(223, Icons.shuffle_rounded, 'topic.discrete_derangements.title'),
      link(224, Icons.account_tree_rounded, 'topic.discrete_stirling.title'),
      link(225, Icons.bubble_chart_rounded, 'topic.discrete_bell.title'),
      link(226, Icons.polyline_rounded, 'topic.discrete_catalan.title'),
      link(227, Icons.grid_view_rounded, 'topic.discrete_partitions.title'),
      link(228, Icons.repeat_rounded, 'topic.discrete_recurrence.title'),
      link(229, Icons.rule_rounded, 'topic.discrete_crt.title'),
      link(230, Icons.lock_rounded, 'topic.discrete_modinv.title'),
      link(231, Icons.toggle_on_rounded, 'topic.discrete_boolean.title'),
      link(232, Icons.route_rounded, 'topic.discrete_graph_paths.title'),
      link(233, Icons.hub_rounded, 'topic.discrete_graph_structure.title'),
      link(258, Icons.verified_rounded, 'topic.discrete_isprime.title'),
      link(259, Icons.call_split_rounded, 'topic.discrete_factorize.title'),
      link(260, Icons.percent_rounded, 'topic.discrete_phi.title'),
      link(261, Icons.account_tree_rounded, 'topic.discrete_relation.title'),
    ],
  );
}

_DrawerEntry _probabilityGroup(L10n l10n) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.insights_rounded,
    label: l10n.t('ui.area.probability'),
    hint: l10n.t('ui.area.probability.blurb'),
    children: [
      link(234, Icons.call_split_rounded, 'topic.prob_bayes.title'),
      link(235, Icons.merge_type_rounded, 'topic.prob_total.title'),
      link(236, Icons.bar_chart_rounded, 'topic.prob_binomial.title'),
      link(237, Icons.stairs_rounded, 'topic.prob_geometric.title'),
      link(238, Icons.repeat_on_rounded, 'topic.prob_negbinom.title'),
      link(239, Icons.inventory_2_rounded, 'topic.prob_hypergeometric.title'),
      link(240, Icons.scatter_plot_rounded, 'topic.prob_poisson.title'),
      link(241, Icons.ssid_chart_rounded, 'topic.prob_normal.title'),
      link(242, Icons.waves_rounded, 'topic.prob_gamma.title'),
      link(243, Icons.water_drop_rounded, 'topic.prob_beta.title'),
      link(244, Icons.functions_rounded, 'topic.prob_chi2.title'),
      link(245, Icons.compare_arrows_rounded, 'topic.prob_t.title'),
      link(246, Icons.balance_rounded, 'topic.prob_f.title'),
      link(247, Icons.summarize_rounded, 'topic.prob_describe.title'),
      link(248, Icons.timeline_rounded, 'topic.prob_correlation.title'),
      link(249, Icons.show_chart_rounded, 'topic.prob_regression.title'),
      link(250, Icons.straighten_rounded, 'topic.prob_ztest.title'),
      link(251, Icons.linear_scale_rounded, 'topic.prob_ttest.title'),
      link(252, Icons.compare_arrows_rounded, 'topic.prob_ttest2.title'),
      link(253, Icons.checklist_rounded, 'topic.prob_chisq_gof.title'),
      link(254, Icons.stacked_bar_chart_rounded, 'topic.prob_anova.title'),
      link(255, Icons.vertical_align_center_rounded, 'topic.prob_ci.title'),
      link(256, Icons.alt_route_rounded, 'topic.prob_markov.title'),
      link(257, Icons.functions_rounded, 'topic.prob_mgf.title'),
      link(262, Icons.grid_on_rounded, 'topic.prob_chisq_indep.title'),
    ],
  );
}

_DrawerEntry _geometryGroup(L10n l10n, {bool includeTrajectoryLinks = true}) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.join_inner_rounded,
    label: l10n.t('ui.area.geometry'),
    hint: l10n.t('ui.area.geometry.blurb'),
    children: [
      link(
        kGeometryLinePage,
        Icons.straighten_rounded,
        'topic.geom_line_2d.title',
      ),
      link(
        kGeomTriangleSolverPage,
        Icons.change_history_rounded,
        'topic.geom_triangle_solver.title',
      ),
      link(
        kGeomTriangleCentersPage,
        Icons.scatter_plot_rounded,
        'topic.geom_triangle_centers.title',
      ),
      link(
        kGeomCircleTheoremsPage,
        Icons.circle_outlined,
        'topic.geom_circle_theorems.title',
      ),
      link(
        kGeomPolygonMetricsPage,
        Icons.hexagon_outlined,
        'topic.geom_polygon_metrics.title',
      ),
      link(
        kGeomSimilarityRatiosPage,
        Icons.percent_rounded,
        'topic.geom_similarity_ratios.title',
      ),
      link(
        kGeomSolids3dPage,
        Icons.view_in_ar_rounded,
        'topic.geom_solids_3d.title',
      ),
      link(
        kGeomVectors3dPage,
        Icons.threed_rotation_rounded,
        'topic.geom_vectors_3d.title',
      ),
      link(
        kGeomLinePlane3dPage,
        Icons.linear_scale_rounded,
        'topic.geom_line_plane_3d.title',
      ),
      link(
        kGeomSphere3dPage,
        Icons.public_rounded,
        'topic.geom_sphere_3d.title',
      ),
      link(
        kGeomCoordsConvertPage,
        Icons.swap_horiz_rounded,
        'topic.geom_coords_convert.title',
      ),
      link(
        kGeomCurve2dDiffPage,
        Icons.timeline_rounded,
        'topic.geom_curve_2d_diff.title',
      ),
      link(
        kGeomOsculatingEvolutePage,
        Icons.blur_circular_rounded,
        'topic.geom_osculating_evolute.title',
      ),
      link(
        kGeomFrenet3dPage,
        Icons.threed_rotation_rounded,
        'topic.geom_frenet_3d.title',
      ),
      link(
        kGeomArcReparamPage,
        Icons.straighten_rounded,
        'topic.geom_arc_reparam.title',
      ),
      link(
        kGeomIsoclinesPage,
        Icons.grid_on_rounded,
        'topic.geom_isoclines.title',
      ),
      link(
        kGeomPhaseGeometryPage,
        Icons.scatter_plot_rounded,
        'topic.geom_phase_geometry.title',
      ),
      link(
        kGeomTransform2dPage,
        Icons.transform_rounded,
        'topic.geom_transform_2d.title',
      ),
      link(
        kGeomTransform3dPage,
        Icons.threed_rotation_rounded,
        'topic.geom_transform_3d.title',
      ),
      link(
        kGeomConicClassifyPage,
        Icons.adjust_rounded,
        'topic.geom_conic_classify.title',
      ),
      link(
        kGeomQuadricClassifyPage,
        Icons.blur_circular_rounded,
        'topic.geom_quadric_classify.title',
      ),
      link(
        kGeomQuadraticFormPage,
        Icons.grid_4x4_rounded,
        'topic.geom_quadratic_form.title',
      ),
      link(
        kGeomLeastSquaresFitPage,
        Icons.show_chart_rounded,
        'topic.geom_least_squares_fit.title',
      ),
      link(
        kGeomSurfaceTangentPage,
        Icons.architecture_rounded,
        'topic.geom_surface_tangent.title',
      ),
      link(
        kGeomFirstFundamentalPage,
        Icons.straighten_rounded,
        'topic.geom_first_fundamental.title',
      ),
      link(
        kGeomSecondFundamentalPage,
        Icons.layers_rounded,
        'topic.geom_second_fundamental.title',
      ),
      link(
        kGeomSurfaceCurvaturePage,
        Icons.blur_on_rounded,
        'topic.geom_surface_curvature.title',
      ),
      link(
        kGeomSurfaceCurvesPage,
        Icons.gesture_rounded,
        'topic.geom_surface_curves.title',
      ),
      link(
        kGeomChristoffelPage,
        Icons.grid_on_rounded,
        'topic.geom_christoffel.title',
      ),
      link(
        kGeomGeodesicsPage,
        Icons.route_rounded,
        'topic.geom_geodesics.title',
      ),
      link(
        kGeomGlobalSurfacePage,
        Icons.travel_explore_rounded,
        'topic.geom_global_surface.title',
      ),
      link(
        kGeomProjective2dPage,
        Icons.filter_center_focus_rounded,
        'topic.geom_projective_2d.title',
      ),
      link(
        kGeomBarycentricPage,
        Icons.pie_chart_outline_rounded,
        'topic.geom_barycentric.title',
      ),
      link(
        kGeomResultantElimPage,
        Icons.functions_rounded,
        'topic.geom_resultant_elim.title',
      ),
      link(
        kGeomBezierSplinePage,
        Icons.draw_rounded,
        'topic.geom_bezier_spline.title',
      ),
      link(
        kGeomVoronoiDelaunayPage,
        Icons.hub_rounded,
        'topic.geom_voronoi_delaunay.title',
      ),
      link(
        kGeomPolygonClipPage,
        Icons.crop_rounded,
        'topic.geom_polygon_clip.title',
      ),
      link(
        kGeomConvexHullPage,
        Icons.scatter_plot_rounded,
        'topic.geom_convex_hull.title',
      ),
      link(
        kGeomMeshSimplifyPage,
        Icons.deblur_rounded,
        'topic.geom_mesh_simplify.title',
      ),
      link(
        kImplicitSurfacePage,
        Icons.view_in_ar_rounded,
        'ui.implicit_surface',
      ),
      link(kCurve3DPage, Icons.timeline_rounded, 'ui.curve_3d'),
      link(kParamSurfacePage, Icons.grid_3x3_rounded, 'ui.param_surface_3d'),
      // The drawer lists these four workbenches under their own chapters, so
      // repeating them here would duplicate search and history entries.
      if (includeTrajectoryLinks) ...[
        link(4, Icons.join_inner_rounded, 'ui.envelope'),
        link(20, Icons.swap_calls_rounded, 'ui.orthogonal_trajectories'),
        // Oblique trajectories are a secondary route from the envelope page.
        link(21, Icons.swap_horiz_rounded, 'ui.oblique_trajectories'),
        link(3, Icons.grid_on_rounded, 'ui.wronskian'),
      ],
    ],
  );
}

List<_DrawerEntry> _navSections(L10n l10n) {
  _DrawerEntry soon(int index, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: index, icon: icon, label: l10n.t(labelKey));

  // An implemented curriculum slot.  It looks like a normal link because the
  // workbench behind it is ready, not a reserved placeholder.
  _DrawerEntry topic(int index, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: index, icon: icon, label: l10n.t(labelKey));

  return _collapseSingleChildGroups(<_DrawerEntry>[
    _DrawerEntry.group(
      icon: Icons.grid_on_rounded,
      label: l10n.t('nav.group.linalg'),
      hint: l10n.t('ui.matrices_eigenvalues'),
      children: [
        _DrawerEntry.link(
          index: 1,
          icon: Icons.dashboard_customize_rounded,
          label: l10n.t('linalg.home.overview'),
          hint: l10n.t('linalg.home.subtitle'),
        ),
        _DrawerEntry.group(
          icon: Icons.table_rows_rounded,
          label: l10n.t('nav.group.linalg.matrices'),
          children: [
            topic(127, Icons.table_rows_rounded, 'topic.linalg_rank.title'),
            topic(128, Icons.calculate_rounded, 'topic.linalg_det.title'),
            topic(129, Icons.flip_rounded, 'topic.linalg_inverse.title'),
            topic(130, Icons.call_split_rounded, 'topic.linalg_lu.title'),
            topic(126, Icons.calculate_rounded, 'topic.linear_solve.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.blur_on_rounded,
          label: l10n.t('nav.group.linalg.vector_spaces'),
          children: [
            topic(131, Icons.blur_on_rounded, 'topic.linalg_span.title'),
            topic(132, Icons.rule_rounded, 'topic.linalg_independence.title'),
            topic(133, Icons.account_tree_rounded, 'topic.linalg_basis.title'),
            topic(
              134,
              Icons.my_location_rounded,
              'topic.linalg_coordinates.title',
            ),
            topic(
              135,
              Icons.swap_horiz_rounded,
              'topic.linalg_change_basis.title',
            ),
            topic(136, Icons.checklist_rounded, 'topic.linalg_subspace.title'),
            topic(144, Icons.hub_rounded, 'topic.linalg_graph.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.vertical_align_center_rounded,
          label: l10n.t('nav.group.linalg.orthogonality'),
          children: [
            topic(
              137,
              Icons.vertical_align_center_rounded,
              'topic.linalg_projection.title',
            ),
            topic(
              138,
              Icons.auto_fix_high_rounded,
              'topic.linalg_gram_schmidt.title',
            ),
            topic(139, Icons.qr_code_2_rounded, 'topic.linalg_qr.title'),
            topic(
              140,
              Icons.show_chart_rounded,
              'topic.linalg_least_squares.title',
            ),
            topic(
              143,
              Icons.blur_circular_rounded,
              'topic.linalg_orthogonal_complement.title',
            ),
            topic(145, Icons.graphic_eq_rounded, 'topic.linalg_fft.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.filter_center_focus_rounded,
          label: l10n.t('nav.group.linalg.eigen'),
          children: [
            topic(28, Icons.grid_4x4_rounded, 'topic.matrix_eigen.title'),
            topic(
              141,
              Icons.filter_center_focus_rounded,
              'topic.linalg_diagonalize.title',
            ),
            topic(142, Icons.bolt_rounded, 'topic.linalg_power.title'),
            topic(
              146,
              Icons.compare_arrows_rounded,
              'topic.linalg_similarity.title',
            ),
            topic(147, Icons.timeline_rounded, 'topic.linalg_matrix_exp.title'),
            topic(156, Icons.balance_rounded, 'topic.linalg_symmetric.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.check_circle_rounded,
          label: l10n.t('nav.group.linalg.positive'),
          children: [
            topic(
              148,
              Icons.check_circle_rounded,
              'topic.linalg_positive_definite.title',
            ),
            topic(149, Icons.auto_graph_rounded, 'topic.linalg_svd.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.straighten_rounded,
          label: l10n.t('nav.group.linalg.numerical'),
          children: [
            topic(150, Icons.straighten_rounded, 'topic.linalg_norm.title'),
            topic(
              151,
              Icons.trending_up_rounded,
              'topic.linalg_power_iteration.title',
            ),
            topic(
              152,
              Icons.qr_code_2_rounded,
              'topic.linalg_qr_algorithm.title',
            ),
            topic(153, Icons.sync_rounded, 'topic.linalg_iterative.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.linear_scale_rounded,
          label: l10n.t('nav.group.linalg.optimization'),
          children: [
            topic(154, Icons.linear_scale_rounded, 'topic.linalg_lp.title'),
            topic(155, Icons.sports_esports_rounded, 'topic.linalg_game.title'),
          ],
        ),
      ],
    ),
    _DrawerEntry.group(
      icon: Icons.functions_rounded,
      label: l10n.t('ui.differential_equations'),
      hint: l10n.t('ui.area.de.blurb'),
      children: [
        // The solver is the primary action, so it stays above the curriculum
        // groups even though it is a single link.
        _DrawerEntry.link(
          index: 2,
          icon: Icons.edit_note_rounded,
          label: l10n.t('ui.solve_an_equation'),
          hint: l10n.t('ui.forms'),
        ),
        _DrawerEntry.group(
          icon: Icons.alt_route_rounded,
          label: l10n.t('nav.group.ch2'),
          children: [
            soon(98, Icons.explore_rounded, 'nav.98.label'),
            soon(66, Icons.compare_arrows_rounded, 'nav.66.label'),
            soon(99, Icons.linear_scale_rounded, 'nav.99.label'),
            soon(100, Icons.call_split_rounded, 'nav.100.label'),
            soon(101, Icons.rule_rounded, 'nav.101.label'),
            soon(102, Icons.balance_rounded, 'nav.102.label'),
            soon(103, Icons.functions_rounded, 'nav.103.label'),
            soon(67, Icons.verified_user_rounded, 'nav.67.label'),
            soon(68, Icons.format_list_numbered_rounded, 'nav.68.label'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.vibration_rounded,
          label: l10n.t('nav.group.ch3'),
          children: [
            topic(3, Icons.grid_on_rounded, 'ui.wronskian'),
            soon(104, Icons.push_pin_rounded, 'nav.104.label'),
            soon(105, Icons.blur_on_rounded, 'nav.105.label'),
            soon(106, Icons.repeat_rounded, 'nav.106.label'),
            soon(107, Icons.add_circle_outline_rounded, 'nav.107.label'),
            soon(108, Icons.tune_rounded, 'nav.108.label'),
            topic(50, Icons.architecture_rounded, 'topic.spring_mass.title'),
            topic(
              51,
              Icons.vibration_rounded,
              'topic.damped_oscillation.title',
            ),
            topic(52, Icons.electrical_services_rounded, 'topic.circuit.title'),
            soon(69, Icons.graphic_eq_rounded, 'nav.69.label'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.stairs_rounded,
          label: l10n.t('nav.group.ch4'),
          children: [
            soon(70, Icons.functions_rounded, 'nav.70.label'),
            soon(109, Icons.layers_rounded, 'nav.109.label'),
            soon(110, Icons.layers_clear_rounded, 'nav.110.label'),
            soon(71, Icons.tune_rounded, 'nav.71.label'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.auto_graph_rounded,
          label: l10n.t('ui.series_special_functions'),
          children: [
            topic(32, Icons.auto_graph_rounded, 'topic.series_power.title'),
            topic(
              33,
              Icons.adjust_rounded,
              'topic.series_singular_points.title',
            ),
            topic(
              35,
              Icons.legend_toggle_rounded,
              'topic.special_legendre.title',
            ),
            topic(111, Icons.functions_rounded, 'topic.euler_equations.title'),
            topic(
              34,
              Icons.account_tree_rounded,
              'topic.series_frobenius.title',
            ),
            topic(36, Icons.cyclone_rounded, 'topic.special_bessel.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.transform_rounded,
          label: l10n.t('ui.transforms'),
          children: [
            topic(37, Icons.transform_rounded, 'topic.laplace.title'),
            topic(
              114,
              Icons.linear_scale_rounded,
              'topic.transform_derivatives.title',
            ),
            topic(115, Icons.rule_rounded, 'topic.laplace_ivp.title'),
            topic(38, Icons.u_turn_left_rounded, 'topic.inverse_laplace.title'),
            topic(72, Icons.stairs_rounded, 'topic.step_functions.title'),
            topic(73, Icons.bolt_rounded, 'topic.discontinuous_forcing.title'),
            topic(74, Icons.flash_on_rounded, 'topic.impulse.title'),
            topic(39, Icons.join_full_rounded, 'topic.convolution.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.account_tree_rounded,
          label: l10n.t('nav.group.ch7'),
          children: [
            topic(27, Icons.hub_rounded, 'topic.linear_system.title'),
            topic(75, Icons.account_tree_rounded, 'topic.system_theory.title'),
            topic(
              76,
              Icons.blur_on_rounded,
              'topic.system_complex_eigen.title',
            ),
            topic(77, Icons.grid_4x4_rounded, 'topic.system_fundamental.title'),
            topic(78, Icons.repeat_rounded, 'topic.system_repeated.title'),
            topic(
              79,
              Icons.add_circle_outline_rounded,
              'topic.system_nonhomogeneous.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.scatter_plot_rounded,
          label: l10n.t('nav.group.ch9'),
          children: [
            topic(29, Icons.scatter_plot_rounded, 'topic.phase_portrait.title'),
            topic(30, Icons.place_rounded, 'topic.critical_points.title'),
            topic(31, Icons.pets_rounded, 'topic.predator_prey.title'),
            topic(
              81,
              Icons.compare_arrows_rounded,
              'topic.competing_species.title',
            ),
            topic(82, Icons.trending_down_rounded, 'topic.liapunov.title'),
            topic(83, Icons.all_inclusive_rounded, 'topic.limit_cycle.title'),
            topic(
              84,
              Icons.scatter_plot_rounded,
              'topic.chaos_attractor.title',
            ),
            topic(
              112,
              Icons.linear_scale_rounded,
              'topic.local_linearization.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.calculate_rounded,
          label: l10n.t('ui.numerical_methods'),
          children: [
            topic(42, Icons.straighten_rounded, 'topic.euler.title'),
            topic(65, Icons.linear_scale_rounded, 'topic.heun.title'),
            topic(43, Icons.stacked_line_chart_rounded, 'topic.rk4.title'),
            topic(
              44,
              Icons.format_list_numbered_rounded,
              'topic.multistep.title',
            ),
            topic(
              45,
              Icons.error_outline_rounded,
              'topic.error_convergence.title',
            ),
            topic(
              80,
              Icons.stacked_line_chart_rounded,
              'topic.system_rk4.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.grid_on_rounded,
          label: l10n.t('nav.group.ch10'),
          children: [
            topic(
              40,
              Icons.multiline_chart_rounded,
              'topic.fourier_series.title',
            ),
            topic(86, Icons.rule_rounded, 'topic.fourier_convergence.title'),
            topic(87, Icons.balance_rounded, 'topic.fourier_even_odd.title'),
            topic(57, Icons.call_split_rounded, 'topic.pde_separation.title'),
            topic(58, Icons.local_fire_department_rounded, 'topic.heat.title'),
            topic(
              88,
              Icons.local_fire_department_rounded,
              'topic.heat_derivation.title',
            ),
            topic(
              113,
              Icons.local_fire_department_rounded,
              'topic.heat_other_bc.title',
            ),
            topic(59, Icons.waves_rounded, 'topic.wave.title'),
            topic(89, Icons.waves_rounded, 'topic.wave_derivation.title'),
            topic(60, Icons.blur_circular_rounded, 'topic.laplace_pde.title'),
            topic(85, Icons.straighten_rounded, 'topic.bvp_two_point.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.auto_graph_rounded,
          label: l10n.t('nav.group.ch11'),
          children: [
            topic(90, Icons.link_rounded, 'topic.bvp_occurrence.title'),
            topic(91, Icons.auto_graph_rounded, 'topic.sturm_liouville.title'),
            topic(
              92,
              Icons.add_chart_rounded,
              'topic.bvp_nonhomogeneous.title',
            ),
            topic(
              93,
              Icons.adjust_rounded,
              'topic.sturm_liouville_singular.title',
            ),
            topic(94, Icons.cyclone_rounded, 'topic.bessel_series.title'),
            topic(95, Icons.functions_rounded, 'topic.orthogonal_series.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.science_rounded,
          label: l10n.t('ui.applications'),
          children: [
            topic(46, Icons.trending_up_rounded, 'topic.growth_decay.title'),
            topic(47, Icons.thermostat_rounded, 'topic.cooling.title'),
            topic(48, Icons.groups_rounded, 'topic.logistic.title'),
            topic(49, Icons.science_rounded, 'topic.mixing.title'),
            topic(53, Icons.arrow_downward_rounded, 'topic.falling_body.title'),
            _DrawerEntry.link(
              index: 4,
              icon: Icons.join_inner_rounded,
              label: l10n.t('ui.envelope'),
            ),
            _DrawerEntry.link(
              index: 20,
              icon: Icons.swap_calls_rounded,
              label: l10n.t('ui.orthogonal_trajectories'),
              hint: l10n.t('ui.right_angles'),
            ),
          ],
        ),
      ],
    ),
    _DrawerEntry.group(
      icon: Icons.calculate_rounded,
      label: l10n.t('ui.differential_integral'),
      hint: l10n.t('ui.area.calculus.blurb'),
      children: [
        _DrawerEntry.group(
          icon: Icons.category_rounded,
          label: l10n.t('nav.group.calculus_foundations'),
          children: [
            _DrawerEntry.link(
              index: 7,
              icon: Icons.linear_scale_rounded,
              label: l10n.t('ui.limit'),
              hint: l10n.t('ui.both_sides'),
            ),
            _DrawerEntry.link(
              index: 8,
              icon: Icons.timeline_rounded,
              label: l10n.t('ui.continuity'),
            ),
            _DrawerEntry.link(
              index: 9,
              icon: Icons.explore_rounded,
              label: l10n.t('ui.domain_range'),
              hint: l10n.t('ui.plot'),
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.drive_file_rename_outline_rounded,
          label: l10n.t('nav.group.calculus_differentiation'),
          children: [
            _DrawerEntry.link(
              index: 5,
              icon: Icons.drive_file_rename_outline_rounded,
              label: l10n.t('ui.derivative'),
              hint: l10n.t('ui.1st_10th_order'),
            ),
            _DrawerEntry.group(
              icon: Icons.insights_rounded,
              label: l10n.t('ui.applications_of_the_derivative'),
              children: [
                _DrawerEntry.link(
                  index: 10,
                  icon: Icons.insights_rounded,
                  label: l10n.t('ui.function_behaviour'),
                ),
                _DrawerEntry.link(
                  index: 11,
                  icon: Icons.show_chart_rounded,
                  label: l10n.t('ui.tangent_normal'),
                ),
                _DrawerEntry.link(
                  index: 12,
                  icon: Icons.vertical_align_bottom_rounded,
                  label: l10n.t('ui.optimisation'),
                ),
                _DrawerEntry.link(
                  index: 13,
                  icon: Icons.speed_rounded,
                  label: l10n.t('ui.related_rates'),
                ),
                _DrawerEntry.group(
                  icon: Icons.rule_rounded,
                  label: l10n.t('ui.important_theorems'),
                  children: [
                    _DrawerEntry.link(
                      index: 14,
                      icon: Icons.compare_arrows_rounded,
                      label: l10n.t('ui.l_h_pital_s_rule'),
                    ),
                    _DrawerEntry.link(
                      index: 15,
                      icon: Icons.rule_rounded,
                      label: l10n.t('ui.mean_value_theorem'),
                    ),
                    _DrawerEntry.link(
                      index: 16,
                      icon: Icons.horizontal_rule_rounded,
                      label: l10n.t('ui.rolle_s_theorem'),
                    ),
                    _DrawerEntry.link(
                      index: 18,
                      icon: Icons.menu_book_rounded,
                      label: l10n.t('ui.derivative_theorems_complete'),
                    ),
                  ],
                ),
              ],
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.integration_instructions_rounded,
          label: l10n.t('nav.group.calculus_integration'),
          children: [
            _DrawerEntry.link(
              index: 6,
              icon: Icons.integration_instructions_rounded,
              label: l10n.t('ui.integral'),
              hint: l10n.t('ui.1d_2d_3d'),
            ),
            _DrawerEntry.link(
              index: 24,
              icon: Icons.architecture_rounded,
              label: l10n.t('ui.integral_applications'),
              hint: l10n.t('ui.area_volume'),
            ),
            topic(
              97,
              Icons.integration_instructions_rounded,
              'topic.integration_techniques.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.multiline_chart_rounded,
          label: l10n.t('nav.group.calculus_series'),
          children: [
            _DrawerEntry.link(
              index: 23,
              icon: Icons.polyline_rounded,
              label: l10n.t('ui.taylor_maclaurin'),
              hint: l10n.t('ui.polynomial'),
            ),
            _DrawerEntry.link(
              index: 26,
              icon: Icons.waves_rounded,
              label: l10n.t('ui.series_convergence'),
              hint: l10n.t('ui.tests'),
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.extension_rounded,
          label: l10n.t('nav.group.calculus_further'),
          children: [
            _DrawerEntry.link(
              index: 25,
              icon: Icons.grid_4x4_rounded,
              label: l10n.t('ui.partial_derivatives'),
              hint: l10n.t('ui.gradient'),
            ),
            topic(96, Icons.show_chart_rounded, 'topic.transcendental.title'),
          ],
        ),
      ],
    ),
    _geometryGroup(l10n, includeTrajectoryLinks: false),
    _discreteGroup(l10n),
    _probabilityGroup(l10n),
  ]);
}

/// One destination row in the drawer. Icon plus label, never icon alone: the
/// subject does not depend on colour memory.
class _DrawerTile extends StatelessWidget {
  const _DrawerTile({
    required this.icon,
    required this.label,
    required this.selected,
    required this.onTap,
    this.hint,
  });

  final IconData icon;
  final String label;
  final String? hint;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 2),
      child: Material(
        color: selected ? c.accentSoft : Colors.transparent,
        borderRadius: BorderRadius.circular(12),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(12),
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 13, vertical: 12),
            child: Row(
              children: [
                Icon(icon, size: 19, color: selected ? c.accent : c.muted),
                const SizedBox(width: 11),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        label,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: 13,
                          fontWeight: selected
                              ? FontWeight.w700
                              : FontWeight.w500,
                          color: selected ? c.accent : c.text,
                        ),
                      ),
                    ],
                  ),
                ),
                if (selected)
                  Container(
                    width: 5,
                    height: 5,
                    decoration: BoxDecoration(
                      color: c.accent,
                      shape: BoxShape.circle,
                    ),
                  )
                else if (hint != null && hint!.isNotEmpty)
                  Flexible(
                    child: Padding(
                      padding: const EdgeInsetsDirectional.only(start: 6),
                      child: Text(
                        hint!,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        textAlign: TextAlign.end,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: 12,
                          color: c.muted,
                        ),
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
}

/// The Infinit Lab mark: the same artwork as the launcher icon, tinted with the
/// active palette. Using the real drawing instead of a tiny hand-built path
/// keeps the loops and the 0/1 counters smooth at header sizes.
class _Header extends StatelessWidget {
  const _Header({
    required this.l10n,
    required this.title,
    required this.isHome,
    required this.onMenu,
    required this.onBack,
    required this.onSearch,
    required this.onSettings,
    required this.onShortcuts,
  });

  final L10n l10n;

  /// The current screen's name. The brand mark is only on Lab; inner screens
  /// show where the reader is, so the title is the way back marker.
  final String title;
  final bool isHome;
  final VoidCallback onMenu;
  final VoidCallback? onBack;
  final VoidCallback onSearch;
  final VoidCallback onSettings;
  final VoidCallback? onShortcuts;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final compact = constraints.maxWidth < 700;
        final showPalette = constraints.maxWidth >= 880;
        return SizedBox(
          height: 56,
          child: Row(
            children: [
              _RoundIconButton(
                tooltip: l10n.t('ui.open_menu'),
                icon: Icons.menu_rounded,
                onPressed: onMenu,
              ),
              if (onBack != null) ...[
                const SizedBox(width: 4),
                _RoundIconButton(
                  tooltip: l10n.t('ui.back'),
                  icon: Icons.arrow_back_rounded,
                  mirror: true,
                  onPressed: onBack!,
                ),
              ],
              const SizedBox(width: 8),
              Expanded(
                child: Align(
                  alignment: AlignmentDirectional.centerStart,
                  child: isHome
                      // The mark and the wordmark are one lockup, so their
                      // order and orientation stay the same in every
                      // language: mark, then "infinit".
                      ? Directionality(
                          textDirection: TextDirection.ltr,
                          child: Row(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              InfinitMark(size: compact ? 26 : 34),
                              SizedBox(width: compact ? 8 : 12),
                              Flexible(
                                child: Text(
                                  title,
                                  maxLines: 1,
                                  overflow: TextOverflow.ellipsis,
                                  style: Theme.of(context).textTheme.titleLarge
                                      ?.copyWith(
                                        fontFamily: 'SpaceGrotesk',
                                        fontSize: compact ? 20 : 24,
                                        fontWeight: FontWeight.w700,
                                        letterSpacing: -0.5,
                                      ),
                                ),
                              ),
                            ],
                          ),
                        )
                      : Text(
                          title,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: Theme.of(context).textTheme.titleLarge
                              ?.copyWith(
                                fontFamily: 'Vazirmatn',
                                fontSize: 16,
                                fontWeight: FontWeight.w700,
                                letterSpacing: -0.3,
                              ),
                        ),
                ),
              ),
              if (showPalette) ...[
                const SizedBox(width: 24),
                Expanded(
                  child: Align(
                    alignment: AlignmentDirectional.centerEnd,
                    child: _HeaderSearch(l10n: l10n, onTap: onSearch),
                  ),
                ),
              ],
              if (onShortcuts != null && !compact) ...[
                const SizedBox(width: 6),
                _RoundIconButton(
                  tooltip: l10n.t('ui.keyboard_shortcuts'),
                  icon: Icons.keyboard_alt_outlined,
                  onPressed: onShortcuts!,
                ),
              ],
              // The palette field already is the search on wide screens.
              if (!showPalette) ...[
                const SizedBox(width: 4),
                _RoundIconButton(
                  tooltip: _isMobilePlatform
                      ? l10n.t('ui.search_modules')
                      : l10n.t('ui.search_modules_ctrl_k'),
                  icon: Icons.search_rounded,
                  onPressed: onSearch,
                ),
              ],
              // A phone has room for the page name, search and one action.
              // Settings stays in the drawer, one clearly labelled tap away.
              // Below 360 dp the brand needs that room more than the gear does.
              if (!compact ||
                  (isHome && MediaQuery.sizeOf(context).width >= 360)) ...[
                const SizedBox(width: 4),
                _RoundIconButton(
                  tooltip: l10n.t('ui.settings_ctrl'),
                  icon: Icons.settings_rounded,
                  onPressed: onSettings,
                ),
              ],
            ],
          ),
        );
      },
    );
  }
}

/// The command-palette field in the desktop header. It is a button, not an
/// input: typing belongs in the palette's own search box, which owns focus,
/// history and keyboard navigation.
class _HeaderSearch extends StatelessWidget {
  const _HeaderSearch({required this.l10n, required this.onTap});

  final L10n l10n;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      button: true,
      label: l10n.t('ui.search_modules_ctrl_k'),
      child: Material(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(10),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(10),
          child: Container(
            constraints: const BoxConstraints(maxWidth: 360),
            padding: const EdgeInsetsDirectional.fromSTEB(11, 9, 7, 9),
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(10),
              border: Border.all(color: c.line),
            ),
            child: Row(
              children: [
                Icon(Icons.search_rounded, size: 17, color: c.muted),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    l10n.t('ui.search_modules_2'),
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: 12.5,
                      color: c.muted,
                    ),
                  ),
                ),
                Container(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 6,
                    vertical: 2,
                  ),
                  decoration: BoxDecoration(
                    color: c.card,
                    borderRadius: BorderRadius.circular(6),
                    border: Border.all(color: c.line),
                  ),
                  child: Text(
                    'Ctrl K',
                    textDirection: TextDirection.ltr,
                    style: TextStyle(
                      fontFamily: 'SpaceGrotesk',
                      fontSize: 10,
                      fontWeight: FontWeight.w600,
                      color: c.muted,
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
}

/// One keycap + description row inside the shortcut sheet and the settings page.
class _ShortcutLine extends StatelessWidget {
  const _ShortcutLine({required this.keys, required this.label});

  final List<String> keys;
  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      children: [
        for (final key in keys) ...[
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
            decoration: BoxDecoration(
              color: c.card,
              borderRadius: BorderRadius.circular(7),
              border: Border.all(color: c.line),
            ),
            child: Text(
              key,
              textDirection: TextDirection.ltr,
              style: TextStyle(
                fontFamily: 'SpaceGrotesk',
                fontSize: 11,
                fontWeight: FontWeight.w600,
                color: c.text,
              ),
            ),
          ),
          const SizedBox(width: 4),
        ],
        const SizedBox(width: 6),
        Expanded(
          child: Text(label, style: Theme.of(context).textTheme.bodySmall),
        ),
      ],
    );
  }
}

class _RoundIconButton extends StatelessWidget {
  const _RoundIconButton({
    required this.tooltip,
    required this.icon,
    required this.onPressed,
    this.mirror = false,
  });

  final String tooltip;
  final IconData icon;
  final VoidCallback onPressed;

  /// Back and forward arrows follow the reading direction; a tool that has a
  /// fixed direction (a settings cog) does not.
  final bool mirror;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return IconButton(
      tooltip: tooltip,
      onPressed: onPressed,
      style: IconButton.styleFrom(
        backgroundColor: c.card,
        side: BorderSide(color: c.line),
        // The circle stays 40; the padded tap target keeps 48 for the
        // accessibility guideline.
        minimumSize: const Size(40, 40),
        padding: const EdgeInsets.all(10),
        tapTargetSize: MaterialTapTargetSize.padded,
      ),
      icon: mirror
          ? MirrorIcon(icon, size: 20, color: c.muted)
          : Icon(icon, size: 20, color: c.muted),
    );
  }
}

// --------------------------------------------------------------------- home

class _LibrarySection extends StatelessWidget {
  const _LibrarySection({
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
    final favorites = settings.favorites;
    if (favorites.isEmpty) return const SizedBox.shrink();
    final nav = _flattenNav(_navSections(l10n));

    _DrawerEntry? entryFor(int page) {
      if (page == kUniversalSolverPage) {
        return _DrawerEntry.link(
          index: kUniversalSolverPage,
          icon: Icons.auto_awesome_rounded,
          label: l10n.t('ui.solve_anything'),
        );
      }
      if (page == kNotebookPage) {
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

    Widget strip(List<LibraryEntry> entries) {
      return SizedBox(
        height: 148,
        child: ListView.separated(
          scrollDirection: Axis.horizontal,
          itemCount: entries.length,
          separatorBuilder: (context, index) => const SizedBox(width: 10),
          itemBuilder: (context, index) {
            final entry = entries[index];
            final target = entryFor(entry.page);
            return SizedBox(
              width: 262,
              child: _LibraryCard(
                entry: entry,
                title: target?.label ?? l10n.t('ui.unknown_workbench'),
                icon: target?.icon ?? Icons.functions_rounded,
                isFavorite: settings.isFavorite(entry),
                onOpen: () => onOpen(entry),
                onToggleFavorite: () => settings.toggleFavorite(entry),
              ),
            );
          },
        ),
      );
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Expanded(
              child: SectionLabel(
                l10n.t('ui.favorite_problems'),
                icon: Icons.bookmark_rounded,
              ),
            ),
            if (onSeeAll != null)
              TextButton(
                onPressed: onSeeAll,
                child: Text(l10n.t('ui.see_all')),
              ),
          ],
        ),
        const SizedBox(height: 10),
        strip(favorites),
        const SizedBox(height: 20),
      ],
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
          padding: const EdgeInsets.fromLTRB(14, 12, 8, 12),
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
              const Spacer(),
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

class _HomePage extends StatelessWidget {
  const _HomePage({
    required this.l10n,
    required this.onOpen,
    required this.onBrowse,
    required this.onScan,
    required this.onSaved,
  });

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;
  final VoidCallback onBrowse;
  final ValueChanged<ScanSource> onScan;
  final VoidCallback onSaved;

  @override
  Widget build(BuildContext context) {
    final l = l10n;
    final settings = SettingsScope.of(context);
    final hasLibrary = settings.favorites.isNotEmpty;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        // One primary action. Everything below is a shortcut into the same
        // Solve screen, never a second way of entering a problem.
        _AskHero(
          l10n: l,
          onType: () => onOpen(kUniversalSolverPage),
          onScan: () => onScan(ScanSource.camera),
          onWrite: () => onScan(ScanSource.ink),
          onUpload: () => onScan(ScanSource.gallery),
        ),
        if (hasLibrary) ...[
          const SizedBox(height: 24),
          _LibrarySection(
            l10n: l,
            onOpen: (entry) =>
                onOpen(entry.page, seed: entry.input, fields: entry.fields),
            onSeeAll: onSaved,
          ),
        ],
        const SizedBox(height: 26),
        // Areas sit before the examples: six compact tiles are a short way to
        // the tool a reader already knows, while the example list is longer.
        SectionLabel(l.t('ui.areas'), icon: Icons.grid_view_rounded),
        const SizedBox(height: 12),
        _Areas(l10n: l, onOpen: onOpen, onBrowse: onBrowse),
        const SizedBox(height: 28),
        SectionLabel(l.t('ui.examples'), icon: Icons.lightbulb_outline_rounded),
        const SizedBox(height: 12),
        _Examples(l10n: l, onOpen: onOpen),
        const SizedBox(height: 30),
        LearningCard(
          l10n: l,
          title: l.t('ui.how_to_read_a_solution'),
          idea: l.t('ui.every_answer_comes_in_three_layers_the_closed_fo'),
          expandLabel: l.t('ui.read_the_workflow'),
          points: [
            l.t('ui.the_answer_card_states_what_was_solved_and_any_a'),
            l.t('ui.the_solution_path_names_each_rule_so_you_can_rep'),
            l.t('ui.validation_substitutes_the_answer_back_a_failed'),
          ],
        ),
      ],
    );
  }
}

/// The home entry: one card that starts a problem three ways.
///
/// The old bar was one 62 dp row with three unlabeled icon buttons. Scan and
/// write looked like decorations, and the entry to a math app was the least
/// legible thing on its first screen. The prompt is now the primary target and
/// the two hands-on paths carry their names.
class _AskHero extends StatelessWidget {
  const _AskHero({
    required this.l10n,
    required this.onType,
    required this.onScan,
    required this.onWrite,
    required this.onUpload,
  });

  final L10n l10n;
  final VoidCallback onType;
  final VoidCallback onScan;
  final VoidCallback onWrite;
  final VoidCallback onUpload;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final prompt = Semantics(
      button: true,
      label: l10n.t('ui.ask_hint'),
      child: Material(
        color: Colors.transparent,
        child: InkWell(
          onTap: onType,
          child: Padding(
            padding: const EdgeInsets.fromLTRB(
              OdeSpace.lg,
              18,
              OdeSpace.md,
              18,
            ),
            child: Row(
              key: const ValueKey('ask-hero-prompt-row'),
              // The entry prompt is an English typing target in every
              // language, so it keeps a physical left-to-right layout even
              // when the surrounding app switches to Persian RTL.
              textDirection: TextDirection.ltr,
              children: [
                Container(
                  width: 46,
                  height: 46,
                  decoration: BoxDecoration(
                    color: c.accentSoft,
                    borderRadius: BorderRadius.circular(12),
                  ),
                  child: Icon(
                    Icons.functions_rounded,
                    size: 23,
                    color: c.accent,
                  ),
                ),
                const SizedBox(width: OdeSpace.md),
                Expanded(
                  child: Align(
                    // Physical left, not AlignmentDirectional: in Persian the
                    // placeholder must not jump to the right edge.
                    alignment: Alignment.centerLeft,
                    child: Text(
                      l10n.t('ui.ask_hint'),
                      // One English placeholder in every language: the field
                      // is a typing target first, and the two labelled
                      // actions below already name scan and write.
                      textDirection: TextDirection.ltr,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                        color: c.text,
                        fontSize: 16,
                        fontWeight: FontWeight.w500,
                        height: 1.4,
                      ),
                    ),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
    final scan = _PathAction(
      icon: Icons.photo_camera_outlined,
      label: l10n.t('ui.ask_scan'),
      onTap: onScan,
    );
    final write = _PathAction(
      icon: Icons.draw_outlined,
      label: l10n.t('ui.ask_write'),
      onTap: onWrite,
    );
    final upload = _PathAction(
      icon: Icons.image_outlined,
      label: l10n.t('ui.ask_upload'),
      onTap: onUpload,
    );
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line, width: 1.2),
      ),
      clipBehavior: Clip.antiAlias,
      child: LayoutBuilder(
        builder: (context, constraints) {
          // A wide window gets one command bar; the labels are still the
          // primary affordance, so scan, write and upload never shrink back to
          // icons. The three actions are compact so the prompt keeps the room.
          if (constraints.maxWidth >= 720) {
            return IntrinsicHeight(
              child: Row(
                // Keep the English physical order in every locale: prompt on
                // the left, scan/write/upload on the right.
                textDirection: TextDirection.ltr,
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Expanded(child: prompt),
                  VerticalDivider(color: c.line, width: 1),
                  SizedBox(width: 104, child: scan),
                  VerticalDivider(color: c.line, width: 1),
                  SizedBox(width: 104, child: write),
                  VerticalDivider(color: c.line, width: 1),
                  SizedBox(width: 104, child: upload),
                ],
              ),
            );
          }
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              prompt,
              Divider(color: c.line, height: 1),
              IntrinsicHeight(
                child: Row(
                  textDirection: TextDirection.ltr,
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    Expanded(child: scan),
                    VerticalDivider(color: c.line, width: 1),
                    Expanded(child: write),
                    VerticalDivider(color: c.line, width: 1),
                    Expanded(child: upload),
                  ],
                ),
              ),
            ],
          );
        },
      ),
    );
  }
}

/// One labeled secondary input path inside the entry card.
class _PathAction extends StatelessWidget {
  const _PathAction({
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

/// Six areas, each with the plain-language one-liner the plan asks for.
class _Areas extends StatelessWidget {
  const _Areas({
    required this.l10n,
    required this.onOpen,
    required this.onBrowse,
  });

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;
  final VoidCallback onBrowse;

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
        Icons.architecture_rounded,
        l10n.t('ui.area.calculus'),
        l10n.t('ui.area.calculus.blurb'),
        c.info,
        () => onOpen(kCalculusHomePage),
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
        Icons.science_outlined,
        l10n.t('ui.area.workbenches'),
        l10n.t('ui.area.workbenches.blurb'),
        c.accentAlt,
        onBrowse,
      ),
    ];
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        // Two word columns inside a 272 dp content box cut "Workbenches" in
        // half, so the narrowest phones get full-width rows instead.
        final columns = width >= 900 ? 3 : (width < 300 ? 1 : 2);
        // On a phone the six blurbs were six extra lines of prose between the
        // reader and the thing they tapped. The icon and the name survive; the
        // sentence is still on the section home behind each card.
        final compact = width < 600;
        const gap = 10.0;
        final itemWidth = (width - gap * (columns - 1)) / columns;
        return Wrap(
          spacing: gap,
          runSpacing: gap,
          children: [
            for (final area in areas)
              SizedBox(
                width: itemWidth,
                child: _AreaCard(area: area, compact: compact),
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

class _Examples extends StatelessWidget {
  const _Examples({required this.l10n, required this.onOpen});

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final rows = <(int, String, String, Map<String, String>?)>[
      (2, 'y\' = x*y', 'ui.example.separable', null),
      (2, 'y\'\' + 3*y\' + 2*y = 0', 'ui.example.second_order', null),
      (42, 'y\' = x + y', 'topic.euler.title', {'f': 'x + y'}),
      (
        128,
        r'\det\begin{bmatrix}1&2\\3&4\end{bmatrix}',
        'topic.linalg_det.title',
        {'matrix': '1, 2; 3, 4'},
      ),
      (
        129,
        r'\begin{bmatrix}2&1\\1&1\end{bmatrix}^{-1}',
        'topic.linalg_inverse.title',
        {'matrix': '2, 1; 1, 1'},
      ),
      (
        kGeomTriangleSolverPage,
        r'a = 3,\ b = 4,\ c = 5',
        'topic.geom_triangle_solver.title',
        {'givens': 'sss', 'a': '3', 'b': '4', 'c': '5'},
      ),
      (
        kGeomTriangleCentersPage,
        r'A(0,0),\ B(4,0),\ C(0,3)',
        'topic.geom_triangle_centers.title',
        {'x1': '0', 'y1': '0', 'x2': '4', 'y2': '0', 'x3': '0', 'y3': '3'},
      ),
      (
        kGeomCircleTheoremsPage,
        r'r_1 = 5,\ r_2 = 3,\ r_3 = 3',
        'topic.geom_circle_theorems.title',
        null,
      ),
      (23, 'sin(x)', 'ui.example.series', null),
    ];
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line),
      ),
      child: Column(
        children: [
          for (var i = 0; i < rows.length; i++) ...[
            if (i > 0)
              Divider(color: c.line, height: 1, indent: 16, endIndent: 16),
            Material(
              color: Colors.transparent,
              child: InkWell(
                onTap: () =>
                    onOpen(rows[i].$1, seed: rows[i].$2, fields: rows[i].$4),
                borderRadius: BorderRadius.circular(OdeRadius.lg),
                child: Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(
                    OdeSpace.lg,
                    13,
                    OdeSpace.md,
                    13,
                  ),
                  child: Row(
                    children: [
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(
                              l10n.t(rows[i].$3),
                              style: Theme.of(context).textTheme.bodySmall
                                  ?.copyWith(
                                    color: c.muted,
                                    fontWeight: FontWeight.w600,
                                    fontSize: 11.5,
                                  ),
                            ),
                            const SizedBox(height: 4),
                            // A formula cannot break mid-expression, so at
                            // 200% text it scales down rather than overflowing.
                            FittedBox(
                              fit: BoxFit.scaleDown,
                              alignment: AlignmentDirectional.centerStart,
                              child: MathText(
                                '\$${rows[i].$2}\$',
                                // The row itself opens the example; a second
                                // tap target on the formula would be both
                                // ambiguous and under the 48 dp guideline.
                                interactive: false,
                                style: Theme.of(context).textTheme.bodyMedium
                                    ?.copyWith(
                                      fontFamily: 'SpaceGrotesk',
                                      fontSize: 14,
                                    ),
                              ),
                            ),
                          ],
                        ),
                      ),
                      Icon(
                        Icons.arrow_forward_rounded,
                        size: 17,
                        color: c.muted,
                      ),
                    ],
                  ),
                ),
              ),
            ),
          ],
        ],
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
        padding: const EdgeInsets.fromLTRB(16, 16, 10, 16),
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
              l10nDirection(context) == TextDirection.rtl
                  ? Icons.arrow_back_rounded
                  : Icons.arrow_forward_rounded,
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

TextDirection l10nDirection(BuildContext context) => Directionality.of(context);
