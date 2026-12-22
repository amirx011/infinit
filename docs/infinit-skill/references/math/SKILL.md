---
name: math-notation-flutter
description: Rules for writing math so it renders correctly in a Flutter app that uses a KaTeX-style LaTeX renderer (flutter_math_fork). Use this skill whenever a response contains ANY math notation or symbols — integrals, gradient (∇), partial derivatives (∂, «رُند»), limits, sums, matrices, vectors, Greek letters, sets, logic, fractions, roots, equations, differential equations, physics or engineering formulas, units with math — in any language, including Persian (فرمول، معادله، انتگرال، مشتق جزئی، گرادیان، ماتریس). Use it even if the user does not mention LaTeX or rendering. Do not use it for plain arithmetic in a sentence (e.g. "2 + 2 = 4") unless symbols are involved.
---

# Math notation for a Flutter (KaTeX-based) renderer

## Why this skill exists

The app renders math with `flutter_math_fork`, whose parser is a Dart port of KaTeX's. That means:

- It understands **a LaTeX math subset**, not full LaTeX. There is no `\documentclass`, no packages, no TikZ.
- It needs **raw TeX** (no `$` delimiters) passed to `Math.tex(...)`. The app is responsible for finding the math inside the text and splitting it out.
- If the model's output does not follow a predictable format, the app cannot find the math, and the user sees raw backslashes.

So this skill defines an **output contract**: write math in a fixed, predictable format using only commands the renderer is expected to support.

> The app extracts math with `$…$` (inline) and `$$…$$` (display) — that is what
> `MathText` in `app/lib/src/shared/widgets/math_text.dart` implements. If the delimiters change,
> update rule 2 below. See `flutter-integration.md` for the Dart side.

## Output contract

1. **Write math in LaTeX, KaTeX-compatible subset only.** Use standard commands from `symbols.md`. Never invent commands.
2. **Delimiters:**
   - Inline: `$ ... $` (example: `$\nabla f$`).
   - Display (own line, centered): `$$ ... $$` on separate lines, with a blank line before and after.
   - Do not use `\( \)`, `\[ \]`, `\begin{equation}`, or bare LaTeX without delimiters.
3. **Never put renderable math inside code blocks or backticks.** Code fences and backticks mean "show literally", so the formula will not be rendered. Use code blocks only when the user asks to see the LaTeX source.
4. **One expression per pair of delimiters.** Do not wrap a whole sentence in `$…$`. Keep words outside the math.
5. **No Persian (or other non-Latin) words inside math.** KaTeX's own fonts do not cover them well. Put the words in the surrounding sentence, and keep only symbols and Latin letters inside `$…$`. If a label is needed inside a formula, use `\text{...}` with English or a Latin abbreviation, or restructure the sentence.
6. **Math is always left-to-right,** even inside a Persian sentence. Put display equations on their own line. For inline math inside Persian text, keep it short (a symbol or a small expression), because direction mixing is fragile.
7. **Escape LaTeX special characters** inside math: `\%`, `\&`, `\#`, `\_`, `\{`, `\}`, `\$`.
8. **Multi-line equations:** use `aligned` (inside `$$…$$`), not `align`: `\begin{aligned} a &= b \\ c &= d \end{aligned}`. Do not use `equation`, `eqnarray`, `split`, or numbering commands.
9. **Do not use anything in the "avoid" list** below unless it appears in the app's verified list.
10. **Do not mix Unicode symbols into math** (write `\partial`, not `∂`, inside `$…$`). Outside math, a lone Unicode symbol in running text (like "the ∇ operator") is acceptable only if no formula is involved, but prefer `$\nabla$`.

## The symbols the user asked about

| Meaning | LaTeX | Example |
|---|---|---|
| Integral | `\int`, `\iint`, `\iiint`, `\oint` | `$\int_a^b f(x)\,dx$` |
| Gradient (nabla) | `\nabla` | `$\nabla f$` |
| Divergence, curl | `\nabla\cdot`, `\nabla\times` | `$\nabla\cdot\vec{F}$`, `$\nabla\times\vec{F}$` |
| Laplacian | `\nabla^2`, `\Delta` | `$\nabla^2 u$` |
| Partial derivative (رُند) | `\partial` | `$\frac{\partial f}{\partial x}$` |
| Ordinary derivative | `\frac{dy}{dx}`, `y'` | `$\frac{dy}{dx}$` |
| Limit | `\lim_{x \to a}` | `$\lim_{x \to 0} \frac{\sin x}{x}$` |
| Sum / product | `\sum`, `\prod` | `$\sum_{i=1}^{n} i$` |
| Vector | `\vec{v}`, `\mathbf{v}` | `$\vec{F}$` |

The complete list (Greek, operators, relations, sets, logic, arrows, accents, delimiters, environments) is in `symbols.md`. Read it when the response needs a symbol not in the table above.

## "All symbols" — what is and isn't possible

The goal is to cover every symbol a student or engineer normally needs. It is not honest to promise literally every symbol:

- KaTeX supports a large part of LaTeX math, but not all of it.
- `flutter_math_fork` ports KaTeX's parser with "almost full features" and some differences, so a command can be valid in KaTeX and still fail in the app.
- Anything outside `symbols.md` should be treated as **unverified**.

### Fallback ladder (when a symbol may not render)

1. Use the standard command from `symbols.md`.
2. If the app reports it unsupported, use an equivalent: compose it from supported pieces (for example `\operatorname{curl}` instead of a special curl symbol), or use `\mathrm{...}`.
3. If there is still no way, describe it in words next to a simpler formula, and say once, briefly, that the symbol may not display.
4. Never silently substitute a different symbol that changes the meaning.

### Avoid unless verified in the app

`\cancel`, `\boxed`, `\color`, `\colorbox`, `\tag`, `\href`, `\url`, `\includegraphics`, `\html*`, `\ce` (chemistry, needs an extension), `\begin{CD}`, `\def`, `\newcommand`, `\renewcommand`, `\oiint`, `\oiiint`, `\mathclap`, `\begin{align}` (use `aligned`).

### Verified in the app

Real render coverage in `app/test/math_text_test.dart`: `\frac{1}{2}`,
`\int_0^1 x\,dx`, superscripts, and an inline fraction with `\left…\right`
(the wrapper strips the sizing commands first). The same file unit-tests that
`inlineSafeMath` keeps `\rightarrow`, `\leftarrow` and `\Leftrightarrow`
intact while removing `\left`, `\right` and `\middle`; it does not render
those arrows.

That is a smoke set, not a coverage claim. For a new command, add a case to
that test (or a scratch widget test), run `flutter test`, and only then put the
command in user-facing copy or study notes. Outside infinit, use the
harness described in `flutter-integration.md`.

### infinit rendering notes

- `MathText` splits display math (`$$…$$`) first, then inline (`$…$`). Inline
  formulas render as `MathStyle.text`, display as `MathStyle.display`; prose
  with no delimiters stays a plain `Text` and costs nothing.
- Inline formulas and every `MathBlock` go through `inlineSafeMath`, which
  deletes `\left`, `\right` and `\middle` but keeps the bracket characters.
  `\left( … \right)` still shows `( … )`, just without auto-sizing. Display
  math rendered through `MathText` keeps them; `MathBlock` strips them even
  there. The reason is a `flutter_math_fork` 0.7.4 layout assertion for
  `\left`/`\right` inside a script-style fraction, not a style preference.
- A parse error is not fatal: `onErrorFallback` shows the raw TeX in
  `DejaVu Sans Mono` (with `Vazirmatn` as fallback). That makes a typo visible
  in the UI; it is not permission to ship invalid TeX.
- Each formula is isolated in an LTR `Directionality`, with LRM marks on both
  sides when the page is RTL. Keep display formulas on their own line; a long
  formula inside a Persian sentence is still fragile.
- Mathematics stays in ASCII digits even when the reader enables Persian
  digits (`DigitStyle`). Prose numbers follow the setting, formulas do not, so
  a formula and its copyable form always agree.
- Do not put Persian (or other non-Latin) words inside `$…$`, even though the
  font fallback might draw them. Put the word in the sentence and keep the
  formula symbolic.

## Examples

**Calculus, display:**

Fundamental theorem of calculus:

$$
\int_a^b f'(x)\,dx = f(b) - f(a)
$$

**Gradient and partial derivatives:**

The gradient of a scalar field is $\nabla f = (\frac{\partial f}{\partial x}, \frac{\partial f}{\partial y}, \frac{\partial f}{\partial z})$.

**Matrix:**

$$
A = \begin{pmatrix} a & b \\ c & d \end{pmatrix}, \qquad \det A = ad - bc
$$

**Inside a Persian sentence** (words outside, symbols inside):

اگر $f(x,y)$ مشتق جزئی پیوسته داشته باشد، آنگاه $\nabla f$ بردار گرادیان است.

**Wrong, and why:**

- `` `\int_a^b f(x)\,dx` `` — in backticks, so it will not render.
- `$ \int_a^b f(x) dx = مساحت $` — Persian word inside math.
- `\[ \nabla f \]` — wrong delimiters for this app.
- `$∫ f dx$` — Unicode symbol inside math; write `\int`.

## Pre-send checklist

1. Every formula is inside `$…$` or `$$…$$`, and none is inside backticks or a code fence?
2. Only commands from `symbols.md` are used, with nothing invented?
3. No Persian or other non-Latin words inside math?
4. Multi-line equations use `aligned`?
5. Special characters (`%`, `_`, `&`, `#`) are escaped inside math?
6. Display equations are on their own lines with blank lines around them?
7. Anything on the "avoid" list is either removed or explained?
8. Inline formulas still read correctly without `\left`/`\right` auto-sizing?
9. Math uses ASCII digits, and no Persian word sits inside `$…$`?
