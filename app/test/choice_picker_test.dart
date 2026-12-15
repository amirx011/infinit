// The task picker on the curriculum workbenches carries up to nine localized
// labels. A SegmentedButton split the width between them, so on a phone each
// segment was narrower than a word and the label wrapped one letter per line.
// ChoicePicker lays the options out as wrapping chips instead; these tests pin
// that contract for every topic that has a choice field, at phone and desktop
// widths and in both interface directions.
import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/workbenches/topic_workbench_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<void> _pumpTopic(
  WidgetTester tester, {
  required String id,
  required Locale locale,
  required Size size,
}) async {
  await tester.binding.setSurfaceSize(size);
  addTearDown(() => tester.binding.setSurfaceSize(null));
  final spec = kTopicCatalog[id]!;
  await tester.pumpWidget(
    MaterialApp(
      theme: buildOdeTheme(dark: true),
      home: Directionality(
        textDirection: locale.languageCode == 'fa'
            ? TextDirection.rtl
            : TextDirection.ltr,
        child: Scaffold(
          body: SingleChildScrollView(
            child: TopicWorkbenchPage(
              spec: spec,
              engine: null,
              l10n: L10n(locale),
            ),
          ),
        ),
      ),
    ),
  );
  await tester.pump();
}

/// Every chip must stay one line high. A chip that wraps twice is already
/// 70 dp tall; the character-per-line failure from the screenshots was over
/// 120 dp.
void _expectReadableChips(WidgetTester tester) {
  final chips = find.byType(ChoiceChip);
  expect(chips, findsWidgets);
  for (final element in chips.evaluate()) {
    final box = element.renderObject! as RenderBox;
    expect(
      box.size.height,
      lessThanOrEqualTo(60),
      reason: 'A choice chip grew past one text line and wrapped its label.',
    );
    final label = find.descendant(
      of: find.byElementPredicate((candidate) => candidate == element),
      matching: find.byType(RichText),
    );
    final paragraph = tester.renderObject<RenderParagraph>(label.first);
    expect(
      paragraph.size.height,
      lessThanOrEqualTo(26),
      reason: 'A choice label wrapped onto more than one line.',
    );
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  final topicsWithChoices = kTopicCatalog.entries
      .where((entry) => entry.value.fields.any((field) => field.choices.isNotEmpty))
      .toList();

  test('the catalogue has topics with long task pickers', () {
    expect(topicsWithChoices.length, greaterThan(10));
    expect(
      kTopicCatalog['discrete_graph_paths']!.fields
          .firstWhere((field) => field.choices.isNotEmpty)
          .choices
          .length,
      8,
    );
    expect(
      kTopicCatalog['discrete_graph_structure']!.fields
          .firstWhere((field) => field.choices.isNotEmpty)
          .choices
          .length,
      5,
    );
  });

  for (final locale in const [Locale('fa'), Locale('en')]) {
    for (final size in const [Size(320, 1400), Size(1280, 1400)]) {
      final tag = '${locale.languageCode} ${size.width.toInt()}dp';
      testWidgets('every task label stays on one line ($tag)', (tester) async {
        for (final entry in topicsWithChoices) {
          await _pumpTopic(
            tester,
            id: entry.key,
            locale: locale,
            size: size,
          );
          _expectReadableChips(tester);
        }
      });
    }
  }

  testWidgets('tapping a chip selects it', (tester) async {
    await _pumpTopic(
      tester,
      id: 'discrete_graph_paths',
      locale: const Locale('en'),
      size: const Size(390, 1400),
    );
    final tree = find.widgetWithText(ChoiceChip, 'Spanning tree');
    expect(tester.widget<ChoiceChip>(tree).selected, isFalse);
    await tester.ensureVisible(tree);
    await tester.tap(tree);
    await tester.pump();
    expect(tester.widget<ChoiceChip>(tree).selected, isTrue);
  });

  testWidgets('inline math in a label is typeset, not printed', (tester) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: ChoicePicker<String>(
            options: const [('gaussian', 'Gaussian curvature \$K\$')],
            selected: 'gaussian',
            onSelected: (_) {},
          ),
        ),
      ),
    );
    expect(find.text('Gaussian curvature \$K\$'), findsNothing);
    expect(
      find.textContaining(
        'Gaussian curvature',
        findRichText: true,
      ),
      findsOneWidget,
    );
  });
}
