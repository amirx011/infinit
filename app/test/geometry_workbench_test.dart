import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/workbenches/topic_workbench_page.dart';
import 'package:infinit/src/domains/geometry/widgets/solid_preview.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';
import 'package:infinit/src/domains/geometry/widgets/view3d.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 60; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The native engine did not finish within 6 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('geom_line_2d solves and draws its scene', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    final spec = kTopicCatalog['geom_line_2d']!;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: TopicWorkbenchPage(
              spec: spec,
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final solve = find.text('Show the answer and steps');
    await tester.ensureVisible(solve);
    await tester.pump();
    await tester.tap(solve);
    await _waitFor(tester, find.text('Simplest answer'));
    expect(find.text('Distance from the point to the first line'), findsOneWidget);
    expect(find.text('Angle between the lines'), findsOneWidget);

    expect(find.text('Plot'), findsNothing);
    await _waitFor(tester, find.byKey(const ValueKey('geom-scene-ready')));
    expect(find.byType(GeomScenePlot), findsOneWidget);
  });

  testWidgets('geom_curve_2d_diff draws the scene and the curvature profile',
      (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    final spec = kTopicCatalog['geom_curve_2d_diff']!;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: TopicWorkbenchPage(
              spec: spec,
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final solve = find.text('Show the answer and steps');
    await tester.ensureVisible(solve);
    await tester.pump();
    await tester.tap(solve);
    await _waitFor(tester, find.text('Simplest answer'));

    expect(find.text('Plot'), findsNothing);
    await _waitFor(tester, find.byKey(const ValueKey('geom-scene-ready')));
    expect(find.byType(GeomScenePlot), findsOneWidget);
    expect(find.byType(MultiCurvePlot), findsOneWidget);
    expect(find.text('Curvature and torsion profile'), findsOneWidget);
  });

  test('solid preview builds a closed mesh for every solid', () {
    const solids = [
      'prism',
      'pyramid',
      'frustum',
      'cylinder',
      'cone',
      'sphere',
      'spherical_cap',
      'spherical_sector',
      'torus',
      'tetrahedron',
      'cube',
      'octahedron',
      'dodecahedron',
      'icosahedron',
    ];
    for (final solid in solids) {
      final mesh = SolidMesh.build({
        'solid': solid,
        'a': 3,
        'b': 4,
        'h': 5,
        'r': 2,
        'r1': 3,
        'r2': 1,
        'R': 5,
      });
      expect(mesh, isNotNull, reason: solid);
      expect(mesh!.indices.length % 3, 0, reason: solid);
      expect(mesh.indices.length, greaterThanOrEqualTo(3), reason: solid);
      expect(mesh.normals.length, mesh.vertices.length, reason: solid);
      for (final index in mesh.indices) {
        expect(index, inInclusiveRange(0, mesh.vertexCount - 1));
      }
      expect(mesh.xmin, lessThan(mesh.xmax), reason: solid);
      expect(mesh.ymin, lessThan(mesh.ymax), reason: solid);
      expect(mesh.zmin, lessThan(mesh.zmax), reason: solid);
    }
  });

  test('solid preview reads the exact text a workbench field holds', () {
    // The workbench keeps `sqrt(2)`/`pi/3` as text so the engine stays exact.
    // The preview must parse that text instead of drawing the fallback size.
    final numeric = SolidMesh.build({'solid': 'sphere', 'r': 2})!;
    final exact = SolidMesh.build({'solid': 'sphere', 'r': 'sqrt(2)'})!;
    expect(exact.vertexCount, numeric.vertexCount);
    expect(exact.xmax, closeTo(1.41421356237, 1e-6));
    final root = SolidMesh.build({'solid': 'cube', 'a': '2*sqrt(2)'})!;
    expect(root.xmax, closeTo(1.41421356237, 1e-6));
    expect(root.zmax, closeTo(1.41421356237, 1e-6));
    // An unreadable dimension still falls back to the old default rather than
    // collapsing the shape.
    expect(SolidMesh.build({'solid': 'sphere', 'r': 'x + 1'}), isNotNull);
  });

  testWidgets('the mesh view orbits and resets', (tester) async {
    final mesh = SolidMesh.build({'solid': 'sphere', 'r': 2})!;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: Builder(
            builder: (context) => Mesh3DView(
              mesh: mesh,
              colors: context.colors,
              graphLabel: 'Graph',
              resetLabel: 'Reset the view',
              readyKey: const ValueKey('mesh-view'),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.byIcon(Icons.restart_alt_rounded), findsNothing);

    await tester.drag(
      find.byKey(const ValueKey('mesh-view')),
      const Offset(60, 30),
    );
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.restart_alt_rounded), findsOneWidget);

    await tester.tap(find.byIcon(Icons.restart_alt_rounded));
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.restart_alt_rounded), findsNothing);
  });

  testWidgets('closing a shared fullscreen view keeps the inline camera controls', (
    tester,
  ) async {
    final mesh = SolidMesh.build({'solid': 'sphere', 'r': 2})!;
    final controller = Mesh3DViewController();
    addTearDown(controller.dispose);
    var showOverlay = false;
    late StateSetter setHostState;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: Builder(
            builder: (context) {
              final colors = context.colors;
              return StatefulBuilder(
                builder: (context, setState) {
                  setHostState = setState;
                  return Column(
                    children: [
                      Mesh3DView(
                        mesh: mesh,
                        colors: colors,
                        height: 160,
                        graphLabel: 'Graph',
                        resetLabel: 'Reset the view',
                        readyKey: const ValueKey('inline-view'),
                        controller: controller,
                      ),
                      if (showOverlay)
                        Mesh3DView(
                          mesh: mesh,
                          colors: colors,
                          height: 160,
                          graphLabel: 'Graph',
                          resetLabel: 'Reset the view',
                          readyKey: const ValueKey('overlay-view'),
                          controller: controller,
                        ),
                    ],
                  );
                },
              );
            },
          ),
        ),
      ),
    );
    await tester.pump();

    double zoomOf(Key key) {
      final paint = tester.widget<CustomPaint>(find.byKey(key));
      return (paint.painter as Mesh3DPainter).zoom;
    }

    controller.zoomBy(2);
    await tester.pump();
    expect(zoomOf(const ValueKey('inline-view')), closeTo(2, 1e-9));

    // A fullscreen copy mounts on the same controller and owns the buttons
    // while it is open.
    setHostState(() => showOverlay = true);
    await tester.pump();
    controller.zoomBy(1.5);
    await tester.pump();
    expect(zoomOf(const ValueKey('overlay-view')), closeTo(1.5, 1e-9));
    expect(zoomOf(const ValueKey('inline-view')), closeTo(2, 1e-9));

    // Closing it must restore the inline view as the registered target, not
    // leave the shared controller detached until another fullscreen opens.
    setHostState(() => showOverlay = false);
    await tester.pump();
    expect(controller.isAttached, isTrue);
    controller.zoomBy(2);
    await tester.pump();
    expect(zoomOf(const ValueKey('inline-view')), closeTo(4, 1e-9));
    controller.reset();
    await tester.pump();
    expect(zoomOf(const ValueKey('inline-view')), closeTo(1, 1e-9));
  });

  testWidgets('geom_solids_3d draws the schematic preview', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    final spec = kTopicCatalog['geom_solids_3d']!;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: TopicWorkbenchPage(
              spec: spec,
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final solve = find.text('Show the answer and steps');
    await tester.ensureVisible(solve);
    await tester.pump();
    await tester.tap(solve);
    await _waitFor(tester, find.text('Simplest answer'));

    expect(find.text('Plot'), findsNothing);
    await _waitFor(tester, find.byKey(const ValueKey('solid-preview-ready')));
    expect(find.byType(SolidPreview), findsOneWidget);
  });
}
