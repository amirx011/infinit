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

Future<void> _openDirectory(WidgetTester tester) async {
  await tester.tap(find.byTooltip('Open menu'));
  await tester.pumpAndSettle();
  await tester.tap(
    find.descendant(
      of: find.byType(Drawer),
      matching: find.text('All modules'),
    ),
  );
  await tester.pumpAndSettle();
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('phones have no bottom dock; the drawer carries the links', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(find.byType(NavigationBar), findsNothing);

    await tester.tap(find.byTooltip('Open menu'));
    await tester.pumpAndSettle();
    final drawer = find.byType(Drawer);
    expect(drawer, findsOneWidget);
    for (final label in ['Home', 'Notebook', 'All modules', 'Settings']) {
      expect(
        find.descendant(of: drawer, matching: find.text(label)),
        findsOneWidget,
      );
    }
  });

  testWidgets(
    'the drawer puts Notebook after Home and drops integral and series shortcuts',
    (tester) async {
      _phone(tester);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 400));

      await tester.tap(find.byTooltip('Open menu'));
      await tester.pumpAndSettle();
      final drawer = find.byType(Drawer);
      double top(String label) => tester
          .getTopLeft(
            find.descendant(of: drawer, matching: find.text(label)),
          )
          .dy;

      expect(top('Home'), lessThan(top('Notebook')));
      expect(top('Notebook'), lessThan(top('Search modules')));
      expect(
        find.descendant(
          of: drawer,
          matching: find.text('Integrals & series'),
        ),
        findsNothing,
      );
      expect(
        find.descendant(
          of: drawer,
          matching: find.text('Series & convergence'),
        ),
        findsNothing,
      );
      expect(
        find.descendant(
          of: drawer,
          matching: find.text('Differential equations'),
        ),
        findsOneWidget,
      );
      expect(
        find.descendant(of: drawer, matching: find.text('Calculus')),
        findsOneWidget,
      );
    },
  );

  testWidgets('a 320 dp phone keeps the drawer inside the screen', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(320, 568);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await tester.tap(find.byTooltip('Open menu'));
    await tester.pumpAndSettle();
    expect(tester.getSize(find.byType(Drawer)).width, lessThanOrEqualTo(320));
    expect(tester.takeException(), isNull);
  });

  testWidgets('the wide shell has no bottom bar', (tester) async {
    tester.view.physicalSize = const Size(1500, 1000);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    expect(find.byType(NavigationBar), findsNothing);
    // No permanent rail at any width; the hamburger opens the drawer.
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(find.byTooltip('Open menu'), findsOneWidget);
  });

  testWidgets('the module directory searches and opens a module', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openDirectory(tester);

    expect(find.text('Search modules'), findsOneWidget);
    await tester.enterText(find.byType(TextField).last, 'Taylor');
    await tester.pumpAndSettle();

    expect(find.text('Taylor & Maclaurin'), findsOneWidget);
    await tester.tap(find.text('Taylor & Maclaurin'));
    await tester.pumpAndSettle();
    expect(find.widgetWithText(AppBar, 'Modules'), findsNothing);
    expect(find.text('Taylor & Maclaurin'), findsWidgets);
  });

  testWidgets('the home screen opens the same directory', (tester) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openDirectory(tester);

    await tester.enterText(find.byType(TextField).last, 'Wronskian');
    await tester.pumpAndSettle();
    expect(find.text('Wronskian'), findsNWidgets(2));
    await tester.tap(find.text('Wronskian').last);
    await tester.pumpAndSettle();
    expect(find.widgetWithText(AppBar, 'Modules'), findsNothing);
    expect(find.text('Wronskian & linear independence'), findsOneWidget);
  });

  test('the directory covers the navigation tree exactly once', () async {
    final l10n = const L10n(Locale('en'));
    final nav = navReachableIndices(l10n).where((i) => i != 22).toList();
    final directory = moduleDirectoryIndices(l10n);
    expect(directory.toSet(), nav.toSet());
    expect(directory.length, directory.toSet().length);
  });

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

  testWidgets('the current module and its input survive a resize', (
    tester,
  ) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openDirectory(tester);
    await tester.enterText(find.byType(TextField).last, 'Taylor');
    await tester.pumpAndSettle();
    await tester.tap(find.text('Taylor & Maclaurin'));
    await tester.pumpAndSettle();

    final input = find.byType(TextField).first;
    await tester.enterText(input, 'exp(x)');
    await tester.pump();

    tester.view.physicalSize = const Size(1500, 1000);
    await tester.pumpAndSettle();

    expect(find.byType(NavigationBar), findsNothing);
    expect(find.text('Taylor & Maclaurin'), findsWidgets);
    // The preview may echo the same text; the field is what must survive.
    expect(find.widgetWithText(TextField, 'exp(x)'), findsOneWidget);
  });

  testWidgets('a search with no match shows the empty state', (tester) async {
    _phone(tester);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 400));

    await _openDirectory(tester);
    await tester.enterText(find.byType(TextField).last, 'zzzz-nothing');
    await tester.pumpAndSettle();
    expect(find.text('No module matches that search.'), findsOneWidget);
  });
}
