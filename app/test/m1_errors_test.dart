import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

void main() {
  setUp(() {
    I18n.instance = I18n.fromMaps({
      'fa': {
        'error.singular': 'undefined at x = {point}',
        'error.unknown_function': 'unknown function',
        'error.unavailable': 'could not analyse',
        'note.interpreted_as': 'read as',
        'error.ode.f16': 'no supported form matched',
        'ui.not_solved': 'Not solved',
        'ui.what_we_tried': 'What we tried',
        'ui.first_order_not_matched': 'Checked against these forms:',
        'ui.type.separable': 'Separable',
        'ui.type.bernoulli': 'Bernoulli',
        'ui.type.riccati': 'Riccati',
      },
      'en': {
        'error.singular': 'undefined at x = {point}',
        'error.unknown_function': 'unknown function',
        'error.unavailable': 'could not analyse',
        'note.interpreted_as': 'read as',
        'error.ode.f16': 'no supported form matched',
        'ui.not_solved': 'Not solved',
        'ui.what_we_tried': 'What we tried',
        'ui.first_order_not_matched': 'Checked against these forms:',
        'ui.type.separable': 'Separable',
        'ui.type.bernoulli': 'Bernoulli',
        'ui.type.riccati': 'Riccati',
      },
    });
  });

  tearDown(() {
    I18n.instance = I18n(const {});
  });

  testWidgets('a coded singular error renders a whole translated sentence', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': false,
      'mode': 'integral',
      'error_code': 'singular',
      'error_point': 0,
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: ThemeData(extensions: const [OdeColors.light]),
        home: Scaffold(
          body: ResultView(result: result, l10n: const L10n(Locale('fa'))),
        ),
      ),
    );

    expect(find.text('undefined at x = 0'), findsOneWidget);
  });

  testWidgets('an unknown function uses the catalogue key', (tester) async {
    final result = SolveResult.fromJson({
      'ok': false,
      'mode': 'integral',
      'error_code': 'unknown_function',
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: ThemeData(extensions: const [OdeColors.light]),
        home: Scaffold(
          body: ResultView(result: result, l10n: const L10n(Locale('fa'))),
        ),
      ),
    );

    expect(find.text('unknown function'), findsOneWidget);
  });

  testWidgets('an unsupported first-order form lists what was tried', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': false,
      'mode': 'ode',
      'error_code': 'ode.f16',
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: ThemeData(extensions: const [OdeColors.light]),
        home: Scaffold(
          body: ResultView(result: result, l10n: const L10n(Locale('en'))),
        ),
      ),
    );

    expect(find.text('Not solved'), findsOneWidget);
    expect(find.text('What we tried'), findsOneWidget);
    await tester.tap(find.text('What we tried'));
    await tester.pumpAndSettle();
    expect(find.text('Checked against these forms:'), findsOneWidget);
    expect(find.text('Separable'), findsOneWidget);
    expect(find.text('Bernoulli'), findsOneWidget);
    expect(find.text('Riccati'), findsOneWidget);
  });
}
