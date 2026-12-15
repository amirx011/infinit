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

  test('ships every language catalogue with its metadata', () async {
    final catalog = await I18n.load();
    expect(catalog.hasKey('error.singular'), isTrue);
    expect(catalog.hasKey('validation.match'), isTrue);
    expect(catalog.languages.length, 6);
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
