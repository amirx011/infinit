import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/app_state.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/settings_store.dart';

Future<AppSettings> _settings([SettingsPersistence? persistence]) async {
  final settings = AppSettings(
    persistence: persistence ?? MemorySettingsPersistence(),
  );
  await settings.load();
  return settings;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  group('library', () {
    test('records newest first and deduplicates the same problem', () async {
      final settings = await _settings();
      await settings.recordSolve(page: 5, input: 'x^2', answer: '2x');
      await settings.recordSolve(page: 5, input: 'x^3', answer: '3x^2');
      await settings.recordSolve(page: 5, input: 'x^2', answer: '2x');

      expect(settings.recent.map((e) => e.input), ['x^2', 'x^3']);
    });

    test('keeps the same input from two workbenches apart', () async {
      final settings = await _settings();
      await settings.recordSolve(page: 5, input: 'x^2', answer: 'a');
      await settings.recordSolve(page: 6, input: 'x^2', answer: 'b');
      expect(settings.recent.length, 2);
    });

    test('caps the history', () async {
      final settings = await _settings();
      for (var i = 0; i < AppSettings.maxRecent + 5; i++) {
        await settings.recordSolve(page: 5, input: 'x^$i', answer: 'a');
      }
      expect(settings.recent.length, AppSettings.maxRecent);
      expect(settings.recent.first.input, 'x^${AppSettings.maxRecent + 4}');
    });

    test('empty input is not recorded', () async {
      final settings = await _settings();
      await settings.recordSolve(page: 5, input: '   ', answer: 'a');
      expect(settings.recent, isEmpty);
    });

    test('round-trips through the settings file', () async {
      final persistence = MemorySettingsPersistence();
      final first = await _settings(persistence);
      await first.recordSolve(
        page: 12,
        input: 'x+1',
        answer: 'x',
        fields: {'f': 'x+1', 'N': '4'},
      );
      await first.toggleFavorite(first.recent.first);

      final second = await _settings(persistence);
      expect(second.recent.single.input, 'x+1');
      expect(second.recent.single.fields['N'], '4');
      expect(second.favorites.single.input, 'x+1');
    });

    test('favorites survive clearing the history', () async {
      final settings = await _settings();
      await settings.recordSolve(page: 5, input: 'x^2', answer: '2x');
      await settings.toggleFavorite(settings.recent.first);
      await settings.clearRecent();
      expect(settings.recent, isEmpty);
      expect(settings.favorites.single.input, 'x^2');
      await settings.clearFavorites();
      expect(settings.favorites, isEmpty);
    });

    test('favorites are not capped like the history', () async {
      final persistence = MemorySettingsPersistence();
      final first = await _settings(persistence);
      final total = AppSettings.maxRecent + 4;
      for (var i = 0; i < total; i++) {
        await first.recordSolve(page: 5, input: 'x^$i', answer: 'a');
        await first.toggleFavorite(first.recent.first);
      }
      // The history keeps only the newest maxRecent entries; older favorites
      // must survive the reload.
      final second = await _settings(persistence);
      expect(second.favorites.length, total);
      expect(second.favorites.last.input, 'x^0');
    });

    test('a damaged row is ignored without failing the load', () async {
      final persistence = MemorySettingsPersistence({
        'library_recent':
            '[{"page": 5, "input": "x^2", "answer": "2x", "at": 1}, 7, '
            '{"page": "bad"}]',
        'theme': 'light',
      });
      final settings = await _settings(persistence);
      expect(settings.recent.single.input, 'x^2');
      expect(settings.themeMode, ThemeMode.light);
    });

    test('reset clears the library', () async {
      final settings = await _settings();
      await settings.recordSolve(page: 5, input: 'x^2', answer: '2x');
      await settings.toggleFavorite(settings.recent.first);
      await settings.resetDefaults();
      expect(settings.recent, isEmpty);
      expect(settings.favorites, isEmpty);
    });
  });

  testWidgets('a recent problem appears on the home screen', (tester) async {
    final settings = await _settings();
    await settings.recordSolve(
      page: 12,
      input: 'x^2 - 4',
      answer: 'x = -2, x = 2',
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(find.text('Continue'), findsOneWidget);
    expect(find.text('x^2 - 4'), findsOneWidget);
    expect(find.byIcon(Icons.bookmark_border_rounded), findsOneWidget);
  });

  testWidgets('a favourite can be stored and removed from the home screen', (
    tester,
  ) async {
    final settings = await _settings();
    await settings.recordSolve(page: 12, input: 'x^2', answer: 'x = 0');
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final bookmark = find.byIcon(Icons.bookmark_border_rounded);
    await tester.ensureVisible(bookmark);
    await tester.pumpAndSettle();
    await tester.tap(bookmark);
    await tester.pumpAndSettle();
    expect(settings.favorites.single.input, 'x^2');
    expect(find.text('Favorites'), findsOneWidget);

    await settings.toggleFavorite(settings.favorites.single);
    await tester.pumpAndSettle();
    expect(settings.favorites, isEmpty);
    expect(find.text('Favorites'), findsNothing);
  });
}
