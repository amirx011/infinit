// Gap-fill workbenches added for the discrete/statistics/geometry plan.
//
// Each topic is opened from the shipped catalogue with its default example and
// must reach the final answer step, so a new engine topic that never appears in
// the app (or a page that throws before solving) fails the gate.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/app/shell/navigation/page_ids.dart';
import 'package:infinit/src/shared/workbenches/topic_workbench_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';

/// Every workbench added by the plan, with the page index it is routed on.
const _gapFillTopics = <String, int>{
  'discrete_gcd': 264,
  'discrete_genfunc': 265,
  'discrete_group': 266,
  'prob_joint': 267,
  'prob_expectation': 268,
  'prob_more_distributions': 269,
  'prob_estimation': 270,
  'prob_tests_proportion': 271,
  'prob_regression_multiple': 272,
  'geom_conic_properties': 273,
  'geom_riemann_metric': 274,
};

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

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  for (final entry in _gapFillTopics.entries) {
    final id = entry.key;

    test('$id is catalogued and routed', () {
      expect(kTopicCatalog.containsKey(id), isTrue, reason: 'missing $id');
      expect(kTopicPages[entry.value], id);
    });

    testWidgets('$id solves its default example', (tester) async {
      await tester.binding.setSurfaceSize(const Size(1200, 2400));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      final spec = kTopicCatalog[id]!;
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

      expect(
        find.text(I18n.instance.value('en', spec.titleKey) ?? spec.titleKey),
        findsWidgets,
      );

      final button = find.text('Show the answer and steps');
      await tester.ensureVisible(button);
      await tester.pump();
      await tester.tap(button);
      await _awaitEngine(tester, find.text('Simplest answer'));
      await tester.pump();

      expect(find.text('Simplest answer'), findsOneWidget);
    });
  }
}
