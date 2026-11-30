import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/native_engine.dart';
import 'package:infinit/src/theme.dart';
import 'package:infinit/src/ux/math_input.dart';
import 'package:infinit/src/widgets.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  late L10n l10n;
  setUpAll(() async {
    I18n.instance = await I18n.load();
    l10n = const L10n(Locale('en'));
  });

  group('structural warnings', () {
    test('empty text is not a problem', () {
      expect(mathInputProblem('   ', l10n), isNull);
    });

    test('balanced brackets pass', () {
      expect(mathInputProblem('sin(x)+sqrt(x^2+1)', l10n), isNull);
    });

    test('an unclosed bracket is reported', () {
      expect(mathInputProblem('sin(x', l10n), l10n.t('ui.input_problem_unclosed'));
    });

    test('an extra closing bracket is reported', () {
      expect(
        mathInputProblem('x+1)', l10n),
        l10n.t('ui.input_problem_extra'),
      );
    });

    test('a trailing operator is reported', () {
      expect(
        mathInputProblem('x +', l10n),
        l10n.t('ui.input_problem_trailing'),
      );
    });

    test('a dangling decimal point is reported', () {
      expect(
        mathInputProblem('1 + .', l10n),
        l10n.t('ui.input_problem_decimal'),
      );
      expect(mathInputProblem('0.5', l10n), isNull);
    });
  });

  Widget host(TextEditingController controller) => MaterialApp(
    theme: buildOdeTheme(dark: false),
    home: Scaffold(
      body: SingleChildScrollView(
        child: MathInputField(
          controller: controller,
          l10n: l10n,
          engine: NativeEngine.instance,
          hint: 'expression',
        ),
      ),
    ),
  );

  testWidgets('warns while typing an incomplete expression', (tester) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.enterText(find.byType(TextField), 'sin(');
    await tester.pump();

    expect(
      find.text(l10n.t('ui.input_problem_unclosed')),
      findsOneWidget,
    );
  });

  testWidgets('previews what the engine understood', (tester) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.enterText(find.byType(TextField), 'x^2 + 1');
    await tester.pump(const Duration(milliseconds: 400));
    await tester.pump();

    expect(find.text(l10n.t('ui.preview')), findsOneWidget);
    expect(find.byType(MathBlock), findsOneWidget);
  });

  testWidgets('the palette inserts a function template', (tester) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.tap(find.byIcon(Icons.functions_rounded));
    await tester.pumpAndSettle();
    expect(find.text('√'), findsOneWidget);

    await tester.tap(find.text('√'));
    await tester.pump();
    expect(controller.text, 'sqrt()');
    expect(controller.selection.baseOffset, 5);
  });
}
