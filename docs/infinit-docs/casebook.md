# Casebook: bugs found and fixed (archive)

Moved out of the engineering skill on 2026-12-17. Historical evidence; the durable rules live in SKILL.md §3 and §8.

## 7. Casebook: bugs found and fixed in this campaign

Each entry is symptom -> root cause -> fix -> regression. These are real traps;
repeat the reasoning, not the bug.

### 7.1 Navigation icons did not describe their section

- **Symptom:** chapter groups used numeric-looking icons (the user saw a "2"
  for first-order and a "3" for second-order), so the menu looked like a
  numbered list instead of a map of topics.
- **Fix:** `ch2` -> `Icons.alt_route_rounded` (families / solution curves),
  `ch3` -> `Icons.vibration_rounded` (oscillations), `ch4` ->
  `Icons.stairs_rounded` (higher order), solver -> `Icons.edit_note_rounded`;
  placeholders 104/109/110 -> `push_pin`, `layers`, `layers_clear`.
- **Rule:** every nav entry gets an icon that names its topic. Never use digit
  icons for chapters. Icons are UI only; labels stay in the 6 locale files.

### 7.2 `x (dy/dx)` parsed as a function call

- **Symptom:** `x (dy/dx) - y^2 ln(x) + 2y ln(x) = ln(x)` failed or was
  misclassified.
- **Root cause:** the implicit-product rule treated a single letter followed by
  `(` as a call, so `x (...)` became `x(...)`.
- **Fix:** a single-letter identifier before a group multiplies; a multi-letter
  identifier followed by `(` is still a function call (`erf(x)`).
- **Regression:** `parseExpr("x (y+1)")` is `x*(y + 1)`; `foo(x)` still throws
  unknown function.

### 7.3 IVP branches at a singular point

- **Symptom:** `y' = y^2, y(0) = 1` and `y(0) = -1` failed with `ode.f17`
  ("numeric coefficients grew too large"); `y(2) = 0` also failed.
- **Root cause:** the family is $y = -\frac{1}{x + C}$ (equivalently
  $\frac{1}{-x - C}$). Fitting $C$ by an explicit/linear probe divides by a
  coefficient that is singular at the initial point, and the fallback branch
  misses the point.
- **Fix in `applyInitialConditions`:**
  1. try the explicit/linear constant solve;
  2. catch the singular probe (`OverflowError`/exception) and fall through;
  3. fit the implicit family $u(x,y) = u(x_0,y_0)$;
  4. validate every explicit curve with `explicitInitialConditionsHold`;
  5. if the family itself is singular at the point, accept the constant
     solution $y = y_0$ only when it satisfies the ODE.
- **Rule:** an explicit IVP formula is valid only when the constants enter
  linearly. Separable branches such as $\tan(C+x)$ and $-\frac{1}{x+C}$ must go
  through the implicit family.
- **Regression:** `y'=y^2,y(0)=1` -> `-1/(x-1)`; `y(0)=-1` -> `-1/(x+1)`;
  `y(2)=0` -> `0`; `y'=1+y^2,y(0)=1` -> `tan(x + pi/4)`.

### 7.4 `atan(±1)` was left unevaluated

- **Symptom:** the IVP answer printed `tan(x + atan(1))` instead of
  `tan(x + pi/4)`.
- **Fix:** exact folding in `expr.cpp` when simplifying `atan` of a numeric
  argument: $\arctan(1) = \pi/4$, $\arctan(-1) = -\pi/4$.
- **Rule:** exact special values belong in the simplification layer, not in a
  solver special case.

### 7.5 A bogus exact potential won the label

- **Symptom:** `y' = sqrt(x+y)` returned
  $x - 2\ln|\sqrt{x+y}+1| + 2\sqrt{x+y}$ as `integrating_factor`, but the
  exactness check failed.
- **Root cause:** after finding $\mu$, the code integrated $M_2$ in $x$ and
  integrated the remainder in $y$; the integrator produced $2x+2y$ instead of
  $2y$ (it dropped a term through a hidden cancellation). The resulting
  "potential" did not actually differentiate back.
- **Fix in `tryExact`:** after building $u$, require
  $\partial u/\partial x = M_2$ and $\partial u/\partial y = N_2$, symbolically
  or with `numericallyZero(..., 8, 1e-6)`. If not, reject the candidate and let
  the catalogue continue; the correct answer is the `linear_sub` solution
  $-2\ln|\sqrt{x+y}+1| - x + 2\sqrt{x+y}$.
- **Rule:** never trust an antiderivative because it "looks right". Verify it
  against the coefficient it came from. Do not loosen this tolerance.

### 7.6 Scaled-oscillator reduction

- **Symptom:** `2*x*y'' + y' + y = 0` was unsolved.
- **Math:** for $x y'' + \frac{1}{2}y' + \frac{q}{x}y = 0$, the substitution
  $t = 2\sqrt{qx}$ gives $y_{tt} + y = 0$, so
  $y = C\cos t + C_2\sin t$.
- **Sign trap:** the code works with $P = a_1/a_2$. Here $P = 1/(2x)$, so
  $xP = +1/2$; the rule must test `zero(Add(xP, Num(Rational(-1,2))))`. During
  the fix the sign was flipped once and the rule never fired.
- **Scope:** positive $q$ only. `2*x*y'' + y' - y = 0` (negative $q$) is
  hyperbolic and is not covered; it must fail honestly rather than reuse the
  cosine form.
- **Regression:** `2*x*y'' + y' + y = 0` -> `C*cos(sqrt(2*x)) + C2*sin(sqrt(2*x))`.

### 7.7 Two power factors were treated as one p-series

- **Symptom:** $\sum \frac{1}{n(n+1)}$ was reported as a divergent p-series
  with $p = 1$.
- **Root cause:** `pSeriesExponent` collected the first negative power and
  ignored the second $n$-dependent factor, so the term looked like $1/n$.
- **Fix:** if a second $n$-dependent power factor is found, return `false` and
  let the ratio/root/numeric tests decide. The series now converges.
- **Also:** a shifted p-series has no Basel-type closed sum; only the pure
  $\sum 1/n^2$ case may return $\pi^2/6$.
- **Rule:** a p-series test requires exactly one $n$-dependent power factor of a
  linear base.

### 7.8 `verified=false` can be the correct answer

- **Symptom:** the audit flagged continuity for $1/x$ at $0$, $\tan x$ at
  $\pi/2$ and $\frac{x^2-1}{x-1}$ at $1$.
- **Reality:** the engine correctly returned `continuous=false` with
  `discontinuity=infinite|removable` and `verified=false`. That is a successful
  answer, not a failure.
- **Rule:** audit continuity by comparing the `continuous` verdict and the
  `discontinuity` kind, not by requiring `verified=true`.

### 7.9 Numerical multistep needs more steps than its order

- **Symptom:** `multistep` with `n=4, order=4` returned `too_few_steps`.
- **Reality:** Adams–Bashforth bootstraps `order-1` RK4 steps, so it needs
  `n > order`; `n=5` is the minimum for order 4.
- **Rule:** in audits and examples use `n >= 10` for order 4. This is not a bug.

### 7.10 Audit harness bugs are not engine bugs

During the campaign the independent audit produced false failures that had to
be fixed **in the harness**, never by changing the engine:

- `e` parsed as a bare SymPy symbol instead of $e$ when converting definite
  integral bounds -> `TypeError: Cannot convert expression to float`.
- `inf` parsed as a symbol -> the limit oracle compared against
  `exp(inf*log(1+1/inf))` instead of $e$.
- points returned as `{"plain": ...}` were parsed as a string instead of the
  `plain` field.
- tangent at a stationary point has no finite normal slope; the oracle had to
  accept `normal_slope=None`.
- `sp.summation` returning `oo` was treated as a finite sum.
- the ODE `y' = 1 + y^2 - 1/x^2` is not solvable by SymPy either.

**Rule:** when an audit fails, first decide whether the engine or the oracle is
wrong. Reproduce the raw JSON. A broken oracle must never drive an engine
change.

### 7.11 Compile-level traps hit while fixing

- `substitute(e, varName, rep)` takes a **string** variable;
  `substituteSubexpr(e, targetEx, rep)` takes an expression. Mixing them up
  gives `invalid initialization of reference of type const std::string&`.
- `Deriv(f, x, order)` takes the variable name as a string, not `Sym(x)`.
  `Deriv(Sym(y), Sym(x), k)` does not compile.
- `Rational` has `isNeg()`, `isZero()`, `isOne()`, `isInt()`; there is no
  `isPos()`. Use `!isNeg() && !isZero()`.
- Same solution, different canonical spelling: C++ `toPlain` produced
  `1/(-x + 1)` while the JSON path produced `-1/(x - 1)`. Both are correct;
  regression tests must accept equivalent forms or verify numerically.
- `r.checks.size() == 1` is not a universal invariant (IVP results have two
  checks; `linear_sub` has none). Prefer `r.verified`.

### 7.12 A labelled button inside `suffixIcon` breaks the widget tests

`ScanFieldButton` started as an `OutlinedButton.icon` inside
`InputDecoration.suffixIcon`. Every page with a scanned field then emitted
thousands of "Invisible SemanticsNodes" failures: the decoration constrains the
suffix to the icon slot, so the button's own semantics node ends up with zero
size. Keep the suffix an `IconButton` (which has an intrinsic 48 px box) and
put the visible label in its `tooltip` plus a compact accent badge. Do not
"fix" this by wrapping the button in `SizedBox` inside `suffixIcon`.

### 7.13 The RTL header stranded the LTR wordmark

- **Symptom:** on the home page in Persian/Arabic, the wordmark was not beside
  the mark; it floated in the middle of the header.
- **Root cause:** a bare `Expanded` in an RTL `Row` aligns its child to the
  start of the available box, but the child is LTR text with a fixed intrinsic
  width. The leftover space stayed on the wrong side.
- **Fix:** wrap the title in
  `Align(alignment: AlignmentDirectional.centerStart)` and keep
  `textDirection: TextDirection.ltr` for the home wordmark.
- **Rule:** direction-sensitive layout uses `AlignmentDirectional`, not
  `Alignment.centerLeft`, so the mark and wordmark stay together in both
  directions.

### 7.14 Goldens flaked because the text cursor blinked

- **Symptom:** golden images differed by the caret even when the UI was
  unchanged.
- **Fix:** `EditableText.debugDeterministicCursor = true` in the golden harness
  before pumping.
- **Rule:** goldens are deterministic screenshots. Pin animation, cursor and
  time-dependent state; regenerate only after an intentional visual change and
  inspect the new images.

### 7.15 The matrix example opened with four cells, not one text field

- **Symptom:** a test looking for `1, 2; 3, 4` failed; the workbench showed
  `1`, `2`, `3`, `4`.
- **Reality:** the native input format accepts `1, 2; 3, 4`, but the Flutter
  workbench renders a cell grid (`MatrixInput`) and stores one controller per
  cell.
- **Rule:** tests assert the per-cell contents (or the `matrix` seed on the way
  in), not the serialized string. Home example rows can carry a `fields` map
  alongside the `seed`.

### 7.16 Flat math surfaces, even cards

- **Decision:** `MathBlock` has no inner panel; formulas sit on the page
  surface and the answer carries one 2.5 px accent rule. `MathInputField` has
  no fill or outline, only an underline that thickens on focus.
- **Decision:** the live preview is flat too, and every result root (not just
  the first) carries the accent rule.
- **Decision:** the six home area cards share one height. The two-line blurb is
  reserved with an invisible ruler and grows to three/four lines at larger text
  scales.
- **Rule:** these are design contracts now. Changing them means updating the
  widget, the shared height test and the affected goldens (including the
  design-system golden) in the same commit.

### 7.17 A copied reference kept its old relative links

- **Symptom:** the math reference moved into `references/math/`, but its text
  still pointed at `references/symbols.md`; from the new folder that resolves
  to `references/math/references/symbols.md`, which does not exist.
- **Rule:** links inside a reference are relative to that reference's own
  folder, not to the repository or the parent skill. After copying, open every
  link, rename the folder to the name the owner asked for, and keep the source
  and the copy in sync.

### 7.18 Collapsing the Examples changed tests, goldens and scroll reach

- **Symptom:** after the home examples became a collapsed disclosure, the home
  goldens differed by 24–44 %, the Persian test could not find a row label, the
  workbench test lost the rows after returning home, and two scroll tests saw
  `offset 0` because the shorter page now fit the virtual window.
- **Fix:** the toggle is keyed `home-examples-toggle`; tests expand it before
  finding rows, re-expand after returning from a workbench (the home state is
  rebuilt), expand before scroll assertions and `jumpTo(0)` afterwards, and the
 18 home goldens were regenerated.
- **Rule:** a disclosure deliberately removes hidden content from the widget
  and semantic tree. Update text finders, navigation tests, goldens and
  scroll-reach assumptions in the same commit, not later.

### 7.19 An explicit empty matrix fell back to the topic default

- **Symptom:** `{"topic":"linalg_det","matrix":""}` returned the determinant of
  the default 2×2 matrix (`-2`) instead of `linalg_bad_matrix`; rank and the
  other matrix topics behaved the same way.
- **Cause:** `TopicRequest::text()` treats an empty string as absent and
  returns the fallback. That is right for optional text, but for matrix input
  an explicit empty value means invalid.
- **Fix:** `TopicRequest::matrixText()` returns the stored string verbatim
  when the key exists; every matrix reader uses it. `""` now fails with
  `linalg_bad_matrix`, while an omitted key still gets the documented example.
- **Rule:** a default is for a missing field, never for an explicitly empty
  one. Pin it with a Python error-path test.

### 7.20 `solve(1/sqrt(x)=2,x)` missed a valid radical equation

- **Symptom:** reciprocal radical equations such as `1/sqrt(x)=2`,
  `1/sqrt(x+1)=1/2` and `1/sqrt(x)-x=0` returned no solution even though the
  isolated radical has an exact root.
- **Cause:** the radical strategy only recognised square-root/power shapes in
  the numerator; a reciprocal `1/sqrt(...)` was not rewritten into the
  polynomial form the substitution expects.
- **Fix:** `solveRadicalSubstitution` normalises reciprocal and affine radicals,
  solves the substituted polynomial, substitutes back and verifies every
  candidate in the original equation. Extraneous roots are rejected, valid
  roots are exact (`{1/4}`, `{4}`, `{5/4}`, `{-4/9}`, `{1}`), and impossible
  cases report `∅`.
- **Rule:** a radical solver must re-check candidates against the original
  equation; the substitution can introduce roots the original domain excludes.

### 7.21 The version bump left the packaged filenames behind

- **Symptom:** after `bump_version.py` moved the app to 1.1.4, `check_versions.sh`
  failed on `scripts/install_linux.sh`, `scripts/verify_apk_signature.sh` and
  `docs/android-emulator.md`, which still printed `infinit-lab-1.1.3-*` names.
  The release itself had already succeeded, so `main` was left failing its own
  guard.
- **Cause:** the bump only wrote `app/pubspec.yaml` and
  `app/lib/src/app_version.dart`; the workflow committed those two files and
  nothing rewrote the asset names quoted in docs and helper scripts.
- **Fix:** `bump_version.py` now rewrites `infinit-lab-<old>` and
  `infinit-lab_<old>` in `.md`, `.sh` and `.txt` files (skipping `.git`,
  `build`, `reports`, `mathrecog_research`), the release workflow commits every
  tracked change with `git add -u`, and a unit test pins the rewrite.
- **Rule:** a version is not single-source unless every printed artifact name
  moves with it. Run `check_versions.sh` after a bump, not only before.

### 7.22 The no-OpenCV camera stub returned the wrong code for a null buffer

- **Symptom:** CI's `scanner_camera` test failed `a null buffer is rejected`
  with `cameraCopyFrame(nullptr, 0) == -2`, while the same commit passed on a
  developer machine with OpenCV installed.
- **Cause:** the null check lived only in the videoio branch. The stub branch
  returned `-2` ("no frame yet") for every call, so the documented error
  contract depended on whether OpenCV happened to be found. A GitHub runner
  image update removed the preinstalled OpenCV and exposed it.
- **Fix:** the stub returns `-1` for a null destination too; the scanner tests
  pass with `-DCMAKE_DISABLE_FIND_PACKAGE_OpenCV=ON` and with OpenCV present.
- **Rule:** an error contract belongs to both implementations. When a feature
  is optional, test the stub branch as well, and do not trust a runner to keep
  its preinstalled system libraries.

### 7.23 The home screen now opens directly on the notebook

- **Decision:** the home page used an ask bar (`_AskHero` / "Type here…") that
  opened the notebook; the owner wanted the notebook itself on the home page.
- **Fix:** `home.dart` embeds `NotebookPage(key: ValueKey('home-notebook'))`
  and keeps Scan/Write/Upload in `_HomeActions` below it; `main.dart` passes
  `engine`, `engineError` and `store` at both `_HomePage` call sites; the old
  ask-bar tests were replaced.
- **Trap:** embedding the notebook puts its cell controls under the home
  accessibility/layout audit. Give evaluate/markdown/popup controls 48 dp
  targets, remove compact density from template chips, and let the
  Variables/History row `Wrap` at larger text. The 125 % text test failed with a
  14 px right overflow until the row wrapped.
- **Rule:** when a shared feature is embedded on home, fix its tap targets and
  overflow for the home audit, update tests that assumed the old entry, and
  regenerate all 18 home matrix goldens.

### 7.24 MSVC has no `__int128` or GCC overflow builtins

- **Symptom:** Windows CI failed to compile the new discrete workbenches
  (`__int128`, `__builtin_add_overflow`/`__builtin_sub_overflow`) that built
  fine on Linux.
- **Fix (`5525e84`):** the `expr.hpp` wrappers got exact 64-bit fallbacks
  forced by `INFINIT_PORTABLE_OVERFLOW`; discrete workbenches replaced
  `__int128` comparisons with checked int64 arithmetic and portable two-limb
  128-bit helpers.
- **Rule:** shared C++ must compile on MSVC and 32-bit targets. Never call
  compiler builtins or `__int128` unguarded; test with
  `-DINFINIT_PORTABLE_OVERFLOW` as well as the normal build.

### 7.25 Study library expansion changed the contract and release ref

- **Change:** the private study library grew from 25 to 55 articles; stale
  25-article references and the old asset guards were wrong.
- **Fix:** study repo `v1.2.0` (`0ac5a49`) raises its CI/publish guard to 4 MiB
  and checks the 55-article description; the main repo stages it with
  `STUDY_SITE_REF=site-v1.2.0`, and `check_study_site.sh` checks the
  55-article asset. Current staged asset: 2,656,806 bytes.
- **Rule:** when the private study repo changes, update `STUDY_SITE_REF`, the
  staging/audit guards, and the numbers in both skill files in the same task.
  The public repo has no `site/` source checkout; only the staged asset.

---

### 7.26 Notebook `det([[matrix]])` lost its elimination steps

- **Symptom:** entering `det([[1,2,3],[4,5,6],[7,8,10]])` in a notebook cell
  returned `-3` with zero steps, while the determinant workbench showed five.
- **Cause:** the universal kernel evaluates `det` directly; the notebook only
  routed a bare matrix literal to `linalg_det`. A named `det(...)` call fell
  through to the kernel path.
- **Fix:** `NativeKernelClient` recognizes `det(<matrix literal>)` (balanced
  outer call, matrix-only inner expression) and routes it to `linalg_det`.
- **Rule:** when a document call has a topic workbench with a richer proof,
  route the matching literal form to that topic rather than accepting the
  kernel's shorthand. Regression in `app/test/native_engine_test.dart`.

### 7.27 Advanced linear algebra tolerances and structured factors

- **Trap:** fixed absolute tolerances broke `1e-15`-scaled systems, and the
  `1e-8` Jordan cluster tolerance missed defective conjugate-pair Schur blocks;
  real-only parsing also rejected complex entries.
- **Fix:** every advanced tolerance is scaled by the matrix/vector norms (with a
  `1e-300` floor), complex inputs parse through `linalg_adv::parseComplexMatrix`,
  and factor actions emit nested `irList` tuples (`[Q, T]`, `[P, J]`, ...) so
  LaTeX and UI callers see each matrix separately. Branch-cut matrices fail
  cleanly with `linalg_matrix_sqrt_branch_cut` / `linalg_matrix_log_branch_cut`.
- **Rule:** do not add fixed-scale epsilons to advanced solvers or parse complex
  matrices through the real workbench parser; keep ill-conditioned/tiny/huge
  scale, branch-cut and non-Hermitian rejection cases in the permanent
  `testAdvancedLinearAlgebraRoadmap` and `ADV-LA-001` suites.

### 7.28 Topic workbench crashed on Linux when a string field threw

- **Symptom:** pressing **Show the answer and steps** on Linux desktop aborted
  with `std::invalid_argument` after `ode_solve` returned; the stack showed
  `std::stod` in `api_detail::handleRaw` and `_Unwind_RaiseException` resolved
  from `libflutter_linux_gtk.so`.
- **Cause:** topic requests carry `lang: "en"`, and the numeric-string probe
  called `std::stod("en")` inside a `try/catch`. The Flutter Linux embedder is
  earlier in the global load order than `libgcc_s`, and its exported
  `_Unwind_RaiseException` cannot unwind into libstdc++'s personality, so the
  caught exception terminated the process.
- **Fix:** parse optional numeric topic strings with non-throwing `std::strtod`
  (`core/src/api/request_handling.cpp`), checking end-of-string, `ERANGE` and
  `std::isfinite`; never rely on a C++ exception crossing the FFI boundary.
- **Rule:** when an app action crashes inside a core `try/catch`, reproduce it
  on the Linux desktop bundle and verify the core path does not throw at all;
  passing CLI/ctest runs do not load the Flutter embedder's unwinder.
