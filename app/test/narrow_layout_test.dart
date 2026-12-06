import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/app_state.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/settings_store.dart';
import 'package:infinit/src/widgets.dart';

/// Regression guards for the small-phone layout bugs found in the UI audit.
///
/// 320 dp is the narrowest phone the app supports and 1.25 is the largest text
/// size it offers, so this is the tightest phone the reader can build. Every
/// shipped catalogue is exercised: German, Spanish, French and Russian words
/// are the ones that used to paint outside their cards.
const _languages = ['en', 'fa', 'de', 'es', 'fr', 'ru'];

/// The screens that carried one of the bugs: home, ODE (scan field), Wronskian
/// (add-function row), theorem catalogue (pitfall header), a topic workbench
/// (inline formulas), a curriculum article (inline formulas), the study
/// library (card footer) and settings.
const _pages = [0, 2, 3, 18, 39, 98, 125, 22];

Future<AppSettings> _settings(String language, int page) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(Locale(language));
  await settings.setTextScale(1.25);
  await settings.setStartPage(page);
  return settings;
}

Future<List<String>> _overflowOn(
  WidgetTester tester,
  Size size,
  String language,
  int page, {
  double textScale = 1.25,
}) async {
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = size;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);

  final messages = <String>[];
  final previous = FlutterError.onError;
  FlutterError.onError = (details) => messages.add(details.exceptionAsString());
  try {
    final settings = await _settings(language, page);
    await settings.setTextScale(textScale);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));
  } finally {
    FlutterError.onError = previous;
  }
  await tester.pumpWidget(const SizedBox.shrink());
  // A workbench starts a plot request on first build; its engine call keeps a
  // one-minute timeout alive until it has had a chance to finish.
  await tester.pump(const Duration(minutes: 2));
  return messages;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('every key screen fits a 320 dp phone at 125% text', (
    tester,
  ) async {
    final problems = <String>[];
    for (final language in _languages) {
      for (final page in _pages) {
        final messages = await _overflowOn(
          tester,
          const Size(320, 568),
          language,
          page,
        );
        if (messages.isNotEmpty) {
          problems.add('$language/$page: ${messages.first}');
        }
      }
    }
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('Russian screen labels fit a 390 dp phone at 100% text', (
    tester,
  ) async {
    final problems = <String>[];
    for (final page in _pages) {
      final messages = await _overflowOn(
        tester,
        const Size(390, 844),
        'ru',
        page,
        textScale: 1.0,
      );
      if (messages.isNotEmpty) {
        problems.add('ru/$page: ${messages.first}');
      }
    }
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('inline maths follows the text scale exactly once', (
    tester,
  ) async {
    Future<double> heightAt(double scale) async {
      await tester.pumpWidget(
        MaterialApp(
          home: MediaQuery(
            data: MediaQueryData(
              size: const Size(600, 400),
              textScaler: TextScaler.linear(scale),
            ),
            child: Center(
              child: SizedBox(
                width: 560,
                child: MathText(
                  r'$x^{2}+y^{2}=r^{2}$',
                  style: const TextStyle(fontSize: 16),
                ),
              ),
            ),
          ),
        ),
      );
      await tester.pump();
      return tester.getRect(find.byType(Math)).height;
    }

    final normal = await heightAt(1);
    final large = await heightAt(1.25);
    expect(normal, greaterThan(0));
    // A WidgetSpan is scaled by the paragraph's text scaler. Asking the
    // formula for the same scale again made it 1.5625x while the prose was
    // 1.25x, which is both inconsistent and the cause of the overflows.
    expect(large / normal, closeTo(1.25, 0.03));
  });
}
