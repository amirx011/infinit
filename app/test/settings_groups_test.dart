import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/app_version.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/features/assistant/widgets/assistant_model_settings_sheet.dart';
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
      'Appearance & Language',
      'Math Preferences',
      'Assistant',
      'Data & About',
    ]) {
      expect(find.text(group), findsWidgets, reason: 'missing $group');
    }
    expect(find.text('Reading'), findsNothing);
    expect(find.text('Solutions & graphs'), findsNothing);
    expect(find.text('This device'), findsNothing);

    // The footer keeps the version, the way back to the defaults and the
    // About route. The expected value comes from the generated single source,
    // so a release bump cannot leave a stale literal behind.
    expect(find.textContaining(kAppVersion), findsWidgets);
    expect(find.text('Recognition'), findsNothing);
    expect(find.byKey(const ValueKey('settings-about')), findsOneWidget);
    expect(find.text('About'), findsOneWidget);
    expect(find.text('Template scanner'), findsNothing);
    expect(
      find.textContaining('Reads handwriting and photos offline'),
      findsNothing,
    );
  });

  testWidgets('assistant settings group controls enablement and quick access', (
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

    Finder switchFor(String key) => find.descendant(
      of: find.byKey(ValueKey(key)),
      matching: find.byType(Switch),
    );

    expect(settings.assistantEnabled, isTrue);
    expect(settings.showAssistantFloatingButton, isTrue);
    expect(
      tester.widget<Switch>(switchFor('settings-assistant-enabled')).value,
      isTrue,
    );
    expect(
      tester.widget<Switch>(switchFor('settings-assistant-floating')).value,
      isTrue,
    );

    await tester.ensureVisible(switchFor('settings-assistant-floating'));
    await tester.pumpAndSettle();
    await tester.tap(switchFor('settings-assistant-floating'));
    await tester.pumpAndSettle();
    expect(settings.assistantFloatingButton, isFalse);
    expect(settings.showAssistantFloatingButton, isFalse);

    await tester.tap(switchFor('settings-assistant-enabled'));
    await tester.pumpAndSettle();
    expect(settings.assistantEnabled, isFalse);
    expect(
      tester.widget<Switch>(switchFor('settings-assistant-enabled')).value,
      isFalse,
    );
    expect(
      tester.widget<Switch>(switchFor('settings-assistant-floating')).onChanged,
      isNull,
    );

    // Quick actions stay wired to the model sheet and the model manager.
    final modelSettings = find.byKey(
      const ValueKey('settings-assistant-model-settings'),
    );
    await tester.ensureVisible(modelSettings);
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('settings-assistant-manage-models')),
      findsOneWidget,
    );
    await tester.tap(modelSettings);
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('assistant-model-settings-sheet')),
      findsOneWidget,
    );
  });

  testWidgets(
    'palette swatches fill one row on wide desktop and two narrower',
    (tester) async {
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);

      for (final (width, expectedRows, perRow) in const [
        (1600.0, 1, 8),
        (1200.0, 2, 4),
      ]) {
        tester.view.physicalSize = Size(width, 1600);
        final settings = await _settings();
        await tester.pumpWidget(
          MaterialApp(
            key: ValueKey('palette-layout-$width'),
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
        expect(tester.takeException(), isNull, reason: '$width dp');

        final centers = <Offset>[
          for (final palette in OdePalette.all)
            tester.getCenter(
              find.byKey(ValueKey('palette-option-${palette.id}')),
            ),
        ];
        expect(centers, hasLength(8));
        final rows = <int, List<Offset>>{};
        for (final center in centers) {
          rows.putIfAbsent(center.dy.round(), () => []).add(center);
        }
        expect(rows, hasLength(expectedRows), reason: '$width dp');
        for (final row in rows.values) {
          expect(row, hasLength(perRow), reason: '$width dp row');
          expect(
            row.map((offset) => offset.dx.round()).toSet(),
            hasLength(perRow),
            reason: '$width dp distinct columns',
          );
        }
      }
    },
  );

  testWidgets('restored appearance and math toggles flip and persist', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final store = MemorySettingsPersistence();
    final settings = AppSettings(persistence: store);
    await settings.load();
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

    Finder switchFor(String key) => find.descendant(
      of: find.byKey(ValueKey(key)),
      matching: find.byType(Switch),
    );

    for (final key in const [
      'settings-high-contrast',
      'settings-reduce-motion',
      'settings-copy-latex',
    ]) {
      expect(switchFor(key), findsOneWidget, reason: key);
      expect(tester.widget<Switch>(switchFor(key)).value, isFalse, reason: key);
      await tester.ensureVisible(switchFor(key));
      await tester.pumpAndSettle();
      await tester.tap(switchFor(key));
      await tester.pumpAndSettle();
      expect(tester.widget<Switch>(switchFor(key)).value, isTrue, reason: key);
    }

    expect(settings.highContrast, isTrue);
    expect(settings.reduceMotion, isTrue);
    expect(settings.copyLatex, isTrue);

    final reloaded = AppSettings(persistence: store);
    await reloaded.load();
    expect(reloaded.highContrast, isTrue);
    expect(reloaded.reduceMotion, isTrue);
    expect(reloaded.copyLatex, isTrue);
  });

  testWidgets('text scale labels start at Normal for 90% and shift up', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    expect(settings.textScale, 0.9);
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
    for (final label in const ['Normal', 'Large', 'Extra large', 'Huge']) {
      expect(find.text(label), findsWidgets, reason: label);
    }
    expect(find.text('Small'), findsNothing);
    expect(find.text('90%'), findsOneWidget);
  }, variant: TargetPlatformVariant.only(TargetPlatform.android));

  test('every preference survives a restart', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();

    await first.setPalette('gruvbox');
    await first.setLocale(const Locale('fa'));
    await first.setTextScale(1.25);
    await first.setShowSteps(false);
    await first.setShowChecks(false);
    await first.setShowGraphs(false);
    await first.setCopyLatex(true);
    await first.setReduceMotion(true);
    await first.setHighContrast(true);
    await first.setCompact(true);
    await first.setAngleUnit('rad');

    final second = AppSettings(persistence: store);
    await second.load();

    expect(second.palette, 'gruvbox');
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
    expect(second.angleUnit, 'rad');
  });

  test('preferences export round-trips through import', () async {
    final first = await _settings();
    await first.setPalette('frost');
    await first.setLocale(const Locale('fr'));
    await first.setTextScale(1.25);
    await first.setAngleUnit('rad');
    await first.setDecimalPlaces(6);

    final raw = first.exportPreferences();
    final second = await _settings();
    expect(await second.importPreferences(raw), isTrue);
    expect(second.palette, 'frost');
    expect(second.locale.languageCode, 'fr');
    expect(second.textScale, 1.25);
    expect(second.angleUnit, 'rad');
    expect(second.decimalPlaces, 6);
    expect(await second.importPreferences('not json'), isFalse);
  });

  test('preferences import preserves omitted and malformed fields', () async {
    final settings = await _settings();
    await settings.setLocale(const Locale('fa'));
    await settings.setPalette('gruvbox');
    await settings.setTextScale(1.12);
    await settings.setAngleUnit('rad');
    await settings.setHaptics(false);
    await settings.toggleModuleFavorite(5);
    await settings.toggleFavorite(
      const LibraryEntry(
        page: 5,
        input: 'x^2',
        answer: '2x',
        at: 1,
        fields: {'variable': 't'},
      ),
    );

    expect(
      await settings.importPreferences(jsonEncode({'palette': 'nord'})),
      isTrue,
    );
    expect(settings.palette, 'nord');
    expect(settings.locale.languageCode, 'fa');
    expect(settings.textScale, 1.12);
    expect(settings.angleUnit, 'rad');
    expect(settings.haptics, isFalse);
    expect(settings.moduleFavorites, [5]);
    expect(settings.favorites.single.fields['variable'], 't');

    expect(
      await settings.importPreferences(
        jsonEncode({
          'palette': 'not-a-palette',
          'library_favorites': 'not json',
          'module_favorites': '{"page": 1}',
          'haptics': 'maybe',
          'angle_unit': 'grad',
          'text_scale': 'huge',
        }),
      ),
      isTrue,
    );
    expect(settings.palette, 'nord');
    expect(settings.favorites.single.input, 'x^2');
    expect(settings.moduleFavorites, [5]);
    expect(settings.haptics, isFalse);
    expect(settings.angleUnit, 'rad');
    expect(settings.textScale, 1.12);

    // A valid empty list still clears, unlike a malformed one.
    expect(
      await settings.importPreferences(
        jsonEncode({'library_favorites': '[]'}),
      ),
      isTrue,
    );
    expect(settings.favorites, isEmpty);
  });
  testWidgets('assistant model settings sheet fits a Persian phone at 200%', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(320, 568);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    final l10n = const L10n(Locale('fa'));
    final errors = <String>[];
    final previous = FlutterError.onError;
    FlutterError.onError = (details) => errors.add(details.exceptionAsString());
    try {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          builder: (context, child) => MediaQuery(
            data: MediaQuery.of(context)
                .copyWith(textScaler: const TextScaler.linear(2)),
            child: Directionality(
              textDirection: TextDirection.rtl,
              child: child ?? const SizedBox.shrink(),
            ),
          ),
          home: Scaffold(
            body: Builder(
              builder: (context) => Center(
                child: FilledButton(
                  key: const ValueKey('open-assistant-model-sheet'),
                  onPressed: () => showAssistantModelSettingsSheet(
                    context,
                    settings: settings,
                    l10n: l10n,
                  ),
                  child: const Text('باز کردن'),
                ),
              ),
            ),
          ),
        ),
      );
      await tester.tap(
        find.byKey(const ValueKey('open-assistant-model-sheet')),
      );
      await tester.pumpAndSettle();
      expect(
        find.byKey(const ValueKey('assistant-model-settings-sheet')),
        findsOneWidget,
      );
      final advanced = find.text(l10n.t('ui.advanced'));
      await tester.ensureVisible(advanced);
      await tester.pumpAndSettle();
      await tester.tap(advanced);
      await tester.pumpAndSettle();
      final hostField = find.byKey(const ValueKey('settings-hf-host'));
      await tester.ensureVisible(hostField);
      await tester.pumpAndSettle();
      expect(hostField, findsOneWidget);
    } finally {
      FlutterError.onError = previous;
    }
    expect(errors, isEmpty, reason: errors.join('\n'));
  });

  testWidgets('assistant model sheet saves HF host and token on blur', (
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
          body: Builder(
            builder: (context) => Center(
              child: FilledButton(
                key: const ValueKey('open-assistant-model-sheet'),
                onPressed: () => showAssistantModelSettingsSheet(
                  context,
                  settings: settings,
                  l10n: const L10n(Locale('en')),
                ),
                child: const Text('Open'),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.tap(find.byKey(const ValueKey('open-assistant-model-sheet')));
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('assistant-model-settings-sheet')),
      findsOneWidget,
    );

    await tester.tap(find.text('Advanced'));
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

    final clearButton = find.widgetWithText(OutlinedButton, 'Clear favourites');
    await tester.ensureVisible(clearButton);
    await tester.pumpAndSettle();
    await tester.tap(clearButton);
    await tester.pumpAndSettle();

    final dialog = find.byType(AlertDialog);
    expect(dialog, findsOneWidget);
    await tester.tap(
      find.descendant(
        of: dialog,
        matching: find.widgetWithText(FilledButton, 'Clear favourites'),
      ),
    );
    await tester.pumpAndSettle();

    expect(settings.favorites, isEmpty);
    expect(settings.moduleFavorites, isEmpty);
    expect(find.text('Favourites cleared'), findsOneWidget);
  });
}
