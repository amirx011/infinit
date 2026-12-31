// A validation failure must not leave the previous derivative on screen.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/domains/calculus/pages/derivative_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The derivative did not arrive within 8 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('an empty expression clears the previous derivative', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    const l10n = L10n(Locale('en'));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: DerivativePage(engine: NativeEngine.instance, l10n: l10n),
          ),
        ),
      ),
    );
    await tester.pump();

    await tester.tap(find.text(l10n.t('ui.compute_first_derivative')));
    await tester.pump();
    await _waitFor(tester, find.byType(ResultView));
    // On desktop the derivative plot is docked beside the answer and starts
    // sampling immediately; let it finish before clearing the expression.
    await _waitFor(tester, find.byKey(const ValueKey('multi-curve-ready')));

    await tester.enterText(find.byType(TextField).first, '');
    await tester.pump();
    await tester.tap(find.text(l10n.t('ui.compute_first_derivative')));
    await tester.pump();

    expect(find.byType(ResultView), findsNothing);
    expect(find.text(l10n.t('ui.enter_an_expression')), findsOneWidget);
  });
}
