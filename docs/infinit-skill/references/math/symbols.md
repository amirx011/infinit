# Symbol reference (KaTeX-compatible LaTeX)

Every entry is a command from KaTeX's supported-functions list, written the way it should appear inside `$…$` or `$$…$$`. Entries are **expected** to work in `flutter_math_fork` (a KaTeX port) but are not individually verified. In infinit, extend `app/test/math_text_test.dart`; the harness in `flutter-integration.md` is for other checkouts.

## Contents
1. Greek letters
2. Calculus and analysis
3. Operators
4. Relations
5. Arrows
6. Sets, logic, number sets
7. Functions and named operators
8. Accents, vectors, fonts
9. Structures: fractions, roots, limits, big operators
10. Delimiters
11. Dots and spacing
12. Environments (matrices, cases, aligned)
13. Special characters and units

## 1. Greek letters

- Lowercase: `\alpha \beta \gamma \delta \epsilon \varepsilon \zeta \eta \theta \vartheta \iota \kappa \lambda \mu \nu \xi \pi \varpi \rho \varrho \sigma \varsigma \tau \upsilon \phi \varphi \chi \psi \omega`
- Uppercase: `\Gamma \Delta \Theta \Lambda \Xi \Pi \Sigma \Upsilon \Phi \Psi \Omega`
- Uppercase letters that look like Latin ones (A, B, E, Z, H, I, K, M, N, O, P, T, X) are just typed as Latin letters.

## 2. Calculus and analysis

| Meaning | LaTeX |
|---|---|
| Integral | `\int`, `\int_a^b`, `\int_{-\infty}^{\infty}` |
| Double, triple integral | `\iint`, `\iiint` |
| Closed-path integral | `\oint` |
| Differential | `\mathrm{d}x`, `dx` (use `\,` before it: `f(x)\,dx`) |
| Partial derivative | `\partial`, `\frac{\partial f}{\partial x}`, `\frac{\partial^2 f}{\partial x^2}`, `\frac{\partial^2 f}{\partial x \partial y}` |
| Nabla / gradient | `\nabla`, `\nabla f` |
| Divergence | `\nabla \cdot \vec{F}` |
| Curl | `\nabla \times \vec{F}` |
| Laplacian | `\nabla^2 f`, `\Delta f` |
| Derivative | `\frac{dy}{dx}`, `y'`, `y''`, `\dot{x}`, `\ddot{x}` |
| Limit | `\lim_{x \to a}`, `\lim_{n \to \infty}` |
| Infinity | `\infty` |
| Sum, product | `\sum_{i=1}^{n}`, `\prod_{i=1}^{n}` |
| Big union/intersection | `\bigcup`, `\bigcap` |
| Little-o, big-O | `o(x)`, `\mathcal{O}(n)` |
| Evaluate at | `\left. f(x) \right|_{a}^{b}` |

## 3. Operators

`\pm \mp \times \div \cdot \ast \star \circ \bullet \oplus \ominus \otimes \oslash \odot \cap \cup \setminus \wedge \vee \neg \land \lor \lnot \uplus \sqcap \sqcup \dagger \ddagger`

Square and nth roots: `\sqrt{x}`, `\sqrt[n]{x}`.

## 4. Relations

`= \neq \ne < > \leq \le \geq \ge \ll \gg \approx \sim \simeq \cong \equiv \propto \parallel \perp \mid \nmid \in \notin \ni \subset \subseteq \supset \supseteq \nsubseteq \not\subset`

Definitions: `\coloneqq` may not be supported; prefer `:=`.

## 5. Arrows

`\to \rightarrow \leftarrow \leftrightarrow \Rightarrow \Leftarrow \Leftrightarrow \iff \implies \impliedby \mapsto \longrightarrow \Longrightarrow \longleftarrow \uparrow \downarrow \updownarrow \hookrightarrow \rightleftharpoons`

Arrows with labels: `\xrightarrow{f}`, `\xleftarrow{g}` (verify in the app).

## 6. Sets, logic, number sets

- Quantifiers: `\forall \exists \nexists`
- Sets: `\emptyset \varnothing \in \notin \subset \subseteq \cup \cap \setminus`
- Number sets: `\mathbb{N} \mathbb{Z} \mathbb{Q} \mathbb{R} \mathbb{C}`
- Logic: `\land \lor \neg \implies \iff \therefore \because \top \bot \vdash \models`
- Misc: `\aleph \hbar \ell \Re \Im \wp \angle \triangle \square`

## 7. Functions and named operators

`\sin \cos \tan \cot \sec \csc \arcsin \arccos \arctan \sinh \cosh \tanh \log \ln \lg \exp \det \dim \gcd \min \max \sup \inf \lim \limsup \liminf \ker \deg \arg \Pr \hom`

Custom named operators: `\operatorname{curl}`, `\operatorname{div}`, `\operatorname{grad}`, `\operatorname{tr}`, `\operatorname{rank}`, `\operatorname{Var}`.

## 8. Accents, vectors, fonts

- Accents: `\hat{x} \bar{x} \tilde{x} \dot{x} \ddot{x} \vec{v} \check{x} \breve{x} \acute{x} \grave{x}`
- Wide: `\widehat{AB} \widetilde{AB} \overline{AB} \underline{AB} \overrightarrow{AB} \overleftarrow{AB}`
- Braces: `\overbrace{a+b}^{n}`, `\underbrace{a+b}_{n}`
- Fonts: `\mathbf{v}` (bold), `\boldsymbol{\alpha}` (bold Greek), `\mathrm{d}` (upright), `\mathit{}`, `\mathbb{R}`, `\mathcal{L}`, `\mathfrak{g}`, `\mathsf{}`, `\mathtt{}`, `\mathscr{}`
- Text inside math: `\text{if } x > 0` (Latin text only)

## 9. Structures

- Fractions: `\frac{a}{b}`, `\dfrac{a}{b}` (display size), `\tfrac{a}{b}` (text size)
- Binomial: `\binom{n}{k}`
- Powers, indices: `x^2`, `x_i`, `x_i^2`, `x^{n+1}`, `x_{i,j}`
- Limits placement: `\sum\limits_{i=1}^{n}`, `\lim\limits_{x \to 0}`
- Stacking: `\overset{!}{=}`, `\underset{x}{\max}`, `\stackrel{def}{=}`

## 10. Delimiters

- Auto-sized: `\left( \right)`, `\left[ \right]`, `\left\{ \right\}`, `\left| \right|`, `\left\| \right\|`, `\left\langle \right\rangle`, `\left\lfloor \right\rfloor`, `\left\lceil \right\rceil`
- In infinit, inline formulas and `MathBlock` delete `\left`/`\right` before
  rendering (the bracket characters stay), so do not rely on grown delimiters.
- One-sided: `\left. ... \right|`
- Manual sizes: `\big`, `\Big`, `\bigg`, `\Bigg`
- Norm and absolute value: `\lVert x \rVert`, `\lvert x \rvert`

## 11. Dots and spacing

- Dots: `\dots \cdots \ldots \vdots \ddots`
- Spaces: `\,` (thin), `\;` (medium), `\quad`, `\qquad`, `\!` (negative thin)

## 12. Environments

```
\begin{pmatrix} a & b \\ c & d \end{pmatrix}   % ( )
\begin{bmatrix} a & b \\ c & d \end{bmatrix}   % [ ]
\begin{vmatrix} a & b \\ c & d \end{vmatrix}   % | |  (determinant)
\begin{Vmatrix} a & b \\ c & d \end{Vmatrix}   % || ||
\begin{matrix} a & b \\ c & d \end{matrix}     % no brackets
\begin{cases} x & x \ge 0 \\ -x & x < 0 \end{cases}
\begin{aligned} a &= b + c \\ &= d \end{aligned}
\begin{gathered} a = b \\ c = d \end{gathered}
\begin{array}{cc} a & b \\ c & d \end{array}
```

Use `aligned`, not `align`. `array` does not support `\cline` or `\multicolumn`.

## 13. Special characters and units

- Escape: `\% \& \# \_ \{ \} \$`
- Degree: `^\circ` (for example `30^\circ`)
- Prime: `f'`, `f''`
- Units: write upright text: `\mathrm{m/s^2}`, `10\,\mathrm{kg}`, `5\,\Omega`
