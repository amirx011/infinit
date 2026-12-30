import 'dart:io';
import 'dart:ui' show Tristate;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

void _size(WidgetTester tester, double width, double height) {
  tester.view.physicalSize = Size(width, height);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Future<void> _openBottom(WidgetTester tester, String label) async {
  final bar = find.byKey(const ValueKey('nav-bottom'));
  await tester.tap(find.descendant(of: bar, matching: find.text(label)));
  await tester.pumpAndSettle();
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  group('chrome decluttering', () {
    testWidgets(
      'desktop has no header hamburger or duplicate settings gear',
      (tester) async {
        _size(tester, 1500, 1000);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        final header = find.byKey(const ValueKey('app-header'));
        expect(
          find.descendant(
            of: header,
            matching: find.byIcon(Icons.menu_rounded),
          ),
          findsNothing,
        );
        expect(
          find.descendant(
            of: header,
            matching: find.byIcon(Icons.settings_rounded),
          ),
          findsNothing,
        );
        final side = find.byKey(const ValueKey('nav-side'));
        expect(
          find.descendant(of: side, matching: find.text('Settings')),
          findsOneWidget,
        );
        expect(find.byTooltip('Show or hide the sidebar'), findsOneWidget);
      },
    );

    testWidgets(
      'mobile settings stays reachable at 320, 360 and 390 dp on all tabs',
      (tester) async {
        for (final width in [320.0, 360.0, 390.0]) {
          _size(tester, width, 800);
          final settings = await _settings();
          await tester.pumpWidget(
            InfinitApp(key: ValueKey('w-$width'), settings: settings),
          );
          await tester.pump(const Duration(milliseconds: 300));

          for (final tab in ['Solve', 'Tools', 'Notebook', 'Library']) {
            await _openBottom(tester, tab);
            final header = find.byKey(const ValueKey('app-header'));
            expect(
              find.descendant(
                of: header,
                matching: find.byIcon(Icons.settings_rounded),
              ),
              findsOneWidget,
              reason: 'settings missing on $tab at $width dp',
            );
            expect(tester.takeException(), isNull);
          }
        }
      },
    );

    testWidgets(
      'desktop assistant toggle lives in the header instead of a FAB',
      (tester) async {
        _size(tester, 1500, 1000);
        final temp = await tester.runAsync(
          () => Directory.systemTemp.createTemp('infinit-assistant-'),
        );
        expect(temp, isNotNull);
        addTearDown(() {
          if (temp!.existsSync()) temp.deleteSync(recursive: true);
        });
        final settings = await _settings();
        await settings.setAssistantEnabled(true);
        await settings.setAssistantFloatingButton(true);
        await tester.pumpWidget(
          InfinitApp(
            settings: settings,
            assistantStorage: ModelStorage(temp!),
          ),
        );
        await tester.pump(const Duration(milliseconds: 300));

        final header = find.byKey(const ValueKey('app-header'));
        final toggle = find.byKey(const ValueKey('header-assistant-toggle'));
        expect(
          find.descendant(of: header, matching: toggle),
          findsOneWidget,
        );
        expect(
          find.byKey(const ValueKey('assistant-panel-toggle')),
          findsNothing,
        );
        expect(find.byKey(const ValueKey('global-assistant-fab')), findsNothing);

        await tester.tap(toggle);
        await tester.pump(const Duration(milliseconds: 300));
        expect(
          find.byKey(const ValueKey('global-assistant-panel')),
          findsOneWidget,
        );
        // The active state is communicated semantically as well.
        expect(
          tester.getSemantics(toggle).flagsCollection.isToggled,
          Tristate.isTrue,
        );
      },
    );

    testWidgets(
      'compact pages suppress the duplicate large PageTitle under the header',
      (tester) async {
        _size(tester, 390, 800);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        await tester.tap(
          find.descendant(
            of: find.byKey(const ValueKey('app-header')),
            matching: find.byIcon(Icons.settings_rounded),
          ),
        );
        await tester.pumpAndSettle();

        expect(find.text('Settings'), findsOneWidget);
      },
    );
  });
}
