# Flutter integration notes (for the developer)

The Dart snippets below are sketches: they have not been compiled or run. In infinit the real implementation is `app/lib/src/shared/widgets/math_text.dart` (`MathText`, `MathBlock`, `inlineSafeMath`); read that before copying anything.

## Contents
1. Who is who (TeX, LaTeX, KaTeX, MathJax, flutter_math)
2. Why LaTeX often "doesn't render"
3. Parsing pipeline
4. Rendering sketch
5. Test harness: find which commands the app really supports

## 1. Who is who

| Name | What it is | Where it comes from |
|---|---|---|
| **TeX** | A typesetting program with a math language | Donald Knuth, from the late 1970s, because he was unhappy with how his books were typeset |
| **LaTeX** | A set of macros on top of TeX; the `\frac`, `\int`, `$…$` syntax people usually mean by "LaTeX" | Leslie Lamport, early 1980s (releases in 1984 and 1985) |
| **MathJax** | A JavaScript library that renders LaTeX math in browsers; broad coverage | Web era, 2010s; used by Wikipedia and many sites |
| **KaTeX** | A fast JavaScript renderer for a large subset of LaTeX math | Khan Academy, started 2013, open-sourced 2014 |
| **flutter_math / flutter_math_fork** | A Dart port of KaTeX's parser plus its own Flutter renderer; the fork exists because the original was not being maintained | Community; the fork keeps compatibility with newer Flutter |

Important: none of these is "the math symbols". They are **a language for writing math (LaTeX)** and **programs that draw it**. The model writes LaTeX text; the app must parse it and draw it.

## 2. Why LaTeX often "doesn't render"

Check these in order:

1. **Delimiters passed to the renderer.** `Math.tex(r'$\nabla f$')` fails; pass `\nabla f` without the dollar signs.
2. **Markdown runs first and damages the math.** A Markdown widget treats `_` and `*` as emphasis and eats backslashes (`\\`, `\_`, `\{`). Extract math **before** Markdown, replace it with placeholders, and put the renderer back afterward.
3. **Not a raw string.** In Dart, `'\frac'` is not what you want, because `\f` is an escape character. Use `r'\frac{a}{b}'`, or double the backslashes.
4. **No splitting at all.** Showing the whole answer in one `Text` widget will never render math; the text must be split into text and math spans.
5. **Wrong delimiters from the model.** The model may output `\( … \)` or `\[ … \]`. The skill asks for `$…$` / `$$…$$`; the parser can also accept the other two if you want.
6. **Unsupported command.** The renderer throws a parse error. Always set `onErrorFallback` so errors are visible (see below), instead of an empty box.
7. **Fonts missing.** Older `flutter_math` versions required declaring the KaTeX fonts in `pubspec.yaml`. Check the fork's README for whether that is still needed. Missing fonts show boxes or wrong glyphs.
8. **Platform.** The README of the package says that only Android was tested at one point, and that Flutter Web with the CanvasKit backend might break. Those notes may be out of date, so test on every target you ship (Android, iOS, web, desktop).
9. **Right-to-left layout.** In a Persian (RTL) app, wrap each formula in `Directionality(textDirection: TextDirection.ltr, ...)`.

## 3. Parsing pipeline

1. Receive the model's text.
2. Find display math (`$$…$$`) first, then inline math (`$…$`), and replace each with a placeholder such as `§§MATH0§§` (keep a list of the TeX strings).
3. Run Markdown (or your normal text rendering) on the text with placeholders.
4. When building widgets, replace each placeholder with a math widget.

If you do not use Markdown at all, step 2 and 4 collapse into splitting by a regular expression, as below.

## 4. Rendering sketch

```dart
import 'package:flutter/widgets.dart';
import 'package:flutter_math_fork/flutter_math.dart';

final _mathRe = RegExp(r'\$\$(.+?)\$\$|\$(.+?)\$', dotAll: true);

Widget mathWidget(String tex, TextStyle style, {required bool display}) {
  return Directionality(
    textDirection: TextDirection.ltr,
    child: Math.tex(
      tex.trim(),
      mathStyle: display ? MathStyle.display : MathStyle.text,
      textStyle: style,
      onErrorFallback: (err) => Text(
        tex, // show the raw TeX so a failure is visible
        style: style.copyWith(color: const Color(0xFFB00020)),
      ),
    ),
  );
}

List<InlineSpan> buildSpans(String input, TextStyle style) {
  final spans = <InlineSpan>[];
  var last = 0;
  for (final m in _mathRe.allMatches(input)) {
    if (m.start > last) {
      spans.add(TextSpan(text: input.substring(last, m.start), style: style));
    }
    final display = m.group(1) != null;
    final tex = (m.group(1) ?? m.group(2))!;
    spans.add(WidgetSpan(
      alignment: PlaceholderAlignment.middle,
      child: mathWidget(tex, style, display: display),
    ));
    last = m.end;
  }
  if (last < input.length) {
    spans.add(TextSpan(text: input.substring(last), style: style));
  }
  return spans;
}
```

Notes:
- Display equations look better as their own block (`Center` + horizontal `SingleChildScrollView`) than as an inline `WidgetSpan`. Split the text at `$$…$$` into separate widgets in a `Column`.
- Wide formulas can overflow on phones; wrap them in a horizontal `SingleChildScrollView`.

## 5. Test harness: find what the app really supports

The renderer is a port, so the only reliable list of supported commands is the
one you test yourself. In infinit, add the case to
`app/test/math_text_test.dart` instead of building a debug screen: it already
pumps `MathText` in LTR and RTL and checks `MathStyle`, fallback text and
`inlineSafeMath`. The snippet below is the standalone version of the same idea.

```dart
const testCases = <String>[
  r'\int_a^b f(x)\,dx',
  r'\iint_D f\,dA',
  r'\oint_C \vec{F}\cdot d\vec{r}',
  r'\nabla f',
  r'\nabla\cdot\vec{F}',
  r'\nabla\times\vec{F}',
  r'\frac{\partial f}{\partial x}',
  r'\lim_{x\to 0}\frac{\sin x}{x}',
  r'\sum_{i=1}^{n} i',
  r'\begin{pmatrix} a & b \\ c & d \end{pmatrix}',
  r'\begin{cases} x & x\ge 0 \\ -x & x<0 \end{cases}',
  r'\begin{aligned} a &= b \\ c &= d \end{aligned}',
  r'\mathbb{R}\ \mathcal{L}\ \mathfrak{g}',
  r'\alpha\beta\gamma\Delta\Omega',
  // add the rest from symbols.md, one per line
];
```

Render each with `onErrorFallback` showing the TeX in red. Then bring the list of failed commands back to the skill: add them to the **avoid** list, and add the successful ones to the **Verified in the app** section of `SKILL.md`. Do the test on every platform you ship, since results may differ.
