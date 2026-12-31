import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

void _phone(WidgetTester tester) {
  tester.view.physicalSize = const Size(500, 900);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void _size(WidgetTester tester, double width, [double height = 1000]) {
  tester.view.physicalSize = Size(width, height);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Finder _navBottomLabel(String label) => find.descendant(
  of: find.byKey(const ValueKey('nav-bottom')),
  matching: find.text(label),
);

Future<void> _openBottomDestination(WidgetTester tester, String label) async {
  await tester.tap(_navBottomLabel(label));
  await tester.pumpAndSettle();
}

bool _sidebarRowSelected(WidgetTester tester, String label) {
  final side = find.byKey(const ValueKey('nav-side'));
  final text = find.descendant(of: side, matching: find.text(label));
  final semantics = find.ancestor(of: text, matching: find.byType(Semantics));
  for (final element in semantics.evaluate()) {
    final widget = element.widget as Semantics;
    if (widget.properties.button == true) {
      return widget.properties.selected == true;
    }
  }
  fail('No sidebar row semantics found for "$label"');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets(
    'compact phones use bottom navigation in Home/Tools/Notebook/Library order',
    (tester) async {
      _phone(tester);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 400));

      expect(find.byKey(const ValueKey('nav-bottom')), findsOneWidget);
      expect(find.byType(NavigationBar), findsOneWidget);
      expect(find.byType(Drawer), findsNothing);
      expect(find.byTooltip('Open menu'), findsNothing);
      expect(find.byTooltip('Show or hide the sidebar'), findsNothing);

      final labels = ['Home', 'Tools', 'Notebook', 'Library'];
      for (final label in labels) {
        expect(_navBottomLabel(label), findsOneWidget, reason: label);
      }
      final xs = [
        for (final label in labels)
          tester.getTopLeft(_navBottomLabel(label)).dx,
      ];
      for (var i = 1; i < xs.length; i++) {
        expect(xs[i], greaterThan(xs[i - 1]));
      }
    },
  );

  testWidgets('a 320 dp phone fits the shell and Tools without overflow', (
    tester,
  ) async {
    _size(tester, 320, 568);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));
    expect(tester.takeException(), isNull);
    expect(find.byKey(const ValueKey('nav-bottom')), findsOneWidget);

    await _openBottomDestination(tester, 'Tools');
    expect(tester.takeException(), isNull);
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);

    await tester.enterText(
      find.byKey(const ValueKey('tools-search')),
      'Taylor',
    );
    await tester.pumpAndSettle();
    expect(tester.takeException(), isNull);
  });

  testWidgets('medium widths use a navigation rail and no header menu', (
    tester,
  ) async {
    _size(tester, 800);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(find.byKey(const ValueKey('nav-rail')), findsOneWidget);
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(find.byKey(const ValueKey('nav-bottom')), findsNothing);
    expect(find.byType(Drawer), findsNothing);
    expect(find.byTooltip('Show or hide the sidebar'), findsNothing);
  });

  testWidgets('wide shells use the collapsible sidebar and no bottom bar', (
    tester,
  ) async {
    _size(tester, 1500);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(find.byType(NavigationBar), findsNothing);
    expect(find.byType(Drawer), findsNothing);
    expect(find.byKey(const ValueKey('nav-bottom')), findsNothing);
    expect(find.byKey(const ValueKey('nav-side')), findsOneWidget);
    expect(find.byTooltip('Show or hide the sidebar'), findsOneWidget);

    final side = find.byKey(const ValueKey('nav-side'));
    for (final label in ['Home', 'Tools', 'Notebook', 'Library', 'Settings']) {
      expect(
        find.descendant(of: side, matching: find.text(label)),
        findsOneWidget,
        reason: label,
      );
    }
  });

  testWidgets('the Tools hub searches and opens a module', (tester) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openBottomDestination(tester, 'Tools');
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
    expect(find.byKey(const ValueKey('tools-search')), findsOneWidget);

    await tester.enterText(
      find.byKey(const ValueKey('tools-search')),
      'Taylor',
    );
    await tester.pumpAndSettle();

    expect(find.text('Taylor & Maclaurin'), findsOneWidget);
    await tester.tap(find.text('Taylor & Maclaurin'));
    await tester.pumpAndSettle();
    expect(find.widgetWithText(AppBar, 'Modules'), findsNothing);
    expect(find.text('Taylor & Maclaurin'), findsWidgets);
  });

  testWidgets('the Tools hub also finds Wronskian and shows an empty state', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openBottomDestination(tester, 'Tools');
    final search = find.byKey(const ValueKey('tools-search'));

    await tester.enterText(search, 'wrons');
    await tester.pumpAndSettle();
    expect(find.text('Wronskian'), findsOneWidget);
    await tester.tap(find.text('Wronskian'));
    await tester.pumpAndSettle();
    expect(find.text('Wronskian & linear independence'), findsWidgets);

    await _openBottomDestination(tester, 'Tools');
    await tester.enterText(
      find.byKey(const ValueKey('tools-search')),
      'zzzz-nothing',
    );
    await tester.pumpAndSettle();
    expect(find.text('No tool matches that search.'), findsOneWidget);
  });

  test('the Tools branches cover the navigation tree exactly once', () async {
    final l10n = const L10n(Locale('en'));
    final nav = navReachableIndices(l10n).where((i) => i != 22).toList();
    final directory = moduleDirectoryIndices(l10n);
    expect(directory.toSet(), nav.toSet());
    expect(directory.length, directory.toSet().length);
  });

  test('the Tools hub has seven branches with 3D separated from Geometry', () {
    const l10n = L10n(Locale('en'));
    expect(
      [
        'ui.area.calculus',
        'ui.area.de',
        'ui.area.linalg',
        'ui.area.geometry',
        'ui.area.discrete',
        'ui.area.probability',
        'ui.home.visual3d',
      ].map(l10n.t).toList(),
      [
        'Calculus',
        'Differential equations',
        'Linear algebra',
        'Geometry',
        'Discrete mathematics',
        'Probability & statistics',
        '3D visualisation',
      ],
    );
  });

  testWidgets(
    'all seven Tools branches are shown and 3D holds its workbenches',
    (tester) async {
      _size(tester, 1200);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 400));

      final side = find.byKey(const ValueKey('nav-side'));
      await tester.tap(find.descendant(of: side, matching: find.text('Tools')));
      await tester.pumpAndSettle();

      for (final id in [
        'calculus',
        'de',
        'linalg',
        'geometry',
        'discrete',
        'probability',
        'visual3d',
      ]) {
        expect(
          find.byKey(ValueKey('tools-branch-$id')),
          findsOneWidget,
          reason: id,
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

  test('the navigation tree reaches every linear algebra workbench', () async {
    final l10n = const L10n(Locale('en'));
    final nav = navReachableIndices(l10n).toSet();
    for (var page = 275; page <= 302; ++page) {
      expect(nav, contains(page), reason: 'page $page is not reachable');
    }
  });

  testWidgets('the command palette finds the advanced linear algebra topics', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await tester.tap(find.byIcon(Icons.search_rounded).first);
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField).last, 'complex hermitian');
    await tester.pumpAndSettle();
    expect(find.text('Complex Hermitian & unitary'), findsOneWidget);

    await tester.tap(find.text('Complex Hermitian & unitary'));
    await tester.pumpAndSettle();
    expect(find.text('Complex Hermitian & unitary'), findsWidgets);
  });

  testWidgets('Settings keeps its selection and opens About inside it', (
    tester,
  ) async {
    _size(tester, 1280);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(_sidebarRowSelected(tester, 'Home'), isTrue);
    expect(_sidebarRowSelected(tester, 'Settings'), isFalse);

    final side = find.byKey(const ValueKey('nav-side'));
    await tester.tap(
      find.descendant(of: side, matching: find.text('Settings')),
    );
    await tester.pumpAndSettle();
    expect(find.text('Appearance & Language'), findsWidgets);
    for (final label in ['Home', 'Tools', 'Notebook', 'Library']) {
      expect(
        _sidebarRowSelected(tester, label),
        isFalse,
        reason: '$label must not look selected on Settings',
      );
    }
    expect(_sidebarRowSelected(tester, 'Settings'), isTrue);

    final about = find.byKey(const ValueKey('settings-about'));
    await tester.ensureVisible(about);
    await tester.pumpAndSettle();
    await tester.tap(about);
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('about')), findsOneWidget);

    await tester.pageBack();
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('settings')), findsOneWidget);
    expect(_sidebarRowSelected(tester, 'Settings'), isTrue);
  });

  testWidgets('Tools subgroups are collapsible accordions with first open', (
    tester,
  ) async {
    _size(tester, 1200, 1400);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final side = find.byKey(const ValueKey('nav-side'));
    await tester.tap(find.descendant(of: side, matching: find.text('Tools')));
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('tools-group-0')), findsOneWidget);
    expect(find.byKey(const ValueKey('tools-group-1')), findsOneWidget);
    expect(find.text('Limit'), findsOneWidget);
    expect(find.text('Derivative'), findsNothing);

    await tester.ensureVisible(find.byKey(const ValueKey('tools-group-1')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('tools-group-1')));
    await tester.pumpAndSettle();
    expect(find.text('Derivative'), findsOneWidget);
    expect(find.text('Limit'), findsOneWidget);

    await tester.ensureVisible(find.byKey(const ValueKey('tools-group-0')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('tools-group-0')));
    await tester.pumpAndSettle();
    expect(find.text('Limit'), findsNothing);
    expect(find.text('Derivative'), findsOneWidget);
  });

  testWidgets('Tools search surfaces matches from collapsed subgroups', (
    tester,
  ) async {
    _size(tester, 1200, 1200);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final side = find.byKey(const ValueKey('nav-side'));
    await tester.tap(find.descendant(of: side, matching: find.text('Tools')));
    await tester.pumpAndSettle();
    expect(find.text('Taylor & Maclaurin'), findsNothing);

    await tester.enterText(
      find.byKey(const ValueKey('tools-search')),
      'Taylor',
    );
    await tester.pumpAndSettle();
    expect(find.text('Taylor & Maclaurin'), findsOneWidget);
  });

  testWidgets('Tools preserves the selected branch across a tool and Back', (
    tester,
  ) async {
    _size(tester, 1200, 1400);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final side = find.byKey(const ValueKey('nav-side'));
    await tester.tap(find.descendant(of: side, matching: find.text('Tools')));
    await tester.pumpAndSettle();
    await tester.ensureVisible(
      find.byKey(const ValueKey('tools-branch-geometry')),
    );
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('tools-branch-geometry')));
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('tools-body-geometry')), findsOneWidget);

    final conic = find.text('Conic properties');
    await tester.ensureVisible(conic);
    await tester.pumpAndSettle();
    await tester.tap(conic);
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('tools-page')), findsNothing);
    expect(find.text('Conic properties'), findsWidgets);

    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
    expect(find.byKey(const ValueKey('tools-body-geometry')), findsOneWidget);
    expect(find.byKey(const ValueKey('tools-body-calculus')), findsNothing);
  });

  testWidgets('Conic properties and Riemannian metrics live in Geometry', (
    tester,
  ) async {
    _size(tester, 1200, 1600);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final side = find.byKey(const ValueKey('nav-side'));
    await tester.tap(find.descendant(of: side, matching: find.text('Tools')));
    await tester.pumpAndSettle();

    await tester.ensureVisible(
      find.byKey(const ValueKey('tools-branch-geometry')),
    );
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('tools-branch-geometry')));
    await tester.pumpAndSettle();
    expect(find.text('Conic properties'), findsOneWidget);
    expect(find.text('Riemannian metrics'), findsOneWidget);

    await tester.ensureVisible(
      find.byKey(const ValueKey('tools-branch-probability')),
    );
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('tools-branch-probability')));
    await tester.pumpAndSettle();
    expect(find.text('Conic properties'), findsNothing);
    expect(find.text('Riemannian metrics'), findsNothing);
  });

  testWidgets('rail clears selection on Settings', (tester) async {
    _size(tester, 800);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(
      tester.widget<NavigationRail>(find.byType(NavigationRail)).selectedIndex,
      0,
    );
    await tester.tap(find.byTooltip('Settings (Ctrl+,)'));
    await tester.pumpAndSettle();
    expect(find.text('Appearance & Language'), findsWidgets);
    expect(
      tester.widget<NavigationRail>(find.byType(NavigationRail)).selectedIndex,
      isNull,
    );
  });

  testWidgets('sidebar owns search without a duplicate header affordance', (
    tester,
  ) async {
    _size(tester, 1280);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final header = find.byKey(const ValueKey('app-header'));
    final side = find.byKey(const ValueKey('nav-side'));
    expect(
      find.descendant(of: header, matching: find.byIcon(Icons.search_rounded)),
      findsNothing,
    );
    expect(
      find.descendant(of: header, matching: find.text('Search tools…')),
      findsNothing,
    );
    expect(
      find.descendant(of: side, matching: find.byIcon(Icons.search_rounded)),
      findsOneWidget,
    );
    expect(
      find.descendant(of: side, matching: find.text('Search tools…')),
      findsOneWidget,
    );
  });

  testWidgets('header search remains available without a sidebar', (
    tester,
  ) async {
    _size(tester, 1000);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    final header = find.byKey(const ValueKey('app-header'));
    expect(
      find.descendant(of: header, matching: find.text('Search tools…')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: header, matching: find.byIcon(Icons.search_rounded)),
      findsOneWidget,
    );
  });

  testWidgets('sidebar toggle uses the panel icon in both states', (
    tester,
  ) async {
    _size(tester, 1280);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    final side = find.byKey(const ValueKey('nav-side'));
    expect(
      find.descendant(
        of: side,
        matching: find.byIcon(Icons.view_sidebar_outlined),
      ),
      findsOneWidget,
    );
    expect(
      find.descendant(of: side, matching: find.byIcon(Icons.menu_rounded)),
      findsNothing,
    );
    expect(
      find.descendant(of: side, matching: find.byIcon(Icons.menu_open_rounded)),
      findsNothing,
    );

    await tester.tap(find.byTooltip('Show or hide the sidebar'));
    await tester.pumpAndSettle();
    expect(
      find.descendant(
        of: side,
        matching: find.byIcon(Icons.view_sidebar_outlined),
      ),
      findsOneWidget,
    );
    expect(
      find.descendant(of: side, matching: find.byIcon(Icons.menu_rounded)),
      findsNothing,
    );
    expect(
      find.descendant(of: side, matching: find.byIcon(Icons.menu_open_rounded)),
      findsNothing,
    );

    // Expanding animates through the narrow widths; the expanded search row
    // must not overflow while it is still growing.
    await tester.tap(find.byTooltip('Show or hide the sidebar'));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 16));
    expect(tester.takeException(), isNull);
    expect(find.byKey(const ValueKey('sidebar-search')), findsNothing);
    for (var i = 0; i < 10; i++) {
      await tester.pump(const Duration(milliseconds: 16));
      expect(tester.takeException(), isNull);
    }
    await tester.pumpAndSettle();
    expect(tester.takeException(), isNull);
    expect(find.byKey(const ValueKey('sidebar-search')), findsOneWidget);
    expect(
      find.descendant(
        of: side,
        matching: find.byIcon(Icons.view_sidebar_outlined),
      ),
      findsOneWidget,
    );
  });

  testWidgets('the current module and its input survive a resize', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openBottomDestination(tester, 'Tools');
    await tester.enterText(
      find.byKey(const ValueKey('tools-search')),
      'Taylor',
    );
    await tester.pumpAndSettle();
    await tester.tap(find.text('Taylor & Maclaurin'));
    await tester.pumpAndSettle();

    final input = find.byType(TextField).first;
    await tester.enterText(input, 'exp(x)');
    await tester.pump();

    tester.view.physicalSize = const Size(1500, 1000);
    await tester.pumpAndSettle();

    expect(find.byType(NavigationBar), findsNothing);
    expect(find.byKey(const ValueKey('nav-side')), findsOneWidget);
    expect(find.text('Taylor & Maclaurin'), findsWidgets);
    // The preview may echo the same text; the field is what must survive.
    expect(find.widgetWithText(TextField, 'exp(x)'), findsOneWidget);
  });
}
