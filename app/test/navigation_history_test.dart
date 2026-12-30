import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/features/saved/pages/saved_page.dart';

Future<void> _pumpApp(WidgetTester tester) async {
  tester.view.physicalSize = const Size(1200, 2400);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);

  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await tester.pumpWidget(InfinitApp(settings: settings));
  await tester.pump(const Duration(milliseconds: 300));
}

/// Opens a page through the command palette, the path a reader uses for a
/// leaf module when the drawer only carries the top-level areas.
Future<void> _openViaSearch(WidgetTester tester, String label) async {
  if (find.byType(Drawer).evaluate().isNotEmpty) {
    await tester.sendKeyEvent(LogicalKeyboardKey.escape);
    await tester.pumpAndSettle();
  }
  if (find.byType(Dialog).evaluate().isNotEmpty) {
    await tester.sendKeyEvent(LogicalKeyboardKey.escape);
    await tester.pumpAndSettle();
  }
  await tester.tap(find.byIcon(Icons.search_rounded).first);
  await tester.pumpAndSettle();
  final field = find.descendant(
    of: find.byType(Dialog),
    matching: find.byType(TextField),
  );
  await tester.enterText(field, label);
  await tester.pumpAndSettle();

  final result = find.descendant(
    of: find.byType(Dialog),
    matching: find.text(label),
  );
  Finder? tile;
  for (final element in result.evaluate()) {
    final ancestor = find.ancestor(
      of: find.byWidget(element.widget),
      matching: find.byType(InkWell),
    );
    if (ancestor.evaluate().isNotEmpty) {
      tile = ancestor;
      break;
    }
  }
  expect(tile, isNotNull, reason: 'no palette result for "$label"');
  await tester.tap(tile!.first);
  await tester.pumpAndSettle();
}

/// Opens the Tools hub, a stable middle-level destination on desktop.
Future<void> _openTools(WidgetTester tester) async {
  await _openSideDestination(tester, 'Tools');
}

/// Taps a top-level destination in the desktop sidebar.
Future<void> _openSideDestination(WidgetTester tester, String label) async {
  final side = find.byKey(const ValueKey('nav-side'));
  expect(side, findsOneWidget);
  await tester.tap(find.descendant(of: side, matching: find.text(label)).first);
  await tester.pumpAndSettle();
}

Finder _headerTitle(String title) => find.descendant(
  of: find.byKey(const ValueKey('app-header')),
  matching: find.text(title),
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('header Back returns to the previous page, not Home', (
    tester,
  ) async {
    await _pumpApp(tester);
    await _openTools(tester);
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
    expect(_headerTitle('Tools'), findsOneWidget);

    await _openViaSearch(tester, 'Taylor & Maclaurin');
    expect(find.text('Build the polynomial'), findsOneWidget);

    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('Build the polynomial'), findsNothing);
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
    expect(_headerTitle('Tools'), findsOneWidget);
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('app-header')),
        matching: find.text('infinit'),
      ),
      findsNothing,
    );

    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.arrow_back_rounded), findsNothing);
    expect(find.text('infinit'), findsOneWidget);
  });

  testWidgets('system Back follows the same page history', (tester) async {
    await _pumpApp(tester);
    await _openTools(tester);
    await _openSideDestination(tester, 'Library');
    expect(_headerTitle('Library'), findsOneWidget);

    await tester.binding.handlePopRoute();
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
    expect(_headerTitle('Tools'), findsOneWidget);
    expect(
      find.descendant(
        of: find.byKey(const ValueKey('app-header')),
        matching: find.text('infinit'),
      ),
      findsNothing,
    );

    await tester.binding.handlePopRoute();
    await tester.pumpAndSettle();
    expect(find.text('infinit'), findsOneWidget);
  });

  testWidgets('Home clears the page history', (tester) async {
    await _pumpApp(tester);
    await _openTools(tester);
    await _openViaSearch(tester, 'Taylor & Maclaurin');

    await _openSideDestination(tester, 'Home');
    expect(find.text('infinit'), findsOneWidget);
    expect(find.byIcon(Icons.arrow_back_rounded), findsNothing);

    // A fresh visit starts a fresh stack: Back lands on Home again.
    await _openTools(tester);
    expect(find.byKey(const ValueKey('tools-page')), findsOneWidget);
    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('infinit'), findsOneWidget);
  });

  testWidgets('a corrupt saved page falls back to Home', (tester) async {
    tester.view.physicalSize = const Size(1200, 2400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    await settings.toggleFavorite(
      const LibraryEntry(page: 999, input: 'x^2', answer: '2x', at: 1),
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _openSideDestination(tester, 'Library');
    final saved = find.byType(SavedPage);
    expect(saved, findsOneWidget);
    final row = find.descendant(of: saved, matching: find.text('x^2'));
    expect(row, findsOneWidget);
    await tester.ensureVisible(row);
    await tester.pumpAndSettle();
    await tester.tap(row);
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('home-notebook')), findsOneWidget);
    expect(find.text('infinit'), findsOneWidget);
    expect(find.text('Modules'), findsNothing);
    expect(find.byIcon(Icons.arrow_back_rounded), findsNothing);
  });
}
