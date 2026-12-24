import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';

import 'app/shell/app_state.dart';
import 'src/shared/ui/brand.dart';
import 'src/features/study/data/curriculum_articles.dart';
import 'src/shared/ui/design.dart';
import 'app/shell/desktop_viewport.dart';
import 'src/shared/i18n/catalog.dart';
import 'src/shared/i18n/l10n.dart';
import 'src/shared/models/library.dart';
import 'src/engine/native_engine.dart';
import 'src/features/assistant/data/assistant_engine_controller.dart';
import 'src/features/assistant/data/model_memory_lifecycle.dart';
import 'src/features/assistant/data/model_downloader.dart';
import 'src/features/assistant/pages/assistant_page.dart';
import 'src/features/assistant/widgets/global_assistant_host.dart';
import 'app/shell/navigation/page_ids.dart';
import 'src/features/scanner/capture/desktop_import.dart';
import 'src/features/scanner/flow/scan_flow.dart';
import 'src/domains/calculus/pages/behaviour_page.dart';
import 'src/features/about/pages/about_page.dart';
import 'src/shared/workbenches/coming_soon_page.dart';
import 'src/domains/calculus/pages/continuity_page.dart';
import 'src/features/study/pages/curriculum_article_page.dart';
import 'src/domains/calculus/pages/optimize_page.dart';
import 'src/domains/calculus/pages/related_rates_page.dart';
import 'src/domains/calculus/pages/tangent_page.dart';
import 'src/domains/calculus/pages/theorems_page.dart';
import 'src/shared/workbenches/topic_workbench_page.dart';
import 'src/shared/catalog/topic_catalog.dart';
import 'src/domains/calculus/pages/derivative_page.dart';
import 'src/domains/calculus/pages/domain_range_page.dart';
import 'src/domains/calculus/pages/envelope_page.dart';
import 'src/features/saved/pages/saved_page.dart';
import 'src/domains/calculus/pages/integral_page.dart';
import 'src/domains/calculus/pages/limit_page.dart';
import 'src/domains/linear_algebra/pages/linear_algebra_page.dart';
import 'src/features/notebook/controller/notebook_workspace.dart';
import 'src/features/notebook/data/notebook_store.dart';
import 'src/features/notebook/pages/notebook_page.dart';
import 'src/domains/differential_equations/pages/ode_page.dart';
import 'src/features/settings/pages/settings_page.dart';
import 'src/features/study/pages/study_browser_page.dart';
import 'src/domains/differential_equations/pages/wronskian_page.dart';
import 'src/domains/calculus/pages/taylor_page.dart';
import 'src/domains/calculus/pages/integral_apps_page.dart';
import 'src/domains/geometry/pages/implicit_surface_page.dart';
import 'src/domains/geometry/pages/curve3d_page.dart';
import 'src/domains/geometry/pages/param_surface_page.dart';
import 'src/domains/calculus/pages/partial_page.dart';
import 'src/domains/calculus/pages/series_page.dart';
import 'src/features/study/study_site.dart';
import 'src/shared/ui/desktop_chrome.dart';
import 'src/shared/ui/system_icon.dart';
import 'src/shared/ui/theme.dart';
import 'src/shared/ux/solve_journal.dart';
import 'src/shared/widgets/widgets.dart';

export 'app/shell/navigation/page_ids.dart';

part 'app/shell/status_bar.dart';
part 'app/shell/navigation/navigation.dart';
part 'app/shell/command_palette.dart';
part 'app/shell/header.dart';
part 'app/shell/home.dart';

/// Reading pages for curriculum slots that are explained but not interactive.
final Map<int, CurriculumArticle> _curriculumArticles = {
  for (final article in kCurriculumArticles) article.index: article,
};

/// The app's own licence must appear in the licence page; Flutter only
/// registers package licences by default.
void registerAppLicence() {
  LicenseRegistry.addLicense(() async* {
    final text = await rootBundle.loadString('assets/legal/LICENSE');
    yield LicenseEntryWithLineBreaks(['infinit'], text);
  });
  LicenseRegistry.addLicense(() async* {
    final text = await rootBundle.loadString('assets/legal/OFL-1.1.txt');
    yield LicenseEntryWithLineBreaks(['Vazirmatn', 'Space Grotesk'], text);
  });
}

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  registerAppLicence();
  I18n.instance = await I18n.load();
  final settings = AppSettings();
  await settings.load();
  runApp(
    InfinitApp(settings: settings, notebookStore: NotebookStore.platform()),
  );
}

class InfinitApp extends StatefulWidget {
  const InfinitApp({
    super.key,
    required this.settings,
    this.notebookStore,
    this.assistantStorage,
  });

  final AppSettings settings;

  /// The notebook store is injectable so widget tests never touch the disk.
  final NotebookStore? notebookStore;

  /// Model storage is injectable so widget tests never depend on models that
  /// happen to be installed on the developer machine.
  final ModelStorage? assistantStorage;

  @override
  State<InfinitApp> createState() => _InfinitAppState();
}

class _InfinitAppState extends State<InfinitApp> {
  /// Lets the desktop toolbar reach search and settings even though it is
  /// drawn above the navigator.
  final _home = GlobalKey<HomeScreenState>();
  late final NotebookStore _notebookStore =
      widget.notebookStore ?? NotebookStore.memory();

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
          title: 'infinit',
          debugShowCheckedModeBanner: false,
          theme: buildOdeTheme(
            dark: palette.isDark,
            palette: palette,
            highContrast: settings.highContrast,
            compact: settings.compact,
          ),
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
            final dark = palette.isDark;
            final chrome = OdeColors.themed(
              palette: palette,
              dark: dark,
              highContrast: settings.highContrast,
            );
            final content = DesktopChromeSync(
              dark: dark,
              background: chrome.background,
              foreground: chrome.text,
              muted: chrome.muted,
              child: SettingsScope(
                settings: settings,
                // Shortcuts live above the virtual desktop window.  The zoom
                // toolbar is drawn outside the page tree, so an inner shortcut
                // scope stopped working as soon as one of its buttons took
                // focus.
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
              ),
            );
            if (!dark) return content;
            return AnnotatedRegion<SystemUiOverlayStyle>(
              value: SystemUiOverlayStyle(
                statusBarColor: Colors.transparent,
                statusBarIconBrightness: Brightness.light,
                statusBarBrightness: Brightness.dark,
                systemNavigationBarColor: chrome.backgroundAlt,
                systemNavigationBarIconBrightness: Brightness.light,
                systemNavigationBarDividerColor: chrome.line,
              ),
              child: content,
            );
          },
          home: HomeScreen(
            key: _home,
            settings: settings,
            notebookStore: _notebookStore,
            assistantStorage: widget.assistantStorage,
          ),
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
  final _scaffoldKey = GlobalKey<ScaffoldState>();
  final _desktopImport = DesktopImageImport();
  final _scroll = ScrollController();
  final List<_PageLocation> _history = <_PageLocation>[];
  int _index = 0;
  String? _odeSeed;

  /// Fields a scanner reading wants prefilled in the target workbench.
  Map<String, String>? _scanFields;

  /// Seed handed to the assistant when explaining a solved result.
  AssistantSeed? _assistantSeed;
  int _assistantSeedVersion = 0;

  /// Live page reading published by ResultView and other shared widgets.
  final AssistantPageReading _pageReading = AssistantPageReading();
  late final AssistantEngineController _assistantController;
  late final ModelMemoryLifecycle _assistantMemoryLifecycle;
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
    _assistantController = AssistantEngineController(
      storage: widget.assistantStorage,
      idleTimeout: const Duration(minutes: 5),
    );
    _configureAssistantController();
    _assistantMemoryLifecycle = ModelMemoryLifecycle(
      controller: _assistantController,
    );
    unawaited(
      _assistantController.detectResourceProfile().then((profile) {
        _assistantMemoryLifecycle.setProfile(profile);
      }),
    );
    unawaited(_assistantController.resolveSelection());
  }

  void _configureAssistantController() {
    _assistantController.configure(
      activeModelId: widget.settings.activeModelId,
      storage: widget.assistantStorage,
      llmThreads: widget.settings.llmThreads,
      llmMaxCtx: widget.settings.llmMaxCtx,
    );
  }

  @override
  void didUpdateWidget(covariant HomeScreen oldWidget) {
    super.didUpdateWidget(oldWidget);
    _notebookWorkspace.setL10n(L10n(widget.settings.locale));
    _configureAssistantController();
    if (_assistantWasEnabled && !widget.settings.assistantEnabled) {
      unawaited(_assistantController.unloadModel());
    }
    _assistantWasEnabled = widget.settings.assistantEnabled;
  }

  /// Wraps a page with the shell's global assistant so every route can read
  /// the current page and open the same model controller.
  Widget _withAssistantHost({
    required L10n l10n,
    required Map<String, dynamic> Function() contextProvider,
    required Widget child,
    bool hideOnAssistantPage = false,
  }) {
    return GlobalAssistantHost(
      l10n: l10n,
      enabled: widget.settings.assistantEnabled,
      floatingButton: widget.settings.showAssistantFloatingButton,
      controller: _assistantController,
      hideOnAssistantPage: hideOnAssistantPage,
      contextProvider: contextProvider,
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
      child: child,
    );
  }

  /// Opens the bundled study library in the in-app browser, or in the system
  /// browser where no WebView implementation is registered. A failed external
  /// launch is reported without disturbing the current page.
  Future<void> _openStudySite({String? articleId}) async {
    final l10n = L10n(widget.settings.locale);
    final palette = OdePalette.byId(widget.settings.palette);
    final dark = palette.isDark;
    if (StudySiteLauncher.supportsInAppWebView) {
      await Navigator.of(context).push(
        MaterialPageRoute<void>(
          builder: (_) => _withAssistantHost(
            l10n: l10n,
            contextProvider: () => <String, dynamic>{
              'title': l10n.t('ui.study_library'),
              'page': 'study_library',
              if (articleId != null) 'article_id': articleId,
            },
            child: StudyBrowserPage(
              l10n: l10n,
              darkMode: dark,
              colors: OdeColors.themed(
                palette: palette,
                dark: dark,
                highContrast: widget.settings.highContrast,
              ),
              articleId: articleId,
              onTryExpression: _openNotebookWithInitial,
            ),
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
    index =
        index < 0 ||
            index > kLastPageIndex ||
            kRetiredStudyPages.contains(index)
        ? 0
        : index;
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
    widget.settings.notePage(index);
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

  /// Opens the assistant with the exact problem, core steps and answer from a
  /// solved result so it can explain them without recomputing or guessing.
  void _explainWithAssistant(AssistantExplainRequest request) {
    _open(
      kAssistantPage,
      assistantSeed: AssistantSeed(
        problem: request.problem,
        steps: request.steps,
        result: request.result,
        fields: request.fields,
        workbench: request.workbench,
        typeLabel: request.typeLabel,
      ),
    );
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
    widget.settings.notePage(previous.index);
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

  Future<void> _scanFromHome(ScanSource source) async {
    final l10n = L10n(widget.settings.locale);
    final outcome = await scanExpression(context, l10n: l10n, source: source);
    if (outcome == null || !mounted) return;
    // Every reading goes to the notebook, which hands it to the exact kernel
    // and keeps the expression in an editable cell.
    _open(kNotebookPage, seed: outcome.text);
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
    _open(kNotebookPage, seed: outcome.text);
  }

  Future<void> _openModuleDirectory() async {
    final l10n = L10n(widget.settings.locale);
    final choice = await Navigator.of(context).push<int>(
      MaterialPageRoute<int>(
        fullscreenDialog: true,
        builder: (context) => _withAssistantHost(
          l10n: l10n,
          contextProvider: () => <String, dynamic>{
            'title': l10n.t('ui.modules'),
            'page': 'module_directory',
          },
          child: _ModuleDirectoryPage(l10n: l10n),
        ),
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
          child: SingleChildScrollView(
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
                  keys: const ['Ctrl', 'B'],
                  label: l10n.t('ui.toggle_sidebar_shortcut'),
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
                  keys: const ['Ctrl', 'L'],
                  label: l10n.t('ui.focus_input_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'Shift', '⌫'],
                  label: l10n.t('ui.clear_input_shortcut'),
                ),
                const SizedBox(height: 16),
                Text(
                  l10n.t('ui.notebook'),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'Enter'],
                  label: l10n.t('ui.run_cell_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Shift', 'Enter'],
                  label: l10n.t('ui.run_cell_and_advance_shortcut'),
                ),
                const SizedBox(height: 16),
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
    _assistantMemoryLifecycle.dispose();
    _assistantController.dispose();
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
        label: l10n.t('ui.notebook'),
      );
    }
    if (page == kAssistantPage) {
      return _DrawerEntry.link(
        index: kAssistantPage,
        icon: Icons.psychology_alt_rounded,
        label: l10n.t('ui.assistant'),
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
    if (_index == kUniversalSolverPage || _index == kNotebookPage) {
      return l10n.t('ui.notebook');
    }
    if (_index == kAssistantPage) return l10n.t('ui.assistant');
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
    if (_index >= kLinalgArithmeticPage && _index <= kLinalgLastPage) {
      final topic = kTopicPages[_index];
      if (topic != null) return l10n.t('topic.$topic.title');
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
    if (page == kAssistantPage) return l10n.t('ui.assistant');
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
        engine: _engine,
        engineError: _engineError,
        store: widget.notebookStore,
        workspace: _notebookWorkspace,
        scrollController: _scroll,
        onOpen: _open,
        onScan: _scanFromHome,
        onSaved: () => _open(kSavedPage),
        onStudySite: _openStudySite,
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
      builder: (context) => _CommandPalette(
        l10n: l10n,
        entries: [
          _DrawerEntry.link(
            index: kAssistantPage,
            icon: Icons.psychology_alt_rounded,
            label: l10n.t('ui.assistant'),
            hint: l10n.t('assistant.subtitle'),
          ),
          ..._flattenNav(_navSections(l10n)),
        ],
      ),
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

  Map<String, dynamic> _assistantContext(L10n l10n) {
    final fields = <String, dynamic>{};
    final scanFields = _scanFields;
    if (scanFields != null) {
      for (final entry in scanFields.entries) {
        if (entry.value.trim().isNotEmpty) fields[entry.key] = entry.value;
      }
    }
    final visible = _pageReading.snapshot;
    final article = _curriculumArticles[_index];
    final context = <String, dynamic>{
      'title': _screenTitle(l10n),
      'page_id': _index,
      if (fields.isNotEmpty) 'fields': fields,
      if (visible.isNotEmpty) 'visible_result': visible,
    };
    if (article != null) {
      context['article'] = <String, dynamic>{
        'title': article.title(l10n),
        'idea': article.idea(l10n),
        'standard_form': article.standard.plain,
        'pitfall': article.pitfall(l10n),
      };
    }
    if (_index == kNotebookPage || _index == kUniversalSolverPage) {
      final cells = <Map<String, dynamic>>[];
      for (final cell in _notebookWorkspace.controller.cells) {
        final source = cell.source.trim();
        if (source.isEmpty && cell.outputs.isEmpty) continue;
        final outputs = <String>[];
        for (final output in cell.outputs) {
          final text = output.result?.resultExpr.isNotEmpty == true
              ? output.result!.resultExpr
              : output.text;
          if (text.trim().isNotEmpty) outputs.add(text.trim());
        }
        cells.add(<String, dynamic>{
          if (source.isNotEmpty) 'source': source,
          if (outputs.isNotEmpty) 'outputs': outputs,
        });
      }
      if (cells.isNotEmpty) {
        context['notebook'] = <String, dynamic>{
          'cells': cells.length > 12 ? cells.sublist(cells.length - 12) : cells,
        };
      }
    }
    return context;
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
        return _HomePage(
          l10n: l10n,
          engine: _engine,
          engineError: _engineError,
          store: widget.notebookStore,
          workspace: _notebookWorkspace,
          scrollController: _scroll,
          onOpen: _open,
          onScan: _scanFromHome,
          onSaved: () => _open(kSavedPage),
          onStudySite: _openStudySite,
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
    // The home and notebook routes own a sliver scroll view so the notebook
    // toolbar can pin and cells can virtualize; every other route keeps the
    // shell's padded list.
    final notebookRoute =
        _index == 0 ||
        _index == kNotebookPage ||
        _index == kUniversalSolverPage;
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
          body: GlobalAssistantHost(
            l10n: l10n,
            enabled: widget.settings.assistantEnabled,
            floatingButton: widget.settings.showAssistantFloatingButton,
            controller: _assistantController,
            hideOnAssistantPage: _index == kAssistantPage,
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
                            // Navigation is drawable on every window class, so
                            // the content column is the only thing that
                            // changes with width.
                            return Center(
                              child: ConstrainedBox(
                                constraints: const BoxConstraints(
                                  maxWidth: 1120,
                                ),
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
                                        14,
                                        24,
                                        0,
                                      ),
                                      child: _Header(
                                        l10n: l10n,
                                        title: _screenTitle(l10n),
                                        isHome: _index == 0,
                                        onMenu: () => _scaffoldKey.currentState
                                            ?.openDrawer(),
                                        onBack: _index == 0 ? null : _goBack,
                                        onSearch: _openSearch,
                                        onSettings: () => _open(22),
                                        onShortcuts: _isMobilePlatform
                                            ? null
                                            : _showShortcuts,
                                      ),
                                    ),
                                    Expanded(
                                      child: notebookRoute
                                          ? AssistantActionsScope(
                                              onExplain: _explainWithAssistant,
                                              child: NotebookActionsScope(
                                                onSend: _sendToNotebook,
                                                child: SolveJournal(
                                                  key: ValueKey(
                                                    'journal-$_index',
                                                  ),
                                                  page: _index,
                                                  child: _page(l10n),
                                                ),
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
                                                  const EdgeInsets.fromLTRB(
                                                    24,
                                                    20,
                                                    24,
                                                    48,
                                                  ),
                                              children: [
                                                AnimatedSwitcher(
                                                  duration:
                                                      widget
                                                          .settings
                                                          .reduceMotion
                                                      ? Duration.zero
                                                      : const Duration(
                                                          milliseconds: 240,
                                                        ),
                                                  switchInCurve:
                                                      Curves.easeOutCubic,
                                                  switchOutCurve:
                                                      Curves.easeInCubic,
                                                  transitionBuilder:
                                                      (
                                                        child,
                                                        animation,
                                                      ) => FadeTransition(
                                                        opacity: animation,
                                                        child: SlideTransition(
                                                          position:
                                                              Tween<Offset>(
                                                                begin:
                                                                    const Offset(
                                                                      0,
                                                                      0.02,
                                                                    ),
                                                                end:
                                                                    Offset.zero,
                                                              ).animate(
                                                                animation,
                                                              ),
                                                          child: child,
                                                        ),
                                                      ),
                                                  child: AssistantActionsScope(
                                                    onExplain:
                                                        _explainWithAssistant,
                                                    child: NotebookActionsScope(
                                                      onSend: _sendToNotebook,
                                                      child: SolveJournal(
                                                        key: ValueKey(
                                                          'journal-$_index',
                                                        ),
                                                        page: _index,
                                                        child: _page(l10n),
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
        ),
      ),
    );
  }
}
