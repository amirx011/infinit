import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUp(() {
    I18n.instance = I18n.fromMaps({
      'fa': {
        'error.singular': 'at x = {point}',
        'validation.match': 'ok {value}',
      },
      'en': {
        'error.singular': 'undefined at x = {point}',
        'validation.match': 'ok {value}',
      },
    });
  });

  tearDown(() {
    I18n.instance = I18n(const {});
  });

  test('dotted keys use params and the requested language', () {
    expect(
      const L10n(Locale('fa')).t('error.singular', {'point': 0}),
      'at x = 0',
    );
    expect(
      const L10n(Locale('en')).t('error.singular', {'point': 2}),
      'undefined at x = 2',
    );
  });

  test('missing keys stay visible and never throw', () {
    expect(const L10n(Locale('fa')).t('missing.key'), 'missing.key');
  });

  test('untranslated languages fall back to the default catalogue', () {
    expect(
      const L10n(Locale('de')).t('error.singular', {'point': 1}),
      'undefined at x = 1',
    );
  });

  test('list-valued params resolve every @key', () {
    I18n.instance = I18n.fromMaps({
      'en': {
        'note.laws': 'Applied: {laws}',
        'ui.law.sum': 'the sum rule',
        'ui.law.power': 'the power rule',
        'ui.list_separator': ' · ',
      },
    });
    expect(
      const L10n(Locale('en')).t('note.laws', {
        'laws': ['@ui.law.sum', 3, '@ui.law.power'],
      }),
      'Applied: the sum rule · 3 · the power rule',
    );
  });

  test('plural expressions follow locale rules and exact matches', () {
    I18n.instance = I18n.fromMaps({
      'en': {
        'items': '{n, plural, =0 {No items} one {{n} item} other {{n} items}}',
      },
      'fa': {'items': '{n, plural, one {{n} مورد} other {{n} موردها}}'},
      'fr': {'items': '{n, plural, one {{n} élément} other {{n} éléments}}'},
      'ru': {
        'items':
            '{n, plural, one {{n} товар} few {{n} товара} '
            'many {{n} товаров} other {{n} товара}}',
      },
    });
    const en = L10n(Locale('en'));
    expect(en.t('items', {'n': 0}), 'No items');
    expect(en.t('items', {'n': 1}), '1 item');
    expect(en.t('items', {'n': 2}), '2 items');
    const ru = L10n(Locale('ru'));
    expect(ru.t('items', {'n': 1}), '1 товар');
    expect(ru.t('items', {'n': 2}), '2 товара');
    expect(ru.t('items', {'n': 5}), '5 товаров');
    expect(ru.t('items', {'n': 11}), '11 товаров');
    expect(ru.t('items', {'n': 21}), '21 товар');
    expect(ru.t('items', {'n': 22}), '22 товара');
    const fa = L10n(Locale('fa'));
    expect(fa.t('items', {'n': 1}), '1 مورد');
    expect(fa.t('items', {'n': '۲'}), '۲ موردها');
    const fr = L10n(Locale('fr'));
    expect(fr.t('items', {'n': 0}), '0 élément');
    expect(fr.t('items', {'n': 2}), '2 éléments');
  });

  test('select expressions use the matching branch with other fallback', () {
    I18n.instance = I18n.fromMaps({
      'en': {
        'shape':
            '{kind, select, circle {A circle} square {A square} '
            'other {A shape}}',
      },
    });
    const en = L10n(Locale('en'));
    expect(en.t('shape', {'kind': 'circle'}), 'A circle');
    expect(en.t('shape', {'kind': 'triangle'}), 'A shape');
  });

  test('real catalogues render plural count strings cleanly', () async {
    final catalog = await I18n.load();
    for (final code in catalog.languages) {
      final tool = catalog.text(code, 'ui.tool_count', {'count': 2});
      expect(tool, isNot(contains('{')), reason: code);
      expect(tool, isNot(contains('plural')), reason: code);
      for (final count in [0, 1, 2, 5, 21]) {
        final roots = catalog.text(code, 'check.roots_found', {'n': count});
        expect(roots, isNot(contains('{')), reason: '$code/$count');
        expect(roots, isNot(contains('plural')), reason: '$code/$count');
      }
    }
    expect(catalog.text('ru', 'ui.tool_count', {'count': 1}), '1 инструмент');
    expect(catalog.text('ru', 'ui.tool_count', {'count': 2}), '2 инструмента');
    expect(catalog.text('ru', 'ui.tool_count', {'count': 5}), '5 инструментов');
    expect(catalog.text('ru', 'ui.tool_count', {'count': 21}), '21 инструмент');
    expect(
      catalog.text('de', 'check.roots_found', {'n': 1}),
      'Es wurde 1 Nullstelle gefunden.',
    );
    expect(
      catalog.text('de', 'check.roots_found', {'n': 2}),
      'Es wurden 2 Nullstellen gefunden.',
    );
  });

  test('ships every language catalogue with its metadata', () async {
    final catalog = await I18n.load();
    expect(catalog.hasKey('error.singular'), isTrue);
    expect(catalog.hasKey('validation.match'), isTrue);
    expect(catalog.languages.length, catalog.manifest!.shipping.length);
    for (final code in catalog.languages) {
      expect(catalog.value(code, '__meta.english_name'), isNotNull);
      expect(catalog.value(code, '__meta.rtl'), anyOf('true', 'false'));
    }
  });

  test('the improper-integral title and the point note are distinct', () async {
    final catalog = await I18n.load();
    for (final code in catalog.languages) {
      final title = catalog.value(code, 'ui.improper_integral')!;
      final note = catalog.value(code, 'ui.improper_integral_points')!;
      expect(title, isNot(contains('{points}')), reason: code);
      expect(note, contains('{points}'), reason: code);
      expect(title, isNot(note), reason: code);
    }
  });

  test('the neural reader label exists in every language', () async {
    final catalog = await I18n.load();
    for (final code in catalog.languages) {
      expect(
        catalog.value(code, 'scan.read_by.neural'),
        isNotNull,
        reason: code,
      );
    }
  });
}
