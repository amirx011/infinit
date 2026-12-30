# infinit — UI design system

This document is the contract for the redesigned interface. A screen that
follows it looks like the rest of the app without copying numbers from another
screen. Everything here is implemented in `app/lib/src/` and tested in
`app/test/design_components_test.dart` (behaviour),
`app/test/design_golden_test.dart` (pixels), `app/test/phase5_matrix_test.dart`
(responsive, theme and locale matrix), `app/test/contrast_test.dart` and
`app/test/theme_switch_test.dart` (themes).

## 1. Principles

1. **The mathematics is the interface.** Answers and steps get the space; chrome
   stays quiet.
2. **One way to do a thing.** One input field, one result layout, one place to
   change a setting. If two screens disagree, that is a bug.
3. **Say what happened.** Every failed operation explains itself and, when
   possible, offers the next action.
4. **Never claim more than the engine measured.** "Verified" means the engine
   substituted the answer back; nothing else earns the badge.
5. **RTL is designed, not mirrored afterwards.** Spacing uses directional
   properties; formulas stay left-to-right inside their own isolate.

## 2. Colour roles

Colours are defined once in `OdeColors` (`app/lib/src/shared/ui/theme.dart`) and reached
through `context.colors`. A screen must not construct a colour from `Colors.*`
except for transparency. Surfaces are tonal, not one flat background: the
theme exposes `background`, `backgroundAlt`, `surfaceLow`, `card`, `cardAlt`
and `surfaceHighest` in ascending elevation order, plus `line`, `text`,
`muted`, semantic status tints and palette accents. Cards, sheets, inputs and
navigation rails pick from that hierarchy through tokens instead of inventing
opaque fills.

| Role | Meaning | Light base | Dark base |
|---|---|---|---|
| `background` / `backgroundAlt` | page and page wells | `#F5F7FA` / `#EBEFF5` | `#181818` / `#141414` |
| `surfaceLow` | inset strip / subtle tonal step | `#F2F5FA` | `#1C1C1C` |
| `card` / `cardAlt` | raised surface / inset surface | `#FFFFFF` / `#F7F9FC` | `#1F1F1F` / `#252526` |
| `surfaceHighest` | highest tonal step | `#E8EDF5` | `#2D2D2E` |
| `line` | borders and dividers | `#E0E6EF` | `#2B2B2B` |
| `text` | primary copy | `#0B1220` | `#ECECEC` |
| `muted` | secondary copy | `#58657A` | `#9A9A9A` |
| `accent` | primary action and selection | palette (`#235CDB` base) | palette (`#5993F7` base) |
| `success` / `warning` / `info` / `creative` | status and subject tints | see theme | see theme |

Measured contrast on the default `indigo` palette (WCAG 2.1, normal text
needs 4.5:1):

| Pair | Light | Dark |
|---|---|---|
| text on page | 17.2:1 | 15.0:1 |
| muted on page | 5.4:1 | 6.3:1 |
| accent on page | 5.3:1 | 5.9:1 |

Every text, muted, accent, accent-alt, warning, success, info, creative and
error role meets 4.5:1 on all six surfaces in every palette, mode and
high-contrast state, and each status role also meets 4.5:1 on its own soft
tint (`contrast_test.dart`).

There are eight named palettes, all selectable in Settings: six dark
(`indigo`, `catppuccin`, `dracula`, `nord`, `gruvbox`, `tokyo_night`) and two
light (`paper`, `frost`). A palette is the single appearance choice: its native brightness
decides whether the app renders light or dark surfaces, and there is no
separate light/dark/system selector. Each palette owns its native
`OdePaletteSurfaces` hierarchy, text tokens and accents; `indigo` keeps the
Cursor Charcoal dark surfaces. Rendering a palette in the opposite mode keeps
the base surfaces tinted with that palette's accent so controls stay readable.
High-contrast mode overrides both and may only raise a ratio, never lower it.
Every palette/mode combination is checked for WCAG AA in
`contrast_test.dart`, and live palette switching is exercised in
`phase5_matrix_test.dart` and `theme_switch_test.dart`.

## 3. Spacing

`OdeSpace` (`app/lib/src/shared/ui/design.dart`) is a 4 dp scale. Use the name, not the
number.

| Token | Value | Typical use |
|---|---|---|
| `xxs` | 2 | hairline nudges inside a pill |
| `xs` | 4 | icon-to-label gap |
| `sm` | 8 | tightly related lines |
| `md` | 12 | card gutters, header padding |
| `lg` | 16 | between cards and controls |
| `xl` | 20 | page padding on a phone |
| `xxl` | 24 | card padding, page padding on desktop |
| `xxxl` | 32 | section breaks |
| `huge` / `giant` / `monster` | 40 / 48 / 64 | empty-state and hero rhythm |

Composed values: `OdeSpace.card` (24 all round), `OdeSpace.cardTight`
(16 x 12), `OdeSpace.pill` (12 x 6), `OdeSpace.chip` (12 x 8). Page outer
padding is width-aware through `OdeBreakpoints.outerPadding(width)` and
`OdeBreakpoints.horizontalGutter(width)`: 12–16 dp on compact phones, 20 dp on
tablets, 24 dp on expanded laptops and 28–32 dp on wide desktops. Do not nest
another page-sized padding inside the shell gutter.

The Phase 6E rhythm audit replaced one-off vertical gaps on Home and notebook
surfaces with the nearest scale token (`10 -> 12`, `28 -> 32`,
`24 -> OdeSpace.xxl`), keeping section gaps consistent on phone, tablet and
desktop. New layout spacing must use the token, not a free number.

## 3a. Breakpoints, fluid scaling and responsive layout

One width table lives in `app/lib/src/shared/ui/breakpoints.dart`
(`OdeBreakpoints`). Shell navigation, page gutters, fluid cards and typography
all read the same thresholds.

| Tier | Width | Shell navigation | Outer padding | Fluid type | Workspace |
|---|---|---|---|---|---|
| `compact` | `< 600` | 4-destination bottom `NavigationBar` (`nav-bottom`) | 12 dp below 360, otherwise 16 dp | 1.00x | stacked; notebook cells can toggle the inline 2D editor |
| `medium` | `600–1023` | 72 dp `NavigationRail` (`nav-rail`) | 20 dp | 1.00x | stacked; fluid card grid |
| `expanded` | `1024–1359` | collapsible sidebar (`nav-side`), 248 dp `sidebarWidth(1280)` | 24 dp | 1.04x | stacked full-width workbench (no cramped split); Assistant opens as overlay side sheet |
| `ultra` | `>= 1360` | collapsible sidebar, 272 dp at 1360–1919 and 280 dp from 1920 | 28 dp, 32 dp from 1920 | 1.08x–1.12x, reaching 1.12x at 1920 | `TwoPaneWorkbench` splits 58/42 side by side |

Rules:

- `OdeBreakpoints.tierFor(width)` is the only width classification. Never add a
  second magic breakpoint in a page.
- Fluid typography is passed through `buildOdeTheme(viewportWidth: width)` by
  `InfinitApp`; `OdeBreakpoints.fluidScale(width)` runs 1.0x on compact/medium,
  1.04x on expanded and smoothly to 1.12x between 1360 and 1920. At >= 1920
  type stays at 1.12x while spacing and grids keep expanding with the window.
- Layout widths stay edge-to-edge. `maxWidth` caps only belong on prose-heavy
  blocks (for example Assistant message prose); workspaces, notebook cells,
  matrix editors, plots and Tools/Library grids expand to the available
  viewport. Tools link grids use the live `constraints.maxWidth` with
  `columns = (width / (340 + 16)).ceil()`, clamped to 1–6; Library actions use
  `((width + 16) / (340 + 16)).floor()`, also clamped to 1–6, so a wider window
  adds columns and card width instead of a fixed cap.
- `TwoPaneWorkbench` stacks below 1360 dp. At `>= 1360 dp` it renders a `Row`
  with `Expanded(flex: 58)` for the scrollable input/result/steps pane and
  `Expanded(flex: 42)` for the pinned plot pane, separated by
  `two-pane-divider`. Before a plot exists the right pane shows the same-sized
  `two-pane-plot-placeholder`, so solving never rearranges the layout. When the
  shell gives the workbench a bounded height it stops wrapping the page in its
  outer `ListView` (`workbench-wide-body`) and the workbench owns two
  independent scroll views (`two-pane-left-scroll`, `two-pane-right-scroll`),
  keeping the plot visible while the derivation scrolls. RTL keeps the input
  pane on the start side, mirroring the split.
- The notebook inspector width is
  `OdeBreakpoints.inspectorWidth(width) = clamp(width * 0.22, 280, 380)`.
- The Assistant docks as a 400 dp side panel from `>= 1280 dp`
  (`OdeBreakpoints.assistantDock`); between 1024 and 1279 dp it opens as a
  modal overlay side sheet (`global-assistant-barrier` plus a 480 dp-max
  surface) that leaves the workspace width untouched, and below 1024 dp the
  shell keeps the floating FAB. Inside either surface a bounded
  `AssistantPage` keeps its composer pinned below the scrolling message list
  and respects `MediaQuery.viewInsets`/`SafeArea`.

## 4. Shape, elevation and motion

| Token | Value | Use |
|---|---|---|
| `OdeRadius.xs` | 8 | inline code and skeleton bars |
| `OdeRadius.sm` | 10 | menu items |
| `OdeRadius.md` | 14 | controls, step cards |
| `OdeRadius.lg` | 18 | small panels |
| `OdeRadius.xl` | 20 | cards (`SoftCard`, empty state) |
| `OdeRadius.field` | 16 | text-field inputs in the theme |
| `OdeRadius.pill` | 999 | badges and chips |

`OdeElevation.card(dark)` is the only light-mode shadow: 5% ink, 18 px blur,
8 px down. Dark mode uses borders instead of shadows.

**Surface and border tokens (Phase 6E).** `OdeBorder.hairline = 1` is the
single default stroke for cards, fields, dialogs, dividers, menus, chips and
selected/active outlines. `OdeBorder.focusRing = 1.6` is the accent ring for
keyboard focus (painted above content with `IgnorePointer`, so focusing never
shifts layout). The theme tokenises both: `DividerThemeData` thickness/space,
input enabled/focused/error border widths, dialog side, chip, menu and tooltip
surfaces all read the hairline; inputs use `OdeRadius.field`. Dark mode keeps
tonal borders instead of shadows; all eight palettes keep their
native surface hierarchy and contrast ratios, and high-contrast mode may only
raise contrast.

`OdeMotion.fast/base/slow` are 120/220/340 ms. Pass any duration through
`OdeMotion.of(context, duration)` so the reduced-motion setting yields
`Duration.zero` everywhere.

## 5. Typography

The app bundles **Vazirmatn** (SIL OFL) for interface text in every language,
so Persian, Arabic and Latin share one rhythm, and **SpaceGrotesk** for the
wordmark only. Mathematics uses `flutter_math_fork` with the KaTeX families.

| Role | Size / weight / line height | Use |
|---|---|---|
| `headlineSmall` | 25 / 700 / 1.35 | page title |
| `titleLarge` | 19 / 700 / 1.4 | card group title |
| `titleMedium` | 15.5 / 600 / 1.5 | card title, step title |
| `bodyMedium` | 14 / 400 / 1.7 | prose |
| `bodySmall` | 12 / 400 / 1.6 | captions, hints |
| `labelLarge` | 14 / 600 | buttons |

When a widget must override a size, it uses the closed `OdeType` scale in
`design.dart` instead of a one-off number:

| Token | Value | Typical use |
|---|---|---|
| `OdeType.micro` | 11 | keycaps, counters, axis ticks, tiny badges |
| `OdeType.caption` | 12 | `bodySmall`, captions, hints |
| `OdeType.label` | 13 | text buttons, segmented controls |
| `OdeType.body` | 14 | reading copy, filled buttons |
| `OdeType.title` | 15.5 | card titles, section labels, step titles |
| `OdeType.titleLarge` | 19 | page groups, display formulas |
| `OdeType.headline` | 25 | page titles, enlarged math previews |

Persian line heights are deliberately generous (1.6–1.7): Vazirmatn's
descenders and the ZWNJ joins need the room. Base sizes scale fluidly with the
viewport through `buildOdeTheme(viewportWidth: ...)` using
`OdeBreakpoints.fluidScale` (see §3a): 1.0x below 1024, 1.04x on laptops and
1.08–1.12x on wide monitors. The user's text scale setting multiplies this
again through `MediaQuery.textScaler`; no screen may hard-code a fixed height
around text that can grow. Heading roles inherit their token size: Settings
section headings use `titleMedium` without an ad-hoc `fontSize`, and
Persian headings inherit `Vazirmatn`. `MathBlock` and `MathInline` defaults
and call-site sizes also use `OdeType` (`titleLarge` and `title`), including
the segmented result answers (`headline`) and notebook markdown headings.

## 6. Components

All live in `app/lib/src/shared/widgets/widgets.dart` unless noted.

| Component | Responsibility | States |
|---|---|---|
| `SoftCard` | the standard raised surface | elevated / flat, custom tint and border |
| `SectionLabel` | a small titled divider with an optional icon and trailing action | — |
| `PageTitle` | screen header: icon, title, one-line subtitle | custom tone |
| `TypeBadge` | a short label (problem type, order, timing) | accent, muted, warning tone |
| `MethodBadge` | the method pill + optional type pill + one-line reason | with/without type and detail |
| `VerifiedBadge` | "Verified" only when substitution succeeded | shown/hidden by the caller |
| `StepCard` | numbered, collapsible solution step | expanded / collapsed |
| `EmptyState` | explains an empty panel and offers one action | with/without action |
| `LoadingSkeleton` | static bars shaped like the arriving content | labelled or decorative |
| `ErrorBanner` | failure title, plain message, hint, retry | with/without retry |
| `SolveStatusBar` (in `app/lib/app/shell/status_bar.dart`) | one progress-and-cancel bar for every running computation | hidden / running |
| `MathBlock` | display math with a copy action and horizontal scroll | plain / accent |
| `MathInline` | one formula inside a sentence | custom size and colour |
| `MathText` | prose with `$...$` inline and `$$...$$` display math | max lines, overflow, alignment |
| `ExampleChip` | "try this" input filler | — |
| `OdeTapSurface` (`interaction.dart`, part of `widgets.dart`) | shared desktop/touch tap surface for rows, cards, chips and palette items | idle / hover / focus / pressed, with click cursor and accent focus ring |

### 6.0 Interaction states

`OdeTapSurface` is the one primitive for interactive surface rows. It adds an
explicit click `MouseRegion`/`SystemMouseCursors.click`, a subtle accent hover
overlay, an inner `InkWell` for tap/focus/keyboard activation, and an accent
`ode-focus-ring` border (`OdeBorder.focusRing`) painted above the child so
layout never jumps. Its `childBuilder(context, hovered, focused)` exposes the
state so callers can tint icons/titles/borders consistently. Pass `tapKey` to
keep an existing widget key on the actual `InkWell` tap target; only one
focused surface shows `ode-focus-ring` at a time.

The same hover/focus/keyboard contract applies to sidebar rows and search,
sidebar Pinned rows, Tools hub branch chips/link cards, header buttons,
command-palette items, settings option/swatch tiles and Library cards/rows.
`_HoverSurface` behind Tools link cards keeps its short lift (suppressed by
reduced motion) and shares the same focus-ring key; `_RoundIconButton` uses
`IconButton.style.side` for its focus ring. The
Command Palette is stateful: `ArrowUp`/`ArrowDown` move the active row
(`command-palette-item-$i`), `Enter`/numpad Enter selects it (IME
`onSubmitted` remains supported), and the active row shares the hover/focus
accent treatment.

### 6.1 Using `MethodBadge`

```dart
MethodBadge(
  label: methodName, // localized method, from the result or the catalogue
  typeLabel: typeName, // localized problem family
  detail: methodReason, // one localized sentence
)
```

Rules:

- `label` is the method or the equation family, never both.
- `detail` is one sentence, in the reader's language, that says why the method
  applies. It may contain `$...$`.
- The badge is a label, not a button. If it needs an action, put a real button
  next to it.

### 6.2 Using `StepCard`

```dart
StepCard(
  index: i + 1,
  title: LocalizedSentence(l10n: l10n, messageKey: step.titleKey, …),
  subtitle: closed ? MathText(step.note, maxLines: 2, …) : null,
  expanded: open.contains(i),
  onToggle: () => toggle(i),
  child: StepBody(step: step),
)
```

- The header is the hit target and is at least `OdeTarget.min` (48 dp) tall.
- The header carries `Semantics(button: true, expanded: …)`, so a screen reader
  announces the state.
- The first step starts open; the rest start closed. "Expand all" and
  "Collapse all" live above the list, not on every card.
- The body is built only while expanded; a twenty-step solution must not lay
  out nineteen hidden subtrees.

### 6.3 Using `ErrorBanner`

```dart
ErrorBanner(
  title: title, // localized
  message: failure, // the localized engine message
  hint: hint, // the localized next action
  onRetry: retry,
  retryLabel: retryLabel,
)
```

The hint must be actionable ("narrow the interval", "check the bracket"),
never a restatement of the failure.

## 7. Mathematics

- **One renderer.** `MathBlock`, `MathInline` and `MathText` are the only places
  that call `Math.tex`. A screen must not construct a `Math` widget directly.
- **Direction.** Every formula is wrapped in
  `Directionality(textDirection: TextDirection.ltr)` so `x + 1` stays
  `x + 1` in an RTL sentence.
- **Width.** Display math sits in a horizontal `SingleChildScrollView`; a wide
  matrix scrolls, it never overflows. Inline math shrinks to the text scale.
- **Failure.** Every renderer has an `onErrorFallback` that shows the LaTeX in
  a monospace face, so a malformed expression is visible instead of blank.
- **Copy.** `MathBlock` shows the copy action only when the caller passes
  `onCopy`; the text copied is plain notation or LaTeX according to the
  `copyLatex` setting.

## 8. Screens already using the system

1. **Result view** (`ResultView`): answer card with `VerifiedBadge`, the type
   badges, `MathBlock` for the answer, and the solution path. It is shared by
   every calculus, ODE and linear-algebra workbench.
2. **ODE and integral workbenches**: `EmptyState` before the first solve, and
   `ErrorBanner`/`LoadingSkeleton` around the result in phase 4. The page
   padding and the gap between cards come from `OdeSpace`.
3. **Settings**: three focused sections use `SoftCard`/`OdeSpace`; on narrow
   widths the section index is a horizontal chip strip, and on desktop it is a
   244 dp side column beside the settings body.
4. **Every workbench during a solve**: `SolveStatusBar` floats above the page
   with the same spinner and the same Cancel action, because the computation
   state lives in the engine, not in a page.

## 8a. Failures

A failed solve renders `ErrorBanner` with three parts: the engine's own
message, a hint chosen from the failure family (simplify or go numeric;
unsupported family; check the syntax), and an "Edit input" action. A hint is
never a restatement of the error.

`EngineCancelled` is not an error and shows nothing: the reader asked to stop.
`EngineTimeout` gets its own sentence naming the limit (60 s) so it is never
confused with a solver bug. A failed plot does the same in place, with a
"Try again" that samples the same function again.

## 8b. Information architecture and navigation

The shell has four top-level destinations in this exact order:

1. **Home** (`home-notebook`) — the notebook workspace itself, with no
   discovery footer below the cells. Home and Notebook share the live
   `NotebookWorkspace` and the `home-scroll` viewport. Saved problems and
   favorite modules live in Library; pinned tools live in the sidebar Pinned
   section and the Tools hub Frequently Used strip; the seven area branches
   live in Tools. Scan and Handwrite live in the notebook overflow menu
   (`notebook-overflow`).
2. **Tools** (`tools-page`) — the searchable Tools hub. One fuzzy search field
   finds every module in the directory; seven branch chips keep Calculus,
   Differential equations, Linear algebra, Geometry, Discrete mathematics,
   Probability & statistics and 3D visualisation separate. Every reusable
   workbench appears exactly once in the navigation tree. Subgroups inside a
   branch are collapsible accordions (`tools-group-<path>`): the first
   subgroup starts expanded, toggling is independent, and a search query
   renders a flat grid (`tools-link-grid`, cards `tools-link-<page>`) so
   matches inside collapsed groups still surface. The selected branch is held
   by the shell (`HomeScreenState`) and restored after opening a tool and
   pressing Back. `geom_conic_properties` and `geom_riemann_metric` live under
   Geometry, not Probability & statistics.
3. **Notebook** (`notebook`) — the same workspace opened as a dedicated
   destination, sharing `_notebookWorkspace` with Home. Its toolbar has three
   primary actions (Run all, Add a cell, Variables/Inspector) plus a File menu
   and an overflow menu for Scan, Handwrite, Markdown, Restart, Undo, Clear
   outputs and History. Cells and matrix editors default to plain-text input
   and can toggle the inline 2D editor.
4. **Library** (`saved-page`) — saved problems and favourite tools with a clear
   empty state and direct actions to reopen a problem. Its top action cards
   (Assistant, Study library) use the same full-width responsive grid formula
   as the rest of the app (`((width + gap) / (340 + gap)).floor()`, clamped to
   1–6 columns). About is not part of this row; it lives inside Settings.
   Saved titles and formulas inherit theme typography so Persian uses
   `Vazirmatn` rather than a hardcoded `SpaceGrotesk`.

Navigation adapts by the §3a tiers: bottom `NavigationBar` on compact phones,
`NavigationRail` on tablets and a collapsible sidebar on desktop. Settings and
About live in the header (phones/tablets) and sidebar/command palette
(desktop), not as a fifth tab. There is no hamburger drawer. The command
palette (Ctrl/Cmd+K) still reaches every destination and module, and supports
`ArrowUp`/`ArrowDown` active-row movement plus `Enter` selection from the
search field (Esc closes; mouse and keyboard share the same accent states).

## 8c. Settings

Settings is deliberately limited to three focused sections:

- **Appearance & Language** — the eight palette swatches (native
  light/dark rendering), all six locales, text/formula scale, Persian digits
  when Persian is active, and the restored **High contrast** and **Reduce
  motion** switches (`settings-high-contrast`, `settings-reduce-motion`).
- **Math Preferences** — persisted `2D / Text` default input mode, angle unit
  (`Deg` / `Rad`), decimal precision, and the restored **Copy as LaTeX**
  switch (`settings-copy-latex`).
- **Data & About** — favourite count and clear action, clear image cache,
  preferences JSON export/import, scanner capture tile, version from the
  single source, About route (`settings-about`, pushed as its own page),
  licences and restore defaults.

Contextual assistant/model tuning (worker threads, context window, Hugging
Face host/token) lives in the Assistant's **Model Settings** sheet, with the
technical controls tucked into a collapsed Advanced section. Obsolete or
never-read toggles (desktop-viewport zoom hack, keyboard-shortcut UI, duplicate
display flags) were removed from the UI; their stored keys and safe defaults
remain for migration so old preference files still load without errors. Every
removed toggle and its rationale is logged in `HANDOFF.md`.

## 8d. Localization and multi-locale sync standards

Six catalogues ship in `app/assets/i18n/`: `en`, `fa`, `de`, `es`, `fr`, `ru`.
English is the canonical key source; Persian is a complete locked register.

- **Tone contract (Persian, locked):** follow
  `docs/skills/references/language/SKILL.md` (`persian-standard-polite`):
  standard polite Persian with «را», formal «شما» verb forms, plain concise
  UI wording, no colloquial «رو»/«تو» or mixed-register imperatives. Keep
  formulas, placeholders and mathematical terminology exact; do not alter
  TeX spans.
- **Sync policy:** any new, renamed or changed user-facing key must be added
  to all six catalogues in the same change, with placeholders and formulas
  preserved. Partial English fallback is allowed only for the documented
  legacy backlog, never for newly added UI keys.
- **Backlog discipline:** the legacy math/corpus fallback backlog in `de`,
  `es`, `fr`, `ru` (7,259 prose strings: `de 1827`, `es 1805`, `fr 1836`,
  `ru 1791`; 2,351 missing keys per catalogue) is recorded factually in
  `docs/i18n_gaps.md` and `i18n_english_fallback_baseline.txt`. Do not
  bulk-translate it during UI work and do not grow the fallback baseline. A
  missing key must be on the complete list in `docs/i18n_gaps.md`;
  `test_i18n_guard.py` enforces parity.
- **Direction and numerals:** `L10n.isRtl` drives `Directionality` for Persian;
  use directional spacing/padding and `MirrorIcon` for directional icons, and
  keep every formula in its own LTR isolate. Persian digits apply to counts
  and preference labels through `L10n.n`, never to formulas or input.
- **Verification:** `test_i18n_guard.py`, `narrow_layout_test.dart` (all six
  locales at 320 dp and text scales up to 200%), and
  `phase5_matrix_test.dart` (all six locales at 360x800 and 1280x800 with
  RTL/LTR mirroring and overflow checks) must pass.

## 9. Accessibility rules

- Interactive targets are at least 48 dp (`OdeTarget.min`); icon-only buttons
  are 44 dp and get a tooltip.
- A component that conveys status (verified, warning, error) has a text label,
  not only a colour.
- `StepCard` exposes `expanded`; `LoadingSkeleton` takes a localized label and
  marks it as a live region.
- Motion passes through `OdeMotion.of`; the app honours the OS reduce-motion
  flag and its own setting.
- Text must survive 200% scaling: no fixed-height boxes around text, no
  `FittedBox` that shrinks instead of wrapping.
- Text, muted, accent and status tints meet WCAG AA on every surface and soft
  tint across all eight palettes in both modes, and high-contrast mode never
  lowers a ratio (`contrast_test.dart`).
- Both RTL and LTR layouts must fit every supported locale at phone and
  desktop widths without overflow (`narrow_layout_test.dart`,
  `phase5_matrix_test.dart`).

## 10. Tests

| Test | What it protects |
|---|---|
| `app/test/design_components_test.dart` | behaviour: labels, expand/collapse, tap targets, retry callback, skeleton semantics, token values |
| `app/test/design_golden_test.dart` | one golden image of the component gallery (`app/test/goldens/design_system.png`) |
| `app/test/phase5_matrix_test.dart` | 4-tier breakpoints/gutters/fluid type; 360x800 bottom nav + persisted 2D mode; 768x1024 rail + fluid grid; 1280x800 sidebar + full-width grids; 1920x1080/2560x1440 grids beyond 1120 px; all eight palettes switch cleanly; all six locales RTL/LTR at phone/laptop |
| `app/test/contrast_test.dart`, `app/test/theme_switch_test.dart` | WCAG AA contrast on all eight palettes in both modes/high contrast; native tonal surface hierarchy and palette selection |
| `app/test/navigation_test.dart`, `app/test/narrow_layout_test.dart` | 4-tab shell tiers; Tools accordion first-open/toggle/search, branch persistence, Geometry categorization; Settings→About route; 320 dp plus 200% text across all six locales and the Phase 2 width matrix |
| `app/test/library_test.dart` | saved favorites/module bookmarks, full-width phone Library actions without About, Persian saved typography with no forced `SpaceGrotesk` |
| `app/test/two_pane_test.dart` | 1280x800 stays stacked/full width; >= 1360 renders a Row with 58/42 flex; left input/result scroll independently of the pinned plot at 1920x1080 and 2560x1440; stable right-pane placeholder pre/post plot; RTL start-side input; shortcuts |
| `app/test/assistant_page_test.dart` | 360x800 pinned composer outside the scrolling list and above `viewInsets`; 1024–1279 modal overlay with unchanged workspace width, docked 400 dp side panel at >= 1280; disabled banner one-tap enable; Model Settings sheet |
| `app/test/settings_groups_test.dart`, `app/test/widget_test.dart` | three Settings sections, palette swatches, restored High contrast/Reduce motion/Copy as LaTeX switches with persistence, pruned/relocated controls, footer-free Home, notebook overflow Scan/Handwrite and Tools/Library discovery, persisted input mode |
| `app/test/ux_matrix_test.dart` | intentional home/workbench/settings goldens at phone/tablet/desktop in light/dark and en/de plus Persian equal card heights |
| `app/test/ui_polish_test.dart` | Phase 6 chrome/navigation, notebook Home + overflow actions, wide two-pane shell, desktop interaction/surface polish: one-pixel hairlines across all eight palettes, sidebar/Tools branch/tool/header/palette hover+pointer+focus+Enter, ArrowDown+Enter palette selection |

Verification matrix: all eight themes (`indigo`, `catppuccin`, `dracula`,
`nord`, `gruvbox`, `tokyo_night`, `paper`, `frost`) and all six locales (`en`,
`fa`, `de`, `es`, `fr`, `ru`) are exercised across
`320/360/390/768/1280/1920/2560` widths by `phase5_matrix_test.dart`,
`narrow_layout_test.dart`, `ui_polish_test.dart`, `theme_switch_test.dart`,
`contrast_test.dart` and `ux_matrix_test.dart`. The colour, contrast and
type-scale pass regenerated all 25 golden images (the component gallery plus
the 24 matrix goldens) after unifying palette contrast, the closed type scale
and math sizes. It kept every key name unchanged, normalised English
spelling/ellipsis copy and lowered the fallback baseline to `de 1827`,
`es 1805`, `fr 1836`, `ru 1791`.

Regenerate a golden only after reviewing the diff:

```bash
cd app
flutter test --no-pub --update-goldens test/design_golden_test.dart
flutter test --no-pub --update-goldens test/ux_matrix_test.dart
```

Run the full gate from `app/`:

```bash
flutter analyze --no-pub
LD_LIBRARY_PATH="$PWD/../scanner/third_party/onnxruntime/lib" flutter test --no-pub
cd ../python && python3 -m pytest tests/test_i18n_guard.py -q
```

The golden runs on Linux with the bundled fonts, the platform where it was
generated; elsewhere it is skipped rather than compared against a different
rasteriser.

## 10a. The workbench layout and the keyboard

`TwoPaneWorkbench` (`app/lib/src/shared/ux/two_pane.dart`) is the shared wrapper
for every solver page. Below `OdeBreakpoints.expanded` (1360 dp) the input,
result and optional plot stack in one reading order and the workbench uses the
full content width; a 1280x800 laptop is intentionally not split. At 1360 dp
and above it renders a `Row`: the input, result and steps share the left 58%,
and the right 42% is always the plot slot -- the live plot when supplied or a
subtle `two-pane-plot-placeholder` preview before solving, so pushing a solve
never shifts the layout. The split always sets
`ResultPlotPaneScope(docked: true)` to drop the redundant Plot tab from the
left result card. At wide desktop sizes the shell skips its outer `ListView`
(`workbench-wide-body`) and hands the bounded height to the workbench, whose
`two-pane-left-scroll` and `two-pane-right-scroll` scroll independently; a long
derivation scrolls while the plot stays pinned in view (locked at 1920x1080
and 2560x1440). An embedded instance with unbounded height keeps the split
geometry without owning scroll controllers. In RTL the input stays on the
start side (right) and the split mirrors. `1280`, `1920` and `2560` are covered
explicitly in `two_pane_test.dart`, `phase5_matrix_test.dart` and
`ui_polish_test.dart`.

On compact phones Home opens directly into the notebook with plain-text cells
and no on-screen Math Keyboard (`math-keyboard` is not mounted). Each cell can
toggle an inline 2D `MathEditorView` (`ui.editor_2d` / `ui.editor_text`
tooltip) without raising the OS keyboard, while `MathKeyboard` remains a
standalone shared widget. The persisted input-mode preference (`input-mode-2d`
/ `input-mode-text`, compact defaults to 2D) lives in Settings. The
Assistant shares the same pinned-composer contract: a bounded `Column` places
the scrolling `assistant-message-list` above the composer and adds
`MediaQuery.viewInsets.bottom` plus `SafeArea` so the input never scrolls away
or hides behind the keyboard. When local assistant is disabled, `AssistantPage`
shows a friendly `assistant-disabled-banner` with a one-tap enable action
(`assistant-enable`) and a Model Settings shortcut
(`assistant-model-settings`); the separate header settings button is hidden
while the banner owns that entry.

The shell header sits above the scroll area, so Back, search and settings stay
reachable at the bottom of a long solution. Page content scrolls underneath it,
and a drag dismisses the keyboard on a phone.

| Shortcut | Action |
|---|---|
| Ctrl/Cmd + Enter | solve the current problem |
| Ctrl/Cmd + E / Ctrl/Cmd + L | focus the input field |
| Ctrl/Cmd + Shift + Backspace | clear the workbench |
| Ctrl/Cmd + K | search the module directory |
| Ctrl/Cmd + , | open settings |
| Ctrl/Cmd + B | collapse/expand the desktop sidebar |
| F1 | the shortcut sheet |

The shortcut sheet in the shell lists all of them, and the three workbench
shortcuts are bound inside `TwoPaneWorkbench`, so they only fire while focus is
in the workbench rather than stealing keys from every page.

## 10b. Accessibility, language and first run

- Every formula has a spoken label (`spokenMath`); the glyphs are excluded from
  the semantics tree. Never put a raw TeX string in a `Semantics` label.
- Text tokens must pass WCAG AA on every palette (`contrast_test.dart`); the
  high-contrast toggle may only raise a ratio, never lower one.
- Every screen must lay out at 200% text. Wrap a label beside an icon in
  `Flexible`, never in an unbounded `Row`.
- Directional icons use `MirrorIcon`; mathematical arrows do not.
- User-facing text lives in `assets/i18n/<language>.json`. A missing key must
  be on the complete list in `docs/i18n_gaps.md`; the parity test enforces
  both directions. Follow the multi-locale sync and locked Persian register
  standards in §8d.
- Persian numerals apply to counts and preference labels through `L10n.n`,
  never to formulas or input.
- There is no first-run modal. Home opens directly into the notebook with an
  empty first cell; camera Scan and Handwriting live in the notebook overflow
  menu. Navigation is the four-destination adaptive shell from §8b: bottom bar
  on compact phones, rail on tablets and collapsible sidebar on desktop, with
  Settings and About in the header/sidebar/command palette and a searchable
  Tools hub for every module.

## 11. Adding a component

1. Compose it from the tokens and `context.colors`; do not introduce a number
   that is not on the scale (a one-off 1 px border is fine).
2. Give it a name that says what it is, not where it is used.
3. Add a widget test that covers its states and its narrow-width behaviour,
   including RTL/LTR where it has directional geometry.
4. Add it to the golden gallery if it has a visual identity of its own.
5. Add a row to the table in section 6 and, if it introduces a rule, a
   paragraph in the relevant section.
6. Run `flutter analyze --no-pub`, the full `flutter test --no-pub` suite and
   `pytest tests/test_i18n_guard.py -q`; update `HANDOFF.md` with the result.
