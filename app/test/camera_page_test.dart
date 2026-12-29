// Camera screen states (section 12B.4 and section 12B.13). The preview itself is a native
// texture, so the tests drive the platform channel: permission refused, camera
// unavailable, and a working preview. Nothing here opens a real camera.
import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/scanner/camera/camera_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  const channel = MethodChannel('ir.infinit/camera');
  final messenger =
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  tearDown(() {
    messenger.setMockMethodCallHandler(channel, null);
  });

  Future<void> pumpCamera(WidgetTester tester, L10n l10n) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        // The test host is Linux, so pin the Camera2 channel path every time.
        home: CameraScanPage(l10n: l10n, useDesktopFeed: false),
      ),
    );
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 50));
  }

  testWidgets('permission denied explains itself and offers a retry', (
    tester,
  ) async {
    messenger.setMockMethodCallHandler(channel, (call) async {
      if (call.method == 'previewStart') {
        throw PlatformException(code: 'permission');
      }
      return null;
    });

    final l10n = const L10n(Locale('en'));
    await pumpCamera(tester, l10n);

    expect(find.text(l10n.t('scan.camera.permission')), findsOneWidget);
    // Never a dead end: retry re-asks for the permission.
    expect(find.text(l10n.t('scan.camera.retry')), findsOneWidget);
  });

  testWidgets('an unavailable camera says so instead of showing a blank box', (
    tester,
  ) async {
    messenger.setMockMethodCallHandler(channel, (call) async {
      if (call.method == 'previewStart') return null;
      return null;
    });

    final l10n = const L10n(Locale('en'));
    await pumpCamera(tester, l10n);
    expect(find.text(l10n.t('scan.camera.unavailable')), findsOneWidget);
  });

  testWidgets('a working preview shows the shutter and the framing hint', (
    tester,
  ) async {
    messenger.setMockMethodCallHandler(channel, (call) async {
      switch (call.method) {
        case 'previewStart':
          return <String, dynamic>{
            'textureId': 7,
            'rotation': 0,
            'width': 1080,
            'height': 1920,
            'zoom': 1.0,
            'maxZoom': 4.0,
          };
        default:
          return null;
      }
    });

    final l10n = const L10n(Locale('en'));
    await pumpCamera(tester, l10n);

    expect(find.text(l10n.t('scan.camera.hint')), findsOneWidget);
    expect(find.byTooltip(l10n.t('scan.camera.capture')), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('the camera screen is localized in Persian', (tester) async {
    messenger.setMockMethodCallHandler(channel, (call) async {
      if (call.method == 'previewStart') return null;
      return null;
    });

    final l10n = const L10n(Locale('fa'));
    await pumpCamera(tester, l10n);
    expect(find.text(l10n.t('scan.camera.title')), findsOneWidget);
  });
  testWidgets('a camera open that finishes after pause is stopped', (
    tester,
  ) async {
    final firstOpen = Completer<Map<String, dynamic>?>();
    var starts = 0;
    var stops = 0;
    messenger.setMockMethodCallHandler(channel, (call) async {
      switch (call.method) {
        case 'previewStart':
          starts++;
          if (starts == 1) return firstOpen.future;
          return <String, dynamic>{
            'textureId': 9,
            'rotation': 0,
            'width': 1080,
            'height': 1920,
            'zoom': 1.0,
            'maxZoom': 4.0,
          };
        case 'previewStop':
          stops++;
          return null;
      }
      return null;
    });

    final l10n = const L10n(Locale('en'));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: CameraScanPage(l10n: l10n, useDesktopFeed: false),
      ),
    );
    await tester.pump();
    expect(starts, 1);

    tester.binding.handleAppLifecycleStateChanged(AppLifecycleState.paused);
    await tester.pump();
    expect(stops, 1);

    // The native open that was in flight completes while paused; its preview
    // must be stopped instead of painted behind the backgrounded app.
    firstOpen.complete(<String, dynamic>{
      'textureId': 1,
      'rotation': 0,
      'width': 1080,
      'height': 1920,
      'zoom': 1.0,
      'maxZoom': 4.0,
    });
    await tester.pump();
    await tester.pump();
    expect(stops, 2);
    expect(find.byType(Texture), findsNothing);

    tester.binding.handleAppLifecycleStateChanged(AppLifecycleState.resumed);
    await tester.pump();
    await tester.pump();
    expect(starts, 2);
    final texture = tester.widget<Texture>(find.byType(Texture));
    expect(texture.textureId, 9);
    expect(stops, 2);
  });

  testWidgets('a failed capture read still deletes the temp file', (
    tester,
  ) async {
    late Directory dir;
    late File file;
    await tester.runAsync(() async {
      dir = await Directory.systemTemp.createTemp('infinit-camera-');
      file = File('${dir.path}/capture.png');
      await file.writeAsBytes([1, 2, 3]);
      final chmod = await Process.run('chmod', ['000', file.path]);
      expect(chmod.exitCode, 0);
    });
    addTearDown(() async {
      if (await dir.exists()) await dir.delete(recursive: true);
    });

    messenger.setMockMethodCallHandler(channel, (call) async {
      switch (call.method) {
        case 'previewStart':
          return <String, dynamic>{
            'textureId': 7,
            'rotation': 0,
            'width': 1080,
            'height': 1920,
            'zoom': 1.0,
            'maxZoom': 4.0,
          };
        case 'previewCapture':
          return file.path;
      }
      return null;
    });

    final l10n = const L10n(Locale('en'));
    await pumpCamera(tester, l10n);
    await tester.tap(find.byTooltip(l10n.t('scan.camera.capture')));
    await tester.pump();
    await tester.runAsync(() async {
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 20));
        await tester.pump();
      }
    });
    await tester.pump();

    expect(find.text(l10n.t('scan.camera.unavailable')), findsOneWidget);
    expect(file.existsSync(), isFalse);
    expect(tester.takeException(), isNull);
  });
}
