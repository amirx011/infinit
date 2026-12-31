import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/features/saved/pages/saved_page.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';
import 'support/locale_manifest.dart';

Future<AppSettings> _settings([SettingsPersistence? persistence]) async {
  final settings = AppSettings(
    persistence: persistence ?? MemorySettingsPersistence(),
  );
  await settings.load();
  return settings;
}

LibraryEntry _entry({
  int page = 5,
  String input = 'x^2',
  String answer = '2x',
  int at = 0,
  Map<String, String> fields = const {},
}) => LibraryEntry(
  page: page,
  input: input,
  answer: answer,
  at: at,
  fields: fields,
);

Future<void> _openLibrary(
  WidgetTester tester, {
  String label = 'Library',
}) async {
  for (final key in const ['nav-side', 'nav-rail', 'nav-bottom']) {
    final shell = find.byKey(ValueKey(key));
    if (shell.evaluate().isEmpty) continue;
    final text = find.descendant(of: shell, matching: find.text(label));
    if (text.evaluate().isEmpty) continue;
    Finder target = text.first;
    if (key == 'nav-rail') {
      final ink = find.ancestor(
        of: text.first,
        matching: find.byWidgetPredicate((widget) => widget is InkResponse),
      );
      if (ink.evaluate().isNotEmpty) target = ink.first;
    }
    await tester.tap(target);
    await tester.pumpAndSettle();
    return;
  }
  fail('Library destination missing from shell nav');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  group('favorites', () {
    test('toggles a problem in and out', () async {
      final settings = await _settings();
      final first = _entry(input: 'x^2');
      await settings.toggleFavorite(first);
      expect(settings.favorites.single.input, 'x^2');

      await settings.toggleFavorite(first);
      expect(settings.favorites, isEmpty);
    });

    test('keeps the same input from two workbenches apart', () async {
      final settings = await _settings();
      await settings.toggleFavorite(_entry(page: 5, input: 'x^2', answer: 'a'));
      await settings.toggleFavorite(_entry(page: 6, input: 'x^2', answer: 'b'));
      expect(settings.favorites.length, 2);
    });

    test('round-trips through the settings file', () async {
      final persistence = MemorySettingsPersistence();
      final first = await _settings(persistence);
      await first.toggleFavorite(
        _entry(
          page: 12,
          input: 'x+1',
          answer: 'x',
          fields: {'f': 'x+1', 'N': '4'},
        ),
      );

      final second = await _settings(persistence);
      expect(second.favorites.single.input, 'x+1');
      expect(second.favorites.single.fields['N'], '4');
    });

    test('undo puts a bookmark back in its old place', () async {
      final settings = await _settings();
      await settings.toggleFavorite(_entry(input: 'old', at: 1));
      await settings.toggleFavorite(_entry(input: 'new', at: 3));
      final old = settings.favorites.last;

      await settings.removeFavorite(old);
      expect(settings.favorites.map((e) => e.input), ['new']);

      await settings.restoreFavorite(old);
      expect(settings.favorites.map((e) => e.input), ['new', 'old']);
    });

    test('a damaged row is ignored without failing the load', () async {
      final persistence = MemorySettingsPersistence({
        'library_favorites':
            '[{"page": 5, "input": "x^2", "answer": "2x", "at": 1}, 7, '
            '{"page": "bad"}]',
        'palette': 'frost',
      });
      final settings = await _settings(persistence);
      expect(settings.favorites.single.input, 'x^2');
      expect(settings.palette, 'frost');
      expect(settings.isDark, isFalse);
    });

    test('a damaged timestamp does not wipe the library', () async {
      final persistence = MemorySettingsPersistence({
        'library_favorites':
            '[{"page": 5, "input": "x^2", "answer": "2x", "at": 1}, '
            '{"page": 6, "input": "y", "answer": "1", "at": "bad"}]',
      });
      final settings = await _settings(persistence);
      expect(
        settings.favorites.map((entry) => entry.input),
        containsAll(<String>['x^2', 'y']),
      );
      final repaired = settings.favorites.firstWhere(
        (entry) => entry.input == 'y',
      );
      expect(repaired.at, 0);
    });

    test('reset clears the library', () async {
      final settings = await _settings();
      await settings.toggleFavorite(_entry());
      await settings.resetDefaults();
      expect(settings.favorites, isEmpty);
    });
  });

  group('module favorites', () {
    test('toggles a page index and keeps the newest first', () async {
      final settings = await _settings();
      await settings.toggleModuleFavorite(12);
      await settings.toggleModuleFavorite(172);
      expect(settings.moduleFavorites, [172, 12]);
      expect(settings.isModuleFavorite(172), isTrue);

      await settings.toggleModuleFavorite(12);
      expect(settings.moduleFavorites, [172]);
      expect(settings.isModuleFavorite(12), isFalse);
    });

    test('round-trips through the settings file', () async {
      final persistence = MemorySettingsPersistence();
      final first = await _settings(persistence);
      await first.toggleModuleFavorite(172);
      final second = await _settings(persistence);
      expect(second.moduleFavorites, [172]);
    });

    test('a removed module can be restored by undo', () async {
      final settings = await _settings();
      await settings.toggleModuleFavorite(172);
      await settings.removeModuleFavorite(172);
      expect(settings.moduleFavorites, isEmpty);
      await settings.restoreModuleFavorite(172);
      expect(settings.moduleFavorites, [172]);
    });

    test('retired study pages are dropped from persisted bookmarks', () async {
      final persistence = MemorySettingsPersistence({
        'module_favorites': '[172, 125, 116, 207, 12]',
        'start_page': '125',
        'last_page': '207',
        'restore_session': 'true',
      });
      final settings = await _settings(persistence);
      expect(settings.moduleFavorites, [172, 12]);
      expect(settings.startPage, 0);
      expect(settings.resumePage, 0);
    });

    test('reset clears module favorites', () async {
      final settings = await _settings();
      await settings.toggleModuleFavorite(172);
      await settings.resetDefaults();
      expect(settings.moduleFavorites, isEmpty);
    });
  });

  testWidgets('empty saved problems keeps its localized copy', (tester) async {
    for (final code in shippingLocaleCodes()) {
      final settings = await _settings();
      await settings.setLocale(Locale(code));
      final l10n = L10n(Locale(code));
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 250));

      // Home is only the notebook; saved problems live in Library.
      expect(find.text(l10n.t('ui.recent_empty')), findsNothing);
      await _openLibrary(tester, label: l10n.t('ui.library'));

      final saved = find.byType(SavedPage);
      expect(saved, findsOneWidget, reason: '$code Library page');
      expect(
        find.descendant(
          of: saved,
          matching: find.text(l10n.t('ui.no_favorites_yet')),
        ),
        findsOneWidget,
        reason: '$code empty saved problems copy',
      );
      expect(
        find.descendant(
          of: saved,
          matching: find.byIcon(Icons.bookmark_outline_rounded),
        ),
        findsOneWidget,
        reason: '$code empty saved problems icon',
      );
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('a saved problem opens from Library', (tester) async {
    final settings = await _settings();
    await settings.toggleFavorite(
      _entry(page: 12, input: 'x^2 - 4', answer: 'x = -2, x = 2'),
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openLibrary(tester);
    final saved = find.byType(SavedPage);
    expect(
      find.descendant(of: saved, matching: find.text('Saved problems')),
      findsOneWidget,
    );
    final row = find.descendant(of: saved, matching: find.text('x^2 - 4'));
    expect(row, findsOneWidget);

    await tester.ensureVisible(row);
    await tester.pumpAndSettle();
    await tester.tap(row);
    await tester.pumpAndSettle();

    expect(
      tester.widget<TextField>(find.byType(TextField).first).controller?.text,
      'x^2 - 4',
    );
  });

  testWidgets('a saved problem can be removed from Library', (tester) async {
    final settings = await _settings();
    await settings.toggleFavorite(
      _entry(page: 12, input: 'x^2', answer: 'x = 0'),
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openLibrary(tester);
    final saved = find.byType(SavedPage);
    final bookmark = find.descendant(
      of: saved,
      matching: find.byIcon(Icons.delete_outline_rounded),
    );
    expect(bookmark, findsOneWidget);
    await tester.ensureVisible(bookmark);
    await tester.pumpAndSettle();
    await tester.tap(bookmark);
    await tester.pumpAndSettle();

    expect(settings.favorites, isEmpty);
    expect(
      find.descendant(of: saved, matching: find.text('x^2')),
      findsNothing,
    );
    expect(
      find.descendant(
        of: saved,
        matching: find.text(const L10n(Locale('en')).t('ui.no_favorites_yet')),
      ),
      findsOneWidget,
    );
  });

  testWidgets(
    'clearing a filtered area after its last bookmark resets the chip',
    (tester) async {
      await tester.binding.setSurfaceSize(const Size(1200, 1800));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      final settings = await _settings();
      await settings.toggleFavorite(
        _entry(page: 172, input: 'alpha', answer: 'a', at: 2),
      );
      await settings.toggleFavorite(
        _entry(page: 127, input: 'beta', answer: 'b', at: 1),
      );
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      await tester.tap(
        find.descendant(
          of: find.byKey(const ValueKey('nav-side')),
          matching: find.text('Library'),
        ),
      );
      await tester.pumpAndSettle();

      final saved = find.byType(SavedPage);
      expect(
        find.descendant(of: saved, matching: find.text('Geometry')),
        findsOneWidget,
      );
      expect(
        find.descendant(of: saved, matching: find.text('Linear algebra')),
        findsOneWidget,
      );

      await tester.tap(
        find.descendant(of: saved, matching: find.text('Geometry')),
      );
      await tester.pumpAndSettle();
      expect(
        find.descendant(of: saved, matching: find.text('alpha')),
        findsOneWidget,
      );
      expect(
        find.descendant(of: saved, matching: find.text('beta')),
        findsNothing,
      );

      await tester.tap(
        find.descendant(
          of: saved,
          matching: find.byIcon(Icons.delete_outline_rounded),
        ),
      );
      await tester.pumpAndSettle();

      expect(settings.favorites.map((entry) => entry.input), ['beta']);
      expect(
        find.descendant(of: saved, matching: find.text('alpha')),
        findsNothing,
      );
      expect(
        find.descendant(of: saved, matching: find.text('beta')),
        findsOneWidget,
      );
      expect(
        find.descendant(of: saved, matching: find.text('Geometry')),
        findsNothing,
      );
    },
  );

  testWidgets('Library actions fill a phone width and omit About', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(390, 1200);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final bottom = find.byKey(const ValueKey('nav-bottom'));
    await tester.tap(
      find.descendant(of: bottom, matching: find.text('Library')),
    );
    await tester.pumpAndSettle();

    expect(
      find.byKey(const ValueKey('library-action-assistant')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('library-action-study-library')),
      findsOneWidget,
    );
    expect(find.byKey(const ValueKey('library-action-about')), findsNothing);
    expect(find.text('About'), findsNothing);

    final actionWidth = tester
        .getSize(find.byKey(const ValueKey('library-action-assistant')))
        .width;
    expect(actionWidth, greaterThan(320));
    expect(tester.takeException(), isNull);
  });

  testWidgets('saved entries drop SpaceGrotesk and inherit Persian type', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(390, 1400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await settings.setLocale(const Locale('fa'));
    await settings.toggleFavorite(_entry(page: 12, input: 'x^2', answer: '2x'));
    await settings.toggleModuleFavorite(12);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final l10n = const L10n(Locale('fa'));
    final bottom = find.byKey(const ValueKey('nav-bottom'));
    await tester.tap(
      find.descendant(of: bottom, matching: find.text(l10n.t('ui.library'))),
    );
    await tester.pumpAndSettle();

    final saved = find.byType(SavedPage);
    final texts = tester.widgetList<Text>(
      find.descendant(of: saved, matching: find.byType(Text)),
    );
    expect(
      texts.where((text) => text.style?.fontFamily == 'SpaceGrotesk'),
      isEmpty,
    );
    final formulas = tester.widgetList<MathText>(
      find.descendant(of: saved, matching: find.byType(MathText)),
    );
    expect(
      formulas.where((text) => text.style?.fontFamily == 'SpaceGrotesk'),
      isEmpty,
    );
    expect(find.text('x^2'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });
}
