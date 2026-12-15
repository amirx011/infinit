import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/ux/two_pane.dart';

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
  TextDirection direction = TextDirection.ltr,
  VoidCallback? onClear,
}) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Directionality(
    textDirection: direction,
    child: Scaffold(
      body: TwoPaneWorkbench(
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

  testWidgets('a narrow window stacks the answer below the input', (
    tester,
  ) async {
    _size(tester, 700);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.text('input side'), findsOneWidget);
    expect(find.text('result side'), findsOneWidget);
    final input = tester.getTopLeft(find.text('input side'));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
  });

  testWidgets('a wide window uses the same one-column reading order', (
    tester,
  ) async {
    _size(tester, 1400);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    // No split and no divider: the reader follows one column at every width.
    expect(find.byKey(const ValueKey('two-pane-divider')), findsNothing);
    final input = tester.getTopLeft(find.text('input side'));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
    // Both panes share the column's start edge. The field's own label is
    // inset inside its frame, so compare the frames rather than the text.
    final inputFrame = tester.getTopLeft(
      find.ancestor(
        of: find.byType(TextField),
        matching: find.byType(Padding),
      ).first,
    );
    final resultFrame = tester.getTopLeft(
      find.ancestor(
        of: find.text('result side'),
        matching: find.byType(Padding),
      ).first,
    );
    expect(resultFrame.dx, closeTo(inputFrame.dx, 0.5));
  });

  testWidgets('RTL keeps the same vertical order', (tester) async {
    _size(tester, 1400);
    await tester.pumpWidget(_host(direction: TextDirection.rtl));
    await tester.pumpAndSettle();

    final input = tester.getTopLeft(find.text('input side'));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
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
