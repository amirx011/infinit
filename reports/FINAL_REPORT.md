# UI/UX redesign — final report

Scope: `UIUX_REDESIGN_PLAN.md`, phases 0 to 8, on branch `feat/ui-redesign`.
Nothing was pushed and nothing was released; the release gates of the bug-hunt
work (`BLOCKERS.md` B-001/B-002) still stand.

The short version: the app still runs on Flutter with the same state
management, the same engine and the same capabilities, but every screen now
has a navigation model that scales to 154 pages, a shared design system, a
result screen that explains itself, keyboard support on desktop, and an
interface that passes automated contrast, tap-target, text-scale, locale and
golden-layout checks.

## 1. What changed, phase by phase

| Phase | Commit | What the reader gets |
| --- | --- | --- |
| 0 — audit | `4608167` | `reports/ux_audit.md`: 14 findings, ranked, with 13 before screenshots. Three real overflows found and fixed as part of the audit. |
| 1 — navigation | `c634aed` | Phone bottom navigation, a searchable module directory covering all 154 pages exactly once, a "Browse all modules" card on Home. Every page reachable in one or two taps. |
| 2 — design system | `31027d3` | Design tokens (`app/lib/src/design.dart`), six shared components (`MethodBadge`, `VerifiedBadge`, `StepCard`, `EmptyState`, `LoadingSkeleton`, `ErrorBanner`), a Linux golden, and `docs/ui_design_system.md` with two screens rebuilt on it. |
| 4 — results | `9e1722d` | The answer names its method and why it was chosen, steps open one at a time or all at once, copy / copy-as-LaTeX / share / save / edit, one shell-level cancel, distinct timeout and failure messages, plot retry. |
| 5 — settings and About | `208247b` | Recognition settings group, About with app and engine versions from one source, and a model-manager preview compiled out unless asked for. |
| 6 — desktop | `5035011` | `TwoPaneWorkbench`: input left, answer right above 940 dp, draggable and keyboard-operable divider, per-workbench split, Ctrl+Enter / Ctrl+E / Ctrl+Shift+Backspace. |
| 7 — access, language, first run | `c28deed` | Spoken alternatives for formulas, WCAG-checked colours, 200% text, i18n parity against an explicit gap list, pseudo-localization, Persian numerals, mirrored directional icons, ≤250 ms motion, three skippable first-run cards. |

The plans' own files stayed the source of truth; `reports/PROGRESS.md` records
each phase as it landed.

## 2. Before and after

The audit's findings and where they closed:

| Finding | Closed in | Evidence |
| --- | --- | --- |
| UX-01 module reachable only through a 162-link drawer | phase 1 | bottom navigation + directory; `navigation_test.dart`; `modules-phone-en.png` |
| UX-02 result had no method story and no actions | phase 4 | `results_experience_test.dart`; `result-phone-en.png` |
| UX-03 bottom labels clip at 1.5x text | phase 4 | `home-phone-en-1.5x.png` |
| UX-04 settings runs under the viewport edge | phases 5, 7 | settings golden at 2x text; `a11y_test.dart` |
| UX-05 three layout overflows | phase 0, plus two more in phase 7 | harness fails on any overflow; `pseudo_locale_test.dart` |
| UX-06 wide screens still one 1120 px column | phase 6 | `ode-desktop-split-en.png`; `two_pane_test.dart` |
| UX-07 no empty, loading or retry state | phase 4 | `EmptyState`, `LoadingSkeleton`, `ErrorBanner`, plot retry |
| UX-08 Arabic and others mostly English | phase 7 | `reports/i18n_gaps.md` (152 keys), enforced by `i18n_parity_test.dart` |
| UX-09 no single "verified" signal | phase 4 | `VerifiedBadge` only when the engine verified |
| UX-10 settings reachable from three places | phase 5 | one destination and one shortcut |
| UX-11 example chips below 48 dp | phase 4 | tap-target guideline test |
| UX-12 icon-only actions had no tooltip | phase 1/4 | tooltips plus labelled tap-target guideline |
| UX-13 Persian digits inconsistent | phase 7 | `persian_digits_test.dart`; formulas stay Latin by design |
| UX-14 home hero duplicated the shortcuts | phase 1 | hero explains the workbench, shortcuts moved to navigation |

Screenshots: `reports/ux/before/` (13) against `reports/ux/after/` (20,
including first-run cards, the module directory, a solved ODE, an integral, the
desktop split and the model-manager preview). The golden matrix lives in
`app/test/goldens/matrix/`: 36 images across phone, tablet and desktop, light
and dark, English, Persian, Arabic and German.

## 3. Tests and measurements

Run on 30 November 2026, Linux, Flutter 3.50.0, Dart 3.14.0:

- **468** widget and integration tests pass (`cd app && flutter test`), of
  which 36 are golden comparisons and 3 are end-to-end reader flows (open a
  module, solve, read the steps, copy, save, reopen from history).
- `flutter analyze` reports no errors or warnings.
- Accessibility: WCAG contrast computed for every palette in both themes
  (4.5:1 for text, 3:1 for accent on tint), Android tap-target and labelled
  tap-target guidelines on Home and Settings, 200% text on three screens and
  the whole Settings page, and a spoken alternative for every formula.
- Localization: every Persian key exists; every missing key in the ten other
  catalogues is written down in `reports/i18n_gaps.md` (152 today) and the
  test fails in both directions; long-string pseudo-locale at four screens.
- Performance (`reports/ux_perf.md`, debug build, no GPU raster): first frame
  814 ms cold (engine load included) and 212 ms warm, a solve renders in
  310 ms, and scrolling the expanded answer costs 4.2 ms mean per frame
  (p95 5.3 ms, worst 5.8 ms, 0 of 40 frames over 16 ms).
- The core, SymPy, cross-check and converter suites are untouched by this work;
  their latest results are in `reports/pass_rates.md` and
  `reports/converter.md`.

Reproduce:

```sh
cd app && flutter test                                  # 468 tests, 36 goldens
cd app && flutter test --update-goldens test/ux_matrix_test.dart
cd app && UX_OUT=after flutter test tool/ux_screenshots_test.dart
cd app && flutter test tool/ux_perf_test.dart           # rewrites reports/ux_perf.md
./scripts/run_tests.sh                                  # everything; INFINIT_UX_REPORTS=1 adds the two harnesses
```

## 4. What could not be verified here

- **Physical devices.** No phone or tablet was attached, so the camera, the
  whiteboard's palm rejection, haptics and real touch scrolling were exercised
  only in widget tests and the Linux build. `HUMAN_CHECK_UX.md` is the
  10-minute list for the owner; tasks 14 and 15 are device-only.
- **Release rendering.** The performance harness measures build and layout in
  a debug JIT without a raster thread. Frame *paint* cost, shader warm-up and
  jank on a real GPU are not measured.
- **Other platforms' builds.** Android, Windows and iOS were not built in this
  session. The code paths are shared and the widget tests are platform-neutral,
  but a Windows build and an APK are still owed (B-002).
- **Real screen readers.** Semantics are asserted through Flutter's semantics
  tree, not through TalkBack or VoiceOver on hardware.
- **Translations.** Nine of the twelve catalogues fall back to English for the
  keys in `reports/i18n_gaps.md` (152 keys). They need a translator, not a
  test.
- **Model manager.** It is a preview against a fake repository and is compiled
  out unless `--dart-define=INFINIT_MODEL_MANAGER=true`.

## 5. Recommended next steps

1. Run `HUMAN_CHECK_UX.md` on one Android phone and one Linux desktop; file
   anything that fails as a numbered UX defect.
2. Translate the 152 keys (`reports/i18n_gaps.md`) — the file is the work
   order, and the parity test keeps it honest.
3. Build and smoke-test the Windows and Android packages, then close B-002.
4. Measure release frame times on the target phone before claiming smoothness;
   the current numbers are a lower bound on jank, not a release claim.
5. Finish the anomaly-audit phases 4–7 (localization audit, documentation
   drift, platform/robustness passes, permanent guards) and publish the
   bug-hunt report.

## 6. Pointers

- Design contract: `docs/ui_design_system.md` (§10a two-pane, §10b access).
- Audit: `reports/ux_audit.md`; screenshots: `reports/ux/{before,after}/`.
- Performance: `reports/ux_perf.md`.
- Owner checklist: `HUMAN_CHECK_UX.md`.
- Decisions taken along the way: `reports/DECISIONS.md` (D-037 onward).
- Phase log: `reports/PROGRESS.md`.
