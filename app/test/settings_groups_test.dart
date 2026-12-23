import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/app_version.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/features/settings/pages/settings_page.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('settings show the rich groups with the single-source version', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: SettingsPage(
              settings: settings,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    for (final group in const [
      'Appearance',
      'Language',
      'Reading',
      'Solutions & graphs',
      'Data',
      'This device',
    ]) {
      expect(find.text(group), findsWidgets, reason: 'missing $group');
    }

    // The footer keeps only the version and the way back to the defaults.
    // The expected value comes from the generated single source, so a release
    // bump cannot leave a stale literal behind.
    expect(find.textContaining(kAppVersion), findsWidgets);
    expect(find.text('Recognition'), findsNothing);
    expect(find.text('About'), findsNothing);
    expect(find.text('Template scanner'), findsNothing);
    expect(
      find.textContaining('Reads handwriting and photos offline'),
      findsNothing,
    );
  });

  test('every preference survives a restart', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();

    await first.setPalette('emerald');
    await first.setLocale(const Locale('fa'));
    await first.setTextScale(1.25);
    await first.setShowSteps(false);
    await first.setShowChecks(false);
    await first.setShowGraphs(false);
    await first.setCopyLatex(true);
    await first.setReduceMotion(true);
    await first.setHighContrast(true);
    await first.setCompact(true);

    final second = AppSettings(persistence: store);
    await second.load();

    expect(second.palette, 'emerald');
    expect(second.isDark, isTrue);
    expect(second.locale.languageCode, 'fa');
    expect(second.textScale, 1.25);
    expect(second.showSteps, isFalse);
    expect(second.showChecks, isFalse);
    expect(second.showGraphs, isFalse);
    expect(second.copyLatex, isTrue);
    expect(second.reduceMotion, isTrue);
    expect(second.highContrast, isTrue);
    expect(second.compact, isTrue);
  });
  testWidgets('HF host and token save on blur and show canonical values', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: SettingsPage(
              settings: settings,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    final hostField = find.byKey(const ValueKey('settings-hf-host'));
    await tester.ensureVisible(hostField);
    await tester.pumpAndSettle();
    await tester.enterText(hostField, 'https://HF-Mirror.com/org/repo');
    FocusManager.instance.primaryFocus?.unfocus();
    await tester.pumpAndSettle();

    expect(settings.hfHost, 'hf-mirror.com');
    final hostText = tester.widget<TextField>(
      find.descendant(of: hostField, matching: find.byType(TextField)),
    );
    expect(hostText.controller?.text, 'hf-mirror.com');

    final tokenField = find.byKey(const ValueKey('settings-hf-token'));
    await tester.ensureVisible(tokenField);
    await tester.pumpAndSettle();
    await tester.enterText(tokenField, '  hf_secret_token  ');
    FocusManager.instance.primaryFocus?.unfocus();
    await tester.pumpAndSettle();

    expect(settings.hfToken, 'hf_secret_token');
    final tokenText = tester.widget<TextField>(
      find.descendant(of: tokenField, matching: find.byType(TextField)),
    );
    expect(tokenText.controller?.text, 'hf_secret_token');
  });

  testWidgets('clear favorites removes problem and module bookmarks', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await settings.toggleFavorite(
      LibraryEntry(page: 5, input: 'x^2', answer: '2x', at: 1),
    );
    await settings.toggleModuleFavorite(172);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: SettingsPage(
              settings: settings,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    final clearButton = find.widgetWithText(OutlinedButton, 'Clear favorites');
    await tester.ensureVisible(clearButton);
    await tester.pumpAndSettle();
    await tester.tap(clearButton);
    await tester.pumpAndSettle();

    final dialog = find.byType(AlertDialog);
    expect(dialog, findsOneWidget);
    await tester.tap(
      find.descendant(
        of: dialog,
        matching: find.widgetWithText(FilledButton, 'Clear favorites'),
      ),
    );
    await tester.pumpAndSettle();

    expect(settings.favorites, isEmpty);
    expect(settings.moduleFavorites, isEmpty);
    expect(find.text('Favorites cleared'), findsOneWidget);
  });
}
