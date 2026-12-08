import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/theme.dart';
import 'package:infinit/src/ux/two_pane.dart';

int solveCalls = 0;
int focusCalls = 0;
int clearCalls = 0;

void _size(WidgetTester tester, double width) {
  tester.view.physicalSize = Size(width, 800);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Widget _host({
  String storageKey = 'workbench',
  TextDirection direction = TextDirection.ltr,
  VoidCallback? onClear,
}) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Directionality(
    textDirection: direction,
    child: Scaffold(
      body: TwoPaneWorkbench(
        storageKey: storageKey,
        dividerLabel: 'Resize the panes',
        onSolve: () => solveCalls++,
        onFocusInput: () => focusCalls++,
        onClear: onClear ?? () => clearCalls++,
        input: const Padding(
          padding: EdgeInsets.all(12),
          child: TextField(
            decoration: InputDecoration(labelText: 'input side'),
          ),
        ),
        result: const Padding(
          padding: EdgeInsets.all(12),
          child: Text('result side'),
        ),
      ),
    ),
  ),
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());
  setUp(() {
    solveCalls = 0;
    focusCalls = 0;
    clearCalls = 0;
  });

  testWidgets('a narrow window keeps one column', (tester) async {
    final semantics = tester.ensureSemantics();
    _size(tester, 700);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.text('input side'), findsOneWidget);
    expect(find.text('result side'), findsOneWidget);
    final input = tester.getTopLeft(find.text('input side'));
    final result = tester.getTopLeft(find.text('result side'));
    // Stacked, not side by side.
    expect(result.dy, greaterThan(input.dy + 40));
    expect(find.byKey(const ValueKey('two-pane-divider')), findsNothing);
    semantics.dispose();
  });

  testWidgets('a wide window shows two panes and a divider', (tester) async {
    final semantics = tester.ensureSemantics();
    _size(tester, 1200);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('two-pane-divider')), findsOneWidget);
    expect(find.bySemanticsLabel('Resize the panes'), findsOneWidget);
    final input = tester.getTopLeft(find.text('input side'));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dx, greaterThan(input.dx + 200));
    // Same band: the label inside the field sits a little lower, so a 60 dp
    // tolerance is the real assertion.
    expect((result.dy - input.dy).abs(), lessThan(60));
    semantics.dispose();
  });

  testWidgets('the divider drags and arrows move it', (tester) async {
    final semantics = tester.ensureSemantics();
    _size(tester, 1200);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    final divider = find.byKey(const ValueKey('two-pane-divider'));
    final before = tester.getTopLeft(find.text('result side')).dx;

    await tester.drag(divider, const Offset(-80, 0));
    await tester.pumpAndSettle();
    final afterDrag = tester.getTopLeft(find.text('result side')).dx;
    expect(afterDrag, lessThan(before - 40));

    await tester.tap(divider);
    await tester.pump();
    await tester.sendKeyEvent(LogicalKeyboardKey.arrowRight);
    await tester.pumpAndSettle();
    final afterKey = tester.getTopLeft(find.text('result side')).dx;
    expect(afterKey, greaterThan(afterDrag));
    semantics.dispose();
  });

  testWidgets('a rightward drag shrinks the first pane in RTL', (
    tester,
  ) async {
    _size(tester, 1200);
    await tester.pumpWidget(_host(direction: TextDirection.rtl));
    await tester.pumpAndSettle();

    final divider = find.byKey(const ValueKey('two-pane-divider'));
    final before = tester.getTopLeft(divider).dx;
    await tester.drag(divider, const Offset(80, 0));
    await tester.pumpAndSettle();
    final after = tester.getTopLeft(divider).dx;
    // In RTL the input pane sits on the right, so dragging right makes it
    // narrower and moves the divider right.
    expect(after, greaterThan(before + 20));
  });

  testWidgets('switching workbench restores its own divider position', (
    tester,
  ) async {
    _size(tester, 1200);
    await tester.pumpWidget(_host(storageKey: 'first'));
    await tester.pumpAndSettle();
    final defaultX = tester.getTopLeft(find.text('result side')).dx;

    await tester.drag(
      find.byKey(const ValueKey('two-pane-divider')),
      const Offset(-80, 0),
    );
    await tester.pumpAndSettle();
    expect(tester.getTopLeft(find.text('result side')).dx, lessThan(defaultX));

    // The shell reuses the state when the module changes; the divider must
    // read the new workbench's stored value instead of keeping the old split.
    await tester.pumpWidget(_host(storageKey: 'second'));
    await tester.pumpAndSettle();
    expect(
      tester.getTopLeft(find.text('result side')).dx,
      closeTo(defaultX, 1),
    );
  });

  testWidgets('keyboard shortcuts reach the page while the field has focus', (
    tester,
  ) async {
    _size(tester, 1200);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();
    await tester.tap(find.byType(TextField));
    await tester.pump();

    await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.enter);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
    await tester.pump();
    expect(solveCalls, 1);

    await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.keyE);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
    await tester.pump();
    expect(focusCalls, 1);

    await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
    await tester.sendKeyDownEvent(LogicalKeyboardKey.shiftLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.backspace);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.shiftLeft);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
    await tester.pump();
    expect(clearCalls, 1);
  });
}
