import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/i18n/locale_manifest.dart';

import 'support/locale_manifest.dart';

class _FakeAssets extends CachingAssetBundle {
  _FakeAssets(this.values);

  final Map<String, String> values;
  final List<String> requested = [];

  @override
  Future<ByteData> load(String key) async {
    final bytes = await loadString(key);
    return ByteData.sublistView(Uint8List.fromList(bytes.codeUnits));
  }

  @override
  Future<String> loadString(String key, {bool cache = true}) async {
    requested.add(key);
    final value = values[key];
    if (value == null) throw FlutterError('missing fake asset: $key');
    return value;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  test('the checked-in manifest lists the six shipping locales in order', () {
    final manifest = testLocaleManifest();
    expect(manifest.defaultLanguage, 'en');
    expect(manifest.shipping.map((entry) => entry.code).toList(), [
      'en',
      'es',
      'fr',
      'de',
      'fa',
      'ru',
    ]);
    expect(manifest.shipping.every((entry) => entry.isShipping), isTrue);
    expect(manifest.drafts, isEmpty);
  });

  test('draft locales stay hidden from appLanguages and supported checks', () {
    final manifest = LocaleManifest.fromJson({
      'default': 'en',
      'locales': [
        {
          'code': 'en',
          'english': 'English',
          'native': 'English',
          'rtl': false,
          'order': 0,
          'status': 'shipping',
        },
        {
          'code': 'xx',
          'english': 'Test',
          'native': 'Test',
          'rtl': false,
          'order': 1,
          'status': 'draft',
        },
      ],
    });
    final previous = I18n.instance;
    I18n.instance = I18n.fromMaps({
      'en': {
        '__meta.english_name': 'English',
        '__meta.native_name': 'English',
        '__meta.rtl': 'false',
        '__meta.order': '0',
      },
    }, manifest: manifest);
    addTearDown(() => I18n.instance = previous);

    expect(appLanguages.map((language) => language.code).toList(), ['en']);
    expect(isSupportedLanguage('xx'), isFalse);
    expect(isSupportedLanguage('en'), isTrue);
  });

  test('I18n.load only reads shipping catalogues and ignores drafts', () async {
    final bundle = _FakeAssets({
      'assets/i18n/locales.json':
          '{"default":"en","locales":['
          '{"code":"en","english":"English","native":"English","rtl":false,"order":0,"status":"shipping"},'
          '{"code":"xx","english":"Draft","native":"Draft","rtl":false,"order":1,"status":"draft"}'
          ']}',
      'assets/i18n/en.json': '{"hello": "Hello"}',
    });
    final catalog = await I18n.load(bundle: bundle);
    expect(catalog.languages.toList(), ['en']);
    expect(catalog.value('en', 'hello'), 'Hello');
    expect(catalog.value('xx', 'hello'), isNull);
    expect(bundle.requested, isNot(contains('assets/i18n/xx.json')));
  });

  test('manifest validation rejects malformed entries', () {
    expect(
      () => LocaleManifest.fromJson({'default': 'en', 'locales': []}),
      throwsFormatException,
    );
    expect(
      () => LocaleManifest.fromJson({
        'default': 'en',
        'locales': [
          {
            'code': 'en',
            'english': 'English',
            'native': 'English',
            'rtl': false,
            'order': 0,
            'status': 'draft',
          },
        ],
      }),
      throwsFormatException,
    );
    expect(
      () => LocaleManifest.fromJson({
        'default': 'en',
        'locales': [
          {
            'code': 'en',
            'english': 'English',
            'native': 'English',
            'rtl': false,
            'order': 0,
            'status': 'shipping',
          },
          {
            'code': 'en',
            'english': 'English',
            'native': 'English',
            'rtl': false,
            'order': 1,
            'status': 'shipping',
          },
        ],
      }),
      throwsFormatException,
    );
  });

  test('shipping metadata reaches AppLanguage', () {
    final manifest = testLocaleManifest();
    final expected = manifest.shipping.map((entry) => entry.code).toList();
    expect(appLanguages.map((language) => language.code).toList(), expected);
    final fa = languageFor('fa');
    expect(fa.rtl, isTrue);
    expect(fa.nativeName, 'فارسی');
    expect(L10n(const Locale('fa')).direction, TextDirection.rtl);
  });
}
