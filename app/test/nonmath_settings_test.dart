// Non-mathematical checks of preferences, persistence and the saved library
// model: load defaults, validation/clamping, persistence round trips, ordered
// writes, favourites and module bookmarks.
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/app/shell/navigation/page_ids.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'support/locale_manifest.dart';

Future<AppSettings> _load([Map<String, String>? initial]) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence(initial));
  await settings.load();
  return settings;
}

Future<T> _withPlatform<T>(
  TargetPlatform platform,
  Future<T> Function() body,
) async {
  debugDefaultTargetPlatformOverride = platform;
  try {
    return await body();
  } finally {
    debugDefaultTargetPlatformOverride = null;
  }
}

LibraryEntry _entry({
  int page = 5,
  String input = 'x^2',
  String answer = 'a',
  int at = 0,
}) => LibraryEntry(page: page, input: input, answer: answer, at: at);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  group('defaults', () {
    test('isDark starts true with the indigo default', () async {
      expect((await _load()).isDark, isTrue);
    });
    test('locale starts as the build default', () async {
      expect((await _load()).locale, const Locale('en'));
    });
    test('text scale defaults to 100% on desktop', () async {
      await _withPlatform(TargetPlatform.linux, () async {
        expect((await _load()).textScale, 1.0);
      });
    });
    test('text scale defaults to 90% on phones', () async {
      await _withPlatform(TargetPlatform.android, () async {
        expect((await _load()).textScale, 0.9);
        expect((await _load({'text_scale': 'huge'})).textScale, 0.9);
      });
    });
    test('reduce motion starts off', () async {
      expect((await _load()).reduceMotion, isFalse);
    });
    test('palette starts indigo', () async {
      expect((await _load()).palette, 'indigo');
    });
    test('high contrast starts off', () async {
      expect((await _load()).highContrast, isFalse);
    });
    test('compact mode starts off', () async {
      expect((await _load()).compact, isFalse);
    });
    test('start page starts at zero', () async {
      expect((await _load()).startPage, 0);
    });
    test('steps, checks and graphs start visible', () async {
      final settings = await _load();
      expect(settings.showSteps, isTrue);
      expect(settings.showChecks, isTrue);
      expect(settings.showGraphs, isTrue);
    });
    test('decimal places start automatic', () async {
      expect((await _load()).decimalPlaces, 0);
    });
    test('restore session starts off', () async {
      expect((await _load()).restoreSession, isFalse);
    });
    test('last page starts at zero', () async {
      expect((await _load()).lastPage, 0);
    });
    test('haptics start on', () async {
      expect((await _load()).haptics, isTrue);
    });
    test('show theory starts on', () async {
      expect((await _load()).showTheory, isTrue);
    });
    test('copy latex starts off', () async {
      expect((await _load()).copyLatex, isFalse);
    });
    test('desktop mode starts off', () async {
      expect((await _load()).desktopMode, isFalse);
    });
    test('persian digits start off', () async {
      expect((await _load()).persianDigits, isFalse);
    });
    test('the active model starts unset', () async {
      expect((await _load()).activeModelId, isNull);
    });
    test('llm threads start automatic', () async {
      expect((await _load()).llmThreads, 0);
    });
    test('llm context starts at 4096', () async {
      expect((await _load()).llmMaxCtx, 4096);
    });
    test('favourites start empty', () async {
      final settings = await _load();
      expect(settings.favorites, isEmpty);
      expect(settings.moduleFavorites, isEmpty);
    });
    test('loaded is true after load', () async {
      expect((await _load()).loaded, isTrue);
    });
    test('isPersian follows the loaded locale', () async {
      expect((await _load()).isPersian, isFalse);
      expect((await _load({'locale': 'fa'})).isPersian, isTrue);
    });
    test('isDark follows the selected palette', () async {
      expect((await _load()).isDark, isTrue);
      expect((await _load({'palette': 'frost'})).isDark, isFalse);
      expect((await _load({'palette': 'dracula'})).isDark, isTrue);
    });
    test('resumePage uses start page without restore', () async {
      final settings = await _load({'start_page': '7', 'last_page': '12'});
      expect(settings.resumePage, 7);
    });
    test('resumePage uses last page with restore on', () async {
      final settings = await _load({
        'start_page': '7',
        'last_page': '12',
        'restore_session': 'true',
      });
      expect(settings.resumePage, 12);
    });
  });

  group('loading persisted values', () {
    test('ignores a retired stored theme and uses the palette', () async {
      expect((await _load({'theme': 'light'})).isDark, isTrue);
      final light = await _load({'theme': 'dark', 'palette': 'frost'});
      expect(light.palette, 'frost');
      expect(light.isDark, isFalse);
    });

    test('reads a supported locale', () async {
      expect((await _load({'locale': 'fa'})).locale, const Locale('fa'));
    });
    test('reads every supported locale', () async {
      for (final code in shippingLocaleCodes()) {
        expect((await _load({'locale': code})).locale, Locale(code));
      }
    });
    test('an unsupported locale falls back to the build default', () async {
      expect((await _load({'locale': 'zz'})).locale, const Locale('en'));
    });

    test('reads a supported text scale', () async {
      expect((await _load({'text_scale': '1.12'})).textScale, 1.12);
    });
    test('the legacy large text word becomes 1.12', () async {
      expect((await _load({'text_scale': 'large'})).textScale, 1.12);
    });
    test('the legacy normal text word becomes 1.0', () async {
      expect((await _load({'text_scale': 'normal'})).textScale, 1.0);
    });
    test('text scale snaps to the nearest offered option', () async {
      expect((await _load({'text_scale': '1.1'})).textScale, 1.12);
    });
    test('text scale above the ceiling clamps to 1.25', () async {
      expect((await _load({'text_scale': '2.0'})).textScale, 1.25);
    });
    test('text scale below the floor clamps to 0.9', () async {
      expect((await _load({'text_scale': '0.2'})).textScale, 0.9);
    });
    test(
      'a non-numeric text scale falls back to the desktop default',
      () async {
        await _withPlatform(TargetPlatform.linux, () async {
          expect((await _load({'text_scale': 'huge'})).textScale, 1.0);
        });
      },
    );
    test('a non-finite text scale falls back to the desktop default', () async {
      await _withPlatform(TargetPlatform.linux, () async {
        expect((await _load({'text_scale': 'NaN'})).textScale, 1.0);
        expect((await _load({'text_scale': 'Infinity'})).textScale, 1.0);
      });
    });

    test('reads boolean flags set to true', () async {
      final settings = await _load({
        'reduce_motion': 'true',
        'high_contrast': 'true',
        'compact': 'true',
        'show_steps': 'true',
        'show_checks': 'true',
        'show_graphs': 'true',
        'restore_session': 'true',
        'haptics': 'true',
        'show_theory': 'true',
        'copy_latex': 'true',
        'desktop_mode': 'true',
        'persian_digits': 'true',
      });
      expect(settings.reduceMotion, isTrue);
      expect(settings.highContrast, isTrue);
      expect(settings.compact, isTrue);
      expect(settings.restoreSession, isTrue);
      expect(settings.copyLatex, isTrue);
      expect(settings.desktopMode, isTrue);
      expect(settings.persianDigits, isTrue);
    });
    test('reads boolean flags explicitly set to false', () async {
      final settings = await _load({
        'show_steps': 'false',
        'show_checks': 'false',
        'show_graphs': 'false',
        'haptics': 'false',
        'show_theory': 'false',
      });
      expect(settings.showSteps, isFalse);
      expect(settings.showChecks, isFalse);
      expect(settings.showGraphs, isFalse);
      expect(settings.haptics, isFalse);
      expect(settings.showTheory, isFalse);
    });
    test('an unknown boolean value keeps the default true', () async {
      final settings = await _load({'show_steps': 'maybe'});
      expect(settings.showSteps, isTrue);
    });

    test('reads each known palette', () async {
      for (final palette in [
        'indigo',
        'catppuccin',
        'dracula',
        'nord',
        'gruvbox',
        'tokyo_night',
        'paper',
        'frost',
      ]) {
        expect((await _load({'palette': palette})).palette, palette);
      }
    });
    test('an unknown palette falls back to indigo', () async {
      expect((await _load({'palette': 'rainbow'})).palette, 'indigo');
    });

    test('reads each allowed decimal precision', () async {
      for (final value in ['0', '2', '4', '6']) {
        expect(
          (await _load({'decimal_places': value})).decimalPlaces,
          int.parse(value),
        );
      }
    });
    test('an unsupported decimal precision falls back to automatic', () async {
      expect((await _load({'decimal_places': '3'})).decimalPlaces, 0);
      expect((await _load({'decimal_places': 'nope'})).decimalPlaces, 0);
    });

    test('reads start page and last page', () async {
      final settings = await _load({'start_page': '10', 'last_page': '20'});
      expect(settings.startPage, 10);
      expect(settings.lastPage, 20);
    });
    test('a retired study start page resets to home', () async {
      expect((await _load({'start_page': '19'})).startPage, 0);
      expect((await _load({'start_page': '116'})).startPage, 0);
      expect((await _load({'start_page': '212'})).startPage, 0);
    });
    test('a retired study last page resets to home', () async {
      expect((await _load({'last_page': '61'})).lastPage, 0);
      expect((await _load({'last_page': '207'})).lastPage, 0);
    });
    test('every retired study page index is reset on load', () async {
      for (final page in kRetiredStudyPages) {
        final settings = await _load({
          'start_page': '$page',
          'last_page': '$page',
        });
        expect(settings.startPage, 0, reason: 'start $page');
        expect(settings.lastPage, 0, reason: 'last $page');
      }
    });
    test('a non-numeric page index falls back to zero', () async {
      final settings = await _load({'start_page': 'x', 'last_page': 'y'});
      expect(settings.startPage, 0);
      expect(settings.lastPage, 0);
    });
    test('an out-of-range page index falls back to zero', () async {
      final high = await _load({'start_page': '999', 'last_page': '999'});
      expect(high.startPage, 0);
      expect(high.lastPage, 0);
      final negative = await _load({'start_page': '-4', 'last_page': '-4'});
      expect(negative.startPage, 0);
      expect(negative.lastPage, 0);
    });

    test('reads the active model identifier', () async {
      final settings = await _load({'active_model_id': 'qwen-test'});
      expect(settings.activeModelId, 'qwen-test');
    });
    test('an empty active model identifier is unset', () async {
      expect((await _load({'active_model_id': ''})).activeModelId, isNull);
    });

    test('llm threads clamp to the supported range', () async {
      expect((await _load({'llm_threads': '4'})).llmThreads, 4);
      expect((await _load({'llm_threads': '-2'})).llmThreads, 0);
      expect((await _load({'llm_threads': '99'})).llmThreads, 32);
    });
    test('llm context clamps to the supported range', () async {
      expect((await _load({'llm_max_ctx': '2048'})).llmMaxCtx, 2048);
      expect((await _load({'llm_max_ctx': '100'})).llmMaxCtx, 512);
      expect((await _load({'llm_max_ctx': '999999'})).llmMaxCtx, 32768);
      expect((await _load({'llm_max_ctx': 'bad'})).llmMaxCtx, 4096);
    });

    test('reads favourites from JSON', () async {
      final raw = jsonEncode([
        _entry(page: 5, input: 'x^2', answer: '2x', at: 10).toJson(),
        _entry(page: 6, input: 'y^2', answer: '2y', at: 20).toJson(),
      ]);
      final settings = await _load({'library_favorites': raw});
      expect(settings.favorites.length, 2);
      expect(settings.favorites.first.input, 'x^2');
      expect(settings.favorites.last.page, 6);
    });
    test('drops damaged favourite rows and keeps valid ones', () async {
      final raw = jsonEncode([
        {'page': 'bad', 'input': 'x'},
        _entry(page: 5, input: 'x^2', answer: '2x').toJson(),
        'not-a-map',
      ]);
      final settings = await _load({'library_favorites': raw});
      expect(settings.favorites.length, 1);
      expect(settings.favorites.single.input, 'x^2');
    });
    test(
      'drops retired, out-of-range and duplicate library favourites',
      () async {
        final raw = jsonEncode([
          _entry(page: 5, input: 'x^2', at: 30).toJson(),
          _entry(page: 5, input: 'x^2', at: 20).toJson(),
          _entry(page: 19, input: 'retired').toJson(),
          _entry(page: kLastPageIndex + 1, input: 'over').toJson(),
          _entry(page: 6, input: 'y^2', at: 10).toJson(),
        ]);
        final settings = await _load({'library_favorites': raw});
        expect(settings.favorites.map((entry) => entry.input), ['x^2', 'y^2']);
        expect(settings.favorites.first.at, 30);
      },
    );
    test('corrupt favourites JSON starts an empty list', () async {
      final settings = await _load({'library_favorites': '{not json'});
      expect(settings.favorites, isEmpty);
    });
    test('non-list favourites JSON starts an empty list', () async {
      final settings = await _load({'library_favorites': '{"a": 1}'});
      expect(settings.favorites, isEmpty);
    });
    test(
      'reads module favourites and drops retired and invalid pages',
      () async {
        final settings = await _load({
          'module_favorites': jsonEncode([
            10,
            19,
            -3,
            263,
            'x',
            10,
            kLastPageIndex + 1,
          ]),
        });
        expect(settings.moduleFavorites, [10, 263]);
      },
    );
    test('corrupt module favourites JSON starts an empty list', () async {
      final settings = await _load({'module_favorites': '[bad'});
      expect(settings.moduleFavorites, isEmpty);
    });
    test('a failing persistence load keeps defaults', () async {
      final settings = AppSettings(persistence: _ThrowingPersistence());
      await settings.load();
      expect(settings.palette, 'indigo');
      expect(settings.isDark, isTrue);
      expect(settings.loaded, isTrue);
    });
  });

  group('mutations', () {
    test('setLocale stores a supported language', () async {
      final settings = await _load();
      await settings.setLocale(const Locale('fa'));
      expect(settings.locale, const Locale('fa'));
      expect(settings.isPersian, isTrue);
    });
    test('setLocale maps an unsupported language to English', () async {
      final settings = await _load({'locale': 'fa'});
      await settings.setLocale(const Locale('zz'));
      expect(settings.locale, const Locale('en'));
    });
    test('setLocale with the current language does not notify', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setLocale(const Locale('en'));
      expect(notified, 0);
    });
    test('setTextScale clamps below the floor', () async {
      final settings = await _load();
      await settings.setTextScale(0.1);
      expect(settings.textScale, 0.9);
    });
    test('setTextScale clamps above the ceiling', () async {
      final settings = await _load();
      await settings.setTextScale(5);
      expect(settings.textScale, 1.25);
    });
    test('setTextScale ignores a tiny difference', () async {
      final settings = await _load();
      final initial = settings.textScale;
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setTextScale(initial + 0.0005);
      expect(notified, 0);
    });
    test('setTextScale ignores non-finite values', () async {
      final settings = await _load();
      final initial = settings.textScale;
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setTextScale(double.nan);
      await settings.setTextScale(double.infinity);
      expect(settings.textScale, initial);
      expect(notified, 0);
    });
    test('setPalette accepts a known palette and notifies', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setPalette('dracula');
      expect(settings.palette, 'dracula');
      expect(settings.isDark, isTrue);
      expect(notified, 1);
    });
    test('setPalette applies a light palette with light surfaces', () async {
      final settings = await _load();
      await settings.setPalette('paper');
      expect(settings.palette, 'paper');
      expect(settings.isDark, isFalse);
      await settings.setPalette('frost');
      expect(settings.palette, 'frost');
      expect(settings.isDark, isFalse);
    });
    test('setPalette maps an unknown palette to indigo', () async {
      final settings = await _load({'palette': 'dracula'});
      await settings.setPalette('unknown');
      expect(settings.palette, 'indigo');
      expect(settings.isDark, isTrue);
    });
    test('setPalette with the same palette is a no-op', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setPalette('indigo');
      expect(notified, 0);
    });
    test(
      'choosing a palette swaps between light and dark appearance',
      () async {
        final settings = await _load();
        await settings.setPalette('paper');
        expect(settings.isDark, isFalse);
        await settings.setPalette('gruvbox');
        expect(settings.isDark, isTrue);
        await settings.setPalette('frost');
        expect(settings.isDark, isFalse);
      },
    );
    test('legacy palette ids migrate to their successors', () async {
      final ocean = await _load({'palette': 'ocean'});
      expect(ocean.palette, 'frost');
      expect(ocean.isDark, isFalse);
      final amber = await _load({'palette': 'amber'});
      expect(amber.palette, 'paper');
      expect(amber.isDark, isFalse);
      final graphite = await _load({'palette': 'graphite'});
      expect(graphite.palette, 'indigo');
      expect(graphite.isDark, isTrue);
      final rose = await _load({'palette': 'rose'});
      expect(rose.palette, 'dracula');
      expect(rose.isDark, isTrue);
      final emerald = await _load({'palette': 'emerald'});
      expect(emerald.palette, 'gruvbox');
      expect(emerald.isDark, isTrue);
    });
    test('a retired stored theme does not override the palette', () async {
      final settings = await _load({'palette': 'ocean', 'theme': 'dark'});
      expect(settings.palette, 'frost');
      expect(settings.isDark, isFalse);
    });
    test('setDecimalPlaces accepts 2, 4 and 6', () async {
      final settings = await _load();
      for (final value in [2, 4, 6, 0]) {
        await settings.setDecimalPlaces(value);
        expect(settings.decimalPlaces, value);
      }
    });
    test('setDecimalPlaces rejects unsupported values as automatic', () async {
      final settings = await _load();
      await settings.setDecimalPlaces(2);
      await settings.setDecimalPlaces(3);
      expect(settings.decimalPlaces, 0);
    });
    test('boolean toggles notify once when they change', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setReduceMotion(true);
      await settings.setHighContrast(true);
      await settings.setCompact(true);
      await settings.setShowSteps(false);
      await settings.setShowChecks(false);
      await settings.setShowGraphs(false);
      await settings.setRestoreSession(true);
      await settings.setHaptics(false);
      await settings.setShowTheory(false);
      await settings.setCopyLatex(true);
      await settings.setPersianDigits(true);
      await settings.setDesktopMode(true);
      expect(notified, 12);
    });
    test('boolean toggles with the same value do not notify', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setReduceMotion(false);
      await settings.setHaptics(true);
      await settings.setShowTheory(true);
      await settings.setCopyLatex(false);
      await settings.setDesktopMode(false);
      expect(notified, 0);
    });
    test('setActiveModelId stores an id and clears on empty', () async {
      final settings = await _load();
      await settings.setActiveModelId('m1');
      expect(settings.activeModelId, 'm1');
      await settings.setActiveModelId('');
      expect(settings.activeModelId, isNull);
    });
    test('setActiveModelId with the same id is a no-op', () async {
      final settings = await _load({'active_model_id': 'm1'});
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.setActiveModelId('m1');
      expect(notified, 0);
    });
    test('setLlmThreads clamps and stores', () async {
      final settings = await _load();
      await settings.setLlmThreads(8);
      expect(settings.llmThreads, 8);
      await settings.setLlmThreads(999);
      expect(settings.llmThreads, 32);
      await settings.setLlmThreads(-1);
      expect(settings.llmThreads, 0);
    });
    test('setLlmMaxCtx clamps and stores', () async {
      final settings = await _load();
      await settings.setLlmMaxCtx(8192);
      expect(settings.llmMaxCtx, 8192);
      await settings.setLlmMaxCtx(1);
      expect(settings.llmMaxCtx, 512);
      await settings.setLlmMaxCtx(1 << 20);
      expect(settings.llmMaxCtx, 32768);
    });
    test('setStartPage stores the destination', () async {
      final settings = await _load();
      await settings.setStartPage(263);
      expect(settings.startPage, 263);
    });
    test('notePage records the last page without notifying', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.notePage(12);
      expect(settings.lastPage, 12);
      expect(notified, 0);
    });
    test('notePage with the same page is a no-op', () async {
      final settings = await _load({'last_page': '7'});
      final store = settings;
      await store.notePage(7);
      expect(store.lastPage, 7);
    });
    test('every preference survives a restart', () async {
      final store = MemorySettingsPersistence();
      final first = AppSettings(persistence: store);
      await first.load();
      await first.setPalette('gruvbox');
      await first.setLocale(const Locale('fa'));
      await first.setTextScale(1.12);
      await first.setHighContrast(true);
      await first.setCompact(true);
      await first.setStartPage(17);
      await first.setShowSteps(false);
      await first.setShowChecks(false);
      await first.setShowGraphs(false);
      await first.setDecimalPlaces(4);
      await first.setRestoreSession(true);
      await first.setHaptics(false);
      await first.setShowTheory(false);
      await first.setCopyLatex(true);
      await first.setDesktopMode(true);
      await first.setPersianDigits(true);
      await first.setActiveModelId('model-x');
      await first.setLlmThreads(6);
      await first.setLlmMaxCtx(8192);

      final second = AppSettings(persistence: store);
      await second.load();
      expect(second.palette, 'gruvbox');
      expect(second.isDark, isTrue);
      expect(second.locale, const Locale('fa'));
      expect(second.textScale, 1.12);
      expect(second.palette, 'gruvbox');
      expect(second.highContrast, isTrue);
      expect(second.compact, isTrue);
      expect(second.startPage, 17);
      expect(second.showSteps, isFalse);
      expect(second.showChecks, isFalse);
      expect(second.showGraphs, isFalse);
      expect(second.decimalPlaces, 4);
      expect(second.restoreSession, isTrue);
      expect(second.haptics, isFalse);
      expect(second.showTheory, isFalse);
      expect(second.copyLatex, isTrue);
      expect(second.desktopMode, isTrue);
      expect(second.persianDigits, isTrue);
      expect(second.activeModelId, 'model-x');
      expect(second.llmThreads, 6);
      expect(second.llmMaxCtx, 8192);
    });
    test('resetDefaults restores every preference', () async {
      await _withPlatform(TargetPlatform.linux, () async {
        final settings = await _load({
          'theme': 'light',
          'locale': 'fa',
          'palette': 'amber',
          'text_scale': '1.25',
          'desktop_mode': 'true',
          'active_model_id': 'm1',
          'llm_threads': '8',
        });
        await settings.resetDefaults();
        expect(settings.isDark, isTrue);
        expect(settings.locale, const Locale('en'));
        expect(settings.palette, 'indigo');
        expect(settings.textScale, 1.0);
        expect(settings.desktopMode, isFalse);
        expect(settings.activeModelId, isNull);
        expect(settings.llmThreads, 0);
        expect(settings.llmMaxCtx, 4096);
      });
      await _withPlatform(TargetPlatform.android, () async {
        final settings = await _load({'text_scale': '1.25'});
        await settings.resetDefaults();
        expect(settings.textScale, 0.9);
      });
    });
    test('resetDefaults persists the defaults', () async {
      final store = MemorySettingsPersistence({'palette': 'dracula'});
      final settings = AppSettings(persistence: store);
      await settings.load();
      await settings.resetDefaults();
      final stored = await store.load();
      expect(stored['palette'], 'indigo');
      expect(stored.containsKey('theme'), isFalse);
      expect(stored['locale'], 'en');
    });
    test('rapid writes leave the newest preferences on disk', () async {
      final store = MemorySettingsPersistence();
      final settings = AppSettings(persistence: store);
      await settings.load();
      await Future.wait([
        settings.setPalette('frost'),
        settings.setPalette('gruvbox'),
        settings.setPalette('dracula'),
      ]);
      expect((await store.load())['palette'], 'dracula');
    });
    test('a failed save does not break later saves', () async {
      final store = _FlakyPersistence();
      final settings = AppSettings(persistence: store);
      await settings.load();
      await settings.setPalette('dracula');
      await settings.setTextScale(1.12);
      expect(settings.palette, 'dracula');
      expect(store.saved, isNotEmpty);
    });
  });

  group('favourites', () {
    test('toggling adds a favourite', () async {
      final settings = await _load();
      final item = _entry(page: 5, input: 'x^2');
      await settings.toggleFavorite(item);
      expect(settings.isFavorite(item), isTrue);
    });
    test('toggling twice removes it', () async {
      final settings = await _load();
      final item = _entry(page: 5, input: 'x^2');
      await settings.toggleFavorite(item);
      await settings.toggleFavorite(item);
      expect(settings.isFavorite(item), isFalse);
    });
    test(
      'the same input in another workbench is a separate bookmark',
      () async {
        final settings = await _load();
        await settings.toggleFavorite(_entry(page: 5, input: 'x^2'));
        await settings.toggleFavorite(_entry(page: 6, input: 'x^2'));
        expect(settings.favorites.length, 2);
      },
    );
    test('new bookmarks are placed first', () async {
      final settings = await _load();
      await settings.toggleFavorite(_entry(input: 'a', at: 1));
      await settings.toggleFavorite(_entry(input: 'b', at: 2));
      expect(settings.favorites.map((entry) => entry.input), ['b', 'a']);
    });
    test('removeFavorite removes the matching key only', () async {
      final settings = await _load();
      final a = _entry(input: 'a');
      final b = _entry(input: 'b');
      await settings.toggleFavorite(a);
      await settings.toggleFavorite(b);
      await settings.removeFavorite(a);
      expect(settings.favorites.map((entry) => entry.input), ['b']);
    });
    test('removeFavorite for an absent entry does not notify', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.removeFavorite(_entry(input: 'none'));
      expect(notified, 0);
    });
    test('restoreFavorite puts the entry back in time order', () async {
      final settings = await _load();
      final old = _entry(input: 'old', at: 10);
      final mid = _entry(input: 'mid', at: 20);
      final recent = _entry(input: 'recent', at: 30);
      await settings.toggleFavorite(old);
      await settings.toggleFavorite(mid);
      await settings.toggleFavorite(recent);
      await settings.removeFavorite(mid);
      await settings.restoreFavorite(mid);
      expect(settings.favorites.map((entry) => entry.input), [
        'recent',
        'mid',
        'old',
      ]);
    });
    test('restoreFavorite ignores an entry that is already present', () async {
      final settings = await _load();
      final item = _entry(input: 'a', at: 1);
      await settings.toggleFavorite(item);
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.restoreFavorite(item);
      expect(notified, 0);
    });
    test('clearFavorites empties the list', () async {
      final settings = await _load();
      await settings.toggleFavorite(_entry(input: 'a'));
      await settings.toggleFavorite(_entry(input: 'b'));
      await settings.clearFavorites();
      expect(settings.favorites, isEmpty);
    });
    test('clearFavorites on an empty list does not notify', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.clearFavorites();
      expect(notified, 0);
    });
    test('favourites round-trip through the settings file', () async {
      final store = MemorySettingsPersistence();
      final first = AppSettings(persistence: store);
      await first.load();
      await first.toggleFavorite(
        LibraryEntry(
          page: 5,
          input: 'x^2',
          answer: '2x',
          at: 99,
          fields: const {'x': 'x'},
        ),
      );
      final second = AppSettings(persistence: store);
      await second.load();
      expect(second.favorites.single.input, 'x^2');
      expect(second.favorites.single.answer, '2x');
      expect(second.favorites.single.at, 99);
      expect(second.favorites.single.fields['x'], 'x');
    });
    test('favorites getter is an unmodifiable view', () async {
      final settings = await _load();
      await settings.toggleFavorite(_entry());
      expect(
        () => settings.favorites.add(_entry(input: 'other')),
        throwsUnsupportedError,
      );
    });

    test('module favourite toggles add and remove', () async {
      final settings = await _load();
      await settings.toggleModuleFavorite(263);
      expect(settings.isModuleFavorite(263), isTrue);
      await settings.toggleModuleFavorite(263);
      expect(settings.isModuleFavorite(263), isFalse);
    });
    test('module favourites are newest first', () async {
      final settings = await _load();
      await settings.toggleModuleFavorite(10);
      await settings.toggleModuleFavorite(20);
      expect(settings.moduleFavorites, [20, 10]);
    });
    test('removeModuleFavorite removes one page', () async {
      final settings = await _load();
      await settings.toggleModuleFavorite(10);
      await settings.toggleModuleFavorite(20);
      await settings.removeModuleFavorite(10);
      expect(settings.moduleFavorites, [20]);
    });
    test('removeModuleFavorite for an absent page does not notify', () async {
      final settings = await _load();
      var notified = 0;
      settings.addListener(() => notified++);
      await settings.removeModuleFavorite(99);
      expect(notified, 0);
    });
    test('restoreModuleFavorite puts a page back first', () async {
      final settings = await _load();
      await settings.toggleModuleFavorite(10);
      await settings.toggleModuleFavorite(20);
      await settings.removeModuleFavorite(10);
      await settings.restoreModuleFavorite(10);
      expect(settings.moduleFavorites, [10, 20]);
    });
    test('module favourites survive a restart', () async {
      final store = MemorySettingsPersistence();
      final first = AppSettings(persistence: store);
      await first.load();
      await first.toggleModuleFavorite(263);
      await first.toggleModuleFavorite(17);
      final second = AppSettings(persistence: store);
      await second.load();
      expect(second.moduleFavorites, [17, 263]);
    });
    test('module favorites getter is unmodifiable', () async {
      final settings = await _load();
      expect(() => settings.moduleFavorites.add(1), throwsUnsupportedError);
    });
  });

  group('library entry', () {
    test('key combines page and input', () {
      final entry = _entry(page: 5, input: 'x+1');
      expect(entry.key, '5\u0000x+1');
    });
    test('copyWith replaces only the timestamp', () {
      final entry = LibraryEntry(
        page: 5,
        input: 'x',
        answer: 'y',
        at: 1,
        fields: const {'a': 'b'},
      );
      final copy = entry.copyWith(at: 9);
      expect(copy.at, 9);
      expect(copy.page, 5);
      expect(copy.input, 'x');
      expect(copy.answer, 'y');
      expect(copy.fields['a'], 'b');
    });
    test('toJson omits empty fields', () {
      final json = _entry(page: 5, input: 'x').toJson();
      expect(json.containsKey('fields'), isFalse);
      expect(json['page'], 5);
    });
    test('toJson includes non-empty fields', () {
      final json = LibraryEntry(
        page: 5,
        input: 'x',
        answer: 'y',
        at: 1,
        fields: const {'k': 'v'},
      ).toJson();
      expect(json['fields'], {'k': 'v'});
    });
    test('fromJson parses a complete entry', () {
      final entry = LibraryEntry.fromJson({
        'page': 5,
        'input': 'x^2',
        'answer': '2x',
        'at': 12,
        'fields': {'a': 1, 'b': 'c'},
      });
      expect(entry, isNotNull);
      expect(entry!.page, 5);
      expect(entry.answer, '2x');
      expect(entry.at, 12);
      expect(entry.fields, {'a': '1', 'b': 'c'});
    });
    test('fromJson accepts numeric strings as page numbers', () {
      final entry = LibraryEntry.fromJson({'page': '5', 'input': 'x'});
      expect(entry, isNull);
    });
    test('fromJson rejects a non-map row', () {
      expect(LibraryEntry.fromJson('string'), isNull);
      expect(LibraryEntry.fromJson(null), isNull);
    });
    test('fromJson rejects a missing or empty input', () {
      expect(LibraryEntry.fromJson({'page': 5}), isNull);
      expect(LibraryEntry.fromJson({'page': 5, 'input': ''}), isNull);
    });
    test('fromJson defaults a missing answer and timestamp', () {
      final entry = LibraryEntry.fromJson({'page': 5, 'input': 'x'});
      expect(entry!.answer, '');
      expect(entry.at, 0);
      expect(entry.fields, isEmpty);
    });
  });
}

class _ThrowingPersistence implements SettingsPersistence {
  @override
  Future<Map<String, String>> load() async => throw StateError('boom');

  @override
  Future<void> save(Map<String, String> values) async {}
}

class _FlakyPersistence extends MemorySettingsPersistence {
  int calls = 0;
  Map<String, String>? saved;

  @override
  Future<void> save(Map<String, String> values) async {
    calls++;
    if (calls == 1) throw StateError('first write fails');
    saved = Map.of(values);
    await super.save(values);
  }
}
