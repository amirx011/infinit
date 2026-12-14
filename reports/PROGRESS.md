# Bug-hunt progress

Resume by reading this file, `reports/DECISIONS.md` and `git log`.

## Phase 0 — harness

- `python/bughunt/harness.py`: calls the core through the JSON C ABI, per-case
  timeout, pass/fail/timeout outcomes.
- `python/bughunt/ode_corpus.py` + `classify_ode.py`: 406 labeled equations and
  the confusion matrix (`reports/ode_classification.md`).
- Existing corpora reused: `testdata/corpus.json`, `python/tests/compare_cpp.py`.

## Phase 1 — differential equations

Done: six bugs fixed (reports/ode_bugs.md), policy documented
(docs/ode_method_selection.md), regression tests (core/test/test_ode_policy.cpp),
classification 406/406.

Next: method-selection coverage for order >= 3 variation of parameters,
initial-value problems through the topic API, step-text replay.

## Phase 2 — linear algebra

Done. `python/bughunt/linalg_hunt.py` covers 31 features with 1 000 random
cases each (1x1–6x6, entries in `[-6, 6]`) plus 25 edge cases, against SymPy
and NumPy oracles. Final run: **31 000/31 000 cases and 25/25 edge cases pass**
(seed 20261129, 212 s, `reports/linear_algebra_hunt.json`).

Eighteen engine bugs were found and fixed (reports/linear_algebra_bugs.md),
with regression tests in `core/test/test_linear.cpp::testPhase2Regressions()`:
the 4x4 size cap, whitespace-separated rows, FFT length, wide QR, the
`integer_overflow` mapping, divergent iterative solvers, the power-iteration
certificate and dominance check, irrational/complex diagonalisation, decimal
coefficients read as zero, the matrix-exponential sign, numeric certificates
compared exactly, the rational-product overflow, the `Pow`-distribution
overflow, characteristic-polynomial factorisation overflow, decimal
`P D^k P^{-1}`, and the 18-digit entry limit.

The engine now accepts 1x1–6x6 everywhere, reduces whole rational products in
128 bits, and falls back to a verified numeric diagonalisation only where the
exact form is unreachable.

## Phase 3 — calculus and the remaining modules

Done. Two harnesses:

* `python/bughunt/calculus_hunt.py` — 17 calculus workbenches, 1 000 random
  cases each, SymPy/mpmath oracles. Final run: **16 999/17 000 pass, 0
  failures, 193 s** (`reports/calculus_hunt.json`). The one non-pass is a
  documented int64 range limit (`integer_overflow`), counted as
  `range_limited`.
* `python/bughunt/topic_hunt.py` — 67 topic workbenches, 200 random cases each.
  Final run: **13 400/13 400 pass, 0 failures, 967 s**
  (`reports/topic_hunt.json`). With the 31 linear-algebra features of phase 2
  this covers all 99 names the dispatcher in `core/src/topics.cpp` accepts;
  `damped_oscillation` is the `spring_mass` alias and is covered there.

Nineteen bugs were found and fixed (`reports/calculus_bugs.md`), with
regression tests in `core/test/test_topic_regressions.cpp`,
`core/test/test_calculus_more.cpp` and `core/test/test_regression.cpp`: the
`integer_overflow` mapping on the calculus path, cosmetic normalisation that
could fail a correct answer, the envelope of a reciprocal-parameter family, the
Bertrand series test, the system matrix text, partial-cell parsing, numeric
parameters sent as text, a `y`-dependent PDE profile, irrational 2x2
fundamental matrices, the round-off order check, the small-N Fourier
convergence tolerances, the non-hyperbolic equilibrium check, the Frobenius
smaller root, its truncated presentation and its hardcoded checks (including
the log-free resonance of the half-order Bessel equation), the doubled inverse-Laplace numerator,
three checks that passed without a probe, the eigenfunction sign in the BVP
table, the rationalised `sqrt(A/C)` in `pde_separation`, and the Taylor
workbench returning the antiderivative when no expansion exists.

The classical scanner is excluded on purpose: the plan replaces it with the
recognizer of `MATH_RECOGNITION_PLAN_V2.md` and says not to spend time on the
old path. Its corpus is `python/bughunt/` + `mathrecog_research/reports/`
(`domain_slice.json`, `boost_eval`), recorded with the recognition work.

Every legitimate refusal is now an explicit error code with a message
(`bad_profile`, `singular`, `integer_overflow`, `irrational_eigenvalues`, …) and
a refused topic reports no checks, so a verified result always has all checks
passing.

Next: phase 4 (cross-cutting robustness), then the UI/UX plan and the remaining
anomaly audit phases.

## Phase 4 — cross-cutting robustness

The corpora of phases 1–3 answer "is the mathematics right". Phase 4 asks
whether malformed, oversized or adversarial input can crash, hang, or answer
differently on a second run or in another language. Two new harnesses:

* `python/bughunt/fuzz_api.py` — forks a child per case and classifies the exit
  status, so a crash or a hang is observed instead of taking the run down.
  Three families: raw JSON bytes (empty, malformed, huge numbers, deeply nested,
  odd Unicode, corrupted bytes), mutated expressions through the calculus
  modes, and random parameters for every topic name.
* `python/bughunt/robustness.py` — `determinism` (the same request twice),
  `parity` (English against Persian, comparing everything that is not text) and
  `timeouts` (adversarial parameter combinations under a deadline).

Measured on the release build: **2 500/2 500** JSON cases, **2 500/2 500**
expression cases and **2 436/2 436** topic cases with no crash and no hang;
**127** determinism cases with **0** mismatches; **127** parity cases with **0**
math and **0** text differences; **25** adversarial timing cases with **0**
problems (one informational slow case, `chaos_attractor` at 200 000 steps in
3.65 s).

An ASan+UBSan build (`core/build-asan`, clang; gcc's sanitizer runtime is broken
on this machine) runs the whole `ctest` suite (**269/269**, no sanitizer report)
and the fuzz families (**400/400**, **400/400**, **348/348**). The corpora are
sampled there (100 linear-algebra, 50 calculus and 20 topic cases per feature)
because instrumentation multiplies every allocation; the full corpora stay on
the release build.

Fourteen numbered defects (ROB-001…ROB-013 and ROB-015; ROB-014 is a
documented cost, not a defect) were found and fixed, each with a regression
test: a LaTeX
nesting stack overflow, an infinite recursion in the ODE dependent-variable
detection (`y'' = c`), `double`→`long long` conversion past 2^63, `llround` on
out-of-range values, invalid UTF-8 echoed into the response, a stale error code
after a successful numeric fallback, `INT64_MIN` negation and magnitude, a
swallowed `EngineError` code, a periodic-wrap loop that never terminates at
`x = 1e308`, a matrix parsed in full before being refused, integer parameters
cast from out-of-range doubles, a square-root simplification that overflowed,
a Taylor refusal that replaced the real reason, an explanation lost on a
singular point, and an unbounded derivative of a nested quotient.
`reports/robustness.md` has the write-ups and the measured numbers.

Next: phase 5, the triage of every defect by root cause (`reports/bugs/`), the
before/after pass-rate table (`reports/pass_rates.md`), then the UI/UX plan.

## Phase 5 — triage by root cause

The defects of phases 1–4 are re-grouped by *why* they happened, not by which
workbench caught them. One file per root cause in `reports/bugs/`, with the
minimal input, the expected answer, the observed answer, the fix commit and the
regression test for every member. Twenty-one causes cover the fifty-eight findings:

| cause | bug | members |
|---|---|---|
| the error fields do not describe the outcome | BUG-001 | LINALG-005, TOPIC-001, ROB-006/008/013 |
| exact arithmetic overflows before factors cancel | BUG-002 | LINALG-012…015, ROB-012 |
| a double becomes an integer outside the range | BUG-003 | ROB-003/004/007/011 |
| the ODE solver ignores its own classification | BUG-004 | ODE-001/002/004/005 |
| variation of parameters refuses a non-elementary integral | BUG-005 | ODE-003 |
| the `method` field is empty | BUG-006 | ODE-006 |
| an iterative solver presents an uncertified answer | BUG-007 | LINALG-006/007/016/017 |
| an answerable spectrum is refused | BUG-008 | LINALG-008…011/014/015, TOPIC-009 |
| the accepted input range is too narrow | BUG-009 | LINALG-001/003/004/018 |
| the matrix readers disagree with each other | BUG-010 | LINALG-002, TOPIC-005/006 |
| a text-encoded number becomes the default | BUG-011 | TOPIC-007 |
| the workbench answers a different question | BUG-012 | TOPIC-008/018 |
| a check reports the wrong thing | BUG-013 | TOPIC-010/011/012/015 |
| a presentation step loses a correct answer | BUG-014 | TOPIC-002 |
| Frobenius builds the wrong series at a resonance | BUG-015 | TOPIC-013/019 |
| the inverse-Laplace numerator is applied twice | BUG-016 | TOPIC-014 |
| the printed result depends on an arbitrary choice | BUG-017 | TOPIC-016/017 |
| the envelope of a rational family is missed | BUG-018 | TOPIC-003 |
| Bertrand series are undecided | BUG-019 | TOPIC-004 |
| work grows without a bound before a limit | BUG-020 | ROB-001/002/009/010/015 |
| the C ABI can return invalid UTF-8 | BUG-021 | ROB-005 |

`reports/pass_rates.md` has the before/after table. Every "before" number was
measured by running the final harness against the previous phase's engine from a
detached worktree, so generator, seed and oracle are identical. No pass rate
dropped: the full gate is 269 native, 733 SymPy, 68 cross-check, 406/406 ODE,
324/324 converter, 200 recognizer checks and 377 widget tests.

The triage produced no new engine change — every fix was already in the phase
that found it, with its regression test. What the re-grouping adds is the
answer to "how many distinct mistakes were there", which is twenty-one, not
fifty-eight.

Next: the UI/UX plan, then the remaining anomaly audit phases.


## UI/UX redesign — phase 1 (navigation shell)

Branch `feat/ui-redesign`. The app now has a phone bottom bar (Home, Modules,
Settings), a searchable module directory that covers the navigation tree
exactly once, and a home card that opens the same directory. The directory is
generated from `_navSections`, so the drawer, command palette and directory
cannot disagree; a test compares their index sets. Selecting a module keeps
the typed input when the window crosses the sidebar breakpoint.

Input (type) is unified: `MathInputField` draws a symbol palette, parses the
text after a 320 ms pause and shows the formatted result, and warns about an
unclosed bracket, an extra one, a trailing operator or a dangling decimal
point in plain language. It is used by the derivative, integral, limit, ODE,
series and Taylor workbenches. Recent and favourite problems live in the
existing settings file, capped at 12 and deduplicated by page and input.

The app version now has one source: `scripts/common/gen_app_version.sh` reads
`app/pubspec.yaml` and writes `app/lib/src/app_version.dart`;
`scripts/common/bump_version.py` regenerates it, `run_tests.sh` checks for drift and
`app/test/app_version_test.dart` guards it.

Tests: 403 widget tests (388 before this phase), including the library,
math-input, navigation and version-source suites.

Next: the design-system documentation and phase 0 screenshots, then the
two-pane result layout, model-manager screen, accessibility and the final
report.

## UI/UX redesign — phase 0 (audit)

`reports/ux_audit.md` describes the app as it stands, from the source inventory
(162 labelled destinations, 154 unique module pages, 19 study articles) and
thirteen automatic screenshots in `reports/ux/before/` (phone/tablet/desktop,
light/dark, en/fa/ar/de, 1.0/1.5x text). The capture harness
`app/tool/ux_screenshots_test.dart` loads the real fonts, runs the real engine
and now fails the run on any layout exception, so an overflow cannot survive a
phase.

The first run found three real overflows, all fixed here: the ODE primary row
at 390 px, the settings quick-preference chips, and `TypeBadge` with a long
label. Twenty findings are ranked; the High ones are the old drawer navigation
(fixed in phase 1), the result without a method story or actions (phase 4) and
bottom-nav labels clipping at 1.5x text (phase 7). Catalogue measurements are
recorded too: ar/de/es/fr/hi/ja/pt/ru/tr/zh are missing the same 23 keys and
have 2666–2732 values identical to English; fa is complete.

Next: `docs/ui_design_system.md` and the shared result components.

## UI/UX redesign — phase 2 (design system)

`docs/ui_design_system.md` now defines the colour roles with measured contrast
(text 17.0:1 light and 18.2:1 dark, muted 5.1/8.0, accent 4.8/6.1), the 4 dp
`OdeSpace` scale, `OdeRadius`, `OdeElevation`, `OdeTarget` and `OdeMotion`
(`app/lib/src/design.dart`). The reusable components live in
`app/lib/src/widgets.dart`: `MethodBadge`, `VerifiedBadge`, `StepCard`,
`EmptyState`, `LoadingSkeleton` and `ErrorBanner`, alongside the existing
`SoftCard`, `SectionLabel`, `TypeBadge` and the three math renderers.

The result view already uses `VerifiedBadge` (only when the engine set
`verified`), and the ODE and integral workbenches use `EmptyState` before the
first solve, so two screens exercise the system. `step` is not wired to
`StepCard` yet; that is phase 4.

Tests: eight behaviour tests in `app/test/design_components_test.dart` (long
labels, expand/collapse with semantics, 48 dp header, retry callback, skeleton
live region, token values) and a Linux-only golden of the component gallery in
`app/test/design_golden_test.dart` (`app/test/goldens/design_system.png`).
The full widget suite is 413 tests, all passing.

Next: the result experience — method explanation, collapsible steps, actions,
verification, honest messages and a cancelable solve.

## UI/UX redesign — phase 4 (results experience)

The answer card now carries the method as `MethodBadge` with a one-sentence
reason drawn from `ui.why.<method>` (20 method names, 29 reasons in `en` and
`fa`). Steps are `StepCard`s: the first opens, the rest wait, and one
"Expand all / Collapse all" control sits above the list. The body of a step is
built only while it is open, so a fifteen-step proof does not lay out fourteen
hidden subtrees.

Four result actions follow the badge: copy as text, copy as LaTeX, share (a
copyable summary with the problem, answer and method), save to favorites, and
"Edit input", which focuses the workbench field again. Save appears only when
the result knows its problem and the surrounding `SolveJournal` knows its
page, because a favourite that cannot be reopened is a dead entry.

Solving already ran on an isolate. Phase 4 makes the wait visible and
stoppable in one place: `SolveStatusBar` in the shell watches
`NativeEngine.running` and shows the same progress-and-cancel bar for every
workbench. `NativeEngine.cancelAll()` completes a cancel signal, the page
clears its busy flag immediately and the abandoned isolate is discarded
(Dart cannot interrupt native code, so the CPU work may finish later; the UI
does not wait for it). A 60 s `EngineTimeout` has its own localized sentence
instead of "engine error", and `EngineCancelled` is silent by design.

Failures render `ErrorBanner` with an actionable hint chosen from the error
family — simplify or ask for a numeric value, unsupported family, or syntax —
and an "Edit input" action. A failed plot shows the same banner in place with
"Try again"; its timeout has a distinct sentence.

"Try another method" is not built: the C ABI has no way to force a method, and
`alsoForms` lists alternative classifications, not alternative solvers. It is
recorded as a recommendation instead of faking a control.

Tests: `app/test/results_experience_test.dart` (8), `app/test/solve_lifecycle_test.dart`
(5: guard, cancel, timeout, status bar, message mapping),
`app/test/plot_failure_test.dart` (1); the full suite is 427 tests.

## UI/UX redesign — phase 5 (Settings, About and the model manager)

Settings now has a **Recognition** group beside Appearance, Language,
Typography, Reading, Solutions, Workspace, Data, Device and About. It states
what actually reads handwriting in this build — the template scanner inside
`libodecore`, offline, no download — and, only when the build opts in on
Linux/Windows, a way into the model-manager preview.

About already drew the app version from the generated `app_version.dart`, which
`test/app_version_test.dart` checks against `app/pubspec.yaml`; the engine
version is a separate badge, because the two numbers are not the same thing.
`test/settings_groups_test.dart` asserts the groups, the version, and that
every preference written through `AppSettings` survives a reload of the same
store (theme, palette, locale, text scale, steps, checks, graphs, LaTeX copy,
reduce motion, contrast, compact, desktop mode).

**Model manager preview** (`app/lib/src/pages/model_manager_page.dart`):
`ModelRepository` is the contract; `FakeModelRepository` provides the built-in
scanner plus the int8 and fp32 pix2text packages with the measured numbers
(20.2% exact at oracle@3, 25/124; 15.3% greedy; 31 MB / 210 MB). Install, set
active, remove, test speed and import-from-file all work against the fake, and
the incompatible package refuses installation with the reason (more RAM than
the 8 GB target) instead of a dead button. A banner says the screen is a
sample repository and that the built-in scanner is what runs today.

The whole screen is compiled out unless
`--dart-define=INFINIT_MODEL_MANAGER=true`, and the settings entry appears only
on Linux/Windows, so a phone build cannot link it by accident.

Tests: `app/test/model_manager_test.dart` (7) and
`app/test/settings_groups_test.dart` (2). Screenshots:
`reports/ux/after/model-manager-desktop-en.png` and
`model-manager-phone-fa.png`.

## UI/UX redesign — phase 6 (two-pane workbench and the keyboard)

Wide windows now use the space: `TwoPaneWorkbench` splits the ODE, integral,
limit, series and Taylor pages into an input column and an answer column at
940 dp of content width and 640 dp of height, and keeps the single column below
that. The divider drags, takes focus, moves with the arrow keys and exposes
increase/decrease actions to screen readers; each workbench remembers its
split for the session. Either pane scrolls alone, so a long solution does not
push the input off the screen.

The same component binds Ctrl/Cmd+Enter (solve), Ctrl/Cmd+E (focus the input)
and Ctrl/Cmd+Shift+Backspace (clear the workbench), and the shell's shortcut
sheet lists them beside search, settings and F1. The bindings live inside the
workbench's focus subtree, so a text field elsewhere keeps its own keys.

Two honest limits: there is no "try another method" control because the C ABI
cannot force a solver (recorded in phase 4), and `setSurfaceSize` in widget
tests does not move `MediaQuery`, so the split adds a 640 dp minimum height
rule rather than trusting an 800x600 media size. Both rules are documented in
`docs/ui_design_system.md` §10a.

Tests: `app/test/two_pane_test.dart` (4: stacked layout, split layout, drag and
arrow keys, shortcuts). The full suite is 440 tests. Screenshot:
`reports/ux/after/ode-desktop-split-en.png`.

## UI/UX redesign — phase 7 (accessibility, localization, first run)

**Spoken math.** `MathBlock`, `MathInline` and every `$...$` fragment inside
`MathText` now carry a `Semantics` label built by `spokenMath`: a formula is
read as "y equals x to the power of 2" rather than TeX, and the visual glyphs
are excluded from the tree so a screen reader does not spell them. It uses the
ASCII `plain` form when the result has one.

**Contrast and targets.** A new test computes WCAG relative luminance for every
palette in light and dark and requires 4.5:1 for text, muted text and accents
and 3:1 for accent-on-tint; the high-contrast mode may only raise a ratio.
Home and Settings are checked against Flutter's Android tap-target and labelled
tap-target guidelines.

**200% text.** Three app screens and the Settings page are pumped at 2x; the
two overflows this found (the "Live preview" label and the writing-direction
row) are fixed with `Flexible`. Settings also gained a 2x test because it is
the densest page.

**Localization.** `app/test/i18n_parity_test.dart` requires Persian to have
every English key, every missing key in the ten lagging catalogues to be on the
complete list in `reports/i18n_gaps.md`, and that no listed key has since been
translated. It also enforces `i18n_leak_allowlist.txt`: no Persian or Arabic
text in `app/lib` except the digit table. A pseudo-localization test lengthens
every English sentence (the German/Finnish case) and pumps four screens; the
two overflows it found in the quick-tour rows and the linear-algebra metadata
row are fixed.

**Persian numerals.** A new preference (`ui.persian_digits`) shows counts and
preference labels as ۰۱۲۳۴۵۶۷۸۹. Formulas and input stay in Latin digits on
purpose: the engine reads and writes Latin, and a copyable formula must match
what was typed. The switch appears only while Persian is selected, and the
mapping lives in `DigitStyle` so it is tested once.

**First run (revised in 1.0.9).** The three-card dialog was removed on the
owner's request: it hid the home screen on every first launch. There is no
replacement modal; the home screen and the drawer explain the app. The phone
bottom dock was removed for the same reason: search, settings and home already
sit in the header, and the drawer now starts with Home, All modules and
Settings so the module tree is still one tap away.

**Motion.** Directional icons use `MirrorIcon`, which flips in RTL; the only
arrow that should not flip is the interval "from → to" glyph, which is
mathematical. The animation scale is now capped at 250 ms and reduce-motion
turns every animation off. Empty, loading and error states were audited across
the workbenches in phases 4-6 (skeletons, `EmptyState`, `ErrorBanner`, plot
retry).

Tests: `a11y_test.dart` (7), `contrast_test.dart` (2), `i18n_parity_test.dart`
(4), `pseudo_locale_test.dart` (1), `persian_digits_test.dart` (3).
`navigation_test.dart` now asserts that phones have no bottom dock and that the
drawer carries Home, All modules and Settings.


## UI/UX redesign — phase 8 (tests, verification, hand-over)

**Golden matrix.** `app/test/ux_matrix_test.dart` compares 36 screenshots:
home at phone/tablet/desktop x light/dark x EN/FA/AR/DE, plus the workbench and
Settings at every size and theme. Desktop is 1280 dp so the golden does not
pin the engine version printed in the sidebar; the 1440 dp shell is in the
review screenshots. `app/test/support/ux_harness.dart` holds the shared font
loading, view sizing and layout-error guard, and a golden run fails on any
overflow, not just on a pixel diff.

**Reader flows.** `app/test/user_flow_test.dart` drives the real shell and the
real engine: find a module in the directory, solve, expand every step, copy,
save, return home, reopen from history; then the same for an integral; then
move between two modules. It presses the visible Solve button; the performance harness starts the solve
with the documented Ctrl+Enter shortcut and says so.

**Measured performance.** `app/tool/ux_perf_test.dart` writes
`reports/ux_perf.md`: first frame 876 ms cold / 213 ms warm, solve 310 ms,
scroll 4.41 ms mean per frame (p95 7.23 ms, worst 8.72 ms, 0/40 over 16 ms) in
a debug build without a raster thread. It also records the host, Dart and Flutter versions so
the numbers are not floating claims. Two harness bugs were fixed while getting
honest numbers: asset loading inside `testWidgets` deadlocks on the fake clock
(load in `setUpAll`), and a pending plot timer fails the leak check unless the
fake clock is drained.

**Hand-over.** `HUMAN_CHECK_UX.md` is a 15-task, ten-minute list for the owner
(15 because three device-only checks cannot be automated). `reports/UIUX_REDESIGN_REPORT.md`
closes the audit's findings with the phase that fixed each, lists the test and
performance numbers, and states what was not verified: physical devices,
release raster, other platform builds, real screen readers and the 152
translation gaps.

`scripts/common/run_tests.sh` still runs `flutter test` (goldens included); the two
report-writing harnesses are opt-in behind `INFINIT_UX_REPORTS=1` so a test
run never rewrites reviewed screenshots.

Tests: 468 passing at the phase 8 commit, `flutter analyze` clean.

## Anomaly audit, phases 4–5 (done)

**Phase 4 — localization.** `en.json` is the source; `fa.json` is complete.
The ten fallback catalogues are allowed to lag by exactly the documented
152-key gap, their English-prose counts are frozen in
`i18n_english_fallback_baseline.txt`, and the guard checks empty values and
placeholders. An engine sweep of 424 requests in both languages found no
leaks. Reports: `reports/i18n_audit.md`, `reports/i18n_gaps.md`.

**Phase 5 — docs and contract.** 15 documented requests, 17 sample equations,
11 method claims, 7 README claims, 5 limitation probes and 48 stale-phrase
checks pass; 107 corpus responses satisfy the contract. The
variation-of-parameters fix is covered by `test_ode_policy`. ODE answers now
carry `variable`. Reports: `reports/doc_audit.md`, `reports/doc_tests.json`.
Open: AN-014 (release packaging does not stage the recogniser or its model).

**Next:** phase 6 (ASan/UBSan fuzz, slowest-solve table, 1,000-solve memory
loop, platform/packaging parity), then phase 7 guard scripts and the final
bug-hunt report.

## Anomaly audit, phases 6–7 (done)

**Phase 6 — robustness, performance, platform.** The clang ASan+UBSan build
passes all 269 native tests. A 30-minute JSON-ABI fuzz session stopped making
progress and exposed BUG-023: an implicit derivative had no node bound, so
order 10 of `y' = sin(x*y)` ran for more than 35 minutes. The loop now applies
the same 5,000-node bound as the explicit path and refuses with `too_complex`;
the fuzz driver gained a per-call watchdog so a hang costs one iteration. The
rebuilt library then ran the fixed seed again. The 107 corpus cases take 252 ms
in total and the slowest is 17.5 ms; 1,000 mixed solves grow RSS by 12 KiB after
the first 100 calls. Linux desktop is measured; Android and Windows are not
available here (`reports/platform_parity.md`, `reports/perf_solves.md`,
`reports/memory_solves.md`, `reports/asan_ctest.log`).

**Phase 7 — permanent guards.** `scripts/audit/` now holds `check_versions`,
`check_license`, `check_i18n`, `check_todos`, `check_docs`, `check_contract`,
`check_artifacts` and `check_routes`, plus the opt-in `fuzz_api`. The cheap ones
run in `scripts/common/run_tests.sh`; full route flows and fuzzing sit behind
`INFINIT_FULL_AUDIT` and `INFINIT_FUZZ_SECONDS`. The app now registers its own
Apache-2.0 licence, and `NOTICE` / `THIRD_PARTY_NOTICES.md` list every bundled
component. `reports/guards.md` documents each guard and its deliberate limits.

**Phase 8 — closing report.** `reports/UIUX_REDESIGN_REPORT.md` part II carries the
per-severity and per-category counts, the measurements, what could not be
checked and the follow-ups.

## Geometry campaign, Phase 0 (2026-12-04)

**Baseline before Phase 0.** `ctest` 269/269, `pytest` 734 passed,
`compare_cpp.py` 68 passed / 1 skipped, and every audit guard OK except
`check_license`: `Settings does not open the licence page`. `LicencesPage`
exists but is not instantiated anywhere. The owner chose to fix the guard
rather than the Settings UI (D-057). Flutter was not reached in the first
baseline run because `run_tests.sh` stops at the first failing guard.

**Changes.** `syncVerified` in `core/src/solver.hpp`; `addCheck` clears
`verified` on a failed check. New `geom_math.hpp`, `geom_common.hpp`,
`geometry.hpp`, `geometry.cpp` and `core/test/test_geometry.cpp`.
`geom_*` prefix routing in `topics.cpp`; `src/geometry.cpp` and the
`odetest_geometry` ctest entry in `core/CMakeLists.txt`. The route table is an
empty `std::array<GeomRoute, 0>` because a zero-size C array is ill-formed C++.
`check_license.sh` now accepts Settings -> `LicencesPage` or About ->
`showLicensePage`. Decisions D-056 (ask before real decisions) and D-057
(licence route) are recorded in `reports/DECISIONS.md`.

**Results after Phase 0.** `odetest_geometry` all checks passed; `ctest`
270/270; `pytest` 734 passed; `compare_cpp.py` 68 passed / 1 skipped; all audit
guards OK; `flutter analyze --no-pub --no-fatal-infos` no issues; `flutter test
--no-pub` 474 passed / 19 skipped. A final `./scripts/common/run_tests.sh` exited 0
with `All checks completed.`

**Flutter environment note.** The first full run failed with `Type 'Hyphens'
not found` because `app/.dart_tool/package_config.json` pointed at
`/home/RooTx/flutter` (Flutter 3.50.0) while `run_tests.sh` uses
`~/toolchains/flutter-sdk` (Flutter 3.47.8). `flutter pub get --offline` with
the pinned SDK regenerated the package config; the `pubspec.lock` churn
(`test_api` 0.7.14 -> 0.7.12, removed `listen`) was reverted. `.dart_tool/` is
generated and untracked.

**Open items.** `LicencesPage` is still not instantiated; the guard accepts the
About route, and the dead page is a follow-up. Phase 1 workbenches, their locale
keys, `kTopicCatalog` entries, navigation wiring and `geom_scene_2d` are not
started.

## Geometry campaign, Phase 1 vertical slice (2026-12-05)

**Scope.** The owner confirmed the reference table for `geom_line_2d` (intersection,
angle, point-to-line distance, foot, reflection, and explicit parallel/coincident
failures), a separate `geom_scene_2d` drawing request, and a dedicated page
index 171 under the Geometry section (D-058).

**Changes.** `core/src/geometry_basic.cpp` implements the two-line workbench;
`geometry.cpp` registers it in the route table and `CMakeLists.txt` builds it.
`graph.hpp`/`graph.cpp` add `GeomPrim2D`, `GeomScene2DOutput` and
`buildGeomScene2D`; `api.cpp` serialises `geom_scene_2d` and admits it to the
graph whitelist. Native tests cover the exact intersection, symbolic
coordinates, the numeric-coordinate path, all three refusal codes and the scene
primitives. `python/tests/test_geometry_topics.py` checks the topic against
SymPy and pins the scene JSON. The Flutter side gained `GeomPrimView`,
`GeomScene2D`, `NativeEngine.geomScene2dAsync`, the `GeomScenePlot` painter,
`TopicSpec.scene`, the `geom_line_2d` catalogue entry, workbench wiring, the
drawer link at index 171, and `en`/`fa` catalogue keys with the other ten listed
in `reports/i18n_gaps.md`. A widget test solves the default pair, opens the
Graph tab and waits for the painted scene.

**Results.** `odotest_geometry` all checks passed; `ctest` 270/270; `pytest`
739 passed (five new geometry cases); `compare_cpp.py` 68 passed / 1 skipped;
all audit guards OK; `flutter analyze --no-pub --no-fatal-infos` no issues;
`flutter test --no-pub` 478 passed / 19 skipped; `./scripts/common/run_tests.sh`
exited 0 with `All checks completed.`

**Open items.** Phase 1's remaining Group 0/1 workbenches (triangles, circles,
polygons, similarity, solids, 3D lines/planes, spheres, coordinate conversion)
are not started; `geom_scene_2d` currently supports only the two-line scene.

## Geometry campaign, Phase 1 complete (2026-12-05)

**Scope.** The remaining ten Group 0/1 workbenches from the reference table:
`geom_triangle_solver`, `geom_triangle_centers`, `geom_circle_theorems`,
`geom_polygon_metrics`, `geom_similarity_ratios`, `geom_solids_3d`,
`geom_vectors_3d`, `geom_line_plane_3d`, `geom_sphere_3d` and
`geom_coords_convert`. The table's algorithms and checks take precedence over
the earlier per-topic sketches, as the owner asked.

**Changes.** `core/src/geometry_basic.cpp` adds the five 2D workbenches (SSS/SAS/
ASA/AAS/SSA with ambiguous detection, the five triangle centres and the Euler
line, circle power/tangent/polar/radical axis/exact intersections, shoelace and
convex hull, section/bisector/homothety). `core/src/geometry_3d.cpp` adds the
five 3D workbenches (prism-to-Platonic solids, vector products, planes and skew
lines, spheres through four points via a 4x4 determinant, coordinate systems
with Jacobians). `geom_common.hpp` gains the shared degree/vector helpers and
`geometry.cpp` registers all eleven routes. `buildGeomScene2D` now infers the
triangle-centre, circle, polygon and similarity scenes from the present keys and
draws circles and polygon edges as segment primitives; the `geom_scene_2d` key
whitelist was widened accordingly. The Flutter catalog gains ten entries with
segmented selectors, the painter gains roles and labels for vertices, centres,
circles, hulls and bisectors, and navigation uses indices 172-181 under the
Geometry group. `en`/`fa` carry every new topic, field, choice, step, check and
error string; the other ten catalogues list all 395 new keys in
`reports/i18n_gaps.md`.

**Tests.** Native coverage pins every default exact case, a numeric-coordinate
path where one exists, the stable refusal codes and the new scene roles. The
SymPy oracle checks areas, centres, powers, hulls, products, planes, spheres and
coordinate conversions, and pins the four new 2D scenes.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
751 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
`flutter analyze` no issues; `flutter test` 488 passed / 19 skipped;
`./scripts/common/run_tests.sh` exited 0 with `All checks completed.`

**Open items.** Phase 2 and later (analytic geometry, linear-algebra geometry
and the remaining campaign phases) are not started. The 2D painter still draws
circles as 96 segments; a dedicated circle primitive would be a visual change
for a later pass.

## Geometry campaign, Phase 2 complete (2026-12-05)

**Scope.** The six Phase 2 workbenches from the reference plan:
`geom_curve_2d_diff`, `geom_osculating_evolute`, `geom_frenet_3d`,
`geom_arc_reparam`, `geom_isoclines` and `geom_phase_geometry`. The existing
`envelope`, `orthogonal`/`oblique` trajectory and `wronskian` pages stay under
the Geometry section home and keep their top-level JSON modes, as the plan
asks.

**Changes.** `core/src/geometry_diff.cpp` implements all six topics in the
exact-first style: `simplifyStrong` derivatives, signed 2D curvature, the
Frenet frame and planes, symbolic arc length with `integrate`, a labelled
numeric fallback, isocline level sets with a numeric slope witness, and the
2x2 spectral geometry (trace, determinant, eigenvalues, eigenvectors, stable
and unstable subspaces, nullclines). `geometry.hpp`/`geometry.cpp` register the
six routes and `CMakeLists.txt` builds the new translation unit.
`buildGeomScene2D` gained `scene=curve|evolute|isoclines|phase`; curves,
evolutes, isoclines and eigenlines are sampled as segment primitives, the
isocline branch accepts both `field_f/field_p/field_q` and the catalogue
`f/p/q`, and the painter colours the new roles. The Flutter catalogue gains six
entries with `sceneMode` and `profile`, navigation uses pages 182-187 under
Geometry, `_curvatureProfile` draws κ(t)/τ(t) through the existing `sample`
mode, and `en`/`fa` carry 119 new topic, field, choice, step, check, warning and
error keys; the other ten catalogues list them in `reports/i18n_gaps.md`.

**Tests.** `core/test/test_geometry.cpp` pins the helix (κ = τ = 1/2), the
straight line (κ = 0 with the labelled undefined frame), the planar curve
(τ = 0), the circle evolute/involute, the circle and helix arc length, the
non-affine parabola inversion warning, the isocline equations and slope
witness, and the centre/saddle/stable-node phase portraits. The SymPy oracle in
`python/tests/test_geometry_topics.py` re-derives curvature, torsion, the
Frenet frame, the centre of curvature, arc length, the isocline level sets and
the eigenvalues/eigenvectors, and pins the four new scene shapes. A Flutter
widget test solves the default curve, opens the Graph tab and checks both the
scene painter and the curvature profile.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
758 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
`flutter analyze --no-pub --no-fatal-infos` no errors or warnings (the
pre-existing `material.dart` infos remain); `flutter test --no-pub` 495 passed
/ 19 skipped; `./scripts/common/run_tests.sh` exited 0 with `All checks completed.`
The suite was run with `FLUTTER_BIN=/home/RooTx/flutter/bin` because the
`~/toolchains/flutter-sdk` copy (3.47.8) cannot compile its own framework on
this machine; the PATH SDK (3.50.0) is healthy. The JSON ABI fuzz driver now
also mutates `mode: "topic"` geometry requests and `geom_scene_2d` scenes; a
60-second ASan+UBSan run on `core/build-asan` completed 3,498 iterations with
no sanitizer report.

**Open items.** A dedicated circle primitive is still a later visual change.
The phase workbench covers the linear 2x2 case; nonlinear linearisation and
separatrix tracing stay in the existing dynamical-systems pages.

## Follow-up — dedicated circles and nonlinear phase linearisation

**Changes.** `GeomPrim2D` gained a `Circle` kind carrying its centre `(x, y)`
and radius `r`; `api.cpp` emits `"kind":"circle"` with `x`, `y` and `r`, and
`addCircle` now pushes one primitive instead of 96 segments. The Flutter model
adds `GeomPrimKind.circle` and a `radius` field, and `_GeomScenePainter` draws
them as an oval mapped through both axes. `geom_phase_geometry` accepts optional
`f`/`g` with `x0`/`y0`: it differentiates the field, evaluates the Jacobian at
the equilibrium, refuses a point that is not a zero (`geom_not_equilibrium`),
reports the equilibrium and Jacobian, and adds the equilibrium and central-
difference Jacobian checks. `geom_scene_2d`'s `phase` branch mirrors this and
draws the nonlinear field, zero contours and the equilibrium point.

**Tests.** The native geometry test pins the three circle primitives, the
nonlinear saddle `f = x - xy`, `g = y - xy` at `(1, 1)` (Jacobian
`[[0, -1], [-1, 0]]`, six checks), the non-equilibrium refusal, and the circle
JSON fields. The SymPy oracle re-derives the Jacobian and checks the nonlinear
scene roles and equilibrium marker; `plot_geometry_test.dart` parses a circle
primitive. `./scripts/common/run_tests.sh` now runs `flutter pub get` first so a
checkout resolved against another SDK cannot feed the pinned engine a stale
`package_config.json`.

**Open items.** Separatrix tracing and global nonlinear phase portraits stay
in the dynamical-systems pages.

## Geometry campaign, Phase 3 complete — linear-algebra bridge (2026-12-05)

**Scope.** Six workbenches that connect the linear-algebra engine to geometry:
`geom_transform_2d`, `geom_transform_3d`, `geom_conic_classify`,
`geom_quadric_classify`, `geom_quadratic_form` and `geom_least_squares_fit`.
The owner chose named transforms plus a raw matrix as input, and exact
classification with a labelled numeric fallback where the characteristic
polynomial does not close.

**Changes.** `core/src/geometry_lin.cpp` implements all six workbenches without
touching `core/src/linalg.cpp`. `geom_transform_2d`/`geom_transform_3d` compose
`matrix`, `rotate`, `scale`, `shear`, `reflect` and `translate` (3D also
axis-angle, Euler with an explicit order, and a quaternion), then report the
matrix, determinant, inverse and probe images, with a singular transform warned
and left without an inverse. The conic and quadric workbenches classify through
the exact eigenvalues and the affine part; the quadratic form reports its
matrix, eigenvalues, signature, definiteness and diagonal form. Least squares
solves the normal equations exactly, refuses underdetermined and singular
systems, and verifies the normal equations plus the orthogonal residual. The
route table grows from 17 to 23 entries; the Flutter catalogue gains six entries,
navigation uses pages 188-193 under Geometry, and `en`/`fa` gain the topic,
field, choice, step, check, warning and error keys (both catalogues reach 4,983
keys). The other ten catalogues fall back and are listed in
`reports/i18n_gaps.md` (897 missing keys at this point).

**Tests.** The native Phase 3 block in `core/test/test_geometry.cpp` pins a
rotation/reflection composition, a 3D Euler rotation, the conic classes
(ellipse, hyperbola, parabola, circle and the degenerate cases), the quadric
classes, the quadratic-form signature, and the least-squares line/quadratic with
its underdetermined and singular refusals. Six SymPy oracle tests re-derive the
transforms, the eigenvalue classifications and the normal-equation solution.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
764 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
`flutter analyze` no errors or warnings (the pre-existing `material.dart` infos
remain); `flutter test` 501 passed / 19 skipped; the i18n guard 6 passed.

**Open items.** Phase 4 adds the surface and geodesic workbenches.

## Geometry campaign, Phase 4 complete — surfaces, curvature and geodesics (2026-12-05)

**Scope.** Seven workbenches on surfaces: `geom_surface_tangent`,
`geom_first_fundamental`, `geom_second_fundamental`,
`geom_surface_curvature`, `geom_surface_curves`, `geom_christoffel` and
`geom_geodesics`. The owner chose the parametric/graph selector and a symbolic
ODE system plus a numeric geodesic path.

**Changes.** `core/src/geometry_surf.cpp` reduces both surface forms to one map
`r(u, v)` before differentiating, takes every derivative symbolically, and
substitutes `(u0, v0)` only at the end so special angles stay exact. The
workbenches report the normal/tangent plane, `E, F, G` and the line/area
elements, `e, f, g` and the Weingarten matrix, `K`, `H`, the principal
curvatures and the local shape, the normal curvature of a direction and the
asymptotic directions, the six Christoffel symbols with symmetry and
metric-compatibility checks, and the geodesic equations with a constant-speed
RK4 path. Principal curvatures are `H ± sqrt(H^2 - K)` accepted only when both
Vieta identities verify exactly; otherwise the result sets `closedForm = false`
and labels the numeric roots. The geodesic path is always numeric and labelled
`warning.geom_geodesic_path_numeric`; its equations are independently checked
against the Euler-Lagrange equations of `E u'^2 + 2F u'v' + G v'^2`. The route
table grows from 23 to 30 entries. The Flutter catalogue gains seven entries,
navigation uses pages 194-200 under Geometry, and `en`/`fa` gain 127 keys (both
catalogues reach 5,110 keys); the other ten catalogues fall back and the gap
list grows to 1,024 keys. `geom::sumTerms` moved into `core/src/geom_common.hpp`
so the Phase 3 and Phase 4 expression formatting share one implementation.

**Tests.** The native Phase 4 block pins the unit sphere at the equator
(`normal = (1, 0, 0)`, plane `x = 1`, `E = G = 1`, `e = g = -1`, `K = 1`,
`H = -1`, umbilic), the saddle `z = u^2 - v^2` (`K = -4/25`, exact surd
principal curvatures, asymptotic directions 45 and 135 degrees), the cylinder
(parabolic, one zero principal curvature), the plane (planar), the paraboloid
Christoffel symbols, the sphere geodesic equations and constant speed, the flat
cylinder geodesic, and the singular/unknown-form/bad-parameter refusals. Six
SymPy oracle tests re-derive the tangent plane, both fundamental forms, the
curvatures, the normal and asymptotic directions, the Christoffel symbols and
the geodesic path.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
770 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
`flutter analyze` no errors or warnings (the pre-existing `material.dart` infos
remain); `flutter test` 508 passed / 19 skipped; `./scripts/common/run_tests.sh`
exited 0 with `All checks completed.`

**Open items.** Global surface theory (Gauss-Bonnet, parallel transport,
minimal surfaces) stays for the next phase.

## Geometry campaign, Phase 5 complete — projective, algebraic and computational geometry (2026-12-05)

**Scope.** Five workbenches: `geom_projective_2d`, `geom_barycentric`,
`geom_resultant_elim`, `geom_bezier_spline` and `geom_voronoi_delaunay`. The
owner chose all five, the exact-rational Bowyer–Watson triangulation, and
arbitrary-degree Bézier curves.

**Changes.** `core/src/geometry_proj.cpp` adds the five workbenches.
`geom_projective_2d` treats a homography as an invertible exact 3×3 matrix:
the determinant and inverse are symbolic, points map as `P' = H P`, lines as
`l' = H^{-T} l`, and the four-point cross ratio is recomputed before and after
the map. A singular matrix is refused as `geom_bad_matrix`; an image with a zero
third coordinate is reported as `at infinity` with
`warning.geom_point_at_infinity` instead of failing. `geom_barycentric` solves
the 2×2 system for `(beta, gamma)` and sets `alpha = 1 - beta - gamma`, so the
coordinates sum to one by construction; the `case=weights` branch normalises
non-unit weights with `warning.geom_weights_normalized`; the signed-area ratios
and the inside/edge/outside class are checked exactly. `geom_resultant_elim`
builds the Sylvester matrix from low-to-high `polyCoeffs`, evaluates its
determinant with fraction-free Bareiss elimination, and checks both
`Res(q,p) = (-1)^{mn} Res(p,q)` and the product formula when the roots are
available; the gcd and common roots use exact polynomial Euclid, so the
symbolic elimination `x^2 + y`, `x + 1` returns `y + 1`. `geom_bezier_spline`
is arbitrary-degree: the point and its first two derivatives come from the
Bernstein form, subdivision from de Casteljau, and the arc length from adaptive
Simpson on the exact derivative, so the length is numeric and the result is
labelled `closedForm = false` with `warning.geom_bezier_numeric_length`.
`geom_voronoi_delaunay` is exact-rational Bowyer–Watson: orientation and
incircle are exact determinants, circumcentres are exact, and the Euler counts
`T = 2n - 2 - h`, `E = 3n - 3 - h` are checked. Because the incircle
determinant grows like the sixth power of the denominator, the sites are
restricted to integer coordinates in `[-100, 100]` (at most 40 sites) so every
`Rational` operation stays inside int64; duplicate, collinear and non-integer
sites are refused. The route table grows from 30 to 35 entries. The Flutter
catalogue gains five entries, navigation uses pages 201–205 under Geometry, and
`en`/`fa` gain 79 keys (both catalogues reach 5,189 keys); the other ten
catalogues fall back and the gap list grows to 1,103 keys.

**Tests.** The native Phase 5 block pins the default homography, an
affine homography with exact point/line images, the singular refusal and the
point at infinity; barycentric coordinates inside, outside and on an edge, the
weights branch and the degenerate-triangle refusal; the resultant `3` for
`x^2 - 1`, `x - 2`, a shared root, the symbolic elimination `y + 1`, cubic
versus quadratic, coprime quadratics and the zero polynomial; arbitrary-degree
Bézier endpoints, derivative, second derivative, subdivision and the numeric
length bounds; and the square, centre point, 3×3 grid, collinear, duplicate and
non-integer Delaunay cases. Five SymPy oracle tests re-derive the homography,
barycentric and area identities, the Sylvester resultant, the Bézier point and
derivatives with a quadrature arc length, and the Delaunay incircle/circumcentre
conditions.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
775 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
`flutter analyze` no errors or warnings (the pre-existing `material.dart` infos
remain); `flutter test` 513 passed / 19 skipped; `./scripts/common/run_tests.sh`
exited 0 with `All checks completed.`

**Open items.** Global surface theory (Gauss-Bonnet, parallel transport,
minimal surfaces) and the remaining computational-geometry workbenches
(convex hull, clipping, mesh simplification) stay for later phases.

## Geometry campaign, Phase 5.2/5.3 — implicit 3D surfaces and the geometry shelf (2026-12-05)

**Scope.** The owner chose a software 3D viewer and a new Geometry study
shelf, with fast gates only (no release builds). Phase 5.2 adds the
`implicit_3d` graph mode and a zero-dependency viewer; Phase 5.3 adds four
geometry study groups and six bilingual articles.

**Core.** `core/src/numeric.hpp`/`numeric.cpp` now expose `RealProgram` and
`compileReal`, so a parsed expression is compiled to RPN once and evaluated at
every grid point instead of recompiling the AST per sample. `evalReal` keeps
its old signature and delegates to the same path. `core/src/implicit_mesh.cpp`
adds `buildImplicit3DMesh`: the box is sampled on an `(n+1)^3` grid with
`n` clamped to `[8, 48]`, each cube is split into the six tetrahedra around the
body diagonal, and the zero set is extracted with exact sign-change
interpolation on the crossed edges. Per-vertex normals accumulate the
gradient-oriented triangle normals, the winding is chosen outward from the
inside-centre, and the output is capped at `maxTriangles` (default 16,000,
hard ceiling 24,000) with an honest `capped` flag. Empty windows, unknown
symbols and surfaces that miss the box are refused as `plot.empty_window`,
`plot.unsupported_form` and `plot.empty_mesh`. `api.cpp` serialises the mesh
as flat `vertices`/`normals` arrays plus `indices`, `bounds`, the grid size,
`vertex_count` and `triangle_count`, and the mode is on the graph whitelist.

**Flutter.** `ImplicitMeshResult` mirrors the JSON, `NativeEngine` gains
`implicitSurfaceAsync`, and `app/lib/src/implicit_surface_plot.dart` paints the
triangles with a fixed isometric camera: back-to-front depth sort, Lambertian
shading from the per-vertex normals, and a box frame. Page 206
(`ImplicitSurfacePage`) offers the expression, three variable fields, six window
fields, four resolutions and five examples; it is linked from the Geometry home
and the drawer, and `_lastPageIndex` moved from the stale 187 to 212 so every
new page is resumable. The Geometry shelf is `StudySection.geometry` with four
groups (`geomEuclidean`, `geomConics`, `geomCurvesSurfaces`,
`geomProjective`) and six articles on pages 207–212: Euclidean geometry,
conics, plane/space curves, surfaces and curvature, geodesics, and projective
geometry. Each article carries two worked examples with three steps.

**i18n.** `en` and `fa` gain 197 keys (11 page/plot strings and 186 article,
group and section strings) and reach 5,386 keys. The ten fallback catalogues
still hold 4,086 keys; `reports/i18n_gaps.md` grows from 1,103 to 1,300
documented gaps and its counts are updated.

**Tests.** `odetest_geometry` pins the implicit sphere (vertices on the
surface, unit normals, index bounds, box containment), the plane (`2n^2`
triangles at `z = 0`), the empty mesh, the unknown symbol, the empty window and
the triangle cap. The SymPy oracle re-derives the sphere radius, radial-normal
agreement and the plane, and checks the two refusals and the cap. The fuzz
driver adds `implicit_3d` and `surface` mutations and the expanded geometry
topic list. Flutter gains `geometry_articles_test.dart` (shelf membership,
pages, and every sentence in `en`/`fa`) and `implicit_surface_test.dart` (the
native mesh reaches the painter and the triangle count is shown). The existing
math-catalogue test renders every new formula in both languages.

**Phase 5 completion — parametric curves and surfaces.** After the owner chose
to close the scope gap, `curve_3d` and `param_surface_3d` were added.
`core/src/curve_surface_3d.cpp` samples `(x(t), y(t), z(t))` on a uniform grid
(`samples` clamped to `[16, 2000]`), stores a NaN for every undefined sample so
the painter breaks the polyline at a pole, and reports the finite bounds with a
five-percent margin. `param_surface_3d` samples `P(u, v)` on an
`(nu + 1) × (nv + 1)` grid (`nu`, `nv` clamped to `[4, 96]`), triangulates each
finite quad, and derives unit normals from central differences. A collapsed
pole column borrows the average of the neighbouring ring, which restores the
true pole normal; seam flags are computed by comparing the two boundary
columns/rows. Empty windows, unknown symbols and surfaces with no finite quad
are refused as `plot.empty_window`, `plot.unsupported_form` and
`plot.empty_mesh`; a curve with no finite point is `plot.empty_curve`.

`api.cpp` serialises the curve as one `curves` series with `ts/xs/ys/zs` and
`point_count`, and the surface as flat `vertices`/`normals` plus `indices`,
`nu`, `nv`, `u_closed` and `v_closed`. Flutter page 213 (`Curve3DPage`) draws
the polyline and page 214 (`ParamSurfacePage`) draws the triangle mesh; both
share the new `app/lib/src/view3d.dart` camera with the implicit viewer. The
Geometry home and the curve/surface study articles link to them, and
`_lastPageIndex` moves to 214.

**i18n (completion).** `en` and `fa` gain 15 keys for the two pages and reach
5,401 keys; `reports/i18n_gaps.md` grows from 1,300 to 1,315 documented gaps.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
778 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
ASan/UBSan fuzz 2,192 iterations with no finding; `flutter analyze` no errors or
warnings; `flutter test` 519 passed / 19 skipped; `./scripts/common/run_tests.sh`
exited 0 with `All checks completed.`

**Open items.** The Phase 5 exit gate now has all four graph modes
(`geom_scene_2d`, `curve_3d`, `param_surface_3d`, `implicit_3d`). The Phase 5.1
extras (duality, homography from four correspondences, trilinear coordinates,
implicitization, endpoint curvature) stay deferred. No release build or
packaging was run, per the owner's answer.

## Geometry campaign, Phase 5.1 extras complete — trilinears, duality and implicitization (2026-12-06)

**Scope.** The last three Phase 5.1 extras, added as new `case` branches of the
existing workbenches so the route table, navigation and page indices stay
unchanged: trilinear coordinates in `geom_barycentric`, conic polarity/duality
in `geom_projective_2d`, and implicitization in `geom_resultant_elim`. The
earlier extras — homography from four correspondences and exact Bézier
curvature at the midpoint and endpoints — were already committed.

**Trilinears.** `geom_barycentric` now reports the opposite side lengths
`a, b, c` and the trilinears `(\alpha/a : \beta/b : \gamma/c)` for every
barycentric point. `case=trilinear` normalises homogeneous trilinears by
`a x + b y + c z` and reconstructs the barycentrics and the Cartesian point;
the identities `\alpha = a x`, `\beta = b y`, `\gamma = c z` and
`a x + b y + c z = 1` are checked exactly. Equal trilinears `1 : 1 : 1` return
the incenter `1/(\sqrt{2} + 2)` of the reference right isosceles triangle. The
number parser also accepts `:` as a separator, matching the usual `x : y : z`
notation.

**Conic duality.** `geom_projective_2d` gains `case=duality`. The conic matrix
is symmetrised, the polar of `P` is `C P`, the pole of `l` is `C^{-1} l`, and
the dual conic is `adj(C)`. Three exact checks pin
`(C P) \cdot (C^{-1} l) = P \cdot l`, `C^{*} C = \det(C) I` and `C P_l = l`;
a singular conic is refused as `geom_bad_matrix`.

**Implicitization.** `geom_resultant_elim` gains `case=implicitize`: the
resultant of `x - x(t)` and `y - y(t)` with respect to the parameter is the
implicit polynomial `F(x, y)`, checked by substituting the parametrisation at
several parameter values. A non-polynomial component is refused as
`geom_bad_polynomial`; a parametrisation whose resultant vanishes identically
warns `warning.geom_implicitize_degenerate`. The default `(t, t^2)` returns
`y - x^2`, and `(t^2, t^3)` returns `x^3 - y^2`.

**Tests.** The native geometry block pins the incenter point, the side lengths,
the unit-circle polarity (with the pole `(1, 0, 0)` on the line at infinity),
the singular-conic refusal, the parabola and the cusp. The SymPy oracle
re-derives the trilinear relations and incenter, the polar, pole and adjugate,
and `resultant(x - t^2, y - t^3, t)`; it also asserts the non-polynomial
refusal.

**i18n.** `en` and `fa` gain 23 keys and reach 5,466 keys each; the ten
fallback catalogues stay on the documented gap list, which grows from 1,315 to
1,380 keys. The prose counts in `reports/i18n_gaps.md` are updated to match.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
796 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
ASan/UBSan fuzz 9,591 iterations with no finding; `flutter analyze` 111 infos
and no warnings or errors; `flutter test` 522 passed / 19 skipped;
`./scripts/common/run_tests.sh` exited 0 with `All checks completed.`

**Open items.** Phase 6 remains: global surface theory (Gauss–Bonnet, parallel
transport, minimal surfaces) and the computational-geometry workbenches
(convex hull, clipping, mesh simplification). No release build or packaging was
run.

## Catalogue reduction — six interface languages (2026-12-06)

**Scope.** At the owner's request the app now ships six catalogues: `en`,
`fa`, `de`, `es`, `fr` and `ru`. The `ar`, `hi`, `ja`, `pt`, `tr` and `zh`
JSON files were deleted entirely, together with their tests, baseline entries,
goldens and documentation references.

**Changes.** `I18n.load` already discovers languages from the asset manifest,
so the settings picker dropped the six catalogues without a Dart change. The
Dart parity test and the Python guard now enumerate the six remaining
catalogues; the English-prose baseline keeps `de`, `es`, `fr` and `ru`; the UX
golden matrix covers English, Persian and German and the six Arabic home
goldens and two Arabic review images are removed; the opt-in screenshot
harness uses Russian in place of Arabic. `README.md`, the migration status, the
coming-soon catalogue notes and both Myket listings now say six languages.
`reports/i18n_gaps.md` documents 1,380 gaps across four fallback catalogues,
and the 30 November localisation audit keeps its historical table with an
update note. `l10n.dart` keeps the generic `{'fa', 'ar', 'he', 'ur'}` RTL
fallback because it answers script direction for any locale code; it does not
ship an Arabic catalogue.

**Results.** `ctest` 270/270; `pytest` 796 passed; `compare_cpp.py` 68 passed /
1 skipped; all eight audit guards OK; `flutter analyze` 111 infos and no
warnings or errors; `flutter test` 522 passed / 19 skipped;
`./scripts/common/run_tests.sh` exited 0 with `All checks completed.` No native or
JSON change was needed, and `core/src/linalg.cpp` remains untouched.

## Geometry campaign — global surface theory (2026-12-06)

**Scope.** The first half of the remaining geometry work is one workbench,
`geom_global_surface`, with three `case` branches over the same surface form:
`gauss_bonnet`, `parallel_transport` and `minimal_surface`. A surface is
described either parametrically by `x(u, v)`, `y(u, v)`, `z(u, v)` or as the
graph `z = f(u, v)`, with the parameter rectangle `[u1, u2] x [v1, v2]`.

**Symbolic local data.** `buildLocal` keeps its point-substituting behaviour;
the new `buildLocalAt` switch and `buildLocalSymbolic` wrapper return the same
first and second fundamental coefficients as functions of `u` and `v`. A
`CompiledUV` helper compiles each symbolic surface expression once for the
quadrature grid or the transport loop; any free symbol other than `u`, `v` or
the built-in `pi` is refused.

**Gauss–Bonnet.** On a closed surface the workbench integrates
`K sqrt(EG - F^2)` over the parameter rectangle with two-dimensional Simpson
quadrature and compares the total with `2 pi chi`, where the owner supplies
`chi`. The default unit sphere gives `4 pi` (difference `4.1e-7`); the torus
with `chi = 0` gives zero. The result is numeric, sets `closed_form=false` and
warns `warning.geom_gauss_bonnet_numeric`.

**Parallel transport.** The six Christoffel symbols and the surface derivatives
are compiled; classical RK4 integrates
`dX^k/dt + Gamma^k_ij gamma'^i X^j = 0` along a user curve `(u(t), v(t))`.
The workbench reports the initial and final vectors, the relative norm drift
and, for a closed loop, the holonomy angle. A second initial vector rotated by
90 degrees in coordinates must produce the same angle, which checks that the
holonomy is independent of the chosen vector. The default latitude at
colatitude `pi/3` closes with a half-turn holonomy, matching the enclosed solid
angle `2 pi (1 - cos(pi/3)) = pi` up to orientation. The result is numeric and
warns `warning.geom_transport_numeric`.

**Minimal surfaces.** The symbolic mean curvature `H` is classified exactly
when the simplifier reduces it to zero (helicoid, Enneper and Scherk's graph)
and is otherwise sampled on an interior `9 x 9` grid. The catenoid is minimal
only after `cosh^2 - sinh^2 = 1`, which the simplifier does not apply, so it is
classified from the samples and warns `warning.geom_minimal_numeric`. For a
graph the workbench also writes the minimal-surface PDE and checks
`2 (1 + f_u^2 + f_v^2)^(3/2) H = (1 + f_v^2) f_uu - 2 f_u f_v f_uv + (1 + f_u^2) f_vv`;
the unit sphere (`H = -1`) and the paraboloid are not minimal.

**Wiring.** `kGeomRoutes` grows to 36 routes; the catalogue entry carries the
three cases and their fields; page 215 hosts the workbench and the geometry
drawer links it after geodesics. `en` and `fa` gain 52 keys and reach 5,518 keys
each; the four fallback catalogues stay on the documented gap list, which grows
from 1,380 to 1,432 keys. The prose counts in `reports/i18n_gaps.md` match.

**Tests.** `core/test/test_geometry.cpp` pins the sphere and torus integrals,
the latitude holonomy, the catenoid, sphere, Scherk and paraboloid
classifications, the `t`-only curve refusal and the unknown-case refusal. The
SymPy oracle re-derives `integral sin(u) du dv = 4 pi`, the torus integral zero,
the solid angle `2 pi (1 - cos(pi/3))`, the catenoid numerator zero, Scherk's
PDE zero, and the non-minimal sphere and paraboloid.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
797 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards OK;
`flutter analyze` 111 infos and no warnings or errors; `flutter test` 523 passed
/ 19 skipped; `./scripts/common/run_tests.sh` exited 0 with `All checks completed.` No
release build or packaging was run, and `core/src/linalg.cpp` remains untouched.

**Open items.** The computational-geometry workbenches (convex hull, clipping,
mesh simplification) remain.

## Geometry campaign, polygon clipping (2026-12-06)

**Scope.** The first Phase 6b computational-geometry workbench:
`geom_polygon_clip`, Sutherland–Hodgman clipping of a simple subject polygon
against a convex clip window, with exact intersection vertices.

**Algorithm.** Both inputs are parsed as exact coordinate lists. The subject
and window are checked for self-intersection first, then normalized to
counter-clockwise order; the window must be strictly convex. Each window edge
defines an inside half-plane and the subject is clipped edge by edge. Crossing
points come from the exact line-line intersection
`t = cross(a - s, d) / cross(e - s, d)`, and repeated vertices are dropped
after every pass. A disjoint or lower-dimensional intersection is reported as
`warning.geom_clip_degenerate` rather than an error.

**Outputs and checks.** The result lists the clipped vertices `C1…Cn`, the
clipped area, perimeter, the subject and window areas, the removed area and the
area ratio. Three checks verify that every clipped vertex is inside or on the
window, that `0 <= area(clipped) <= min(area(subject), area(window))`, and that
every clipped vertex is inside or on the subject. Malformed lists raise
`geom_bad_data`; zero-area inputs raise `geom_degenerate_polygon`;
self-intersections raise `geom_self_intersecting_polygon`; a non-convex window
raises `geom_nonconvex_window`.

**Wiring.** `kGeomRoutes` grows to 37 routes; page 216 hosts the workbench and
the geometry drawer links it after Delaunay/Voronoi. `en` and `fa` gain 15 keys
and reach 5,533 keys each; the documented gap list grows from 1,432 to 1,447
keys (5,788 strings over the four fallback catalogues).

**Tests.** `core/test/test_geometry.cpp` pins the default square, the disjoint
empty result, the clipped triangle, the concave L-shape, clockwise
normalization, rational intersections, and every refusal. The SymPy oracle
reimplements Sutherland–Hodgman in exact arithmetic and compares the vertex
sets, areas and perimeters for the square, triangle, L-shape and rational
cases, then repeats the error cases.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
798 passed; all eight audit guards OK; `flutter analyze` 111 infos and no
warnings or errors; `flutter test` 524 passed / 19 skipped;
`./scripts/common/run_tests.sh` exited 0 with `All checks completed.` No release build
or packaging was run, and `core/src/linalg.cpp` remains untouched.

**Open items.** Convex hull as a standalone workbench and mesh simplification
remain in Phase 6b.

## Geometry campaign, convex hull and mesh simplification (2026-12-06)

**Scope.** The two remaining Phase 6b computational-geometry workbenches:
`geom_convex_hull` and `geom_mesh_simplify`.

**Convex hull.** The workbench runs Andrew's monotone chain over the input
points, sorting numerically and using exact orientation signs to pop clockwise
turns. Exact duplicates are removed first; the strict chain also drops
collinear boundary points. The hull vertices, area (shoelace) and perimeter are
exact. A collinear input returns a verified segment with zero area and
`warning.geom_hull_collinear`; coincident points return one vertex with
`warning.geom_hull_degenerate`. Four checks verify containment of every input
point, counter-clockwise convexity, that each hull vertex comes from the input,
and that the hull area is bounded by the bounding-box area.

**Mesh simplification.** The workbench accepts a closed, consistently oriented
triangle mesh (`vertices`, 1-based `faces`) and a target face count, then runs
Garland–Heckbert quadric-error edge collapse. Each triangle contributes its
plane quadric to its vertices; the cheapest edge is contracted at the best of
the optimal, endpoint and midpoint candidates. A collapse is accepted only if
the link condition holds, no incident face flips, and no duplicate face is
created. The result is numeric (`closed_form=false`,
`warning.geom_mesh_numeric`) and reports the simplified vertices and faces,
the volume before and after, the volume change and the maximum collapse error.
Checks verify that the output is still closed and consistently oriented, has no
degenerate face, keeps the volume sign, stays inside the input bounding box,
and reduced the face count; a target that cannot be reached adds
`warning.geom_mesh_target_unreached`.

**Wiring.** `kGeomRoutes` grows to 39 routes; pages 217 and 218 host the two
workbenches and the geometry drawer links them after polygon clipping. `en`
and `fa` gain 41 keys and reach 5,574 keys each; the documented gap list grows
from 1,447 to 1,488 keys (5,952 strings over the four fallback catalogues).

**Tests.** `core/test/test_geometry.cpp` pins the square, collinear, coincident
and duplicate hulls, the symbolic `pi` hull, the cube and octahedron
simplifications, and every refusal. The SymPy oracle reimplements the monotone
chain in exact arithmetic and compares hull vertices, areas and perimeters; for
the mesh it rebuilds the output edge map and volume independently, checks the
target and bounding box, and repeats the open, inconsistent, non-manifold and
bad-target refusals.

**Results.** `odetest_geometry` all checks passed; `ctest` 270/270; `pytest`
800 passed; `compare_cpp.py` 68 passed / 1 skipped; all eight audit guards and
the full route audit OK; `flutter analyze` no issues; `flutter test` 526 passed
/ 19 skipped; `./scripts/common/run_tests.sh` exited 0 with `All checks completed.` The Linux
release bundle was then built with `FLUTTER_BIN=/home/RooTx/flutter/bin
./scripts/linux/build_linux.sh` and produced
`app/build/linux/x64/release/bundle/infinit`; `ldd` reports no missing
libraries. No packaging was run, and `core/src/linalg.cpp` remains untouched.

## Bug-hunt and anomaly audit of the geometry workbenches (2026-12-06)

**Scope.** The two reference campaigns — the bug-hunt plan and the anomaly
audit plan — were run against `main` at `45197e6` (after the Phase 5/6
geometry work). The audit re-ran every existing harness first, then added an
independent geometry property harness with exact oracles. No test was deleted,
skipped, weakened or special-cased. `core/src/linalg.cpp` was not touched, and
no release build or packaging was run in this campaign.

**Baseline.** `ctest` 270/270; `pytest` 800 passed; `compare_cpp.py` 68 passed /
1 skipped; `classify_ode.py` 406/406 = 100.0%; `compare_latex.py --random 300`
324/324 = 100.0%; Flutter 526 passed / 19 skipped; all eight audit guards and
the quick route audit OK; `scripts/common/run_tests.sh` exit 0. The measured table is
in `reports/baseline.md`.

**Existing harnesses.** `linalg_hunt.py` exits 0 with 1,000/1,000 in every
feature; `topic_hunt.py --cases 100` exits 0; `calculus_hunt.py` exits 1 with
one range-limited `derivative` case (`integer_overflow`) and 1,000/1,000 in
every other class. The calculus case is an accepted range limit, not a wrong
answer. All 138 topic ids with their default requests return `ok=138`,
`error=0`, no contract violations, no `nan`/`inf`, and every check passes; the
`en`/`fa` catalogues agree on all 138 topics.

**New property harness.** `python/bughunt/geometry_hunt.py` checks the Phase
6b workbenches against independent exact oracles: Sutherland–Hodgman clipping
in `Fraction` arithmetic for convex and concave simple subjects and convex
windows (including collinear window points), Andrew's monotone chain in
`Fraction` arithmetic for hulls (integer, duplicate-heavy, near-equal rational
and collinear inputs), topology/volume/bounds invariants for QEM mesh
simplification on the cube, octahedron and perturbed cubes, and three
global-surface identities (Gauss–Bonnet on spheres, parallel-transport
holonomy modulo a full turn, and the minimal-surface classification of the
helicoid). Final run: 399 clip cases, 400 hull cases, mesh and global-surface
suites, **0 failures**. The harness itself had two oracle bugs (SymPy hull
vertex order, double-based hull sorting) which were fixed before it was used as
evidence; those were harness bugs, not engine bugs.

**Fixed.**

* BUG-024 / AN-023 — the three list parsers destroyed function parentheses, so
  `sqrt(2)` became `sqrt` and `2`. A shared `geom::listTokens` keeps balanced
  parentheses and trims only unmatched enclosing ones.
* BUG-025 / AN-024 — the convex hull sorted and measured its bounding box in
  `double`, so distinct rationals within one ulp compared equal and a real
  extreme point could be dropped; the exact area bound could also reject a
  correct narrow hull. The order, box and bound are now exact.
* BUG-026 / AN-025 — `check.geom_mesh_bounds` claimed every output vertex was
  inside the input box but allowed 25 % padding. The unconstrained QEM optimum
  is now clamped to the true box and the check tests the true box.
* BUG-027 / AN-026 — an irrational quadratic form reported
  `signature=(0,0,0)`, rank 0 and `indeterminate`. It now uses numeric
  eigenvalues, reports the real inertia, and labels the answer
  `closed_form=false` with `warning.geom_quadratic_form_numeric_eigenvalues`.
* BUG-028 / AN-027 — a convex clip window with a collinear point was rejected
  as `geom_nonconvex_window`; only reflex turns are rejected now.
* BUG-029 / AN-028 — an unbound symbol in a geometry field was silently read
  as zero (`evalReal` fallback): the clipper returned a verified `area = 0` for
  `subject="0,0; a,0; 0,1"`, and the 3D transform mixed a symbolic determinant
  with numeric quaternion/SVD values computed from `a = 0`. All geometry
  parsers now refuse free symbols except the constants `pi` and `e`.

**Post-fix measurements.** `odetest_geometry` and the full `ctest` suite
270/270 passed; `pytest` 801 passed (67 geometry tests); `compare_cpp.py` 68
passed / 1 skipped; `classify_ode.py` 406/406; `compare_latex.py --random 300`
324/324; all eight audit guards and the quick route audit OK; the 39 geometry
topics with default requests are all `ok` and `verified`. The authoritative
`scripts/common/run_tests.sh` (`INFINIT_FULL_AUDIT=1`) run is recorded in
`reports/FINAL_REPORT.md`.

**Remaining and unverified.** The convex hull still refuses coordinate
combinations whose exact numerator or denominator exceeds the checked
`int64`/`__int128` range (`integer_overflow`); the smallest observed case is a
denominator of `10^10` in a hull perimeter. This is a clean range refusal, not
a wrong answer, and is recorded as an accepted limit. QEM remains numeric by
design; the volume is diagnostic and not exactly preserved. `flutter analyze`
on the local 3.50.0 still shows 111 info-only `deprecated_member_use` notices
(AN-002); the pinned 3.47.8 is clean. No release build or packaging was run.

## UI/UX bug-hunt and anomaly audit (2026-12-06)

**Scope.** The same two reference campaigns were then run against the UI of
`main` at `e37df74` (after the geometry campaign). The redesign report
(`reports/UIUX_REDESIGN_REPORT.md`) and `reports/ux_audit.md` were read first,
then every reachable page was built at the two contract sizes and the overflow
stream was captured. No test was deleted, skipped or weakened;
`core/src/linalg.cpp` was not touched and no release build or packaging was
run.

**Contract.** 320×568 dp at the largest in-app text size
(`kTextScaleOptions.last = 1.25`), and 390×844 dp at 1.0, in the six shipped
catalogues (`en`, `fa`, `de`, `es`, `fr`, `ru`). This is recorded as D-077.

**Reconnaissance.** Read the navigation/flow/a11y/golden harnesses,
`ux_harness.dart`, the page controllers' dispose and async paths, and the
settings/locale plumbing. Two facts shaped the sweep: the app shell replaces
the platform text scaler with the saved in-app value (so the old a11y test's
“200%” was actually 1.25, AN-029), and Flutter 3.50 auto-scales a `WidgetSpan`
child (`_AutoScaleInlineWidget`), which `MathText` also scaled explicitly
(AN-030).

**Before.** The first en/fa sweep at 320 dp recorded 106 overflow errors: 102
inline-math `RenderLine` overflows at
`flutter_math_fork-0.7.4/lib/src/ast/syntax_tree.dart:563` over 51 pages (the
widest by 368 px), 2 Wronskian control rows and 2 study-library card footers.
As the maths fix landed, the other catalogues were swept: `de`/`es`/`fr`/`ru`
added 56 overflows (50 scan-button labels, 6 math-input suffix rows), and
Russian at 390 dp at 1.0 still had 21 scan-button overflows. The
theorem-pitfall header added 3 more in the en/fa sweep. Because fixes landed
between sweeps, these are recorded per evidence source rather than as one
additive total.

**Fixed.**

* BUG-030 / AN-030 — `MathText` scaled an inline formula twice (1.5625x at a
  1.25 setting) and gave it no width bound. It now asks `Math.tex` for 1.0,
  lets the `WidgetSpan` do the single scaling, and wraps the result in
  `FittedBox(fit: scaleDown)`. 102 overflows → 0.
* BUG-031 / AN-031 — the scan button always painted its localized word, which
  did not fit the suffix slot in de/es/fr at 320 dp or ru at 390 dp. It now
  measures the label under the inherited scaler and shows the icon alone when
  the word does not fit; the tooltip still names the action. 50 + 21 → 0.
* BUG-032 / AN-032 — the Wronskian add-function button and 96 dp variable
  field sat in a fixed `Row`; now a `Wrap`.
* BUG-033 / AN-033 — the theorem pitfall header was an unbounded `Text` in an
  icon `Row`; now `Expanded`.
* BUG-034 / AN-034 — the study-library card footer used `Text` + `Spacer` +
  arrow; the text is now `Expanded` and the `Spacer` removed, and the `_Stat`
  label is `Flexible`.
* BUG-035 / AN-035 — the math-input `suffixIcon` row inserted the trailing
  control unconstrained; it is now `Flexible`, so the scan button can drop its
  word and the keypad button keeps its place. 6 → 0 at 320 dp.
* AN-029 — the a11y test's 200% claim was corrected: it now asserts the real
  in-app ceiling (1.25) and a separate test keeps a raw 2.0 `MediaQuery` on
  `SettingsPage` alone. Raising the product ceiling is left open and is not
  claimed.

**Post-fix measurements.** A six-catalogue sweep of all 219 page indices at
320×568 dp and 1.25 records **0 overflow errors**, and the same sweep at
390×844 dp and 1.0 records **0**. A probe over 932 inline formulas found 30
reduced by the `FittedBox` (minimum 0.426, median 0.590), all others at natural
size. `app/test/narrow_layout_test.dart` (3 tests) is the permanent matrix;
the existing math-text, localized-widget, a11y, navigation, user-flow and
two-pane tests remain green (34/34), as do the UX matrix and design goldens
(7/7). `flutter analyze --no-fatal-infos` reports 0 errors and 0 warnings, with
only the tracked info-level `deprecated_member_use` notices (AN-002). The
authoritative `scripts/common/run_tests.sh` (`INFINIT_FULL_AUDIT=1`) result is
recorded in `reports/FINAL_REPORT.md`.

**Remaining and unverified.** The in-app ceiling was still 1.25 at the end of
this campaign; the next campaign raises it to 200% and measures it (D-081), so
this paragraph is superseded. The widest formula is reduced to ~43% of its
natural width on a 320 dp phone (D-078); it is readable but small. The six
catalogues still lag on prose keys listed in `reports/i18n_gaps.md`, unchanged
by this campaign. Release builds and packaging were not run.

## Maths-rendering and 200% campaign (2026-12-06, at `d2a7cb2`)

The UI/UX layout campaign closed at a 125% text ceiling and left AN-029 open.
The reader asked for the remaining issues to be fixed, so this campaign raised
the ceiling to 200% and audited every formula path.

**1. Shell sweep at 200%.** All 219 page indices, six catalogues,
320×568 dp, text scale 2.0. First run: 234 errors — 228 matrix-selector
`RenderFlex` overflows at `scanner/matrix_input.dart:357` (38 matrix pages × 6
languages, up to 29 px) and 6 `RangeError`s at
`pages/settings_page.dart:484` (the `_typography` label list still had four
entries while `kTextScaleOptions` had six). Fixed by making the Rows/Columns
label+picker a `Wrap` and naming all six sizes, with a percentage fallback if
the list and the names ever diverge, plus new `ui.text_huge` and
`ui.text_largest` keys in all six catalogues. Re-run: **0**.

**2. Permanent matrix at 150%.** Nine key screens × six catalogues, text scale
1.5: **0** errors, measured after the fixes. The full 219-index sweep at 1.5
was not run; 2.0 is the stricter case and it is the one swept in full.

**3. Formula corpora.** Every unique `$…$` in six catalogues (1,554), every
`en`/`fa` sentence containing maths (2,629), every static `ExView`/theorem
formula (304) and every engine-returned LaTeX string from 107 default requests
(258) was rendered in text and display style, at 320 dp, LTR and RTL, at 1.25
and 2.0. **0** parse or layout failures in every corpus. The equations were
never the problem; readability and announcement were.

**4. Readability probe.** At 320 dp and 2.0, 841 of the 1,554 catalogue
formulas were reduced by `FittedBox`: min 0.127, p10 0.294, median 0.589. The
worst was a long Euler step, effectively a grey line. Decision D-082: the
inline form stays a fitted preview and a tap opens the same TeX in a
display-style, scrollable dialog at 22 px (BUG-039), available at every text
size and announced through semantics.

**5. Screen-reader labels.** `spokenMath` replaced `\le` before `\leq` and
`\ge` before `\geq`, leaving a stray `q`; `\frac{1}{2}` became “over 1 2”;
`90^{\circ}` became “to the power of degrees”; arrows, integrals and most
Greek letters were stripped. The function now reads fraction/root operands
first, handles the degree sign, matches commands with a letter boundary and
names arrows, set relations, sums, integrals, limits, functions, all lower-case
Greek letters and the capital Greek letters (BUG-037, 3 new unit tests).

**6. Latent result-row defect.** `MonotoneStrip` placed a horizontal
`MathInline` in a `Row` without a bounded width; a wide interval plus the trend
label overflowed at 2.0. It is now a `Wrap` inside the existing `Expanded`
(BUG-038, new widget test). The route sweep does not solve a problem, so this
result-only row had been outside Part II's coverage.

**7. Permanent guards.** `app/test/narrow_layout_test.dart` now runs six
catalogues × nine key pages at 1.25, 1.5 and 2.0 (matrix and settings added),
plus the monotone-strip test and the single-scale ratio. `a11y_test.dart`
asserts `kTextScaleOptions.last = 2.0` inside the real shell.
`math_text_test.dart` covers comparisons, fractions/roots, degrees and the
enlargement dialog. `math_corpus_test.dart` renders every catalogue `$…$`
fragment plus every theorem statement in both styles (over 1,500 strings) and
fails on a parse or layout error. Throwaway probes were deleted.

**8. Analysis.** `flutter analyze --no-fatal-infos`: 0 errors, 0
warnings, only the tracked info-level `deprecated_member_use` notices (AN-002).
The authoritative `scripts/common/run_tests.sh` (`INFINIT_FULL_AUDIT=1`) result is
recorded below and in `reports/FINAL_REPORT.md`.

**Reports updated.** `reports/bugs/BUG-036.md` … `BUG-039.md`,
`reports/anomalies.md` (AN-029 closed; AN-036 … AN-039 added),
`reports/DECISIONS.md` (D-081, D-082), `reports/baseline.md`,
`reports/pass_rates.md`, `reports/FINAL_REPORT.md` Part III.

**Authoritative full suite** (`INFINIT_FULL_AUDIT=1`, log
`/tmp/opencode/full_suite_math_final.log`, exit 0, `All checks completed.`):
ctest **270/270**, pytest **801 passed**, native↔SymPy cross-check **68
passed / 1 skipped**, ODE classification **406/406 = 100%**, LaTeX round-trip
**324/324 = 100%**, Flutter **534 passed / 19 skipped**, audit guards
`check_versions`, `check_license`, `check_i18n` (6), `check_todos`,
`check_docs` (0 problems), `check_contract` (107 responses, 0 violations),
`check_artifacts` (1.0.9) and `check_routes --full` all OK. `flutter analyze`
reported 0 errors and 0 warnings. Screenshot regeneration stayed opt-in and
was skipped. No release build or package was produced.

## Handwriting board and recogniser campaign (2026-12-06)

**1. The board was a fixed 1600×900 canvas.** `InkBoard` painted into a
`CustomPaint` sized by a constant, so on a 390×844 phone the writable area was
the top-left part of a landscape sheet: the rest of the screen swallowed the
stroke, and a stroke that started outside the canvas vanished. The board now
takes the real constraints from `LayoutBuilder`, owns `_boardWidth/_boardHeight`,
and passes the visible size to the ink encoder. On a resize the existing strokes
are scaled uniformly and re-centred instead of being clipped, and the size is
persisted with the ink. `app/test/board_test.dart` adds a portrait (390×844)
and a landscape (1280×720) case that assert the canvas fills the window and a
stroke drawn at the bottom-right corner is recorded. 7/7 pass.

**2. Screenshot harness.** `app/tool/ux_screenshots_test.dart` still looked for
the pre-redesign drawer label "Browse all modules" and for a bare `FilledButton`
text; both had changed. The finders now use "All modules" and
`find.widgetWithText(FilledButton, …).first`. Regenerated
`reports/ux/after/` with `UX_OUT=after flutter test tool/ux_screenshots_test.dart`
(8/8) and the store set with `INFINIT_CAPTURE=1 flutter test --no-pub
test/store_screens_test.dart` (19/19), then `python3
scripts/common/make_store_assets.py` (exit 0). `05-ink.png` now shows the board filling
the phone.

**3. Recognition: what was actually wrong.** The shipped reader is the classical
OpenCV/template path. Six independent defects limited it:

- The 16×16 correlation compared one sharp raster against one sharp template, so
  a stroke a pixel off scored as another letter. It now compares a blurred
  (sigma 0.8) grid at nine one-pixel alignments and takes the best cosine
  (D-083).
- Stroke grouping merged strokes when their *boxes* nearly touched. A `/` and
  the following `s` 132 px apart became one glyph; the sample produced 9 symbols
  for 11. The touching rule now requires the sampled polylines themselves to be
  within a pen width (D-084, BUG-041). The same sample now yields 11 groups and
  recovers `)` at 0.89.
- `findContainer` accepted any tall glyph that enclosed a neighbour as a radical,
  so a parenthesis started a `sqrt(sqrt(...))` cascade. A radical must also be
  wide and shallow (`height <= 0.60 * width`); a parenthesis cannot pass
  (BUG-040).
- At phone resolution an italic `x` broke into a main diagonal plus a dot at
  each end. The fragment rule insisted on comparable heights and touching
  boxes, so `x` read as `,` `.` or `-` `t`. A compact-fragment rule now joins
  pieces with a size disparity, and the "÷" rule requires its dots to be a
  real share of the bar width so a long fraction bar cannot swallow a digit
  (BUG-042, D-086). Segmentation F1 rose 0.938 → 0.958.
- `f'(x)` was read as `integral((x)=2x, ')`: an italic `f` and `∫` are the same
  hook, and a prime is never an integration bound. `1/x` lost its numerator to
  `l`, because the existing `l`/`1` rule only looked left and right. Two
  context rules use the prime and the fraction bar to pick the classifier's
  alternative (BUG-043, D-087). The fraction rule accepts the one at any rank
  in the top three, because on a noisy STIX page `l` beat `]` while the digit
  sat third (D-090).
- The bank was built from STIX Two Math, but matplotlib's `stix` and `stixsans`
  math sets use STIXGeneral: its slanted `∫` scored as `f 0.813` and its `x`
  as `t 0.808`. The bank now also renders STIXGeneral and STIXGeneral Italic
  (495 templates, still 66 labels), which fixed both without a code rule
  (BUG-044, D-089).

The bank also gained a `sqrt` class (66 labels), rendered from the same
permissive fonts. It gives a handwritten radical a name and lets the renderer
fall back to `sqrt(...)` when the radicand is beside the sign rather than under
its bar; it did not by itself raise the measured handwriting score (D-088).

**4. Measured result.** The only external handwriting corpus available locally
is the MathWriting excerpt (CC-BY-NC-SA), so it is used for evaluation only and
nothing derived from it ships (D-085).

| path | before | after |
|---|---|---|
| symbol instances rebuilt from expression annotations (86 with the radical) | 8/81 top-1 (9.9%), 24/81 top-3 (29.6%) | **25/86 top-1 (29.1%), 36/86 top-3 (41.9%)** |
| isolated symbol inks whose class the bank has (34) | 5/34 top-1 (14.7%) | **8/34 top-1 (23.5%)** |
| MathWriting test expressions, exact | 0/100 | 1/100 |
| MathWriting test expressions, parser acceptance | 0/100 | 0/100 |
| printed dataset, segmentation F1 | 0.938 | **0.958** |
| printed dataset, symbol top-1 | 0.973 | **1.000** (113 symbols) |
| printed dataset, exact / parser | 10/12, 90.9% | **12/12, 100%** |
| 72-image tuning set, segmentation F1 | 0.989 | **0.993** |
| 72-image tuning set, symbol top-1 | 0.990 | **0.994** (695 symbols) |
| 72-image tuning set, exact / parser | 68/72, 98.0% | **72/72, 100% of 48 measured** |

The 72-image "before" row is commit `3a7ce6e` re-measured today on the same
generated set. The older plan document quoted 0.996 and 71/72 from an earlier
bank and commit; that number was not reproducible at `3a7ce6e`, so it is not
used as the baseline here.

The 86-instance handwriting count includes the five radical samples, which are
still 0/5 at 16×16; top-1 is 25/86 and top-3 36/86. They are reported, not
hidden. The 72-image set is the reproducible tuning set
(`make_dataset.py --variants 4 --seed 42`); its parser number is measured only
on the 48 readings that took the repair path, because `parse_valid` is null
when the repair does not run. Exact expression match, not that percentage, is
the primary number.

The expression number is the honest limit: 99 of the 100 test labels use
classes outside the 66-label bank (`\frac`, Greek, upper case), so a perfect
symbol matcher still cannot spell them. The local excerpt is also only 100
expressions. The gains that are real are printed expression reading (12/12 on
both printed sets) and handwriting symbol recognition (about three times
top-1); no 90–100% handwritten expression claim is made.

**5. Reproduce.** Build with `./scripts/common/build_core.sh` and
`cmake --build scanner/build -j8`; run `ctest --test-dir scanner/build
--output-on-failure` (9/9), `flutter test test/board_test.dart` (7/7) and
`flutter test test/scanner_engine_test.dart` (16/16). The evaluation harness
scripts are throwaway under `/tmp/opencode/` (`eval_symbols_full.py`,
`eval_symbols_supported.py`, `eval_ink.py`); the MathWriting excerpt stays in
`mathrecog_research/` and is not packaged.

## Shell navigation history and rebuilt artifacts (2026-12-06)

**Reported defect.** From an inner page, Back left the module and returned to
the Lab home. Reproduced as Home → Calculus → Taylor & Maclaurin → header Back:
the app showed `infinit` instead of `Differential & integral`. The same happened
with the Android system gesture.

**Root cause.** `HomeScreenState` does not push Navigator routes; it swaps
`_index` in place. That kept the header and scroll controller persistent, but
it also meant no page history existed. `_open` overwrote the current page, the
`PopScope` handler called `setState(() => _index = 0)`, and the header arrow
called `_open(0)` — three Home shortcuts rather than a stack (AN-045).

**Fix.** A `_PageLocation` list stores the page index, ODE seed, scan fields and
scroll offset. `_open` pushes the current location before moving; `_goBack`
pops and restores it, including scroll position after layout; Home clears the
stack. The header arrow and `PopScope` call the same `_goBack`, so the visible
button and the system gesture cannot drift. Launch-time start/resume pages have
an empty stack and still fall back to Home instead of exiting (BUG-045, D-091).

**Regression tests.** New `app/test/navigation_history_test.dart` covers the
header path Home → Calculus → Taylor, the system `handlePopRoute()` path
through a four-level article stack, and clearing the stack via Home. Full
`flutter test` is **539 passed, 19 skipped, 0 failed**; `flutter analyze
--no-fatal-infos` has no warning or error, and the eight audit guards
(`check_contract`, `check_i18n`, `check_todos`, `check_versions`, `check_docs`,
`check_license`, `check_routes`, `check_artifacts`) exit 0.

**Requested builds, rebuilt after the fix.**

| artifact | size | sha256 |
|---|---|---|
| `release/infinit-lab-1.0.9-android.apk` | 105.3 MB | `7769443d0d0ab1a9b842dee4a3f00973c1153b222c79a555e23e21134a147355` |
| `app/build/linux/x64/release/bundle` | 75 MB | — |

The APK carries `libodecore.so` for `arm64-v8a`, `armeabi-v7a` and `x86_64`,
and the release certificate is unchanged. The Linux bundle starts from
`app/build/linux/x64/release/bundle/infinit`; `ldd` reports no missing library
for the executable or `libodecore.so.0`. Nothing was packaged, published or
uploaded, and `app/pubspec.lock` was not committed.

## Release workflow guarantee (2026-12-07)

The 1.0.9 hotfix raised the build number by hand to `1.0.9+112`. Dispatching
the release workflow would then have bumped the name to `1.1.0` with the
formula's build `110`, which Android treats as a downgrade. The prepare step
also committed only `pubspec.yaml` even though the bump regenerates
`app_version.dart`, so the built package would have named `1.0.9` on its About
screen. `scripts/common/bump_version.py` now takes
`max(formula, current_build + 1)`; the workflow commits both version files.
`test_version_bump.py` covers `1.0.9+112 → 1.1.0+113` and the unchanged
formula-ahead path (BUG-046, AN-046).

The first dispatch after that fix exposed a second automation defect: the
version bump captured `gen_app_version.sh`'s stdout confirmation together with
the version, pushed a commit whose message contained both lines, and then
failed to create the tag. The confirmation now goes to stderr, stdout is one
version line, and a temporary-tree test pins that contract (BUG-047, AN-047).
The pushed `1.1.0+113` commit is retained and tagged for the corrected run.

CI on the release commit caught one stale assertion: the Settings footer test
hardcoded `1.0.x`, so the correct `1.1.0` screen failed it. The test now reads
`kAppVersion` from the generated single source (AN-048). The six workbench
goldens still differ only on the CI runner (0.08–0.27% of pixels) and pass
locally with the pinned 3.47.8; that pre-dates this release and is not a
release blocker.

## DFS/BFS bug hunt (2026-12-07)

The owner asked for a shallow-then-deep bug hunt driven by graph traversal.
A graph builder (output `reports/bug_hunt_graph.json`, write-up
`reports/bug_hunt_dfs_bfs.md`) walked 407 source files from the API, scanner,
app and script entry points: 109 reachable, BFS depth 3, DFS depth 8, five Dart
import cycles and nine test-unnamed leaves. A literal token sweep
(`stoi`/`stod`, `.value()`, `reinterpret_cast`, raw `new`, `assert`, division,
`sqrt`, `catch (...)`) was read hit by hit; none was a bug by itself.

The DFS leaves produced six real defects, all fixed with regression tests:

- BUG-048 / AN-049: Android never handled `load_board`/`save_board`/`clear_board`,
  so the handwriting board was blank after every restart.
- BUG-049 / AN-050: the ink prototype bank used `ink_samples` instead of the
  native `load_ink_samples`/`save_ink_samples`/`clear_ink_samples`, so personal
  calibration was lost on Android.
- BUG-050 / AN-051: `dispose()` cancelled the 700 ms autosave without flushing.
- BUG-051 / AN-052: a bow-tie crop was folded through the line at infinity; the
  corner-sign guard now returns the upright original.
- BUG-052 / AN-053: four `1.0.9` example filenames survived the 1.1.0 bump and
  failed `check_versions.sh`.
- BUG-053 / AN-054: removing the standalone scanner page left the desktop
  `infinit/import` channel with no Dart handler, so Linux/Windows drag-and-drop
  and Ctrl+V paste silently did nothing; the scan flow now owns the channel,
  accepts a dropped image directly, and offers Paste and Ctrl+V again.

The oracle harnesses found no new math defect: linalg 200/200 per workbench and
25/25 edge cases, geometry clip 79/79 and hull 80/80, calculus all features at
1000/1000 except the documented integer-overflow range limit, topics 200/200,
ODE 406 cases, determinism/parity 127/127 with zero differences, timeouts 25/25,
and a 30 s fuzz with 1400 iterations and no crash. Full `flutter test --no-pub`
is **553 passed, 19 skipped, 0 failed**; `flutter analyze --no-pub` is clean and
all eight audit guards exit 0.
