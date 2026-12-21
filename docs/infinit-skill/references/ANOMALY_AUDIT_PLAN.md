# infinit — Anomaly Audit Plan (find inconsistencies like a stale version label)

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

Systematically find and fix **anomalies**: places where the app, its build, its docs or its data disagree with themselves or with reality. Example already reported by the owner: the app's version is 1.0.7, but the **Settings screen still shows 1.0.0**. Find that bug's root cause and, more importantly, find every other bug of the same family, then add **automated invariant checks** so these anomalies cannot silently come back.

## 2. What counts as an anomaly (categories to hunt)

A. **Single-source-of-truth drift:** the same fact stored in several places that get out of sync (version, build number, app name, package names, release file names, **license type** (LICENSE file vs README badge vs About screen vs file headers vs package metadata; all must say Apache-2.0), license year/owner, supported ABIs, supported platforms).
B. **Stale or non-reactive UI:** a screen shows a value that does not update (settings not applied until restart, values cached too long, state lost on rotation, theme/language not refreshing a screen).
C. **Dead or placeholder UI:** buttons or menu items without a handler, TODO/placeholder text, unreachable screens, unused routes, options that change nothing.
D. **Localization anomalies (six UI locales; Persian and Arabic are RTL):** keys missing in one language, hard-coded strings, English text inside Persian mode (including solver step text), mixed digit styles, wrong text direction, untranslated errors.
E. **Documentation drift:** README/docs claim something the code does not do (or the reverse): limitations lists, supported methods, API examples, expression-syntax examples, build instructions, file names.
F. **Packaging and release anomalies (every shipped artifact: Linux tar.gz, RPM and AppImage; Windows Setup.exe and portable zip; Android universal APK and the three per-ABI APKs):** artifacts in `release/` or `dist/` built from an older version, wrong version inside the APK/bundle, wrong app name/icon/menu entry, install/uninstall leaving files behind, missing license files, debug builds shipped as release.
G. **Platform parity anomalies:** features or behavior that differ between Linux, Android (and Windows) without being intended.
H. **API/contract anomalies:** JSON fields that are sometimes missing, inconsistent error shapes, `closed_form`/status flags that contradict the result, version fields that do not match, unit/format inconsistencies between modes.
I. **Display anomalies:** text overflow/clipping, wrong minus signs, ugly or inconsistent number/fraction/exponent formatting, unreadable long expressions, wrong colors in one theme.
J. **Robustness anomalies:** crashes, hangs or freezes on empty input, huge input, odd Unicode (Persian digits, Arabic-Indic digits, full-width characters), pasted LaTeX, malformed JSON.
K. **Performance anomalies:** UI freezes during solving, solves that take much longer than similar ones, memory growth after many solves.
L. **Dependency and build hygiene:** unused or outdated dependencies, analyzer warnings, compiler warnings, hard-coded absolute paths, scripts that only work on the author's machine.

## 3. Phase 0 — Setup

1. Read the repository (see operating rules). Record the baseline test result. Read `INFINIT_TECHNICAL_AUDIT.md` and treat its items as already-known findings: verify whether each one is fixed, still open, or outdated, and add them to your table.
2. Create `reports/anomalies.md` with a table: `ID | category | severity | where | evidence | fix | status`. Every finding gets an ID (`AN-001`, ...).
3. Create the folder `scripts/audit/` for automated checks (Phase 7).

## 4. Phase 1 — Start with the reported bug: the stale version

1. Find **every** occurrence of a version number or version source: `pubspec.yaml`, Android `versionName`/`versionCode`, Linux/Windows runner metadata and CMake project version, `ode_core_version()` in the C++ core, build scripts (`build_*.sh`, `package_linux.sh`, `install_linux.sh`), file names in `README.md` and `release/`, About/Settings screens, docs, git tags, changelogs.
2. Trace exactly how the Settings screen gets its version string (hard-coded constant? stale generated file? cached value? wrong field?). Write the root cause in `reports/anomalies.md`.
3. Fix it with a **single source of truth**: the app version comes from `pubspec.yaml` and is read at runtime through the standard Flutter mechanism (or a build-time generated file produced by a script from the same source). The C++ engine version is separate and labeled "Engine version". Release file names and package names are generated from the same source by the scripts.
4. Add a test that checks the Settings/About screen shows the version from `pubspec.yaml`.
5. Verify that the **built artifacts** carry the correct version (Linux bundle/package metadata; for the APK read its manifest version with the SDK tools if available, otherwise inspect the Gradle output) and that anything stale in `release/` is flagged (do not publish; just report and regenerate only if the build works locally).

**Exit gate:** root cause documented, fix + test in place, `scripts/audit/check_versions.sh` passes.

## 5. Phase 2 — Static and structural sweeps (fast, broad)

Run these and record each finding in the table:
- Search for `TODO`, `FIXME`, `HACK`, `XXX`, `placeholder`, `lorem`, `coming soon`, `not implemented`, commented-out code blocks, empty `onPressed`/`onTap` handlers, unused routes and widgets.
- Hard-coded user-facing strings (not going through localization) in the Dart code.
- Hard-coded absolute paths, user names, versions, dates, URLs.
- `flutter analyze` (strict), `dart fix --dry-run`, `dart pub outdated`, compiler warnings with `-Wall -Wextra` for C++, `clang-tidy` and `cppcheck` if available. Triage; fix what is cheap and safe, log the rest.
- Dead code and unused dependencies.

## 6. Phase 3 — UI audit by actually driving the app

1. Write an integration test (or script) that **visits every route and taps every tappable element** on a fresh install in both languages and both themes, failing on any exception, render overflow, or unhandled error. Save screenshots of each screen.
2. **Settings audit:** for every setting, change it, check the visible effect immediately, restart the app (new process/test run), and check that it persisted and still applies. Also check defaults on first run.
3. Rotation/resizing/background-foreground: state must survive.
4. Text scale 1.0, 1.5, 2.0: no clipping or overflow.
5. Persian mode: direction, digit style, alignment, icon mirroring, mixed-direction strings (expressions inside Persian text).
6. Copy/share/export actions: verify the clipboard/output content is exactly what the screen shows.

## 7. Phase 4 — Localization audit

0. Start from the **existing** i18n leak check and `i18n_leak_allowlist.txt`: review every allowlist entry (an allowlist can hide real leaks), then extend the check to cover what it misses (solver step text, error messages, new modules). Do not rewrite it from scratch.
1. Compare **all six** locale files against the English source: missing keys, empty values, identical values that look untranslated, placeholders (`{x}`) mismatched between languages.
2. Run **every example of every module** through the core in both `"lang":"en"` and `"lang":"fa"` and check: same result, same number of steps, no Latin prose in Persian step text (math and symbols excluded), no Persian text in English mode.
3. Check error messages and validation messages in both languages.

## 8. Phase 5 — Documentation and contract drift

1. **Doc-tests:** extract every code/JSON/expression example from `README.md` and `docs/*` and execute it against the real core; each must behave as documented. Fix the doc or the code, whichever is wrong (decide by the intended behavior; record the decision).
2. Make sure README, docs and in-app texts never mention the deleted classical scanner or the old "no machine learning" claim, and that the offline/privacy statements stay true (network only for the optional, user-started model download).
3. Check the README "What it solves" and "Limitations" lists against reality using the corpora in `testdata/` plus new probes: every claimed solvable class has at least one passing test; every claimed limitation actually behaves as an explicit "unsupported" result (not a wrong answer).
4. JSON contract audit: define a JSON schema for responses (`docs/api.md` is the base); validate every response produced by the test corpora against it (required fields, types, error shape, flags like `closed_form` consistent with the result).

## 9. Phase 6 — Robustness, performance and platform checks

1. **Fuzzing** of the expression parser and the JSON API: generate random and mutated inputs (empty, extremely long, deeply nested parentheses, odd Unicode, Persian/Arabic digits, control characters, malformed JSON, huge numbers, repeated operators). Build with AddressSanitizer + UndefinedBehaviorSanitizer and run a time-boxed fuzz session (for example 30-60 minutes total). Every crash/hang/sanitizer report becomes a finding.
2. **Timeouts and freezes:** time each solver on the test corpora; list the slowest 20; verify that the UI stays responsive during the slowest ones.
3. **Memory:** run 1,000 solves in a loop and check that memory does not keep growing (leak check).
4. **Platform parity:** compare behavior and feature availability across the platforms you can build (record the ones you cannot).
5. **Packaging:** only with owner approval per `SKILL.md` §0, build release packages, install in a clean directory/profile, run, uninstall, and verify nothing is left behind and names/icons/menu entries/versions are consistent.

## 10. Phase 7 — Turn findings into permanent guards

Create runnable scripts in `scripts/audit/` and call them from `./scripts/run_tests.sh` (cheap ones always, expensive ones behind a flag):
- `check_versions.sh`: every version occurrence agrees with `pubspec.yaml` (allowed exceptions listed explicitly).
- `check_license.sh`: the license named in `LICENSE`, `README.md`, the About screen, package metadata and any file headers is Apache-2.0 everywhere; `NOTICE`/`THIRD_PARTY_NOTICES.md` exist and list every bundled third-party component (Dart packages, ONNX Runtime, models).
- `check_i18n.sh`: key parity across all six UI locales (or an explicit gap list), placeholder parity, no hard-coded strings in a defined set of directories.
- `check_todos.sh`: fails on new `TODO/FIXME/placeholder` in user-facing code unless listed.
- `check_docs.sh`: doc-tests from Phase 5.
- `check_contract.sh`: JSON schema validation of API responses.
- `check_artifacts.sh`: version/name consistency of built artifacts (when they exist).
- `check_routes.sh`: the "visit and tap everything" integration test.

## 11. Fix policy

- Fix an anomaly immediately when the fix is small and safe, and add a regression test or a guard script for it. For larger or risky changes, log them with a recommended fix in `reports/anomalies.md` and continue.
- Never hide an anomaly by deleting the check. Never change documented behavior silently: update docs and tests together.
- Prioritize: wrong data shown to users and crashes first, then dead UI and stale state, then localization, then cosmetic issues.

## 12. Deliverables

1. `reports/anomalies.md` (all findings with status), `reports/DECISIONS.md`, `reports/baseline.md`.
2. Fixes committed with regression tests, and the guard scripts in `scripts/audit/` wired into the test run.
3. A short summary table in `reports/FINAL_REPORT.md`: number of findings per category and severity, fixed vs open, what could not be checked (devices/platforms), and recommended follow-ups.