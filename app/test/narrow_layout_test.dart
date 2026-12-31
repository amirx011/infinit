import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/widgets/calc_widgets.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';
import 'support/locale_manifest.dart';

/// Regression guards for the small-phone layout bugs found in the UI audit.
///
/// 320 dp is the narrowest phone the app supports and 200% is the largest text
/// size it offers, so this is the tightest phone the reader can build. Every
/// shipped catalogue is exercised: German, Spanish, French and Russian words
/// are the ones that used to paint outside their cards.
final _languages = shippingLocaleCodes();

/// Screens that carried a layout bug or that stress a distinct control: home,
/// ODE (scan field), Wronskian (add-function row), theorem catalogue (pitfall
/// header), a matrix workbench (size selectors), a topic workbench (inline
/// formulas), a curriculum article (inline formulas) and settings (six
/// text-size options).
const _pages = [0, 2, 3, 18, 28, 39, 98, 22];

Future<AppSettings> _settings(String language, int page) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(Locale(language));
  await settings.setStartPage(page);
  return settings;
}

Future<List<String>> _overflowOn(
  WidgetTester tester,
  Size size,
  String language,
  int page, {
  required double textScale,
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

  testWidgets('every key screen fits a 320 dp phone at every text size', (
    tester,
  ) async {
    final problems = <String>[];
    for (final scale in const [1.25, 1.5, 2.0]) {
      for (final language in _languages) {
        for (final page in _pages) {
          final messages = await _overflowOn(
            tester,
            const Size(320, 568),
            language,
            page,
            textScale: scale,
          );
          if (messages.isNotEmpty) {
            problems.add('$language/$page @${scale}x: ${messages.first}');
          }
        }
      }
    }
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('desktop home sections fit a 320 dp window at every text size', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.linux;
    try {
      final problems = <String>[];
      for (final scale in const [1.25, 1.5, 2.0]) {
        for (final language in _languages) {
          final messages = await _overflowOn(
            tester,
            const Size(320, 568),
            language,
            0,
            textScale: scale,
          );
          if (messages.isNotEmpty) {
            problems.add('$language/home @${scale}x: ${messages.first}');
          }
        }
      }
      expect(problems, isEmpty, reason: problems.join('\n'));
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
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

  testWidgets('solve home and notebook fit the responsive width matrix', (
    tester,
  ) async {
    final problems = <String>[];
    for (final width in const [
      320.0,
      360.0,
      390.0,
      768.0,
      1280.0,
      1920.0,
      2560.0,
    ]) {
      final size = Size(width, width < 600 ? 568 : 900);
      for (final page in const [0, 263]) {
        final messages = await _overflowOn(
          tester,
          size,
          'en',
          page,
          textScale: 1.0,
        );
        if (messages.isNotEmpty) {
          problems.add('${width.toInt()}dp/$page: ${messages.first}');
        }
      }
    }
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('a wide monotone interval wraps at 200% text', (tester) async {
    tester.view.devicePixelRatio = 1;
    tester.view.physicalSize = const Size(320, 568);
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: MediaQuery(
          data: const MediaQueryData(
            size: Size(320, 568),
            textScaler: TextScaler.linear(2),
          ),
          child: Scaffold(
            body: Padding(
              padding: const EdgeInsets.all(16),
              child: MonotoneStrip(
                pieces: const [
                  MonotonePieceView(
                    lo: -1000000000,
                    hi: 1000000000,
                    sign: 1,
                    trend: 'increasing',
                  ),
                ],
                l10n: const L10n(Locale('en')),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);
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
    expect(normal, greaterThan(0));
    // A WidgetSpan is scaled by the paragraph's text scaler. Asking the
    // formula for the same scale again made it 1.5625x at 1.25x, which is
    // both inconsistent and the cause of the overflows.
    for (final scale in const [1.25, 2.0]) {
      final large = await heightAt(scale);
      expect(large / normal, closeTo(scale, 0.06), reason: 'at ${scale}x');
    }
  });
}
