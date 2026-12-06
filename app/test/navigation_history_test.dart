import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/app_state.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/settings_store.dart';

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

/// Enters a section home through the drawer's quick-area list, which is how a
/// reader reaches the middle level of the shell.
Future<void> _openCalculusHome(WidgetTester tester) async {
  await tester.tap(find.byIcon(Icons.menu_rounded).first);
  await tester.pumpAndSettle();
  await tester.tap(
    find
        .descendant(of: find.byType(Drawer), matching: find.text('Calculus'))
        .first,
  );
  await tester.pumpAndSettle();
}

/// Taps a top-level drawer tile such as Study library.
Future<void> _openFromDrawer(WidgetTester tester, String label) async {
  await tester.tap(find.byIcon(Icons.menu_rounded).first);
  await tester.pumpAndSettle();
  await tester.tap(
    find.descendant(of: find.byType(Drawer), matching: find.text(label)).first,
  );
  await tester.pumpAndSettle();
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('header Back returns to the previous page, not Home', (
    tester,
  ) async {
    await _pumpApp(tester);
    await _openCalculusHome(tester);
    expect(find.text('Differential & integral'), findsWidgets);

    await _openViaSearch(tester, 'Taylor & Maclaurin');
    expect(find.text('Build the polynomial'), findsOneWidget);

    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('Build the polynomial'), findsNothing);
    expect(find.text('Differential & integral'), findsWidgets);
    expect(find.text('infinit'), findsNothing);

    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.arrow_back_rounded), findsNothing);
    expect(find.text('infinit'), findsOneWidget);
  });

  testWidgets('system Back follows the same page history', (tester) async {
    await _pumpApp(tester);
    await _openCalculusHome(tester);
    await _openFromDrawer(tester, 'Study library');
    await _openViaSearch(tester, 'Solving first-order equations');
    expect(find.text('Short answer'), findsOneWidget);

    await tester.binding.handlePopRoute();
    await tester.pumpAndSettle();
    expect(find.text('Short answer'), findsNothing);
    expect(find.text('Study library'), findsWidgets);

    await tester.binding.handlePopRoute();
    await tester.pumpAndSettle();
    expect(find.text('Differential & integral'), findsWidgets);
    expect(find.text('infinit'), findsNothing);

    await tester.binding.handlePopRoute();
    await tester.pumpAndSettle();
    expect(find.text('infinit'), findsOneWidget);
  });

  testWidgets('Home clears the page history', (tester) async {
    await _pumpApp(tester);
    await _openCalculusHome(tester);
    await _openViaSearch(tester, 'Taylor & Maclaurin');

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(
      find.descendant(of: find.byType(Drawer), matching: find.text('Home')).first,
    );
    await tester.pumpAndSettle();

    expect(find.text('infinit'), findsOneWidget);
    expect(find.byIcon(Icons.arrow_back_rounded), findsNothing);

    // A fresh visit starts a fresh stack: Back lands on Home again.
    await _openCalculusHome(tester);
    expect(find.text('Differential & integral'), findsWidgets);
    await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('infinit'), findsOneWidget);
  });
}
