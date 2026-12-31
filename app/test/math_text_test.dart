import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Widget _host(Widget child, {bool rtl = false}) => MaterialApp(
  home: Directionality(
    textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
    child: Scaffold(body: Center(child: child)),
  ),
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('plain prose stays a plain Text', (tester) async {
    await tester.pumpWidget(_host(const MathText('no mathematics here')));
    expect(find.text('no mathematics here'), findsOneWidget);
    expect(find.byType(Math), findsNothing);
  });

  testWidgets('an inline fraction becomes a typeset formula', (tester) async {
    await tester.pumpWidget(
      _host(const MathText(r'a fraction $\frac{1}{2}$ inside a sentence')),
    );
    // The sentence is still there, but the fraction is a Math widget.
    expect(find.byType(Math), findsOneWidget);
    final math = tester.widget<Math>(find.byType(Math));
    expect(math.mathStyle, MathStyle.text);
    expect(find.textContaining('a fraction'), findsOneWidget);
    expect(find.textContaining('inside a sentence'), findsOneWidget);
  });

  testWidgets('display math uses the display style', (tester) async {
    await tester.pumpWidget(_host(const MathText(r'$$\int_0^1 x\,dx$$')));
    final math = tester.widget<Math>(find.byType(Math));
    expect(math.mathStyle, MathStyle.display);
  });

  testWidgets('two formulas in one sentence are both typeset', (tester) async {
    await tester.pumpWidget(_host(const MathText(r'$x$ and $y$')));
    expect(find.byType(Math), findsNWidgets(2));
  });

  testWidgets('invalid TeX falls back to readable text', (tester) async {
    await tester.pumpWidget(_host(const MathText(r'broken $\frac{1}{$ here')));
    // The Math widget shows the raw TeX instead of throwing.
    expect(find.text(r'\frac{1}{'), findsOneWidget);
  });

  testWidgets('right-to-left prose keeps the formula isolated', (tester) async {
    // Persian letters built from code points keep this source file free of
    // literal Arabic script (the i18n guard forbids it outside the catalogue).
    final rtl = String.fromCharCodes([0x645, 0x642, 0x62F, 0x627, 0x631]);
    await tester.pumpWidget(
      _host(MathText('$rtl \$\\frac{1}{2}\$ $rtl'), rtl: true),
    );
    expect(find.byType(Math), findsOneWidget);
    expect(
      Directionality.of(tester.element(find.byType(Math))),
      TextDirection.ltr,
    );
  });

  test('inline math keeps delimiters but drops their sizing hints', () {
    expect(
      inlineSafeMath(r'\frac{4xy}{\left(x^{2} + 1\right)}'),
      r'\frac{4xy}{(x^{2} + 1)}',
    );
    expect(
      inlineSafeMath(r'\left\{x\right\} \middle| \left. y \right.'),
      r'\{x\} |  y ',
    );
    // Arrows and other commands that merely start with "left"/"right" survive.
    expect(
      inlineSafeMath(r'x \rightarrow y \leftarrow z \Leftrightarrow w'),
      r'x \rightarrow y \leftarrow z \Leftrightarrow w',
    );
  });

  test('safe math fills an empty matrix so layout has a cell', () {
    expect(
      safeMath(r'\det\left(\begin{bmatrix}\end{bmatrix}\right)'),
      r'\det\left(\begin{bmatrix}\phantom{0}\end{bmatrix}\right)',
    );
    expect(
      safeMath(r'\begin{array}{ll}\end{array}'),
      r'\begin{array}{ll}\phantom{0}\end{array}',
    );
    const full = r'\begin{bmatrix}1 & 2\\ 3 & 4\end{bmatrix}';
    expect(safeMath(full), full);
  });

  testWidgets('an empty matrix from a half-typed preview lays out', (
    tester,
  ) async {
    await tester.pumpWidget(
      _host(
        Theme(
          data: buildOdeTheme(dark: false),
          child: MathBlock(
            math: ExView(
              plain: 'det([[',
              pretty: 'det([[',
              latex: r'\det\left(\begin{bmatrix}\end{bmatrix}\right)',
            ),
          ),
        ),
      ),
    );
    expect(tester.takeException(), isNull);
    expect(find.byType(Math), findsOneWidget);
  });

  testWidgets('display math with an empty matrix does not throw', (
    tester,
  ) async {
    await tester.pumpWidget(
      _host(const MathText(r'$$\begin{bmatrix}\end{bmatrix}$$')),
    );
    expect(tester.takeException(), isNull);
    expect(find.byType(Math), findsOneWidget);
  });

  test('spoken math expands comparisons without leaving command letters', () {
    expect(spokenMath(r'x \leq 2'), 'x less or equal 2');
    expect(spokenMath(r'x \le 2'), 'x less or equal 2');
    expect(spokenMath(r'x \geq 2'), 'x greater or equal 2');
    expect(spokenMath(r'x \ge 2'), 'x greater or equal 2');
    expect(spokenMath(r'x \neq 2'), 'x not equal 2');
    // `\left` and `\rightarrow` must not be read as `\le` + letters.
    expect(spokenMath(r'\left\{x\right\}'), 'x');
    expect(spokenMath(r'x \rightarrow \infty'), 'x tends to infinity');
  });

  test('spoken math reads the operands of fractions and roots', () {
    expect(spokenMath(r'\frac{1}{2}'), '1 over 2');
    expect(spokenMath(r'\sqrt{x+1}'), 'root of x+1');
    expect(spokenMath(r'\sin x + \cos x'), 'sine x + cosine x');
    expect(spokenMath(r'90^{\circ}'), '90 degrees');
  });

  test('spoken math recurses into nested fractions', () {
    expect(spokenMath(r'\frac{\frac{a}{b}}{c}'), 'a over b over c');
  });

  test('spoken math keeps the index of an n-th root', () {
    expect(spokenMath(r'\sqrt[3]{x}'), '3 root of x');
  });

  testWidgets('a bracketed fraction renders in the text style', (tester) async {
    await tester.pumpWidget(
      _host(
        const MathText(r'inline $\frac{4xy}{\left(x^{2} + 1\right)}$ here'),
      ),
    );
    expect(tester.takeException(), isNull);
    final math = tester.widget<Math>(find.byType(Math));
    expect(math.mathStyle, MathStyle.text);
  });

  testWidgets('tapping an inline formula opens the enlarged view', (
    tester,
  ) async {
    await tester.pumpWidget(_host(const MathText(r'see $\frac{1}{2}$ here')));
    await tester.tapAt(tester.getCenter(find.byType(Math)));
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsOneWidget);
    expect(find.text('Enlarge formula'), findsOneWidget);
    // The dialog renders the same formula again at display size.
    final maths = tester.widgetList<Math>(find.byType(Math)).toList();
    expect(maths.length, 2);
    expect(maths.last.mathStyle, MathStyle.display);
  });
}
