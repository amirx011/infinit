# infinit — Bug Hunt and Fix Plan (every module, with extra ODE and linear algebra testing)

> **Historical campaign plan.** Kept for its method and operating rules; current
> repository facts live in `../SKILL.md` (and `../SKILL.fa.md`). Where this plan
> conflicts with SKILL.md §0/§0.1 (owner approval for builds, tags, publishing)
> or with the current architecture, SKILL.md and the source code win. Current
> facts: 6 UI locales (`en` and `fa` authored, the other 4 fallback), ONNX-only
> scanner (no classical pipeline), 55-article study library in the private
> `amirx011/infinit-study` repo (`site-v1.2.0`), Android APKs are universal +
> `arm64-v8a` + `x86_64` (32-bit ABI dropped), and Linux/Windows/Android release
> assets are defined by `.github/workflows/release.yml`.

## 0. Operating rules (apply to the whole plan)

You (the coding agent) own this task end to end. The owner is not able to review code line by line, so you must verify your own work with automated tests and measured results, and never claim a result you did not measure.

**Autonomy**
- Execute ALL phases in order in one continuous run. Exit gates are verified by you (tests, measurements); they are not approvals from the owner.
- You may ask the owner a question whenever there is a real question you cannot answer from this document or from the repository. **Never ask permission to proceed** ("should I continue?", "shall I go to the next phase?", "is this OK?"). Just continue.
- You MUST ask the owner (do not decide alone) for: (1) spending money, (2) accepting a license restriction (AGPL/GPL/non-commercial), (3) irreversible or destructive actions (deleting existing project files, force-push, publishing a release, rewriting history), (4) credentials or access only the owner has.
- For other real questions: batch them in one short message with your recommended default for each, keep working on everything that does not depend on the answer, and if no answer comes use your default and record it in `reports/DECISIONS.md`.
- Decide everything else yourself and record each non-trivial decision (one short entry) in `reports/DECISIONS.md`.
- Work on a feature branch, commit after each phase, do not push or publish unless the owner asked.
- Keep `reports/PROGRESS.md` updated after every phase (what is done, what is next, open issues) so the work can be resumed after an interruption: when resuming, read `reports/PROGRESS.md`, `reports/DECISIONS.md` and `git log` first and continue from there.
- If a target is missed, record it, finish the remaining phases anyway, and report it. Send **one final message** at the end with the short content of the final report: what was done, measured numbers, what is below target or unverified, and anything that needs the owner.

**Quality rules**
- Host project: `https://github.com/amirx011/infinit` (Apache-2.0): `core/` C++17 exact engine (`libodecore.so`, JSON C API, C99 verification evaluator), `app/` Flutter UI (Linux, Android, Windows), `python/` SymPy oracle tests, `scripts/`, `docs/`, `testdata/`, `release/`. Read `README.md`, `docs/*`, `Makefile`, `scripts/*.sh` first. **Enumerate all modules and screens from the source code; do not assume the README list is complete** (for example linear algebra and other modules may exist beyond the five listed in the README).
- **Project license:** Apache-2.0 (see `LICENSE`). Do not change the license. Keep new files consistent with it, add the license text of every new third-party component to `THIRD_PARTY_NOTICES.md`, and keep or create a `NOTICE` file as Apache-2.0 requires.
- **Secrets:** `app/android/infinit-release.jks` and `app/android/key.properties` are git-ignored signing secrets. Never read, print, copy, modify, move or commit them, and never write credentials or tokens into logs, reports or commits. `scripts/verify_apk_signature.sh` may be run as is.
- **Current state of the host project:** see `SKILL.md` §1–§3 and the code; this plan is historical. Do not trust old snapshots here for locale count, scanner architecture, study-library size or supported Android ABIs.
  Content: differential equations (many families, constant-coefficient second and higher order, direct integration, order reduction for equations missing `x` or `y`); calculus (derivatives up to order 10, integrals, Taylor/Maclaurin with Lagrange remainder, area between curves, volumes of revolution, arc length, partial derivatives, gradient, Laplacian, directional derivatives); applications and series (monotonicity, concavity, inflection points, asymptotes, tangent/normal lines, extrema, related rates, mean value theorems, L'Hopital, convergence tests with exact sums); **linear algebra as a standalone section of 32 workbenches** (rank and four subspaces, determinants, inverses, LU, Gaussian elimination, Cramer, span/independence, bases and coordinates, change of basis, projections, Gram-Schmidt, QR, least squares, orthogonal complements, DFT, diagonalisation, matrix powers and exponentials, similar matrices, spectral theorem, positive-definite matrices, SVD, norms and conditioning, power iteration, QR algorithm, iterative solvers, linear programming, 2x2 matrix games) plus six articles; geometry (Wronskians, envelopes, orthogonal/oblique trajectories); workbenches (linear systems and phase portraits, critical points and stability, Lotka-Volterra, Laplace and inverse Laplace, discontinuous forcing and impulses, convolution, Fourier series and transform, Euler/Heun/RK4/Adams-Bashforth with error and convergence, application models such as cooling, logistic growth, mixing, spring-mass, circuits, free fall, and a PDE group); an **ONNX-only math scanner** (the classical template pipeline was deleted; weights are staged, not committed) and an offline study library (currently 55 articles, private source repo; staged as an app asset). When no exact method fits, the app offers a clearly labeled RK4 approximation; it must never be presented as exact.
  The repository already contains `INFINIT_TECHNICAL_AUDIT.md` and `i18n_leak_allowlist.txt`: read them first, build on them, and do not duplicate their work.
- Run `./scripts/run_tests.sh` before you start and record the baseline in `reports/baseline.md`. It must pass after every phase. Never delete, skip or weaken an existing test to make something pass.
- Never change what the solvers compute unless the task is a bug fix, and then add a regression test.
- Never special-case a test input to make it pass; fixes must be general.
- All code, comments, docs, reports and commit messages are in **English**. User-facing strings go through the host app's existing localization mechanism for **all six UI locales**: write the English and Persian text yourself; for the other languages follow the project's existing translation/fallback policy and never invent translations silently (fall back to English and list the gaps in `reports/i18n_gaps.md`).
- Measure, do not assume. Save command output and tables under `reports/`.
- Never fake results. If something cannot be verified (a device, a platform), say so.

## 1. Goal

Go through **every section of the app** (every module and every feature the code exposes), find bugs with large automated test corpora checked by independent oracles, fix the root causes in the solver code, and leave behind permanent regression tests. Two areas get special attention because the owner reports concrete problems:

1. **Differential equations:** second-order type detection is weak and some equations are solved wrongly; higher-order linear **non-homogeneous** equations mostly go through *reduction of order*, but they should use **undetermined coefficients** or **variation of parameters**, whichever is easier for the given equation.
2. **Linear algebra:** mostly good, but contains bugs that must be found by systematic testing.

## 2. Principles

- **Correctness first:** a wrong answer is worse than an explicit "unsupported". If the engine cannot solve something, it must say so clearly and never return a wrong result.
- **Independent oracles:** SymPy (already used in `python/`) for symbolic comparison, plus **verification by substitution** that does not trust the solver: for ODEs plug the solution back in and check that the residual is zero (exactly with rational arithmetic where possible, otherwise numerically at many random points using the C99 verification evaluator or Python); for integrals differentiate the result; for matrices check defining identities.
- **Compare mathematically, not textually:** different but equivalent forms of an answer are fine (constants named `C1..Cn`, rearranged terms). Do not require string equality with SymPy.
- **General fixes only:** no special-casing inputs, no weakening tests, no deleting failing cases. Every fixed bug gets a regression test in `testdata/regression/` (or the existing test layout) that fails before the fix and passes after.
- Keep the public JSON API stable. If a new field is required (for example a method name), add it in a backward-compatible way and document it in `docs/api.md`.

## 3. Phase 0 — Inventory and harness

1. List all modules/features from the source (derivative, integral, ODE, Wronskian, envelope and orthogonal trajectories, linear algebra, and any others the code exposes). Write `reports/module_inventory.md` with, per module: supported input forms, solver methods implemented, existing tests, existing corpora.
2. Build a **test harness** (`python/bughunt/`): load a corpus file, call the core through the same JSON API the app uses, run the oracle/verifier, and produce a result table (pass/fail/unsupported/crash/timeout) with a per-test time limit (for example 10 s) and per-class pass rates. Failures are written to `reports/failures/<module>.md` with input, expected, actual, and the verifier output.
3. Reuse existing corpora in `testdata/` and `docs/` (for example any ODE corpus already present) as the starting point; then extend them with generators (below).

**Exit gate:** harness runs on existing data, baseline pass rates recorded.

## 4. Phase 1 — Differential equations (highest priority)

### 4.1 Classification audit
Build a labeled corpus (at least 400 equations; more is better) covering, with the *expected type and the expected method* for each:
- **First order:** separable, homogeneous (degree 0), exact, needing an integrating factor, linear, Bernoulli, Clairaut, Lagrange, Riccati (with given particular solution), equations that look similar but belong to another class (traps).
- **Second order and higher, homogeneous:** constant coefficients (distinct real, repeated, complex, mixed, repeated complex), Cauchy-Euler (all three root cases), missing `y`, missing `x`, variable coefficients with a given or discoverable solution (reduction of order), orders 3 to 6 with multiplicities.
- **Second order and higher, non-homogeneous, constant coefficients:** right-hand sides that are polynomials, exponentials, sines/cosines, and products and sums of them; **resonance cases** (for example `y'' - y = e^x`, `y'' + y = sin x`, `y''' - y'' = x + 1`, repeated-root resonance with `x^s` modification); right-hand sides that need variation of parameters (`tan x`, `sec x`, `1/x`, `ln x`, `e^x/x`, `1/cos^2 x`, `1/(1+x^2)`).
- **Non-homogeneous Cauchy-Euler** and non-homogeneous with variable coefficients where the homogeneous solutions are known.
- **Initial value problems** for all of the above.
- Notation variants: `y''+3y'+2y=e^x`, spaces or none, implicit multiplication (`2y`), terms on both sides, leading coefficient not 1, swapped sides, different dependent/independent variable names (`x(t)`, `y(x)`), `D` operator form if supported, negative coefficients, fractions as coefficients.

Run the classifier on the corpus, produce a **confusion matrix** (`reports/ode_classification.md`), and for every misclassification find and fix the root cause (order of checks, missing normalization such as moving all terms to one side and dividing by the leading coefficient, constant-coefficient detection, handling of `a(x)y''+b(x)y'+c(x)y=g(x)`, etc.).

### 4.2 Method-selection policy for linear non-homogeneous equations (required behavior)
Implement an explicit, documented policy in the C++ core (`docs/ode_method_selection.md`) and make the step text name the method and the reason:

1. Solve the **complementary (homogeneous) equation first** and present it.
2. **Undetermined coefficients** when the coefficients are constant (or the equation is Cauchy-Euler after substitution) **and** the right-hand side is UC-eligible (sums/products of polynomials, exponentials, sines and cosines), including correct **resonance modification** (multiply the trial form by `x^s` where `s` is the multiplicity of the matching root). Use an annihilator/trial-form construction and solve the coefficient system with exact rational arithmetic.
3. **Variation of parameters** when the right-hand side is not UC-eligible (`tan`, `sec`, `ln`, `1/x`, `e^x/x`, etc.), or when the equation has variable coefficients and a fundamental set of homogeneous solutions is available. Use Wronskian-based formulas for general order `n` (for orders above 2, determinant/Cramer form), with exact integration; if an integral is non-elementary, keep it as an exact integral node and say so, never approximate.
4. **Choose by estimated difficulty when both apply.** Define a deterministic cost model, document it, and test it: for example `cost_UC` = number of unknown coefficients after resonance modification plus the size of the linear system, and `cost_VP` = `n` integrals of Wronskian ratios times the right-hand side. Use UC when eligible unless the cost model says VP is clearly cheaper (record thresholds in `reports/DECISIONS.md`). Include one test per branch of the policy.
5. **Reduction of order is NOT the default for non-homogeneous constant-coefficient equations.** Use it only to find an additional homogeneous solution when one solution is known (variable coefficients) or for missing-variable forms. If the current code routes non-homogeneous linear equations to reduction of order, re-route them according to this policy and keep reduction of order available for the cases above.
6. The response must expose the chosen method name (for example `undetermined_coefficients`, `variation_of_parameters`) in a backward-compatible field so the UI can show a method badge.
7. Add a **final check** inside every ODE solve: substitute the general solution into the equation; report verified only if the residual is exactly zero (or numerically zero with the documented tolerance). If the check fails, the engine must not return that solution as final.

### 4.3 Oracles and generators
- Oracle: SymPy `dsolve` plus `checkodesol`-style residual verification; SymPy may fail or return odd forms, so **the substitution check is the primary verdict** and SymPy is secondary.
- Random generators: build equations from chosen homogeneous solutions (pick roots with multiplicities, build the operator, choose a right-hand side from UC-eligible and non-UC families), so the true solution is known by construction. Generate thousands per class, orders 2 to 6.
- Check the number of arbitrary constants equals the order, constants are named consistently (`C1..Cn`), and IVPs satisfy their initial conditions exactly.

### 4.4 Step-text quality
For every method verify that the steps are mathematically correct and in the right order (characteristic equation, roots, complementary solution, trial form, coefficient system, particular solution, general solution; or Wronskian, `u_i'`, integrals, particular solution), in English and Persian. Replay intermediate expressions through the evaluator to confirm each step is true.

**Exit gate:** classification accuracy on the labeled corpus >= 95% with every remaining miss listed and explained; 0 wrong answers among supported classes on the generated corpora (every failure either fixed or turned into an explicit "unsupported"); policy tests pass; `reports/ode_classification.md` and `reports/ode_bugs.md` written.

## 5. Phase 2 — Linear algebra

1. Enumerate every linear-algebra feature from the code and UI. The README lists a standalone section of **32 workbenches**: rank and the four fundamental subspaces, exact determinants, inverses, LU, Gaussian elimination and Cramer's rule, span and independence, bases and coordinates, change of basis, projections, Gram-Schmidt, QR, least squares, orthogonal complements, the discrete Fourier transform, diagonalisation, matrix powers and exponentials, similar matrices, the spectral theorem, positive-definite matrices, SVD, norms and conditioning, power iteration, the QR algorithm, iterative linear solvers, linear programming and 2x2 matrix games (verify the list against the code; test every one, one corpus per workbench). Also check the six linear-algebra articles for mathematical errors.
2. **Property-based tests** (at least 1,000 random cases per feature, matrices from 1x1 to 6x6, small integer and rational entries, including negative, zero and fractional values), with SymPy as oracle and with mathematical identities as independent checks:
   - `det(AB) = det(A)det(B)`, `det(A^T) = det(A)`, `A * inverse(A) = I`, `rank + nullity = n`, RREF equals SymPy's, `Av = lambda v` for every reported eigenpair, `charpoly(lambda)` roots equal reported eigenvalues with correct algebraic multiplicities, diagonalization `P D P^-1 = A`, LU/QR reproduce `A`, solutions satisfy `Ax = b` (and the general solution's free-variable form is correct for under-determined systems, inconsistent systems are reported as such).
3. **Edge cases:** zero matrix, identity, 1x1, non-square, singular, repeated eigenvalues, defective (non-diagonalizable) matrices, complex eigenvalues, rational/negative entries, very large entries (**check for integer overflow in exact arithmetic**: test near 2^31, 2^63 and beyond; overflow must either be handled with big integers or fail loudly, never silently wrap), huge dimensions (clear limit message), empty input, ragged rows, non-numeric entries.
4. **Input parsing:** all supported matrix formats, spaces/newlines/commas/semicolons/brackets, fractions, decimals if supported, Persian digits if intended, error messages for malformed input.
5. **Step-by-step output:** replay each row operation and verify that every intermediate matrix in the steps is correct; verify that pivot choices and operation descriptions match the matrices shown.
6. Same-answer check in English and Persian output; display formatting of fractions and negative numbers.

**Exit gate:** all property tests pass at the sample sizes above; every bug found has a regression test; `reports/linear_algebra_bugs.md` written.

## 6. Phase 3 — Calculus and the other modules

- **Derivative:** random expressions from a grammar (polynomials, powers, rational functions, trig, inverse trig, hyperbolic, exp/log, products/quotients/chains, nested), orders 1 and 2 (and higher via the API); oracle SymPy `diff` plus numeric check against finite differences at random points. Check domain issues (`ln`, `sqrt`, `abs`, division by zero).
- **Integral:** random integrands for the supported techniques (tables, substitution, by parts, rational functions/partial fractions, trig powers); **verify by differentiating the result** and comparing with the integrand; known non-elementary integrands must stay as exact `Integral(...)` with `closed_form=false`; the constant of integration appears consistently; check absolute values in logs and trig identities that change the form but not the value.
- **Wronskian:** random function sets (polynomial, exponential, trig), sizes 2 to 5; oracle SymPy `wronskian`; independence verdict correct, including tricky dependent sets.
- **Envelope and orthogonal trajectories:** families such as lines, circles, parabolas, `y = cx + c^2`; verify that the envelope satisfies the family and the discriminant conditions, that orthogonal-trajectory ODEs have slope product -1 against the family's slope, and that results are reported as implicit/parametric/singular correctly.
- **Laplace transform:** forward/inverse transforms of random functions from tables and properties (shifts, derivatives, products with `t^n`, step/impulse if supported); oracle SymPy `laplace_transform`/`inverse_laplace_transform` plus a round-trip check; Laplace-based IVP solutions verified by substitution.
- **Fourier series:** coefficients for standard functions on symmetric and general intervals; verify by comparing partial sums numerically against the function (L2 error shrinks as terms grow) and coefficients against SymPy/numerical quadrature; check even/odd simplifications and Gibbs-aware tolerances.
- **Sturm-Liouville problems:** eigenvalues and eigenfunctions for standard boundary conditions; verify each eigenpair satisfies the ODE and boundary conditions by substitution and that eigenfunctions are orthogonal with the correct weight; check eigenvalue ordering/indexing.
- **Euler (Cauchy-Euler) equations:** all three root cases, non-homogeneous cases, and IVPs; cross-check with the ODE corpus.
- **Phase portraits:** classification of the equilibrium (node, saddle, spiral, center, degenerate) against eigenvalues computed independently, for random 2x2 systems including edge cases (zero or repeated eigenvalues, trace/determinant on the boundaries).
- **RK4 numerical fallback:** verify it is only used when no exact method applies, is always labeled as an approximation in the UI and in the JSON (never as an exact answer), and meets an accuracy check against SymPy/mpmath reference solutions with the documented step size.
- **Calculus extras:** Taylor/Maclaurin polynomials and the Lagrange remainder (verify the remainder bound numerically), area between curves, volumes of revolution, arc length (check against numerical quadrature), partial derivatives, gradient, Laplacian and directional derivatives (oracle SymPy), L'Hopital limits, convergence tests and exact sums (oracle SymPy `summation`/numeric partial sums), extrema on a closed interval, related rates, monotonicity/concavity/inflection/asymptote results.
- **Numerical methods and models:** Euler, Heun, RK4 and Adams-Bashforth must show the expected convergence order when the step size is halved (measure it); application models (cooling, logistic growth, mixing, spring-mass, damped oscillation, circuits, free fall), Lotka-Volterra and critical-point stability must agree with an independent reference solution (SymPy/mpmath or scipy).
- **PDE group** (transport, characteristics, classification, separation of variables, heat/wave/Laplace on a rectangle) and **Fourier transform/DFT/convolution**: verify solutions by substitution into the PDE and boundary/initial conditions, and transforms by inverse round trip.
- **Scanner:** the ONNX reader is the only recognizer; there is no classical fallback. Test it with a corpus of rendered and augmented LaTeX images (several fonts, sizes, rotation, blur, noise, lighting) with known ground truth; measure exact match and per-category errors (fractions, roots, powers, sums, integrals, limits, systems); every systematic failure becomes a bug.
- **Any other module** found in the inventory (for example discrete math or precalculus items): create a corpus with an oracle appropriate to it and apply the same method.

**Exit gate:** each module has a corpus, pass rates are recorded, and every failure is fixed or explicitly classified as "unsupported" with a clear message.

## 7. Phase 4 — Cross-cutting robustness

1. Build the C++ core and tests with **AddressSanitizer and UndefinedBehaviorSanitizer** and run all corpora under them; every report is a bug.
2. Time-boxed **fuzzing** of the parser and the JSON API (empty, huge, deeply nested, odd Unicode, malformed JSON); every crash or hang is a bug.
3. **Timeouts:** every solver must terminate within a bounded time on adversarial input (deep nesting, huge exponents, large matrices); return a clear timeout/unsupported result instead of hanging.
4. **Determinism:** the same input always gives the same output (same step order, same constant naming).
5. **Language parity:** results identical in `"lang":"en"` and `"lang":"fa"` apart from text.

## 8. Phase 5 — Triage, fix, regress (loop)

Repeat until the exit conditions hold or time is exhausted:
1. Run the full harness; collect failures.
2. Group failures by root cause (not by input). Create `reports/bugs/BUG-###.md` per root cause: minimal failing input, expected (oracle/verification), actual, root cause, fix commit, regression test id, severity.
3. Fix in this priority order: **wrong answers**, then crashes/hangs/overflow, then wrong method or wrong classification, then wrong or confusing steps, then formatting/cosmetic issues.
4. Add the regression test, rerun the **whole** suite (old tests included), and check that pass rates in other classes did not drop (`reports/pass_rates.md` table with before/after).
5. Commit with a message that references the BUG id.

## 9. Exit conditions and reporting

- All pre-existing tests pass.
- ODE: classification accuracy >= 95% on the labeled corpus; zero wrong answers among supported ODE classes on generated corpora; the method-selection policy is implemented and tested for every branch; non-homogeneous constant-coefficient equations no longer default to reduction of order.
- Linear algebra: all property tests pass at >= 1,000 random cases per feature; no silent overflow.
- Calculus and other modules: wrong answers fixed or turned into explicit "unsupported"; no crash or hang in the fuzz sessions.
- Write `reports/FINAL_REPORT.md`: per-module before/after pass rates, list of fixed bugs (BUG ids), known remaining issues with examples, unsupported classes now explicitly reported, what could not be verified, and recommended next steps. Be honest about what is still unverified; no module is "100% correct", only "verified on N cases of class X".