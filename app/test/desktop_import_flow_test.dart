import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/features/scanner/capture/desktop_import.dart';
import 'package:infinit/src/features/scanner/flow/scan_flow.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

/// A one-pixel PNG: enough for the review page to decode and then reject it
/// as too small, without depending on the native scanner or an image codec.
final _png = base64Decode(
  'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk'
  'YAAAAAYAAjCB0C8AAAAASUVORK5CYII=',
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('a desktop drop opens the scan review page', (tester) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.linux;
    tester.view.physicalSize = const Size(1200, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    try {
      final settings = AppSettings(persistence: MemorySettingsPersistence());
      await settings.load();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final directory = Directory.systemTemp.createTempSync(
        'infinit-drop-test',
      );
      addTearDown(() => directory.deleteSync(recursive: true));
      final file = File('${directory.path}/page.png')..writeAsBytesSync(_png);

      final messenger =
          TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
      // File IO and the navigation both need the real event loop; the test's
      // fake clock alone would leave the drop handler waiting forever.
      await tester.runAsync(
        () => messenger.handlePlatformMessage(
          DesktopImageImport.channelName,
          const StandardMethodCodec().encodeMethodCall(
            MethodCall('drop', file.path),
          ),
          (_) {},
        ),
      );
      await tester.pump();
      await tester.pump(const Duration(milliseconds: 300));

      expect(find.byType(ScanFlowPage), findsOneWidget);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });
}
