import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/ux/math_editor_field.dart';
import 'package:infinit/src/shared/ux/math_input.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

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
      expect(
        mathInputProblem('sin(x', l10n),
        l10n.t('ui.input_problem_unclosed'),
      );
    });

    test('an extra closing bracket is reported', () {
      expect(mathInputProblem('x+1)', l10n), l10n.t('ui.input_problem_extra'));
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

    expect(find.text(l10n.t('ui.input_problem_unclosed')), findsOneWidget);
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

  test('foreign digits normalize to the ASCII math alphabet', () {
    expect(normalizeMathInput('x+1'), 'x+1');
    expect(normalizeMathInput('\u06F1\u06F2+\u0663\u0664'), '12+34');
    expect(normalizeMathInput('\u0662\u066B\u0665'), '2.5');
    expect(mathInputProblem('\u06F2\u066B\u06F5', l10n), isNull);
  });

  testWidgets('typing Persian digits stores ASCII and previews them', (
    tester,
  ) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.enterText(find.byType(TextField), '\u06F2+\u06F3');
    await tester.pump();
    expect(controller.text, '2+3');

    await tester.pump(const Duration(milliseconds: 400));
    await tester.pump();
    expect(find.byType(MathBlock), findsOneWidget);
    expect(find.text(l10n.t('ui.input_problem_unclosed')), findsNothing);
  });

  testWidgets(
    'swapping the plain controller loads its expression into the 2D editor',
    (tester) async {
      final first = TextEditingController(text: 'x+1');
      final second = TextEditingController(text: 'y + 2');
      addTearDown(first.dispose);
      addTearDown(second.dispose);

      Widget host(TextEditingController controller) => MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MathEditorField(plainController: controller, l10n: l10n),
          ),
        ),
      );

      await tester.pumpWidget(host(first));
      await tester.pump();
      expect(first.text, 'x+1');

      await tester.pumpWidget(host(second));
      await tester.pump();
      expect(second.text, 'y+2');
    },
  );

  testWidgets('the palette inserts a function template', (tester) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.tap(find.byIcon(Icons.functions_rounded));
    await tester.pumpAndSettle();
    // The keypad opens on numbers; the function templates live in their tab.
    await tester.tap(find.text('Functions'));
    await tester.pumpAndSettle();
    expect(find.text('√'), findsOneWidget);

    await tester.tap(find.text('√'));
    await tester.pump();
    expect(controller.text, 'sqrt()');
    expect(controller.selection.baseOffset, 5);
  });

  testWidgets('the keypad opens on numbers and groups the keys in tabs', (
    tester,
  ) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.tap(find.byIcon(Icons.functions_rounded));
    await tester.pumpAndSettle();

    // Numbers first: the common case needs no scrolling.
    expect(find.text('Numbers'), findsOneWidget);
    expect(find.text('7'), findsOneWidget);
    expect(find.text('sin'), findsNothing);

    await tester.tap(find.text('Functions'));
    await tester.pumpAndSettle();
    expect(find.text('sin'), findsOneWidget);
    expect(find.text('7'), findsNothing);

    await tester.tap(find.text('Calculus'));
    await tester.pumpAndSettle();
    expect(find.text('y′'), findsOneWidget);

    await tester.tap(find.text('Symbols'));
    await tester.pumpAndSettle();
    expect(find.text('^'), findsOneWidget);
  });

  testWidgets('a long press inserts the alternate of a key', (tester) async {
    final controller = TextEditingController();
    addTearDown(controller.dispose);
    await tester.pumpWidget(host(controller));

    await tester.tap(find.byIcon(Icons.functions_rounded));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Symbols'));
    await tester.pumpAndSettle();

    // `^` is the common key; `^()` is its long-press alternate, and the
    // cursor lands between the brackets.
    await tester.longPress(find.text('^'));
    await tester.pump();
    expect(controller.text, '^()');
    expect(controller.selection.baseOffset, 2);
  });
}
