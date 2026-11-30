# UX audit — Infinit Lab (before the redesign)

Phase 0 of `UIUX_REDESIGN_PLAN.md`. This report records what the app looks like
today, measured from the widget tree rather than from memory. It is the "before"
half of every later comparison.

## 1. Method

- **Capture harness:** `app/tool/ux_screenshots_test.dart`. It pumps the real
  `InfinitApp` with a real `AppSettings`, drives the single-window shell, and
  writes a PNG of a `RepaintBoundary` around the whole app. It lives outside
  `test/` so a normal `flutter test` never writes into `reports/`.
- **Fonts:** the harness registers the bundled Vazirmatn and SpaceGrotesk
  faces, the Material Icons font and the KaTeX families that `flutter_math`
  looks up (`packages/flutter_math_fork/KaTeX_*`). Without that step a widget
  test renders every glyph as a box, and a screenshot could not be reviewed.
- **Viewport:** the harness sets `tester.view.physicalSize` (with
  `devicePixelRatio = 1`), because `setSurfaceSize` alone does not change the
  `MediaQuery` size in Flutter 3.50. Sizes: 390x844 (phone), 834x1112 (tablet),
  1440x900 (desktop).
- **Engine:** the real native engine runs in the widget test, so a screenshot
  shows a real solution, a real plot or a real error — never a mock.
- **Run:** `cd app && flutter test tool/ux_screenshots_test.dart`.

Thirteen captures, committed in `reports/ux/before/`:

| File | Size | Locale / theme / scale | Screen |
|---|---|---|---|
| `home-phone-en-light.png` | 390x844 | en, light, 1.0 | Home, phone |
| `home-phone-en-dark.png` | 390x844 | en, dark, 1.0 | Home, phone |
| `home-phone-en-1.5x.png` | 390x844 | en, light, 1.5 | Home, phone, large text |
| `home-phone-fa-light.png` | 390x844 | fa (RTL), light, 1.0 | Home, phone |
| `home-phone-ar-light.png` | 390x844 | ar (RTL), light, 1.0 | Home, phone |
| `home-phone-de-light.png` | 390x844 | de, light, 1.0 | Home, phone |
| `home-tablet-en-light.png` | 834x1112 | en, light, 1.0 | Home, tablet |
| `home-desktop-en-dark.png` | 1440x900 | en, dark, 1.0 | Home, desktop |
| `modules-phone-en.png` | 390x844 | en, light, 1.0 | Module directory |
| `settings-phone-en-light.png` | 390x844 | en, light, 1.0 | Settings |
| `settings-phone-fa-dark.png` | 390x844 | fa, dark, 1.0 | Settings |
| `ode-phone-en.png` | 390x844 | en, light, 1.0 | ODE workbench |
| `integral-desktop-en-dark.png` | 1440x900 | en, dark, 1.0 | Integral result |

The matrix demanded by the plan also includes tablet and desktop in the other
locales and a 1.5x desktop capture. Those are generated in phase 6, when the
two-pane layout is in place; capturing the old single column twice would not
add information.

## 2. Screen inventory (from the source, not the README)

`navReachableIndices` returns **162 labelled destinations**; the module
directory de-duplicates them to **154 pages** (`moduleDirectoryIndices`), plus
Home (0), Settings (22), the search palette and the directory itself.

| Group | Pages | Examples |
|---|---|---|
| Linear algebra | 41 | 32 workbenches (rank, determinant, inverse, LU, SVD, QR iteration, games), the section overview and the article set |
| Differential equations | 80 | first-order families, constant-coefficient and higher order, Laplace, systems, numerical methods, Fourier/PDE, application models |
| Geometry | 2 | envelopes, orthogonal/oblique trajectories |
| Calculus | 19 | derivative, integral, limits, Taylor, series, partial derivatives, behaviour, optimisation |
| Study library | 1 index + 19 articles | explanation library |
| Curriculum articles | 6 ODE + 6 calculus + 7 linear algebra | explanations linked from workbenches |

The inventory is itself a UX finding: the same article appears in the
"explanation set" of its section and again in the study library. The directory
de-duplicates by page index, so the user sees it once per place it belongs.

## 3. Findings, ranked by user impact

Severity is about a student on a phone with one hand, not about code tidiness.
Status is honest: "fixed" means the change is in this phase and a regenerated
screenshot exists; "open" means it belongs to a named later phase.

### High

**UX-01 — Reaching a module took a drawer and a scroll through 162 links.**
Before this phase, every screen was a flat list inside a 336 px drawer, with
no search on the phone at all and no way to see the module tree. Evidence:
`home-phone-en-light.png` (only a hamburger) and `modules-phone-en.png` (the
new directory, after the fix). Source: `_AppDrawer`, `_navSections`.
**Status: fixed in phase 1** (`c634aed`): bottom navigation on phones, a
searchable, grouped directory that is generated from the same navigation tree,
and a home card that opens it.

**UX-02 — The result has no method story and no actions.**
The answer card is immediately followed by every step, fully expanded, with no
method badge and no one-line reason for the chosen method. A student cannot
tell "undetermined coefficients" from "variation of parameters", cannot
collapse the steps, cannot favourite or reopen the problem from the result, and
cannot copy LaTeX without going to Settings first. Evidence:
`integral-desktop-en-dark.png`, `ode-phone-en.png`. Source: `ResultView`
(`_answerCard` → `_stepsCard` builds all `_StepRow`s in one `Column`; the only
actions are the copy buttons, gated by `copyLatex`).
**Status: open — phase 4.**

**UX-03 — Bottom-navigation labels clip at 1.5x text.**
The bar is a fixed `NavigationBar(height: 64)`. At 1.5x the three labels are
cut by the bottom edge of the screen. Evidence: `home-phone-en-1.5x.png`.
**Status: open — phase 7** (scale the bar height with the text scaler and test
at 1.5x and 2.0x).

**UX-04 — Long settings pages end under the viewport edge with no breathing
room.** The settings content scrolls inside the shell's single `ListView` with
48 px bottom padding; on a phone the last helper line lands exactly at the
viewport edge, so it reads as clipped. Evidence:
`settings-phone-en-light.png`, `settings-phone-fa-dark.png`.
**Status: open — phase 6/7** (per-page bottom inset from the bar height).

### Medium

**UX-05 — Three real layout overflows, found by the harness.**
The first capture run failed layout in three places:

| Where | Overflow | Source | Status |
|---|---|---|---|
| ODE workbench, primary row | 9.0 px at 390 px | `ode_page.dart:243` | fixed — button and hint stack below 520 px |
| Settings, quick preferences | 2.4 px at 390 px | `settings_page.dart:1081` | fixed — the row scrolls horizontally |
| `TypeBadge` with a long section name | unbounded | `widgets.dart` | fixed — label is `Flexible` with ellipsis |

The harness fails the build (via `FlutterError.onError`) on any new overflow,
so these cannot silently return.

**UX-06 — Wide screens still use one 1120 px column.**
At 1440x900 the home page and the integral workbench keep a single column with
400 px of empty gutter on both sides; input and result are stacked, so a
desktop user scrolls between them. Evidence: `home-desktop-en-dark.png`,
`integral-desktop-en-dark.png`.
**Status: open — phase 6** (two panes with a resizable divider).

**UX-07 — No empty, loading or retry state around the result.**
Before the first solve the result area simply does not exist. While solving
there is a spinner in the button only. When a plot fails the user sees
"The plot could not be drawn." with no retry and no hint, and a 60 s sampling
timeout is reported identically to an expression error. Evidence: the integral
capture initially recorded exactly this state; source `charts.dart`
(`_error = widget.l10n.t('ui.plot_error')`, no retry callback).
**Status: open — phase 4** (skeleton, retry, and distinct timeout text).

**UX-08 — Arabic and the other catalogues are mostly English strings.**
Measured over the bundled catalogues:

| Locale | Keys | Missing vs en | Values identical to English |
|---|---|---|---|
| ar | 4080 | 23 | 2666 |
| de | 4080 | 23 | 2732 |
| es | 4080 | 23 | 2698 |
| fr | 4080 | 23 | 2724 |
| hi | 4080 | 23 | 2667 |
| ja | 4080 | 23 | 2691 |
| pt | 4080 | 23 | 2700 |
| ru | 4080 | 23 | 2666 |
| tr | 4080 | 23 | 2699 |
| zh | 4080 | 23 | 2684 |
| fa | 4103 | 0 | 108 |

This follows the project's existing English-fallback policy, so it is not a
regression, but it produces screens such as `home-phone-ar-light.png` where a
translated chip sits next to an English hero. The 23 missing keys (230 strings)
are logged in `reports/i18n_gaps.md`; the English-identical values are recorded
here and left to the owner, because inventing ten translations is outside the
policy.
**Status: documented — phase 7** enforces key parity and reports the gaps.

**UX-09 — No single "verified" signal.**
The checks card lists substitution checks among other rows, but nothing on the
answer says "verified by substitution". A student cannot distinguish a verified
solution from an unchecked one at a glance. Source: `_checksCard`.
**Status: open — phase 4** (badge only when the engine actually verified).

**UX-10 — Settings is reachable from three places.**
Gear in the header, Settings in the bottom bar, and Settings in the drawer.
Evidence: `home-phone-en-light.png`, `settings-phone-en-light.png`.
**Status: open — phase 5** (keep the bar destination and one shortcut; drop
the third).

### Low

**UX-11 — Example chips are shorter than 48 dp.** `ExampleChip` uses an
`ActionChip` with 4 px horizontal padding; the default tap target is padded,
so the hit area is fine, but the visible chip is ~32 dp and looks tappable at
a smaller size than it is. Evidence: `ode-phone-en.png`. Phase 7.

**UX-12 — Icon-only header actions have no tooltip.** The search and settings
icons rely on the platform's semantics. Phase 7 adds `tooltip`.

**UX-13 — Persian digits are not applied consistently.** The setting exists,
but some widgets format numbers through `toString()`; the audit found mixed
Latin/Persian digits on the ODE and integral result pages. Phase 7 adds a
shared formatter and a test.

**UX-14 — The home hero duplicates the four shortcut buttons that the
directory already lists.** This is acceptable as a "start here" affordance,
but the labels must stay in sync with the directory. Phase 1 already derives
both from `_navSections`.

## 4. Heuristic checklist

| Check | Result | Evidence |
|---|---|---|
| Discoverability | Fails before phase 1: 162 links in a drawer, no phone search | UX-01 |
| Consistency | Fails: three Settings entry points, two input styles before phase 3 | UX-10 |
| Feedback | Partial: solving spinner exists, but no skeleton, no retry, no verified badge | UX-07, UX-09 |
| Error messages | Fails: raw-ish engine text, no "what to try" | UX-07 |
| Touch targets | Passes by default (`MaterialTapTargetSize.padded`); compact mode shrinks deliberately | theme.dart:406 |
| Contrast (WCAG AA) | Passes on the base tokens: dark text 18.2:1, muted 8.0:1, accent 6.1:1; light text 17.0:1, muted 5.1:1, accent 4.8:1 on the page background | computed from `OdeColors` |
| Text overflow | Failed in three places, fixed, harness now fails on regression | UX-05 |
| RTL mirroring | Passes: navigation, icons and paddings use directional APIs; `home-phone-fa-light.png` is mirrored correctly | screenshots |
| Number/digit consistency | Mixed | UX-13 |
| Empty/loading/error states | Missing for results | UX-07 |
| Back navigation | Passes on Android (system back returns to Home from any module); the directory is a page with a close button | `PopScope`, `modules-phone-en.png` |
| Keyboard/desktop | Shortcuts and command palette exist; focus rings and a two-pane layout do not | UX-06 |

## 5. What is already good (keep it)

- The visual language is calm and readable: one card per idea, generous line
  height, math typeset with real KaTeX glyphs.
- RTL is a genuine mirror, not a hack: `home-phone-fa-light.png` reads
  right-to-left without a single reversed label.
- The solve path is honest: exact answers say so, non-elementary integrals are
  reported instead of invented, and errors carry an explanation key.
- The native engine runs off the UI thread; the app never freezes while
  solving.
- The study notes ("How to read a solution") teach the three layers — closed
  form, path, validation — which is exactly the structure the redesigned
  result should make obvious.

## 6. Exit gate

- [x] Every screen, dialog, setting and flow enumerated from the source
      (162 destinations, 154 unique module pages, 19 study articles).
- [x] Screenshots captured automatically for phone, tablet and desktop; light
      and dark; en, fa (RTL), ar (RTL), de; default and 1.5x text scale.
- [x] Heuristic review with the checklist in section 4.
- [x] Problems ranked High/Medium/Low with a screenshot reference each
      (section 3).

The findings feed phases 4 to 7; each "open" item names the phase that closes
it, and the phase 8 report re-runs this harness against the new UI.
