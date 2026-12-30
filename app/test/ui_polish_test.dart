import 'dart:io';
import 'dart:ui' show Tristate;

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/editor/math_editor_controller.dart';
import 'package:infinit/src/shared/editor/math_editor_view.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';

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

Future<void> _awaitFinder(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 50; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('Timed out waiting for $done');
}

void _androidPhone(WidgetTester tester) {
  debugDefaultTargetPlatformOverride = TargetPlatform.android;
  addTearDown(() => debugDefaultTargetPlatformOverride = null);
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
      'assistant opens as an overlay between 1024 and 1279 dp without squeezing the shell',
      (tester) async {
        final temp = await tester.runAsync(
          () => Directory.systemTemp.createTemp('infinit-assistant-'),
        );
        expect(temp, isNotNull);
        addTearDown(() {
          if (temp!.existsSync()) temp.deleteSync(recursive: true);
        });

        for (final width in const [1024.0, 1180.0, 1279.0]) {
          _size(tester, width, 800);
          final settings = await _settings();
          await settings.setAssistantEnabled(true);
          await settings.setAssistantFloatingButton(true);
          await tester.pumpWidget(
            InfinitApp(
              key: ValueKey('assistant-overlay-$width'),
              settings: settings,
              assistantStorage: ModelStorage(temp!),
            ),
          );
          await tester.pump(const Duration(milliseconds: 300));

          expect(
            find.byKey(const ValueKey('global-assistant-fab')),
            findsNothing,
            reason: '$width',
          );
          final toggle = find.byKey(
            const ValueKey('header-assistant-toggle'),
          );
          expect(toggle, findsOneWidget, reason: '$width');

          final homeScroll = find.byKey(const ValueKey('home-scroll'));
          final before = tester.getSize(homeScroll).width;
          await tester.tap(toggle);
          await tester.pump(const Duration(milliseconds: 300));

          expect(
            find.byKey(const ValueKey('global-assistant-panel')),
            findsOneWidget,
            reason: '$width',
          );
          expect(
            find.byKey(const ValueKey('global-assistant-close')),
            findsOneWidget,
            reason: '$width',
          );
          expect(
            find.byKey(const ValueKey('assistant-panel-toggle')),
            findsNothing,
            reason: '$width',
          );
          expect(
            tester.getSize(homeScroll).width,
            closeTo(before, 0.5),
            reason: '$width',
          );
          expect(
            tester
                .getSize(find.byKey(const ValueKey('global-assistant-panel')))
                .width,
            lessThanOrEqualTo(480),
            reason: '$width',
          );

          await tester.tap(
            find.byKey(const ValueKey('global-assistant-close')),
          );
          await tester.pump(const Duration(milliseconds: 300));
          expect(
            find.byKey(const ValueKey('global-assistant-panel')),
            findsNothing,
            reason: '$width',
          );
          await tester.pumpWidget(const SizedBox.shrink());
        }
      },
    );

    testWidgets(
      'wide desktop workbenches own their pane scrolling while 1280 stays stacked',
      (tester) async {
        _size(tester, 1920, 1080);
        final settings = await _settings();
        await settings.setStartPage(5);
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        expect(tester.takeException(), isNull);
        expect(
          find.byKey(const ValueKey('workbench-wide-body')),
          findsOneWidget,
        );
        expect(find.byKey(const ValueKey('home-scroll')), findsNothing);
        expect(
          find.byKey(const ValueKey('two-pane-divider')),
          findsOneWidget,
        );
        expect(
          find.byKey(const ValueKey('two-pane-left-scroll')),
          findsOneWidget,
        );
        expect(
          find.byKey(const ValueKey('two-pane-right-scroll')),
          findsOneWidget,
        );
        final placeholder = find.byKey(
          const ValueKey('two-pane-plot-placeholder'),
        );
        expect(placeholder, findsOneWidget);
        expect(tester.getSize(placeholder).width, greaterThan(500));

        await tester.pumpWidget(const SizedBox.shrink());
        _size(tester, 1280, 800);
        final laptop = await _settings();
        await laptop.setStartPage(5);
        await tester.pumpWidget(InfinitApp(settings: laptop));
        await tester.pump(const Duration(milliseconds: 300));

        expect(tester.takeException(), isNull);
        expect(
          find.byKey(const ValueKey('workbench-wide-body')),
          findsNothing,
        );
        expect(find.byKey(const ValueKey('home-scroll')), findsOneWidget);
        expect(
          find.byKey(const ValueKey('two-pane-divider')),
          findsNothing,
        );
        expect(
          find.byKey(const ValueKey('two-pane-left-scroll')),
          findsNothing,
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

  group('solve home and mobile math keyboard', () {
    testWidgets(
      'compact home starts without the keyboard, focuses on tap and dismisses cleanly',
      (tester) async {
        _androidPhone(tester);
        _size(tester, 390, 844);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
        expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);

        await tester.tap(find.byKey(const ValueKey('solve-2d-input')));
        await tester.pump();
        expect(find.byKey(const ValueKey('math-keyboard')), findsOneWidget);

        await tester.tap(find.byKey(const ValueKey('math-keyboard-dismiss')));
        await tester.pump();
        expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);

        await tester.tap(find.byKey(const ValueKey('solve-2d-input')));
        await tester.pump();
        expect(find.byKey(const ValueKey('math-keyboard')), findsOneWidget);

        // A tap outside the editor + keyboard region collapses it again.
        await tester.tap(find.text('infinit'));
        await tester.pump();
        expect(find.byKey(const ValueKey('math-keyboard')), findsNothing);
      },
    );

    testWidgets('math templates leave the caret inside their parentheses', (
      tester,
    ) async {
      _androidPhone(tester);
      _size(tester, 390, 844);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      await tester.tap(find.byKey(const ValueKey('solve-2d-input')));
      await tester.pump();

      MathEditorController controller() => tester
          .widget<MathEditorView>(find.byType(MathEditorView))
          .controller;

      Future<void> tapTab(String name) async {
        final tab = find.byKey(ValueKey('math-keyboard-tab-$name'));
        await tester.ensureVisible(tab);
        await tester.pumpAndSettle();
        await tester.tap(tab);
        await tester.pump();
      }

      await tapTab('calc');
      await tester.tap(find.byKey(const ValueKey('math-key-sin')));
      await tester.pump();
      expect(controller().canonicalText, 'sin()');

      // The next key lands inside the parentheses rather than after them.
      await tapTab('ops');
      await tester.tap(find.byKey(const ValueKey('math-key-2')));
      await tester.pump();
      expect(controller().canonicalText, 'sin(2)');
      expect(find.byKey(const ValueKey('math-keyboard')), findsOneWidget);

      // The derivative template opens the expression slot before the comma.
      controller().clear();
      await tester.pump();
      await tapTab('calc');
      await tester.tap(find.byKey(const ValueKey('math-key-d/dx')));
      await tester.pump();
      expect(controller().canonicalText, 'diff(, x)');
      await tapTab('abc');
      await tester.tap(find.byKey(const ValueKey('math-key-x')));
      await tester.pump();
      expect(controller().canonicalText, 'diff(x, x)');

      // The root key inserts a root with the radicand slot already focused.
      controller().clear();
      await tester.pump();
      await tapTab('ops');
      await tester.tap(find.byKey(const ValueKey('math-key-√')));
      await tester.pump();
      await tester.tap(find.byKey(const ValueKey('math-key-2')));
      await tester.pump();
      expect(controller().canonicalText, 'sqrt(2)');
    });

    testWidgets(
      'Quick Solve shows the answer inline and Open in Notebook transfers it',
      (tester) async {
        _size(tester, 1200, 1800);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        expect(find.byKey(const ValueKey('solve-action-type')), findsNothing);
        expect(find.byKey(const ValueKey('solve-action-scan')), findsOneWidget);
        expect(
          find.byKey(const ValueKey('solve-action-handwrite')),
          findsOneWidget,
        );

        final heroField = find.descendant(
          of: find.byKey(const ValueKey('solve-hero')),
          matching: find.byType(TextField),
        );
        await tester.enterText(heroField, 'x^2 - 4 = 0');
        await tester.tap(find.byKey(const ValueKey('solve-submit')));
        await tester.pump();
        await _awaitFinder(
          tester,
          find.byKey(const ValueKey('home-result')),
        );
        await tester.pumpAndSettle();

        expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
        expect(find.byKey(const ValueKey('notebook')), findsNothing);
        expect(find.byKey(const ValueKey('home-result')), findsOneWidget);
        expect(find.text('Answer'), findsOneWidget);
        expect(find.text('Open in Notebook'), findsOneWidget);
        expect(find.byType(Math), findsWidgets);

        await tester.ensureVisible(
          find.byKey(const ValueKey('home-open-notebook')),
        );
        await tester.pumpAndSettle();
        await tester.tap(find.byKey(const ValueKey('home-open-notebook')));
        await tester.pump();
        await _awaitFinder(tester, find.text('Out [1]'));
        await tester.pumpAndSettle();

        expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
        expect(find.text('Out [1]'), findsOneWidget);
        final sources = tester
            .widgetList<TextField>(find.byType(TextField))
            .map((field) => field.controller?.text)
            .toList();
        expect(sources, contains('x^2 - 4 = 0'));
      },
    );

    testWidgets('home area cards match the seven Tools branches in order', (
      tester,
    ) async {
      _size(tester, 1280, 1800);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final l10n = const L10n(Locale('en'));
      const keys = [
        'ui.area.calculus',
        'ui.area.de',
        'ui.area.linalg',
        'ui.area.geometry',
        'ui.area.discrete',
        'ui.area.probability',
        'ui.home.visual3d',
      ];
      await tester.ensureVisible(
        find.byKey(const ValueKey('home-area-6')),
      );
      await tester.pumpAndSettle();

      for (var i = 0; i < keys.length; i++) {
        final card = find.byKey(ValueKey('home-area-$i'));
        expect(card, findsOneWidget, reason: keys[i]);
        expect(
          find.descendant(of: card, matching: find.text(l10n.t(keys[i]))),
          findsOneWidget,
          reason: keys[i],
        );
      }
      expect(
        find.descendant(
          of: find.byKey(const ValueKey('home-areas')),
          matching: find.text(l10n.t('ui.area.applications')),
        ),
        findsNothing,
      );

      await tester.tap(find.byKey(const ValueKey('home-area-6')));
      await tester.pumpAndSettle();
      expect(
        find.byKey(ValueKey('section-home-$kVisual3dHomePage')),
        findsOneWidget,
      );
      expect(find.text('Implicit 3D surfaces'), findsWidgets);
      expect(find.text('Space curve'), findsWidgets);
      expect(find.text('Parametric surface'), findsWidgets);
    });
  });
}
