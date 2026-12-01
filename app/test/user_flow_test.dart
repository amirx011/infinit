import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/app_state.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/settings_store.dart';
import 'package:infinit/src/widgets.dart';

/// One reader's round trip, through the real shell and the real engine:
/// find the module, type a problem, solve it, read the steps, copy the answer,
/// keep it, and come back to it from the home screen.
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
  await tester.tap(find.byTooltip('Open menu'));
  await tester.pumpAndSettle();
  await tester.tap(
    find.descendant(
      of: find.byType(Drawer),
      matching: find.text('Browse all modules'),
    ),
  );
  await tester.pumpAndSettle();
  await tester.enterText(find.byType(TextField).last, query);
  await tester.pumpAndSettle();
  await tester.tap(find.widgetWithText(InkWell, label).first);
  await tester.pumpAndSettle();
}

Future<void> _home(WidgetTester tester) async {
  await tester.tap(find.byTooltip('Home'));
  await tester.pumpAndSettle();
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

    await tester.ensureVisible(find.text('Copy answer'));
    await tester.tap(find.text('Copy answer'));
    await tester.pumpAndSettle();
    expect(copied, isNotNull);
    expect(copied!.trim(), isNotEmpty);

    await tester.ensureVisible(find.text('Save'));
    await tester.tap(find.text('Save'));
    await tester.pumpAndSettle();
    expect(settings.favorites.single.input, problem);

    // Home shows what was just solved, and the card reopens it.
    await _home(tester);
    expect(find.text('Recent problems'), findsOneWidget);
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

  testWidgets('integral: solve and keep the problem in history', (
    tester,
  ) async {
    final settings = await _open(tester);
    await _openFromDirectory(tester, 'Integral', 'Integral');

    await tester.enterText(find.byType(TextField).first, 'x*exp(x)');
    await tester.tap(find.text('Compute integral'));
    await _awaitResult(tester, find.text('Copy answer'));
    await tester.pumpAndSettle();

    expect(find.text('Copy answer'), findsOneWidget);
    expect(settings.recent, isNotEmpty);
    expect(settings.recent.first.input, 'x*exp(x)');
    expect(settings.recent.first.page, isNot(2));
    expect(settings.recent.first.answer.trim(), isNotEmpty);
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
