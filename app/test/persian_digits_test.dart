import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());
  tearDown(() => DigitStyle.persian = false);

  test('the mapping is one-to-one and leaves letters alone', () {
    DigitStyle.persian = true;
    expect(DigitStyle.of('0123456789'), '۰۱۲۳۴۵۶۷۸۹');
    expect(DigitStyle.of('100%'), '۱۰۰٪');
    expect(DigitStyle.of('x^2 + 3'), 'x^۲ + ۳');
    DigitStyle.persian = false;
    expect(DigitStyle.of('0123456789'), '0123456789');
  });

  test('the choice survives a restart', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();
    expect(first.persianDigits, isFalse);
    await first.setPersianDigits(true);

    final second = AppSettings(persistence: store);
    await second.load();
    expect(second.persianDigits, isTrue);
  });

  testWidgets('Persian numerals reach the preference labels', (tester) async {
    tester.view.physicalSize = const Size(390, 2600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    await settings.setLocale(const Locale('fa'));
    await settings.setPersianDigits(true);
    await settings.setStartPage(22);

    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 500));

    // The typography cards carry their percentage in Persian digits.
    expect(find.text('۱۰۰٪'), findsWidgets);
    expect(find.text('رقم‌های فارسی'), findsWidgets);
  });
}
