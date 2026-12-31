import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

/// One reader's round trip, through the real shell and the real engine:
/// find the module, type a problem, solve it, read the steps, copy the answer,
/// keep it, and come back to it from the Library.
Future<AppSettings> _open(WidgetTester tester) async {
  tester.view.physicalSize = const Size(1200, 3200);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);

  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await tester.pumpWidget(InfinitApp(settings: settings));
  await tester.pump(const Duration(milliseconds: 300));
  return settings;
}

Future<void> _openFromDirectory(
  WidgetTester tester,
  String query,
  String label,
) async {
  // The drawer carries destinations only now, so the palette is the search
  // that still reaches every module leaf.
  await tester.tap(find.byIcon(Icons.search_rounded).first);
  await tester.pumpAndSettle();
  final field = find.descendant(
    of: find.byType(Dialog),
    matching: find.byType(TextField),
  );
  await tester.enterText(field, query);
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

Future<void> _home(WidgetTester tester) async {
  await tester.tap(find.byIcon(Icons.arrow_back_rounded).first);
  await tester.pumpAndSettle();
}

Future<void> _openLibrary(WidgetTester tester) async {
  for (final key in const ['nav-side', 'nav-rail', 'nav-bottom']) {
    final shell = find.byKey(ValueKey(key));
    if (shell.evaluate().isEmpty) continue;
    final text = find.descendant(of: shell, matching: find.text('Library'));
    if (text.evaluate().isEmpty) continue;
    Finder target = text.first;
    if (key == 'nav-rail') {
      final ink = find.ancestor(
        of: text.first,
        matching: find.byWidgetPredicate((widget) => widget is InkResponse),
      );
      if (ink.evaluate().isNotEmpty) target = ink.first;
    }
    await tester.tap(target);
    await tester.pumpAndSettle();
    return;
  }
  fail('Library destination missing from shell nav');
}

Future<void> _awaitResult(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The solve did not finish within eight seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('ODE: solve, read the steps, copy, save, reopen', (tester) async {
    final settings = await _open(tester);
    String? copied;
    tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
      SystemChannels.platform,
      (call) async {
        if (call.method == 'Clipboard.setData') {
          copied = (call.arguments as Map)['text'] as String?;
        }
        return null;
      },
    );
    addTearDown(
      () => tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        SystemChannels.platform,
        null,
      ),
    );

    await _openFromDirectory(tester, 'Solve an equation', 'Solve an equation');
    const problem = "y'' - 3y' + 2y = exp(x)";
    await tester.enterText(find.byType(TextField).first, problem);
    await tester.tap(find.text('Solve equation'));
    await _awaitResult(tester, find.text('Undetermined coefficients'));
    await tester.pumpAndSettle();

    // The steps start collapsed; "Expand all" reveals the whole path.
    await tester.ensureVisible(find.text('Expand all'));
    await tester.tap(find.text('Expand all'));
    await tester.pumpAndSettle();
    final cards = tester.widgetList<StepCard>(find.byType(StepCard));
    expect(cards.length, greaterThan(2));
    expect(cards.every((card) => card.expanded), isTrue);

    final more = find.byKey(const ValueKey('result-more-actions'));
    await tester.ensureVisible(more);
    await tester.pumpAndSettle();
    await tester.tap(more);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Copy answer'));
    await tester.pumpAndSettle();
    expect(copied, isNotNull);
    expect(copied!.trim(), isNotEmpty);

    final bookmark = find.byKey(const ValueKey('result-bookmark'));
    await tester.ensureVisible(bookmark);
    await tester.pumpAndSettle();
    await tester.tap(bookmark);
    await tester.pumpAndSettle();
    expect(settings.favorites.single.input, problem);

    // Home is the Solve centerpiece with a conditional resume strip; the full
    // saved-problem list lives in Library and reopens the workbench.
    await _home(tester);
    expect(find.byKey(const ValueKey('solve-home')), findsOneWidget);
    expect(find.byKey(const ValueKey('home-continuity')), findsOneWidget);
    expect(find.text('Saved problems'), findsNothing);
    await _openLibrary(tester);
    expect(find.text('Saved problems'), findsOneWidget);
    final card = find.text(problem).first;
    await tester.ensureVisible(card);
    await tester.pumpAndSettle();
    await tester.tap(card);
    await tester.pumpAndSettle();

    expect(
      tester.widget<TextField>(find.byType(TextField).first).controller?.text,
      problem,
    );
  });

  testWidgets('integral: solve and save the problem', (tester) async {
    final settings = await _open(tester);
    await _openFromDirectory(tester, 'Integral', 'Integral');

    await tester.enterText(find.byType(TextField).first, 'x*exp(x)');
    await tester.tap(find.text('Compute integral'));
    await _awaitResult(
      tester,
      find.byKey(const ValueKey('result-more-actions')),
    );
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('result-more-actions')), findsOneWidget);
    final bookmark = find.byKey(const ValueKey('result-bookmark'));
    await tester.ensureVisible(bookmark);
    await tester.pumpAndSettle();
    await tester.tap(bookmark);
    await tester.pumpAndSettle();

    expect(settings.favorites, isNotEmpty);
    expect(settings.favorites.first.input, 'x*exp(x)');
    expect(settings.favorites.first.page, isNot(2));
    expect(settings.favorites.first.answer.trim(), isNotEmpty);
  });

  testWidgets('a scan-free reader can move between two modules', (
    tester,
  ) async {
    await _open(tester);
    await _openFromDirectory(tester, 'Integral', 'Integral');
    expect(find.text('Compute integral'), findsOneWidget);

    await _openFromDirectory(tester, 'Solve an equation', 'Solve an equation');
    expect(find.text('Solve equation'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });
}
