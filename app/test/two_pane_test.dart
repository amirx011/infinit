import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/ux/two_pane.dart';

int solveCalls = 0;
int focusCalls = 0;
int clearCalls = 0;

void _size(WidgetTester tester, double width, [double height = 800]) {
  tester.view.physicalSize = Size(width, height);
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
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
  });

  testWidgets('a wide window splits 58/42 with the answer beside the input', (
    tester,
  ) async {
    _size(tester, 1400);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('two-pane-divider')), findsOneWidget);
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, closeTo(input.dy, 1));
    expect(result.dx, greaterThan(input.dx + 200));

    final inputFlex = find
        .ancestor(of: find.byType(TextField), matching: find.byType(Expanded))
        .first;
    final resultFlex = find
        .ancestor(of: find.text('result side'), matching: find.byType(Expanded))
        .first;
    final inputWidth = tester.getSize(inputFlex).width;
    final resultWidth = tester.getSize(resultFlex).width;
    final total = inputWidth + resultWidth;
    expect(inputWidth / total, closeTo(58 / 100, 0.01));
    expect(resultWidth / total, closeTo(42 / 100, 0.01));
  });

  testWidgets('a 1280x800 laptop keeps the workspace stacked and full width', (
    tester,
  ) async {
    _size(tester, 1280, 800);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('two-pane-divider')), findsNothing);
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
    expect(tester.getSize(find.byType(TextField)).width, greaterThan(1100));
  });

  testWidgets('1920x1080 and 2560x1440 desktops split 58/42 side by side', (
    tester,
  ) async {
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    for (final size in const [Size(1920, 1080), Size(2560, 1440)]) {
      tester.view.physicalSize = size;
      await tester.pumpWidget(_host());
      await tester.pumpAndSettle();

      expect(
        find.byKey(const ValueKey('two-pane-divider')),
        findsOneWidget,
        reason: '$size',
      );
      final divider = find.byKey(const ValueKey('two-pane-divider'));
      final row = tester.widget<Row>(
        find.ancestor(of: divider, matching: find.byType(Row)).first,
      );
      expect(
        row.children.whereType<Expanded>().map((child) => child.flex).toList(),
        [58, 42],
        reason: '$size',
      );

      final input = tester.getTopLeft(find.byType(TextField));
      final result = tester.getTopLeft(find.text('result side'));
      expect(result.dy, closeTo(input.dy, 1), reason: '$size');
      expect(result.dx, greaterThan(input.dx + 200), reason: '$size');

      final inputFlex = find
          .ancestor(of: find.byType(TextField), matching: find.byType(Expanded))
          .first;
      final resultFlex = find
          .ancestor(of: find.text('result side'), matching: find.byType(Expanded))
          .first;
      final inputWidth = tester.getSize(inputFlex).width;
      final resultWidth = tester.getSize(resultFlex).width;
      final total = inputWidth + resultWidth;
      expect(inputWidth / total, closeTo(58 / 100, 0.01), reason: '$size');
      expect(resultWidth / total, closeTo(42 / 100, 0.01), reason: '$size');

      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('RTL keeps the input on the start side, right of the answer', (
    tester,
  ) async {
    _size(tester, 1400);
    await tester.pumpWidget(_host(direction: TextDirection.rtl));
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('two-pane-divider')), findsOneWidget);
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    expect(input.dy, closeTo(result.dy, 1));
    expect(input.dx, greaterThan(result.dx + 200));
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
