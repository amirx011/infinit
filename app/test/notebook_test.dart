import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/pages/notebook_page.dart';
import 'package:infinit/src/theme.dart';

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('the notebook opens with its example cells and adds one', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: const Scaffold(
          body: SingleChildScrollView(
            child: NotebookPage(engine: null, l10n: L10n(Locale('en'))),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    // The example notebook defines a function, uses its derivative, then adds
    // a variable definition and reads it in the last cell.
    expect(find.widgetWithText(TextField, 'f(x) := x^3 - 3*x'), findsOneWidget);
    expect(find.widgetWithText(TextField, 'a := 2'), findsOneWidget);
    expect(find.text('Add a cell'), findsOneWidget);

    final before = find.byType(TextField).evaluate().length;
    await tester.ensureVisible(find.text('Add a cell'));
    await tester.tap(find.text('Add a cell'));
    await tester.pump();
    expect(find.byType(TextField).evaluate().length, before + 1);
  });
}
