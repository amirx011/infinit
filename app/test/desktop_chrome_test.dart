import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/ui/system_icon.dart';
import 'package:infinit/src/shared/ui/theme.dart';

/// A valid 1x1 PNG so the menu icon request has real bytes in the mock.
final Uint8List _png = base64Decode(
  'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk'
  '+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==',
);

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

List<MethodCall> _chromeCalls(List<MethodCall> calls) =>
    calls.where((call) => call.method == 'chrome').toList();

/// Pins the platform for one test and restores the foundation debug variable
/// before the test body returns, which older Flutter test bindings require.
Future<void> _withPlatform(
  TargetPlatform platform,
  Future<void> Function() body,
) async {
  debugDefaultTargetPlatformOverride = platform;
  try {
    await body();
  } finally {
    debugDefaultTargetPlatformOverride = null;
  }
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  Future<List<MethodCall>> pumpApp(
    WidgetTester tester,
    AppSettings settings,
  ) async {
    final calls = <MethodCall>[];
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(SystemIcon.channel, (call) async {
          calls.add(call);
          if (call.method == 'icon') return _png;
          return null;
        });
    addTearDown(() {
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
          .setMockMethodCallHandler(SystemIcon.channel, null);
    });
    await tester.binding.setSurfaceSize(const Size(1200, 900));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pumpAndSettle();
    return calls;
  }

  testWidgets('Linux sends the dark app palette for the native title bar', (
    tester,
  ) async {
    await _withPlatform(TargetPlatform.linux, () async {
      final settings = await _settings();
      final calls = await pumpApp(tester, settings);

      final chrome = _chromeCalls(calls);
      expect(chrome, isNotEmpty);
      final args = chrome.first.arguments as Map;
      final expected = OdeColors.themed(palette: OdePalette.indigo, dark: true);
      expect(args['dark'], isTrue);
      expect(args['background'], expected.backgroundAlt.toARGB32());
      expect(args['foreground'], expected.text.toARGB32());
      expect(args['muted'], expected.muted.toARGB32());
      expect(args['line'], expected.line.toARGB32());
    });
  });

  testWidgets('switching to a light palette repaints the title bar', (
    tester,
  ) async {
    await _withPlatform(TargetPlatform.linux, () async {
      final settings = await _settings();
      final calls = await pumpApp(tester, settings);

      await settings.setPalette('frost');
      await tester.pumpAndSettle();

      final chrome = _chromeCalls(calls);
      expect(chrome.length, greaterThan(1));
      final args = chrome.last.arguments as Map;
      final expected = OdeColors.themed(palette: OdePalette.frost, dark: false);
      expect(args['dark'], isFalse);
      expect(args['background'], expected.backgroundAlt.toARGB32());
      expect(args['foreground'], expected.text.toARGB32());
      expect(args['line'], expected.line.toARGB32());
    });
  });

  testWidgets('Windows sends the app palette to the DWM caption', (
    tester,
  ) async {
    await _withPlatform(TargetPlatform.windows, () async {
      final settings = await _settings();
      final calls = await pumpApp(tester, settings);

      final chrome = _chromeCalls(calls);
      expect(chrome, isNotEmpty);
      final args = chrome.first.arguments as Map;
      expect(args['dark'], isTrue);
      expect(
        args['background'],
        OdeColors.themed(
          palette: OdePalette.indigo,
          dark: true,
        ).backgroundAlt.toARGB32(),
      );
    });
  });

  testWidgets('mobile keeps the platform window chrome untouched', (
    tester,
  ) async {
    await _withPlatform(TargetPlatform.android, () async {
      final settings = await _settings();
      final calls = await pumpApp(tester, settings);

      expect(_chromeCalls(calls), isEmpty);
    });
  });
}
