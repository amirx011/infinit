import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/app_state.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/settings_store.dart';

Future<AppSettings> _fresh() async {
  final settings = AppSettings(
    persistence: MemorySettingsPersistence({'onboarding_seen': 'false'}),
  );
  await settings.load();
  return settings;
}

void _phone(WidgetTester tester) {
  tester.view.physicalSize = const Size(390, 844);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('three cards walk from welcome to the first solve', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _fresh();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pumpAndSettle();

    expect(find.text('Welcome to Infinit Lab'), findsOneWidget);
    expect(find.text('Skip'), findsOneWidget);
    expect(find.text('1 / 3'), findsOneWidget);

    await tester.tap(find.text('Next'));
    await tester.pumpAndSettle();
    expect(find.text('Type it the way you write it'), findsOneWidget);
    expect(find.text('2 / 3'), findsOneWidget);

    await tester.tap(find.text('Next'));
    await tester.pumpAndSettle();
    expect(find.text('Your work stays here'), findsOneWidget);
    expect(find.text('Start solving'), findsOneWidget);

    await tester.tap(find.text('Start solving'));
    await tester.pumpAndSettle();
    expect(find.text('Welcome to Infinit Lab'), findsNothing);
    expect(settings.onboardingSeen, isTrue);
  });

  testWidgets('skipping closes the cards and records it', (tester) async {
    _phone(tester);
    final store = MemorySettingsPersistence({'onboarding_seen': 'false'});
    final settings = AppSettings(persistence: store);
    await settings.load();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pumpAndSettle();

    await tester.tap(find.text('Skip'));
    await tester.pumpAndSettle();
    expect(find.text('Welcome to Infinit Lab'), findsNothing);

    final next = AppSettings(persistence: store);
    await next.load();
    expect(next.onboardingSeen, isTrue);
  });

  testWidgets('a returning reader never sees the cards', (tester) async {
    _phone(tester);
    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    expect(settings.onboardingSeen, isTrue);

    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pumpAndSettle();
    expect(find.text('Welcome to Infinit Lab'), findsNothing);
  });

  testWidgets('the cards render in Persian at a phone width', (tester) async {
    _phone(tester);
    final settings = await _fresh();
    await settings.setLocale(const Locale('fa'));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pumpAndSettle();

    expect(find.text('به اینفینیت لب خوش آمدید'), findsOneWidget);
    expect(find.text('رد کردن'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });
}
