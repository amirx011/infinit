import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/workbenches/topic_workbench_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';

/// The 31 curriculum slots that used to render ComingSoonPage.
const _reservedIds = <String>[
  'series_power',
  'series_singular_points',
  'series_frobenius',
  'euler_equations',
  'special_legendre',
  'special_bessel',
  'system_theory',
  'system_complex_eigen',
  'system_fundamental',
  'system_repeated',
  'system_nonhomogeneous',
  'system_rk4',
  'competing_species',
  'liapunov',
  'limit_cycle',
  'chaos_attractor',
  'local_linearization',
  'bvp_two_point',
  'bvp_occurrence',
  'sturm_liouville',
  'bvp_nonhomogeneous',
  'sturm_liouville_singular',
  'bessel_series',
  'orthogonal_series',
  'fourier_convergence',
  'fourier_even_odd',
  'heat_derivation',
  'wave_derivation',
  'heat_other_bc',
  'transcendental',
  'integration_techniques',
];

Future<void> _awaitEngine(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 50; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The native engine did not finish within 5 seconds.');
}

Widget _host(TopicSpec spec) {
  return MaterialApp(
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
  );
}

String _en(String key) => I18n.instance.value('en', key) ?? key;

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  test('the reserved ids are all catalogued', () {
    for (final id in _reservedIds) {
      expect(kTopicCatalog.containsKey(id), isTrue, reason: 'missing $id');
    }
  });

  for (final id in _reservedIds) {
    testWidgets('$id renders its title and fields', (tester) async {
      final spec = kTopicCatalog[id]!;
      await tester.pumpWidget(_host(spec));
      await tester.pump();

      expect(find.text(_en(spec.titleKey)), findsWidgets);
      for (final field in spec.fields) {
        expect(
          find.text(_en(field.labelKey)),
          findsWidgets,
          reason: '$id is missing ${field.labelKey}',
        );
      }
      expect(find.text('Show the answer and steps'), findsOneWidget);
    });
  }

  testWidgets('a late answer does not land on a different workbench', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(_host(kTopicCatalog['discrete_gcd']!));
    await tester.pump();

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await tester.pump();

    // Switching to another workbench abandons the in-flight request.
    await tester.pumpWidget(_host(kTopicCatalog['discrete_genfunc']!));
    await tester.pump();

    for (var attempt = 0; attempt < 20; attempt++) {
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pump();
    }

    expect(find.text('Simplest answer'), findsNothing);
    expect(find.text('Show the answer and steps'), findsOneWidget);
  });

  // One run per module family proves the workbench renders the answer, the
  // numeric evidence and the engine tables, not just the input form.
  testWidgets('a recurrence page solves a Master theorem instance', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(_host(kTopicCatalog['discrete_recurrence']!));
    await tester.pump();

    await tester.tap(find.text(_en('topic.choice.master')));
    await tester.pump();
    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Simplest answer'));
    await tester.pump();

    expect(find.text('Simplest answer'), findsOneWidget);
    expect(
      find.byWidgetPredicate(
        (widget) =>
            widget is RichText && widget.text.toPlainText().contains('Θ'),
      ),
      findsWidgets,
    );
  });

  testWidgets('a t test page draws the rejection region', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(_host(kTopicCatalog['prob_ttest']!));
    await tester.pump();

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pump();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Simplest answer'));
    await tester.pump();
    expect(find.text('Plot'), findsNothing);
    expect(find.byType(RejectionRegionChart), findsOneWidget);

    // Editing the raw data after solving must not recompute df for the chart
    // while the answer still advertises the previous statistic and critical
    // value.  Five observations gave df = 4; two must not shrink the drawn
    // t density to df = 1 until the workbench is solved again.
    final chartBefore = tester.widget<RejectionRegionChart>(
      find.byType(RejectionRegionChart),
    );
    expect(chartBefore.df, 4);
    final dataField = find.byWidgetPredicate(
      (w) => w is TextField && w.controller?.text == '1,2,3,4,5',
    );
    expect(dataField, findsOneWidget);
    await tester.enterText(dataField, '1,2');
    await tester.pump();
    final chartAfter = tester.widget<RejectionRegionChart>(
      find.byType(RejectionRegionChart),
    );
    expect(chartAfter.df, 4);
  });

  for (final id in <String>[
    'series_power',
    'system_theory',
    'bvp_two_point',
    'heat_derivation',
    'transcendental',
  ]) {
    testWidgets('$id runs and shows the answer', (tester) async {
      await tester.binding.setSurfaceSize(const Size(1200, 2400));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      final spec = kTopicCatalog[id]!;
      await tester.pumpWidget(_host(spec));
      await tester.pump();

      final button = find.text('Show the answer and steps');
      await tester.ensureVisible(button);
      await tester.pump();
      await tester.tap(button);
      await _awaitEngine(tester, find.text('Simplest answer'));
      await tester.pump();

      expect(find.text('Simplest answer'), findsOneWidget);
      expect(find.text(_en('ui.computed_results')), findsWidgets);
    });
  }
}
