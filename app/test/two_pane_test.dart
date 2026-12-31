import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/ux/two_pane.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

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
  Widget? input,
  Widget? result,
  Widget? plot,
}) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Directionality(
    textDirection: direction,
    child: Scaffold(
      body: TwoPaneWorkbench(
        onSolve: () => solveCalls++,
        onFocusInput: () => focusCalls++,
        onClear: onClear ?? () => clearCalls++,
        input:
            input ??
            const Padding(
              padding: EdgeInsets.all(12),
              child: TextField(
                decoration: InputDecoration(labelText: 'input side'),
              ),
            ),
        result:
            result ??
            const Padding(
              padding: EdgeInsets.all(12),
              child: Text('result side'),
            ),
        plot: plot,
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
    expect(find.byKey(const ValueKey('two-pane-divider')), findsNothing);
    expect(
      find.byKey(const ValueKey('two-pane-plot-placeholder')),
      findsNothing,
    );
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
  });

  testWidgets(
    'a wide window splits 52/48 with input and answer stacked in the left pane',
    (tester) async {
      _size(tester, 1400);
      await tester.pumpWidget(_host());
      await tester.pumpAndSettle();

      expect(find.byKey(const ValueKey('two-pane-divider')), findsOneWidget);
      final divider = find.byKey(const ValueKey('two-pane-divider'));
      final row = tester.widget<Row>(
        find.ancestor(of: divider, matching: find.byType(Row)).first,
      );
      expect(
        row.children.whereType<Expanded>().map((child) => child.flex).toList(),
        [52, 48],
      );

      final input = tester.getTopLeft(find.byType(TextField));
      final result = tester.getTopLeft(find.text('result side'));
      expect(result.dy, greaterThan(input.dy + 40));
      expect(result.dx, closeTo(input.dx, 1));

      final placeholder = find.byKey(
        const ValueKey('two-pane-plot-placeholder'),
      );
      expect(placeholder, findsOneWidget);
      expect(
        tester.getTopLeft(placeholder).dx,
        greaterThan(input.dx + 200),
      );
      // The docked graph pane uses the window height instead of leaving a
      // short floating card at the top.
      expect(
        tester.getSize(placeholder).height,
        greaterThan(700),
      );
      final grid = find.byKey(
        const ValueKey('two-pane-plot-placeholder-grid'),
      );
      expect(tester.getSize(grid).height, greaterThan(500));

      final inputFlex = find
          .ancestor(of: find.byType(TextField), matching: find.byType(Expanded))
          .first;
      final resultFlex = find
          .ancestor(of: placeholder, matching: find.byType(Expanded))
          .first;
      expect(
        find.descendant(of: inputFlex, matching: find.text('result side')),
        findsOneWidget,
      );
      final inputWidth = tester.getSize(inputFlex).width;
      final resultWidth = tester.getSize(resultFlex).width;
      final total = inputWidth + resultWidth;
      expect(inputWidth / total, closeTo(52 / 100, 0.01));
      expect(resultWidth / total, closeTo(48 / 100, 0.01));
    },
  );

  testWidgets('the desktop split starts at the workbench dock threshold', (
    tester,
  ) async {
    _size(tester, 899, 800);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('two-pane-divider')), findsNothing);
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    expect(result.dy, greaterThan(input.dy + 40));
    expect(tester.getSize(find.byType(TextField)).width, greaterThan(850));

    await tester.pumpWidget(const SizedBox.shrink());
    _size(tester, 900, 800);
    await tester.pumpWidget(_host());
    await tester.pumpAndSettle();
    expect(find.byKey(const ValueKey('two-pane-divider')), findsOneWidget);
  });

  testWidgets(
    '1920x1080 and 2560x1440 scroll the left pane while the plot stays visible',
    (tester) async {
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);

      Widget tallHost() => _host(
        input: const SizedBox(
          height: 900,
          child: Padding(
            padding: EdgeInsets.all(12),
            child: TextField(
              decoration: InputDecoration(labelText: 'input side'),
            ),
          ),
        ),
        result: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            const SizedBox(height: 180, child: Text('result side')),
            for (var i = 0; i < 40; i++)
              SizedBox(height: 48, child: Text('step $i')),
          ],
        ),
        plot: const SizedBox(
          key: ValueKey('test-plot'),
          height: 320,
          child: Center(child: Text('live plot')),
        ),
      );

      for (final size in const [Size(1920, 1080), Size(2560, 1440)]) {
        tester.view.physicalSize = size;
        await tester.pumpWidget(tallHost());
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
          [52, 48],
          reason: '$size',
        );

        final leftScroll = find.byKey(
          const ValueKey('two-pane-left-scroll'),
        );
        final rightScroll = find.byKey(
          const ValueKey('two-pane-right-scroll'),
        );
        expect(leftScroll, findsOneWidget, reason: '$size');
        expect(rightScroll, findsOneWidget, reason: '$size');
        final leftController = tester
            .widget<SingleChildScrollView>(leftScroll)
            .controller!;
        final rightController = tester
            .widget<SingleChildScrollView>(rightScroll)
            .controller!;
        expect(leftController.offset, 0, reason: '$size');
        expect(rightController.offset, 0, reason: '$size');

        final plot = find.byKey(const ValueKey('test-plot'));
        expect(plot, findsOneWidget, reason: '$size');
        expect(
          find.descendant(of: leftScroll, matching: plot),
          findsNothing,
          reason: '$size',
        );
        expect(
          find.descendant(of: rightScroll, matching: plot),
          findsOneWidget,
          reason: '$size',
        );
        final plotBefore = tester.getTopLeft(plot);
        expect(plotBefore.dy, greaterThanOrEqualTo(0), reason: '$size');
        expect(
          tester.getBottomLeft(plot).dy,
          lessThanOrEqualTo(size.height),
          reason: '$size',
        );

        await tester.drag(leftScroll, const Offset(0, -600));
        await tester.pumpAndSettle();

        expect(leftController.offset, greaterThan(300), reason: '$size');
        expect(rightController.offset, 0, reason: '$size');
        expect(tester.getTopLeft(plot), plotBefore, reason: '$size');
        final plotRect = tester.getRect(plot);
        expect(plotRect.top, greaterThanOrEqualTo(0), reason: '$size');
        expect(
          plotRect.bottom,
          lessThanOrEqualTo(size.height),
          reason: '$size',
        );
        expect(find.text('live plot'), findsOneWidget, reason: '$size');

        await tester.pumpWidget(const SizedBox.shrink());
      }
    },
  );

  testWidgets('a docked chart fills the plot pane height', (tester) async {
    _size(tester, 1600, 900);
    const color = Color(0xFF3366FF);
    final spec = PlotSpec(
      series: [
        PlotSeries(
          xs: const [0, 1, 2],
          ys: const [0, 1, 2],
          color: color,
          label: 'y = x',
        ),
      ],
      xMin: 0,
      xMax: 2,
      yMin: 0,
      yMax: 2,
    );
    await tester.pumpWidget(
      _host(plot: InteractivePlot(spec: spec, title: 'Docked chart')),
    );
    await tester.pumpAndSettle();

    final plot = find.byType(MathPlot);
    expect(plot, findsOneWidget);
    final card = find.ancestor(of: plot, matching: find.byType(PlotCard));
    expect(card, findsOneWidget);
    expect(tester.getSize(card).height, greaterThan(800));
    expect(tester.getSize(plot).height, greaterThan(700));
    expect(tester.takeException(), isNull);
  });

  testWidgets('the right slot stays stable before and after the plot arrives', (
    tester,
  ) async {
    _size(tester, 1600, 900);

    Widget build({Widget? plot}) => _host(
      result: Builder(
        builder: (context) {
          final docked = ResultPlotPaneScope.dockedOf(context);
          return Padding(
            padding: const EdgeInsets.all(12),
            child: Text(docked ? 'result side docked' : 'result side floating'),
          );
        },
      ),
      plot: plot,
    );

    await tester.pumpWidget(build());
    await tester.pumpAndSettle();

    expect(find.text('result side docked'), findsOneWidget);
    final placeholder = find.byKey(
      const ValueKey('two-pane-plot-placeholder'),
    );
    expect(placeholder, findsOneWidget);
    final dividerBefore = tester.getRect(
      find.byKey(const ValueKey('two-pane-divider')),
    );
    final slotBefore = tester.getRect(placeholder);

    await tester.pumpWidget(
      build(
        plot: const SizedBox(
          key: ValueKey('test-plot'),
          height: 320,
          child: Center(child: Text('plot')),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(
      find.byKey(const ValueKey('two-pane-plot-placeholder')),
      findsNothing,
    );
    final plot = find.byKey(const ValueKey('test-plot'));
    expect(plot, findsOneWidget);
    expect(find.text('result side docked'), findsOneWidget);
    expect(
      tester.getRect(find.byKey(const ValueKey('two-pane-divider'))),
      dividerBefore,
    );
    final slotAfter = tester.getRect(plot);
    expect(slotAfter.left, closeTo(slotBefore.left, 0.5));
    expect(slotAfter.top, closeTo(slotBefore.top, 0.5));
    expect(slotAfter.width, closeTo(slotBefore.width, 0.5));
    expect(slotAfter.height, closeTo(slotBefore.height, 0.5));
  });

  testWidgets('RTL keeps the input pane on the start side, right of the plot', (
    tester,
  ) async {
    _size(tester, 1400);
    await tester.pumpWidget(_host(direction: TextDirection.rtl));
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('two-pane-divider')), findsOneWidget);
    final input = tester.getTopLeft(find.byType(TextField));
    final result = tester.getTopLeft(find.text('result side'));
    final placeholder = tester.getTopLeft(
      find.byKey(const ValueKey('two-pane-plot-placeholder')),
    );
    expect(result.dy, greaterThan(input.dy + 40));
    expect(result.dx, closeTo(input.dx, 1));
    expect(input.dx, greaterThan(placeholder.dx + 200));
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
