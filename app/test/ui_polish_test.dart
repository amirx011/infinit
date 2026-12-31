import 'dart:io';
import 'dart:ui' show PointerDeviceKind, Tristate;

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/ui/theme.dart';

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

Future<void> _openDestination(WidgetTester tester, String label) async {
  for (final key in const ['nav-side', 'nav-rail', 'nav-bottom']) {
    final shell = find.byKey(ValueKey(key));
    if (shell.evaluate().isEmpty) continue;
    final text = find.descendant(of: shell, matching: find.text(label));
    if (text.evaluate().isEmpty) continue;
    if (key == 'nav-rail') {
      final ink = find.ancestor(
        of: text.first,
        matching: find.byWidgetPredicate((widget) => widget is InkResponse),
      );
      await tester.tap(ink.evaluate().isNotEmpty ? ink.first : text.first);
    } else {
      await tester.tap(text.first);
    }
    await tester.pumpAndSettle();
    return;
  }
  fail('destination "$label" in the shell nav');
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

TestGesture? _activeHover;

Future<TestGesture> _hover(WidgetTester tester, Finder target) async {
  // MouseTracker tracks one state per mouse device, so a second mouse pointer
  // cannot be added until the previous one is removed.
  final previous = _activeHover;
  _activeHover = null;
  if (previous != null) await previous.removePointer();
  final gesture = await tester.createGesture(kind: PointerDeviceKind.mouse);
  await gesture.addPointer(location: Offset.zero);
  _activeHover = gesture;
  addTearDown(() async {
    if (identical(_activeHover, gesture)) {
      _activeHover = null;
      await gesture.removePointer();
    }
  });
  await gesture.moveTo(tester.getCenter(target));
  await tester.pump();
  return gesture;
}

bool _hasClickCursor(WidgetTester tester, Finder target) {
  final regions = find.ancestor(of: target, matching: find.byType(MouseRegion));
  return tester
      .widgetList<MouseRegion>(regions)
      .any((region) => region.cursor == SystemMouseCursors.click);
}

FocusNode _focusNodeForInkWell(WidgetTester tester, Finder inkWell) {
  final regions = find.descendant(
    of: inkWell,
    matching: find.byType(MouseRegion),
  );
  expect(regions, findsWidgets);
  return Focus.of(tester.element(regions.first));
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  group('chrome decluttering', () {
    testWidgets('desktop has no header hamburger or duplicate settings gear', (
      tester,
    ) async {
      _size(tester, 1500, 1000);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final header = find.byKey(const ValueKey('app-header'));
      expect(
        find.descendant(of: header, matching: find.byIcon(Icons.menu_rounded)),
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
    });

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

          for (final tab in ['Home', 'Tools', 'Notebook', 'Library']) {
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
          InfinitApp(settings: settings, assistantStorage: ModelStorage(temp!)),
        );
        await tester.pump(const Duration(milliseconds: 300));

        final header = find.byKey(const ValueKey('app-header'));
        final toggle = find.byKey(const ValueKey('header-assistant-toggle'));
        expect(find.descendant(of: header, matching: toggle), findsOneWidget);
        expect(
          find.byKey(const ValueKey('assistant-panel-toggle')),
          findsNothing,
        );
        expect(
          find.byKey(const ValueKey('global-assistant-fab')),
          findsNothing,
        );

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
          final toggle = find.byKey(const ValueKey('header-assistant-toggle'));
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
      'desktop workbenches dock the graph beside the workspace',
      (tester) async {
        for (final entry in const [
          (width: 1920.0, height: 1080.0, minPlotWidth: 500.0),
          (width: 1280.0, height: 800.0, minPlotWidth: 380.0),
        ]) {
          _size(tester, entry.width, entry.height);
          final settings = await _settings();
          await settings.setStartPage(5);
          await tester.pumpWidget(InfinitApp(settings: settings));
          await tester.pump(const Duration(milliseconds: 300));

          expect(tester.takeException(), isNull, reason: '${entry.width}');
          expect(
            find.byKey(const ValueKey('workbench-wide-body')),
            findsOneWidget,
            reason: '${entry.width}',
          );
          expect(find.byKey(const ValueKey('home-scroll')), findsNothing);
          expect(
            find.byKey(const ValueKey('two-pane-divider')),
            findsOneWidget,
            reason: '${entry.width}',
          );
          expect(
            find.byKey(const ValueKey('two-pane-left-scroll')),
            findsOneWidget,
            reason: '${entry.width}',
          );
          expect(
            find.byKey(const ValueKey('two-pane-right-scroll')),
            findsOneWidget,
            reason: '${entry.width}',
          );
          final placeholder = find.byKey(
            const ValueKey('two-pane-plot-placeholder'),
          );
          expect(placeholder, findsOneWidget, reason: '${entry.width}');
          expect(
            tester.getSize(placeholder).width,
            greaterThan(entry.minPlotWidth),
            reason: '${entry.width}',
          );
          expect(
            tester.getSize(placeholder).height,
            greaterThan(entry.height - 150),
            reason: '${entry.width}',
          );

          await tester.pumpWidget(const SizedBox.shrink());
        }

        _size(tester, 1024, 768);
        final narrow = await _settings();
        await narrow.setStartPage(5);
        await tester.pumpWidget(InfinitApp(settings: narrow));
        await tester.pump(const Duration(milliseconds: 300));

        expect(tester.takeException(), isNull);
        expect(find.byKey(const ValueKey('workbench-wide-body')), findsNothing);
        expect(find.byKey(const ValueKey('home-scroll')), findsOneWidget);
        expect(find.byKey(const ValueKey('two-pane-divider')), findsNothing);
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

  group('home centerpiece and destination parity', () {
    testWidgets('home is the Solve centerpiece with inline input actions', (
      tester,
    ) async {
      debugDefaultTargetPlatformOverride = TargetPlatform.linux;
      addTearDown(() => debugDefaultTargetPlatformOverride = null);
      _size(tester, 1280, 1800);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
      expect(find.byKey(const ValueKey('solve-hero')), findsOneWidget);
      expect(find.byKey(const ValueKey('home-notebook')), findsNothing);
      expect(find.byKey(const ValueKey('notebook')), findsNothing);
      expect(find.byKey(const ValueKey('home-footer')), findsNothing);
      expect(find.byKey(const ValueKey('home-numerical')), findsNothing);
      expect(find.byKey(const ValueKey('home-visual3d')), findsNothing);
      expect(find.byKey(const ValueKey('solve-action-scan')), findsOneWidget);
      expect(
        find.byKey(const ValueKey('solve-action-handwrite')),
        findsOneWidget,
      );
      expect(find.byKey(const ValueKey('home-areas')), findsOneWidget);
      expect(find.byKey(const ValueKey('solve-2d-input')), findsOneWidget);
      expect(find.byType(TextField), findsNothing);

      // The notebook keeps its own overflow menu for scan and handwrite.
      await _openDestination(tester, 'Notebook');
      expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
      await tester.tap(find.byKey(const ValueKey('notebook-overflow')));
      await tester.pumpAndSettle();
      expect(find.text('Scan'), findsOneWidget);
      expect(find.text('Handwrite'), findsOneWidget);
    });

    testWidgets(
      'home solves in place and Open in Notebook carries the problem',
      (tester) async {
        _size(tester, 1200, 1800);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        await tester.tap(find.byKey(const ValueKey('solve-mode-text')));
        await tester.pumpAndSettle();
        await tester.enterText(find.byType(TextField).first, 'x^2 - 4 = 0');
        await tester.tap(find.byKey(const ValueKey('solve-submit')));
        await tester.pump();
        await _awaitFinder(tester, find.byKey(const ValueKey('home-result')));
        await tester.pumpAndSettle();
        expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
        expect(find.byKey(const ValueKey('home-result')), findsOneWidget);

        final open = find.byKey(const ValueKey('home-open-notebook'));
        await tester.ensureVisible(open);
        await tester.pumpAndSettle();
        await tester.tap(open);
        await tester.pump();
        await _awaitFinder(tester, find.text('Out [1]'));
        await tester.pumpAndSettle();

        expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
        expect(find.byKey(const ValueKey('home-footer')), findsNothing);
        expect(find.text('Out [1]'), findsOneWidget);
        final sources = tester
            .widgetList<TextField>(find.byType(TextField))
            .map((field) => field.controller?.text)
            .toList();
        expect(sources, contains('x^2 - 4 = 0'));
        expect(find.byType(Math), findsWidgets);
      },
    );

    testWidgets(
      'Tools branches match the seven areas and open 3D workbenches',
      (tester) async {
        _size(tester, 1280, 1800);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        await _openDestination(tester, 'Tools');
        expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);

        final l10n = const L10n(Locale('en'));
        const branches = [
          ('calculus', 'ui.area.calculus'),
          ('de', 'ui.area.de'),
          ('linalg', 'ui.area.linalg'),
          ('geometry', 'ui.area.geometry'),
          ('discrete', 'ui.area.discrete'),
          ('probability', 'ui.area.probability'),
          ('visual3d', 'ui.home.visual3d'),
        ];
        for (final (id, key) in branches) {
          final chip = find.byKey(ValueKey('tools-branch-$id'));
          expect(chip, findsOneWidget, reason: id);
          expect(
            find.descendant(of: chip, matching: find.text(l10n.t(key))),
            findsOneWidget,
            reason: key,
          );
        }

        final visual3d = find.byKey(const ValueKey('tools-branch-visual3d'));
        await tester.ensureVisible(visual3d);
        await tester.pumpAndSettle();
        await tester.tap(visual3d);
        await tester.pumpAndSettle();
        expect(find.text('Implicit 3D surfaces'), findsWidgets);
        expect(find.text('Space curve'), findsWidgets);
        expect(find.text('Parametric surface'), findsWidgets);
      },
    );
  });

  group('desktop interaction and surface polish', () {
    test('all eight palettes share one-pixel hairlines and tonal surfaces', () {
      expect(OdeBorder.hairline, 1);
      expect(OdeBorder.focusRing, greaterThan(OdeBorder.hairline));
      expect(OdeRadius.field, 16);
      final backgrounds = <Color>{};
      for (final palette in OdePalette.all) {
        final theme = buildOdeTheme(dark: palette.isDark, palette: palette);
        final colors = OdeColors.themed(palette: palette, dark: palette.isDark);
        backgrounds.add(colors.background);

        expect(
          theme.dividerTheme.thickness,
          OdeBorder.hairline,
          reason: palette.id,
        );
        final enabled =
            theme.inputDecorationTheme.enabledBorder! as OutlineInputBorder;
        expect(
          enabled.borderSide.width,
          OdeBorder.hairline,
          reason: palette.id,
        );
        final focused =
            theme.inputDecorationTheme.focusedBorder! as OutlineInputBorder;
        expect(
          focused.borderSide.width,
          OdeBorder.focusRing,
          reason: palette.id,
        );
        final dialog = theme.dialogTheme.shape! as RoundedRectangleBorder;
        expect(dialog.side.width, OdeBorder.hairline, reason: palette.id);

        final native = palette.nativeSurfaces!;
        expect(
          {
            native.background,
            native.surfaceLow,
            native.card,
            native.cardAlt,
            native.surfaceHighest,
          }.length,
          5,
          reason: '${palette.id} surface hierarchy',
        );
      }
      expect(backgrounds, hasLength(8));
    });

    testWidgets('sidebar rows and search highlight on hover, focus and Enter', (
      tester,
    ) async {
      _size(tester, 1500, 1000);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final side = find.byKey(const ValueKey('nav-side'));
      final rowInk = find
          .descendant(of: side, matching: find.widgetWithText(InkWell, 'Tools'))
          .first;
      expect(_hasClickCursor(tester, rowInk), isTrue);

      final context = tester.element(rowInk);
      final colors = Theme.of(context).extension<OdeColors>()!;
      final rowText = find.descendant(of: rowInk, matching: find.text('Tools'));
      expect(tester.widget<Text>(rowText).style?.color, colors.text);
      await _hover(tester, rowInk);
      expect(tester.widget<Text>(rowText).style?.color, colors.accent);

      final rowFocus = _focusNodeForInkWell(tester, rowInk);
      rowFocus.requestFocus();
      await tester.pump();
      expect(find.byKey(const ValueKey('ode-focus-ring')), findsOneWidget);

      await tester.sendKeyEvent(LogicalKeyboardKey.enter);
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);

      final search = find.byKey(const ValueKey('sidebar-search'));
      expect(_hasClickCursor(tester, search), isTrue);
      final searchIcon = find.descendant(
        of: search,
        matching: find.byIcon(Icons.search_rounded),
      );
      expect(tester.widget<Icon>(searchIcon).color, colors.muted);
      await _hover(tester, search);
      expect(tester.widget<Icon>(searchIcon).color, colors.accent);

      final searchFocus = _focusNodeForInkWell(tester, search);
      searchFocus.requestFocus();
      await tester.pump();
      expect(find.byKey(const ValueKey('ode-focus-ring')), findsOneWidget);
      await tester.sendKeyEvent(LogicalKeyboardKey.enter);
      await tester.pumpAndSettle();
      expect(
        find.byKey(const ValueKey('command-palette-item-0')),
        findsOneWidget,
      );
    });

    testWidgets(
      'Tools branch chips and tool cards expose pointer, focus and keyboard states',
      (tester) async {
        _size(tester, 1280, 1000);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        await _openDestination(tester, 'Tools');
        final context = tester.element(
          find.byKey(const ValueKey('tools-page')),
        );
        final colors = Theme.of(context).extension<OdeColors>()!;

        final branch = find.byKey(const ValueKey('tools-branch-de'));
        await tester.ensureVisible(branch);
        await tester.pumpAndSettle();
        expect(_hasClickCursor(tester, branch), isTrue);
        final branchTitle = find.descendant(
          of: branch,
          matching: find.text('Differential equations'),
        );
        expect(tester.widget<Text>(branchTitle).style?.color, colors.text);
        await _hover(tester, branch);
        expect(tester.widget<Text>(branchTitle).style?.color, colors.accent);

        final branchFocus = _focusNodeForInkWell(tester, branch);
        branchFocus.requestFocus();
        await tester.pump();
        expect(find.byKey(const ValueKey('ode-focus-ring')), findsOneWidget);
        await tester.sendKeyEvent(LogicalKeyboardKey.enter);
        await tester.pumpAndSettle();
        expect(find.byKey(const ValueKey('tools-body-de')), findsOneWidget);

        final search = find.byKey(const ValueKey('tools-search'));
        await tester.enterText(search, 'laplace');
        await tester.pumpAndSettle();
        final cardTitle = find.text('Laplace transform').last;
        final cardInk = find
            .ancestor(of: cardTitle, matching: find.byType(InkWell))
            .first;
        expect(_hasClickCursor(tester, cardInk), isTrue);
        expect(tester.widget<Text>(cardTitle).style?.color, colors.text);
        await _hover(tester, cardInk);
        expect(tester.widget<Text>(cardTitle).style?.color, colors.accent);
        final cardFocus = _focusNodeForInkWell(tester, cardInk);
        cardFocus.requestFocus();
        await tester.pump();
        expect(find.byKey(const ValueKey('ode-focus-ring')), findsOneWidget);
      },
    );

    testWidgets(
      'header buttons show hover/focus feedback and keyboard activation',
      (tester) async {
        _size(tester, 1500, 1000);
        debugDefaultTargetPlatformOverride = TargetPlatform.linux;
        addTearDown(() => debugDefaultTargetPlatformOverride = null);
        final temp = await tester.runAsync(
          () => Directory.systemTemp.createTemp('infinit-polish-'),
        );
        expect(temp, isNotNull);
        addTearDown(() {
          if (temp!.existsSync()) temp.deleteSync(recursive: true);
        });
        final settings = await _settings();
        await settings.setAssistantEnabled(true);
        await settings.setAssistantFloatingButton(true);
        await tester.pumpWidget(
          InfinitApp(settings: settings, assistantStorage: ModelStorage(temp!)),
        );
        await tester.pump(const Duration(milliseconds: 300));

        final context = tester.element(
          find.byKey(const ValueKey('app-header')),
        );
        final colors = Theme.of(context).extension<OdeColors>()!;

        final assistant = find.byKey(const ValueKey('header-assistant-toggle'));
        expect(_hasClickCursor(tester, assistant), isTrue);
        final assistantIcon = find.descendant(
          of: assistant,
          matching: find.byIcon(Icons.psychology_alt_rounded),
        );
        expect(tester.widget<Icon>(assistantIcon).color, colors.muted);
        await _hover(tester, assistant);
        expect(tester.widget<Icon>(assistantIcon).color, colors.accent);

        final assistantFocus = _focusNodeForInkWell(tester, assistant);
        assistantFocus.requestFocus();
        await tester.pump();
        expect(find.byKey(const ValueKey('ode-focus-ring')), findsOneWidget);
        await tester.sendKeyEvent(LogicalKeyboardKey.enter);
        await tester.pump(const Duration(milliseconds: 300));
        expect(
          find.byKey(const ValueKey('global-assistant-panel')),
          findsOneWidget,
        );

        final shortcutsGlyph = find.descendant(
          of: find.byKey(const ValueKey('app-header')),
          matching: find.byIcon(Icons.keyboard_alt_outlined),
        );
        expect(shortcutsGlyph, findsOneWidget);
        expect(_hasClickCursor(tester, shortcutsGlyph), isTrue);
        final roundButton = tester.widget<IconButton>(
          find.ancestor(of: shortcutsGlyph, matching: find.byType(IconButton)),
        );
        final focusedSide = roundButton.style!.side!.resolve({
          WidgetState.focused,
        })!;
        expect(focusedSide.color, colors.accent);
        expect(focusedSide.width, OdeBorder.focusRing);
      },
    );

    testWidgets(
      'command palette items show hover/focus states and arrow selection',
      (tester) async {
        _size(tester, 1500, 1000);
        final settings = await _settings();
        await tester.pumpWidget(InfinitApp(settings: settings));
        await tester.pump(const Duration(milliseconds: 300));

        await tester.tap(find.byKey(const ValueKey('sidebar-search')));
        await tester.pumpAndSettle();

        final item0 = find.byKey(const ValueKey('command-palette-item-0'));
        final item1 = find.byKey(const ValueKey('command-palette-item-1'));
        expect(item0, findsOneWidget);
        expect(item1, findsOneWidget);

        final item0Ink = find
            .descendant(of: item0, matching: find.byType(InkWell))
            .first;
        expect(_hasClickCursor(tester, item0Ink), isTrue);

        final paletteContext = tester.element(item0);
        final colors = Theme.of(paletteContext).extension<OdeColors>()!;
        final item1Text = find
            .descendant(of: item1, matching: find.byType(Text))
            .first;
        expect(tester.widget<Text>(item1Text).style?.color, colors.text);
        await _hover(tester, item1);
        expect(tester.widget<Text>(item1Text).style?.color, colors.accent);

        final item0Focus = _focusNodeForInkWell(tester, item0Ink);
        item0Focus.requestFocus();
        await tester.pump();
        expect(find.byKey(const ValueKey('ode-focus-ring')), findsOneWidget);

        final field = find.descendant(
          of: find.byType(Dialog),
          matching: find.byType(TextField),
        );
        await tester.tap(field);
        await tester.pump();
        await tester.sendKeyEvent(LogicalKeyboardKey.arrowDown);
        await tester.pump();
        await tester.sendKeyEvent(LogicalKeyboardKey.enter);
        await tester.pumpAndSettle();
        expect(find.byKey(const ValueKey('saved')), findsOneWidget);
      },
    );
  });
}
