part of '../../main.dart';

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
            final responsiveTheme = buildOdeTheme(
              dark: dark,
              palette: palette,
              highContrast: settings.highContrast,
              compact: settings.compact,
              viewportWidth: media.size.width,
            );
            final content = Theme(
              data: responsiveTheme,
              child: DesktopChromeSync(
              dark: dark,
              // Match the sidebar/gutter tone so the native title bar joins
              // the sidebar instead of sitting above it as a lighter band.
              background: chrome.backgroundAlt,
              foreground: chrome.text,
              muted: chrome.muted,
              line: chrome.line,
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
