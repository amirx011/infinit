import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/ui/system_icon.dart';
import 'package:infinit/src/shared/ui/theme.dart';

/// A valid 1x1 PNG so `Image.memory` has real bytes to decode in the tests.
final Uint8List _png = base64Decode(
  'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk'
  '+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==',
);

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('Linux asks the GTK icon theme for the open and close glyphs', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.linux;
    final calls = <MethodCall>[];
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(SystemIcon.channel, (call) async {
          calls.add(call);
          return _png;
        });
    addTearDown(
      () => TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
          .setMockMethodCallHandler(SystemIcon.channel, null),
    );
    try {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: true),
          home: const Scaffold(
            body: Row(
              children: [
                SystemIcon(
                  kind: SystemIconKind.menu,
                  fallback: Icons.menu_rounded,
                  color: Colors.white,
                ),
                SystemIcon(
                  kind: SystemIconKind.close,
                  fallback: Icons.close_rounded,
                  color: Colors.white,
                ),
              ],
            ),
          ),
        ),
      );
      await tester.pumpAndSettle();

      expect(calls, hasLength(2));
      expect(calls[0].method, 'icon');
      expect(
        (calls[0].arguments as Map)['names'],
        contains('open-menu-symbolic'),
      );
      expect(
        (calls[1].arguments as Map)['names'],
        contains('window-close-symbolic'),
      );
      expect(find.byType(Image), findsNWidgets(2));
      final image = tester.widget<Image>(find.byType(Image).first);
      expect(image.color, Colors.white);
      expect(image.colorBlendMode, BlendMode.srcIn);
      expect(find.byIcon(Icons.menu_rounded), findsNothing);
      expect(find.byIcon(Icons.close_rounded), findsNothing);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('Linux falls back to Material when the theme has no icon', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.linux;
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(SystemIcon.channel, (call) async => null);
    addTearDown(
      () => TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
          .setMockMethodCallHandler(SystemIcon.channel, null),
    );
    try {
      await tester.pumpWidget(
        const MaterialApp(
          home: Scaffold(
            body: Row(
              children: [
                SystemIcon(
                  kind: SystemIconKind.menu,
                  fallback: Icons.menu_rounded,
                  color: Colors.white,
                ),
                SystemIcon(
                  kind: SystemIconKind.close,
                  fallback: Icons.close_rounded,
                  color: Colors.white,
                ),
              ],
            ),
          ),
        ),
      );
      await tester.pumpAndSettle();

      expect(find.byIcon(Icons.menu_rounded), findsOneWidget);
      expect(find.byIcon(Icons.close_rounded), findsOneWidget);
      expect(find.byType(Image), findsNothing);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('Windows draws the system Segoe icon-font glyphs', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.windows;
    try {
      await tester.pumpWidget(
        const MaterialApp(
          home: Scaffold(
            body: Row(
              children: [
                SystemIcon(
                  kind: SystemIconKind.menu,
                  fallback: Icons.menu_rounded,
                  color: Colors.white,
                ),
                SystemIcon(
                  kind: SystemIconKind.close,
                  fallback: Icons.close_rounded,
                  color: Colors.white,
                ),
              ],
            ),
          ),
        ),
      );
      await tester.pumpAndSettle();

      final menu = find.text(String.fromCharCode(0xE700));
      final close = find.text(String.fromCharCode(0xE711));
      expect(menu, findsOneWidget);
      expect(close, findsOneWidget);
      final style = tester.widget<Text>(menu).style;
      expect(style?.fontFamily, 'Segoe Fluent Icons');
      expect(style?.fontFamilyFallback, contains('Segoe MDL2 Assets'));
      expect(find.byIcon(Icons.menu_rounded), findsNothing);
      expect(find.byIcon(Icons.close_rounded), findsNothing);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('mobile keeps the Material menu icon', (tester) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.android;
    try {
      await tester.pumpWidget(
        const MaterialApp(
          home: Scaffold(
            body: SystemIcon(
              kind: SystemIconKind.menu,
              fallback: Icons.menu_rounded,
              color: Colors.white,
            ),
          ),
        ),
      );
      await tester.pumpAndSettle();

      expect(find.byIcon(Icons.menu_rounded), findsOneWidget);
      expect(find.text(String.fromCharCode(0xE700)), findsNothing);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets(
    'the app bar blends into the page and uses system icons on Linux',
    (tester) async {
      debugDefaultTargetPlatformOverride = TargetPlatform.linux;
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
          .setMockMethodCallHandler(SystemIcon.channel, (call) async {
            if (call.method == 'icon') return _png;
            return null;
          });
      addTearDown(
        () => TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
            .setMockMethodCallHandler(SystemIcon.channel, null),
      );
      await tester.binding.setSurfaceSize(const Size(1200, 900));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      try {
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));
        await tester.pumpAndSettle();

        final header = find.byKey(const ValueKey('app-header'));
        expect(header, findsOneWidget);
        // Only the page-background gradient sits behind the bar; the old card
        // surface is gone, so the bar carries the app colour.
        expect(
          find.ancestor(of: header, matching: find.byType(DecoratedBox)),
          findsOneWidget,
        );
        final side = find.byKey(const ValueKey('nav-side'));
        expect(side, findsOneWidget);
        final expandedWidth = tester.getSize(side).width;
        final toggle = find.byTooltip('Show or hide the sidebar');
        expect(toggle, findsOneWidget);
        expect(
          find.descendant(of: toggle, matching: find.byType(Image)),
          findsOneWidget,
        );
        expect(find.byTooltip('Open menu'), findsNothing);
        expect(find.byTooltip('Close menu'), findsNothing);

        await tester.tap(toggle);
        await tester.pumpAndSettle();
        expect(tester.getSize(side).width, lessThan(expandedWidth));
      } finally {
        debugDefaultTargetPlatformOverride = null;
      }
    },
  );
}
