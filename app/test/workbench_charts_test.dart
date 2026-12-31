import 'package:flutter/gestures.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/ux/two_pane.dart';
import 'package:infinit/src/shared/widgets/calc_widgets.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';
import 'package:infinit/src/domains/geometry/widgets/solid_preview.dart';

Widget _app(Widget child) => MaterialApp(
  theme: buildOdeTheme(dark: false),
  home: Scaffold(body: child),
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the responsive form grid collapses to one, two and three columns', (
    tester,
  ) async {
    Widget grid() => ResponsiveFormGrid(
      fields: [
        for (var i = 0; i < 4; i++)
          ResponsiveFormField(
            SizedBox(
              key: ValueKey('field-$i'),
              height: 24,
              child: Text('Field $i'),
            ),
          ),
      ],
    );

    Future<void> pumpWidth(double width) async {
      await tester.pumpWidget(
        _app(Center(child: SizedBox(width: width, child: grid()))),
      );
      await tester.pump();
    }

    await pumpWidth(320);
    final narrow0 = tester.getTopLeft(find.byKey(const ValueKey('field-0')));
    final narrow1 = tester.getTopLeft(find.byKey(const ValueKey('field-1')));
    expect(narrow1.dy, greaterThan(narrow0.dy));

    await pumpWidth(400);
    final mid0 = tester.getTopLeft(find.byKey(const ValueKey('field-0')));
    final mid1 = tester.getTopLeft(find.byKey(const ValueKey('field-1')));
    final mid2 = tester.getTopLeft(find.byKey(const ValueKey('field-2')));
    expect(mid1.dy, closeTo(mid0.dy, 0.5));
    expect(mid1.dx, greaterThan(mid0.dx));
    expect(mid2.dy, greaterThan(mid0.dy));

    await pumpWidth(800);
    final wide0 = tester.getTopLeft(find.byKey(const ValueKey('field-0')));
    final wide1 = tester.getTopLeft(find.byKey(const ValueKey('field-1')));
    final wide2 = tester.getTopLeft(find.byKey(const ValueKey('field-2')));
    final wide3 = tester.getTopLeft(find.byKey(const ValueKey('field-3')));
    expect(wide1.dy, closeTo(wide0.dy, 0.5));
    expect(wide2.dy, closeTo(wide0.dy, 0.5));
    expect(wide2.dx, greaterThan(wide1.dx));
    expect(wide3.dy, greaterThan(wide0.dy));
  });

  testWidgets('a full-width form field takes its own row', (tester) async {
    await tester.pumpWidget(
      _app(
        Center(
          child: SizedBox(
            width: 640,
            child: ResponsiveFormGrid(
              fields: [
                ResponsiveFormField(
                  const SizedBox(
                    key: ValueKey('short'),
                    height: 24,
                    child: Text('short'),
                  ),
                ),
                ResponsiveFormField(
                  const SizedBox(
                    key: ValueKey('wide'),
                    height: 24,
                    child: Text('wide'),
                  ),
                  fullWidth: true,
                ),
                ResponsiveFormField(
                  const SizedBox(
                    key: ValueKey('short-2'),
                    height: 24,
                    child: Text('short 2'),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    final short = tester.getTopLeft(find.byKey(const ValueKey('short')));
    final wide = tester.getTopLeft(find.byKey(const ValueKey('wide')));
    final short2 = tester.getTopLeft(find.byKey(const ValueKey('short-2')));
    expect(wide.dx, closeTo(short.dx, 0.5));
    expect(wide.dy, greaterThan(short.dy));
    expect(short2.dy, greaterThan(wide.dy));
  });

  testWidgets('a step card shows a numbered badge, rail and smooth body', (
    tester,
  ) async {
    var expanded = false;
    await tester.pumpWidget(
      _app(
        StatefulBuilder(
          builder: (context, setState) => StepCard(
            key: const ValueKey('step-0'),
            index: 1,
            title: const Text('Step title'),
            expanded: expanded,
            onToggle: () => setState(() => expanded = !expanded),
            child: const Text('Step body'),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.text('1'), findsOneWidget);
    expect(find.byType(AnimatedSize), findsOneWidget);
    expect(find.text('Step body'), findsNothing);

    await tester.tap(find.text('Step title'));
    await tester.pumpAndSettle();
    expect(expanded, isTrue);
    expect(find.text('Step body'), findsOneWidget);

    await tester.tap(find.text('Step title'));
    await tester.pumpAndSettle();
    expect(expanded, isFalse);
    expect(find.text('Step body'), findsNothing);
  });

  testWidgets('the answer card has a tinted header band and quick actions', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': true,
      'mode': 'solve',
      'type_id': 'linear',
      'solution': {
        'plain': 'x = 2',
        'pretty': 'x = 2',
        'latex': 'x = 2',
      },
    });
    await tester.pumpWidget(
      _app(
        SingleChildScrollView(
          child: ResultView(
            result: result,
            l10n: const L10n(Locale('en')),
            onEditInput: () {},
          ),
        ),
      ),
    );
    await tester.pump();
    final header = find.byKey(const ValueKey('result-answer-header'));
    expect(header, findsOneWidget);
    final box = tester.widget<Container>(header);
    final decoration = box.decoration as BoxDecoration;
    final border = decoration.border as Border?;
    expect(border?.bottom.width, greaterThan(0));
    expect(find.byKey(const ValueKey('result-copy-answer')), findsOneWidget);
  });

  testWidgets('the two-pane placeholder paints a coordinate grid', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1400, 900);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    await tester.pumpWidget(
      _app(
        TwoPaneWorkbench(
          onSolve: () {},
          onFocusInput: () {},
          onClear: () {},
          input: const Padding(
            padding: EdgeInsets.all(12),
            child: TextField(decoration: InputDecoration(labelText: 'input')),
          ),
          result: const Padding(
            padding: EdgeInsets.all(12),
            child: Text('result'),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();
    final placeholder = find.byKey(
      const ValueKey('two-pane-plot-placeholder'),
    );
    expect(placeholder, findsOneWidget);
    expect(
      tester.getSize(placeholder).height,
      greaterThanOrEqualTo(320),
    );
    expect(
      find.byKey(const ValueKey('two-pane-plot-placeholder-grid')),
      findsOneWidget,
    );
  });

  testWidgets('the plot toolbar zooms, resets, toggles grid and opens fullscreen', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(900, 900);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final controller = MathPlotController();
    addTearDown(controller.dispose);
    const color = Color(0xFF3366FF);
    final spec = PlotSpec(
      series: [
        PlotSeries(
          xs: const [0, 1, 2],
          ys: const [0, 0.75, 3],
          color: color,
          label: 'curve',
        ),
        PlotSeries(
          xs: const [0, 1, 2],
          ys: const [1, 0.5, 0],
          color: const Color(0xFFFF5533),
          label: 'other',
          dashed: true,
        ),
      ],
      xMin: 0,
      xMax: 2,
      yMin: 0,
      yMax: 3,
      xLabel: 'x',
      yLabel: 'y',
    );
    final base = resolvePlotBounds(spec)!;
    final card = PlotCard(
      title: 'Interactive test',
      actions: [
        PlotToolbar(
          onZoomIn: () => controller.zoomBy(base, 1.5),
          onZoomOut: () => controller.zoomBy(base, 1 / 1.5),
          onReset: controller.resetView,
          onToggleGrid: () => controller.toggleGrid(spec),
          gridVisible: controller.gridVisible(spec),
        ),
      ],
      fullscreen: (context, available) => MathPlot(
        spec: spec,
        height: 300,
        controller: controller,
      ),
      child: MathPlot(
        spec: spec,
        height: 260,
        controller: controller,
      ),
    );
    await tester.pumpWidget(_app(card));
    await tester.pump();

    expect(controller.view, isNull);
    await tester.tap(find.byKey(const ValueKey('plot-zoom-in')));
    await tester.pump();
    expect(controller.view, isNotNull);
    expect(controller.view!.xSpan, lessThan(base.xSpan));

    await tester.tap(find.byKey(const ValueKey('plot-zoom-in')));
    await tester.pump();
    expect(controller.view!.xSpan, lessThan(base.xSpan));

    await tester.tap(find.byKey(const ValueKey('plot-zoom-out')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('plot-zoom-out')));
    await tester.pump();
    expect(
      controller.effectiveWindow(base).xSpan,
      closeTo(base.xSpan, base.xSpan * 0.02),
    );

    await tester.tap(find.byKey(const ValueKey('plot-reset-view')));
    await tester.pump();
    expect(controller.view, isNull);

    expect(controller.gridVisible(spec), isTrue);
    await tester.tap(find.byKey(const ValueKey('plot-toggle-grid')));
    await tester.pump();
    expect(controller.gridVisible(spec), isFalse);

    await tester.tap(find.byKey(const ValueKey('plot-legend-curve')));
    await tester.pump();
    expect(controller.isHidden('curve'), isTrue);

    await tester.tap(find.byKey(const ValueKey('plot-fullscreen')));
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.fullscreen_exit_rounded), findsOneWidget);
    await tester.tap(find.byIcon(Icons.fullscreen_exit_rounded));
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.fullscreen_exit_rounded), findsNothing);
  });

  testWidgets('hovering a curve shows the edge-aware readout', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    const color = Color(0xFF3366FF);
    final spec = PlotSpec(
      series: [
        PlotSeries(
          xs: const [0, 1, 2],
          ys: const [0, 0.75, 3],
          color: color,
        ),
      ],
      xMin: 0,
      xMax: 2,
      yMin: 0,
      yMax: 3,
      xLabel: 'x',
      yLabel: 'y',
    );
    await tester.pumpWidget(
      _app(
        Center(
          child: SizedBox(
            width: 520,
            child: MathPlot(spec: spec, height: 280),
          ),
        ),
      ),
    );
    await tester.pump();
    final plot = find.byType(MathPlot);
    final origin = tester.getTopLeft(plot);
    final size = tester.getSize(plot);
    final frame = resolvePlotFrame(
      spec,
      Size(size.width, 280),
      tickStyle: const TextStyle(
        color: Color(0xFF777777),
        fontSize: OdeType.micro,
        fontFamily: 'Vazirmatn',
        fontFeatures: [FontFeature.tabularFigures()],
      ),
    )!;
    final px =
        frame.rect.left +
        (1 - frame.bounds.x0) / frame.bounds.xSpan * frame.rect.width;
    final py =
        frame.rect.bottom -
        (0.75 - frame.bounds.y0) / frame.bounds.ySpan * frame.rect.height;

    final mouse = await tester.createGesture(kind: PointerDeviceKind.mouse);
    await mouse.addPointer(location: origin);
    await mouse.moveTo(origin + Offset(px, py));
    await tester.pump();
    expect(find.text('x = 1'), findsOneWidget);
    expect(find.text('0.75'), findsOneWidget);
    await mouse.removePointer();
  });

  testWidgets('the solid preview exposes camera and fullscreen controls', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(900, 900);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    await tester.pumpWidget(
      _app(
        const SingleChildScrollView(
          child: SolidPreview(
            params: {'solid': 'sphere', 'r': 2},
            l10n: L10n(Locale('en')),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.byKey(const ValueKey('solid-preview-ready')), findsOneWidget);
    expect(find.byKey(const ValueKey('plot-zoom-in')), findsOneWidget);
    expect(find.byKey(const ValueKey('plot-zoom-out')), findsOneWidget);
    expect(find.byKey(const ValueKey('plot-reset-view')), findsOneWidget);
    expect(find.byTooltip('Reset camera'), findsOneWidget);
    await tester.tap(find.byKey(const ValueKey('plot-zoom-in')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('plot-reset-view')));
    await tester.pump();
    await tester.tap(find.byKey(const ValueKey('plot-fullscreen')));
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.fullscreen_exit_rounded), findsOneWidget);
    await tester.tap(find.byIcon(Icons.fullscreen_exit_rounded));
    await tester.pumpAndSettle();
  });
}
