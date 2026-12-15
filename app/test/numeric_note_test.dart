// A numeric ODE result carries a catalogue key plus parameters.  Printing the
// key itself showed `ode.n.numeric_second_order` instead of a sentence.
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
      'en': {
        'ode.n.numeric_order': 'Numeric solution with order {order}.',
      },
    });
  });
  tearDown(() => I18n.instance = I18n(const {}));

  testWidgets('a numeric note is translated with its parameters', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': true,
      'mode': 'ode',
      'numeric_only': true,
      'order': 2,
      'numeric_note': 'ode.n.numeric_order',
      'numeric_note_params': {'order': 2},
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ResultView(result: result, l10n: const L10n(Locale('en'))),
          ),
        ),
      ),
    );
    await tester.pump();

    expect(find.text('Numeric solution with order 2.'), findsOneWidget);
    expect(find.textContaining('ode.n.numeric_order'), findsNothing);
  });
}
