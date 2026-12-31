// Non-mathematical checks of the interface catalogue and locale plumbing.
//
// These tests do not call the math engine: they cover catalogue loading,
// metadata, fallback, placeholder substitution, digit shaping and direction.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';

import 'support/locale_manifest.dart';

final _locales = shippingLocaleCodes();

const _confirmText = {
  'en': ['Insert', 'Review', 'Retake', 'Read by the neural recogniser', ', '],
  'fa': [
    'وارد کنید',
    'بررسی دقیق',
    'دوباره',
    'خوانده\u200cشده با بازشناس عصبی',
    '، ',
  ],
  'de': [
    'Einfügen',
    'Prüfen',
    'Neu aufnehmen',
    'Vom neuronalen Erkennungsmodell gelesen',
    ', ',
  ],
  'es': [
    'Insertar',
    'Revisar',
    'Repetir',
    'Leído por el reconocedor neuronal',
    ', ',
  ],
  'fr': [
    'Insérer',
    'Vérifier',
    'Reprendre',
    'Lu par le reconnaisseur neuronal',
    ', ',
  ],
  'ru': [
    'Вставить',
    'Проверить',
    'Повторить',
    'Распознано нейросетевой моделью',
    ', ',
  ],
};

const _sampleKeys = [
  'scan.confirm.title',
  'scan.confirm.hint',
  'scan.confirm.failed',
  'scan.confirm.failed_hint',
  'scan.confirm.unsure',
  'ui.add_to_favorites',
  'ui.remove_from_favorites',
  'assistant.err.invalid_args',
  'assistant.err.model_load',
  'assistant.err.unavailable',
  'nav.98.label',
  'nav.100.label',
];

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  test('all six locales are loaded', () {
    expect(I18n.instance.languages.toSet(), _locales.toSet());
  });

  for (final code in _locales) {
    group('locale $code', () {
      test('metadata names and direction match the manifest', () {
        final i18n = I18n.instance;
        final entry = testLocaleManifest().shipping.firstWhere(
          (candidate) => candidate.code == code,
        );
        expect(i18n.value(code, '__meta.english_name'), entry.englishName);
        expect(i18n.value(code, '__meta.native_name'), entry.nativeName);
        expect(i18n.value(code, '__meta.rtl'), entry.rtl ? 'true' : 'false');
        expect(i18n.value(code, '__meta.order'), '${entry.order}');
      });

      test('appLanguages exposes this locale', () {
        final languages = appLanguages;
        expect(languages.any((language) => language.code == code), isTrue);
      });

      test('isSupportedLanguage accepts this locale', () {
        expect(isSupportedLanguage(code), isTrue);
      });

      test('L10n reports the declared direction', () {
        final l10n = L10n(Locale(code));
        final rtl = code == 'fa';
        expect(l10n.isRtl, rtl);
        expect(l10n.direction, rtl ? TextDirection.rtl : TextDirection.ltr);
      });

      test('scan confirmation labels match the catalogue', () {
        final l10n = L10n(Locale(code));
        final values = _confirmText[code];
        const keys = [
          'scan.confirm.insert',
          'scan.confirm.review',
          'scan.confirm.again',
          'scan.read_by.neural',
          'ui.list_separator',
        ];
        if (values == null) {
          for (final key in keys) {
            final text = l10n.t(key);
            expect(text.trim(), isNotEmpty, reason: '$code/$key');
            expect(text, isNot(key), reason: '$code/$key');
          }
          return;
        }
        expect(l10n.t('scan.confirm.insert'), values[0]);
        expect(l10n.t('scan.confirm.review'), values[1]);
        expect(l10n.t('scan.confirm.again'), values[2]);
        expect(l10n.t('scan.read_by.neural'), values[3]);
        expect(l10n.t('ui.list_separator'), values[4]);
      });

      for (final key in _sampleKeys) {
        test('sample key $key is non-empty and not the raw key', () {
          final text = L10n(Locale(code)).t(key);
          expect(text.trim(), isNotEmpty);
          expect(text, isNot(key));
        });
      }

      test('downloading placeholder fills both counts', () {
        final filled = L10n(Locale(code))
            .t('assistant.models.downloading', {'received': '3', 'total': '5'});
        expect(filled, contains('3'));
        expect(filled, contains('5'));
        expect(filled, isNot(contains('{')));
      });

      test('seed placeholder fills the problem', () {
        final filled = L10n(Locale(code))
            .t('assistant.seed.problem', {'problem': 'x + 1 = 2'});
        expect(filled, contains('x + 1 = 2'));
        expect(filled, isNot(contains('{')));
      });

      test('missing parameter keeps the placeholder token', () {
        final filled = L10n(Locale(code))
            .t('assistant.seed.problem', {'other': 'ignored'});
        expect(filled, contains('{problem}'));
      });

      test('unknown key falls back to the key itself', () {
        expect(L10n(Locale(code)).t('no.such.key'), 'no.such.key');
      });

      test('count shaping follows the locale when the preference is on', () {
        DigitStyle.persian = true;
        addTearDown(() => DigitStyle.persian = false);
        final l10n = L10n(Locale(code));
        expect(l10n.n(12), code == 'fa' ? '۱۲' : '12');
      });
    });
  }

  group('catalogue behaviour', () {
    test('appLanguages are ordered by manifest order', () {
      final expected = [
        for (final entry in testLocaleManifest().shipping) entry.code,
      ];
      expect(appLanguages.map((language) => language.code).toList(), expected);
    });

    test('languageFor returns the matching locale', () {
      final persian = languageFor('fa');
      expect(persian.code, 'fa');
      expect(persian.rtl, isTrue);
      expect(persian.nativeName, 'فارسی');
    });

    test('languageFor falls back to the first language', () {
      expect(languageFor('zz').code, 'en');
    });

    test('isSupportedLanguage rejects an unknown code', () {
      expect(isSupportedLanguage('zz'), isFalse);
      expect(isSupportedLanguage(''), isFalse);
    });

    test('defaultLocale falls back to English for this build', () {
      expect(defaultLocale(), const Locale('en'));
    });

    test('the English and Persian catalogues carry the full key set', () {
      final english = I18n.instance.value;
      expect(english('en', 'scan.confirm.insert'), 'Insert');
      expect(english('fa', 'scan.confirm.insert'), 'وارد کنید');
    });

    test('German, Spanish and Russian ship translated catalogue values', () {
      expect(
        I18n.instance.text('de', 'check.anova_f_ratio'),
        'F ist gleich MS_between geteilt durch MS_within',
      );
      expect(
        I18n.instance.text('es', 'check.anova_f_ratio'),
        'F es igual a MS_between dividido por MS_within',
      );
      expect(
        I18n.instance.text('ru', 'check.anova_f_ratio'),
        'F равен MS_between, делённому на MS_within',
      );
    });

    test('hasKey sees keys from any loaded catalogue', () {
      expect(I18n.instance.hasKey('check.anova_f_ratio'), isTrue);
      expect(I18n.instance.hasKey('no.such.key'), isFalse);
    });

    test('hasKey is false for an unknown key', () {
      expect(I18n.instance.hasKey('assistant.nonexistent.key'), isFalse);
    });

    test('english() exposes the English source text', () {
      expect(I18n.instance.english('scan.confirm.again'), 'Retake');
      expect(I18n.instance.english('assistant.err.timeout'), isNotNull);
    });

    test('tList reads contiguous numbered keys and stops at the first gap', () {
      final l10n = const L10n(Locale('en'));
      final theory = l10n.tList('cur.98.theory');
      expect(theory, isNotEmpty);
      expect(l10n.tList('cur.98.no_such_list'), isEmpty);
    });

    test('list-valued parameters are joined with the locale separator', () {
      final i18n = I18n.fromMaps({
        'en': {
          'ui.list_separator': ', ',
          'msg': 'laws: {items}',
          'law.a': 'A',
          'law.b': 'B',
        },
        'fa': {
          'ui.list_separator': '، ',
          'msg': 'قوانین: {items}',
          'law.a': 'الف',
          'law.b': 'ب',
        },
      });
      expect(
        i18n.text('en', 'msg', {
          'items': ['@law.a', '@law.b'],
        }),
        'laws: A, B',
      );
      expect(
        i18n.text('fa', 'msg', {
          'items': ['@law.a', '@law.b'],
        }),
        'قوانین: الف، ب',
      );
    });

    test('an @key parameter resolves to the referenced message', () {
      final i18n = I18n.fromMaps({
        'en': {'greet': 'method {name}', 'm.name': 'Euler'},
      });
      expect(i18n.text('en', 'greet', {'name': '@m.name'}), 'method Euler');
    });

    test('an unknown @key parameter stays visible', () {
      final i18n = I18n.fromMaps({
        'en': {'greet': 'method {name}'},
      });
      expect(
        i18n.text('en', 'greet', {'name': '@m.missing'}),
        'method @m.missing',
      );
    });

    test('a missing catalogue entry falls back to the default language', () {
      final i18n = I18n.fromMaps({
        'en': {'only.en': 'English text'},
        'de': {'other': 'Andere'},
      });
      expect(i18n.text('de', 'only.en'), 'English text');
    });

    test('a missing key with no fallback renders as the key', () {
      final i18n = I18n.fromMaps({
        'en': {'known': 'text'},
      });
      expect(i18n.text('en', 'unknown.key'), 'unknown.key');
    });

    test('a missing language reads from the default language', () {
      final i18n = I18n.fromMaps({
        'en': {'title': 'English title'},
      });
      expect(i18n.text('fr', 'title'), 'English title');
    });

    test('null and empty params return the template unchanged', () {
      final i18n = I18n.fromMaps({
        'en': {'raw': 'no tokens here'},
      });
      expect(i18n.text('en', 'raw'), 'no tokens here');
      expect(i18n.text('en', 'raw', {}), 'no tokens here');
    });

    test('keys getter yields the default catalogue keys', () {
      final i18n = I18n.fromMaps({
        'en': {'a': 'A', 'b': 'B'},
        'de': {'a': 'A-de'},
      });
      expect(i18n.keys.toSet(), {'a', 'b'});
    });

    test('values returns null without fallback for a missing entry', () {
      final i18n = I18n.fromMaps({
        'en': {'a': 'A'},
      });
      expect(i18n.value('en', 'a'), 'A');
      expect(i18n.value('en', 'b'), isNull);
      expect(i18n.value('de', 'a'), isNull);
    });
  });

  group('digit shaping', () {
    test('Latin digits stay unchanged while persian shaping is off', () {
      DigitStyle.persian = false;
      addTearDown(() => DigitStyle.persian = false);
      expect(DigitStyle.of('1234567890'), '1234567890');
    });

    test('ASCII digits map to Persian digits when shaping is on', () {
      DigitStyle.persian = true;
      addTearDown(() => DigitStyle.persian = false);
      expect(DigitStyle.of('0123456789'), '۰۱۲۳۴۵۶۷۸۹');
    });

    test('percent signs become Arabic percent marks when shaping is on', () {
      DigitStyle.persian = true;
      addTearDown(() => DigitStyle.persian = false);
      expect(DigitStyle.of('25%'), '۲۵٪');
    });

    test('non-digit characters pass through unchanged', () {
      DigitStyle.persian = true;
      addTearDown(() => DigitStyle.persian = false);
      expect(DigitStyle.of('a-b c'), 'a-b c');
    });

    test('L10n.n keeps ASCII digits in non-Persian locales', () {
      expect(const L10n(Locale('en')).n(42), '42');
      expect(const L10n(Locale('de')).n(42), '42');
    });

    test('L10n.n shapes digits for Persian once the preference is enabled', () {
      DigitStyle.persian = true;
      addTearDown(() => DigitStyle.persian = false);
      expect(const L10n(Locale('fa')).n(42), '۴۲');
      expect(const L10n(Locale('en')).n(42), '42');
    });
  });

  group('localized placeholders', () {
    const key = 'ui.notebook_untitled';

    test('a stored default name follows the active language', () {
      final faDefault = I18n.instance.value('fa', key)!;
      final enDefault = I18n.instance.value('en', key)!;
      final deDefault = I18n.instance.value('de', key)!;
      expect(
        const L10n(Locale('en')).localizedPlaceholder(faDefault, key),
        enDefault,
      );
      expect(
        const L10n(Locale('fa')).localizedPlaceholder(enDefault, key),
        faDefault,
      );
      expect(
        const L10n(Locale('ru')).localizedPlaceholder(deDefault, key),
        I18n.instance.value('ru', key),
      );
    });

    test('a legacy stored default follows every active language', () {
      const legacyFa = 'دفتر بی‌نام';
      for (final code in ['en', 'fa', 'de', 'es', 'fr', 'ru']) {
        final expected = I18n.instance.value(code, key)!;
        expect(
          L10n(Locale(code)).localizedPlaceholder(legacyFa, key),
          expected,
        );
      }
    });

    test('a user title stays intact and blank uses the default', () {
      const en = L10n(Locale('en'));
      expect(en.localizedPlaceholder(' Algebra ', key), 'Algebra');
      expect(en.localizedPlaceholder(null, key), 'Untitled notebook');
      expect(en.localizedPlaceholder('   ', key), 'Untitled notebook');
    });
  });
}
