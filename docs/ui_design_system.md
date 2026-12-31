# infinit — UI design system

This document is the contract for the redesigned interface. A screen that
follows it looks like the rest of the app without copying numbers from another
screen. Everything here is implemented in `app/lib/src/` and tested in
`app/test/design_components_test.dart` (behaviour),
`app/test/design_golden_test.dart` (pixels), `app/test/responsive_matrix_test.dart`
(responsive, theme and locale matrix), `app/test/workbench_charts_test.dart`
(workbench forms, answer cards and interactive charts),
`app/test/ui_qa_matrix_test.dart` (final nine-width, eight-palette plus
high-contrast and six-locale QA sweep), `app/test/contrast_test.dart` and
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
opaque fills. `pageBackground(c)` always paints the diagonal
`backgroundAlt -> background` gradient in every palette, dark and light, so
the transparent app header blends into the desktop sidebar at the top-left
instead of showing a hard colour seam. Non-high-contrast dark palettes render
`line` as the native line blended 55% over the page background, keeping card
borders, dividers and the title-bar hairline faint; high contrast keeps its
stronger line.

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
`responsive_matrix_test.dart` and `theme_switch_test.dart`.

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

The spacing rhythm audit replaced one-off vertical gaps on Home and notebook
surfaces with the nearest scale token (`10 -> 12`, `28 -> 32`,
`24 -> OdeSpace.xxl`), keeping section gaps consistent on phone, tablet and
desktop. New layout spacing must use the token, not a free number.

## 3a. Breakpoints, fluid scaling and responsive layout

One width table lives in `app/lib/src/shared/ui/breakpoints.dart`
(`OdeBreakpoints`). Shell navigation, page gutters, fluid cards and typography
all read the same thresholds.

| Tier | Width | Shell navigation | Outer padding | Fluid type | Workspace |
|---|---|---|---|---|---|
| `compact` | `< 600` | 4-destination bottom `NavigationBar` (`nav-bottom`) | 12 dp below 360, otherwise 16 dp | 1.00x | stacked; Home Quick Solve docks the focus-gated 2D `MathKeyboard`, notebook cells toggle the inline 2D editor |
| `medium` | `600–1023` | 72 dp `NavigationRail` (`nav-rail`) | 20 dp | 1.00x | stacked; fluid card grid |
| `expanded` | `1024–1359` | collapsible sidebar (`nav-side`), 248 dp `sidebarWidth(1280)` | 24 dp | 1.04x | stacked full-width workbench below 1280 dp; from 1280 dp the graph docks beside the workspace; Assistant opens as overlay side sheet |
| `ultra` | `>= 1360` | collapsible sidebar, 272 dp at 1360–1919 and 280 dp from 1920 | 28 dp, 32 dp from 1920 | 1.08x–1.12x, reaching 1.12x at 1920 | `TwoPaneWorkbench` splits 52/48 side by side with a full-height graph pane |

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
- `TwoPaneWorkbench` stacks below `OdeBreakpoints.workbenchSplit` (900 dp of
  workbench body width after subtracting navigation and gutters), so 1024 dp
  and 1100 dp windows stay stacked while a 1280 dp desktop window has room to
  dock the graph. Above the threshold it renders a `Row` with
  `Expanded(flex: 52)` for the scrollable input/result/steps pane and
  `Expanded(flex: 48)` for the pinned plot pane, separated by
  `two-pane-divider`. The right pane gives its content the full pane height
  inside `two-pane-right-scroll` through `PlotPaneScope`; plots stretch their
  canvas to that tight height (legend and caption stay below), and the
  pre-solve `two-pane-plot-placeholder` mirrors the same card chrome at the
  same height, so solving never rearranges the layout. When the shell gives the
  workbench a bounded height it stops wrapping the page in its outer `ListView`
  (`workbench-wide-body`) and the workbench owns two independent scroll views
  (`two-pane-left-scroll`, `two-pane-right-scroll`), keeping the plot visible
  while the derivation scrolls. RTL keeps the input pane on the start side,
  mirroring the split.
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

**Surface and border tokens.** `OdeBorder.hairline = 1` is the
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
| `ResponsiveFormGrid` / `ResponsiveFormField` (`calc_widgets.dart`) | shared workbench input grid: one column below 360 dp, two from 360 dp, three from 720 dp; `fullWidth` fields span the row | 1 / 2 / 3 columns, `ResponsiveFieldRow` for short rows |
| `ResultAnswerCard` (`result_answer_card.dart`) | answer card with accent rule, tinted header band (`result-answer-header`), verified badge, quick actions (`result-copy-answer`, `result-bookmark`) and verification strip | verified / unverified, with/without actions |
| `StepCard` (`steps.dart`) | numbered rail-style solution step with animated body disclosure and `expanded` semantics | expanded / collapsed |
| `PlotCard` / `PlotToolbar` / `PlotActionButton` (`plot_shell.dart`) | unified chart frame, accent header, title/formula and zoom/reset/grid/fullscreen toolbar (`plot-zoom-in`, `plot-zoom-out`, `plot-reset-view`, `plot-toggle-grid`, `plot-fullscreen`) | idle / hover / active / disabled; optional fullscreen |
| `MathPlot` + `MathPlotController` (`plot_canvas.dart`, `plot_shell.dart`) | interactive canvas plot: hover crosshair/snap readout, legend visibility pills, wheel/pinch zoom, drag pan, reset/toggle grid | bare or controller-driven; legend and caption below canvas |
| `InteractivePlot` / `ZoomableDiagramCard` (`plot_shell.dart`) | responsive wrappers for 2D plots and 2.5D schematic diagrams that share state across inline and fullscreen views via `PlotCanvasController` | loading / ready / fullscreen |
| `PlotLoading` (`plot_shell.dart`) | shared chart loading card with labelled live-region skeleton | labelled / decorative |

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
2. **ODE, integral, topic and calculus workbenches**: `EmptyState` before the
   first solve, and `ErrorBanner`/`LoadingSkeleton` around the result. Inputs
   use `ResponsiveFormGrid`/`ResponsiveFieldRow` (`LabelledField` and
   `MatrixInput` fill their cell) instead of hard-coded field widths. The page
   padding and the gap between cards come from `OdeSpace`.
3. **Settings**: three focused sections use `SoftCard`/`OdeSpace`; on narrow
   widths the section index is a horizontal chip strip, and on desktop it is a
   244 dp side column beside the settings body.
4. **Every workbench during a solve**: `SolveStatusBar` floats above the page
   with the same spinner and the same Cancel action, because the computation
   state lives in the engine, not in a page.
5. **Answers and charts**: `ResultAnswerCard` leads the result, tabs are a
   pilled scrolling strip, and every 2D/statistics/linear-algebra/3D chart is
   wrapped in `PlotCard` with `PlotToolbar` (zoom/reset/grid/fullscreen) and
   responsive height (`responsivePlotHeight`). 2.5D diagrams share pan/zoom
   state between inline and fullscreen (`PlotCanvasController`); 3D previews
   share `Mesh3DViewController` for reset/zoom and open the same fullscreen
   dialog (`showPlotFullscreen`). See §10c.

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

1. **Home** (`solve-home`) — the decoupled Quick Solve centerpiece. The
   centered hero holds the persisted 2D/Text input toggle (2D by default on
   every screen size), Solve action, directly visible Scan, Handwrite and
   Open notebook actions
   (`solve-action-scan`/`solve-action-handwrite`/`solve-action-notebook`) and
   four one-tap example chips (`solve-example-0..3`). The hero and result
   column grow with wide/fullscreen windows up to 1560 dp instead of stopping
   at the laptop cap, and the focused 2D caret blinks. On desktop the input
   receives focus automatically when Home opens; phones and tablets open
   unfocused so no software keyboard appears. Solving renders the
   shared `ResultView` inline under the hero with `home-open-notebook` and
   `home-explain-assistant` actions. On compact phones the docked 2D
   `MathKeyboard` mounts only while the editor owns focus and is dismissed by
   `keyboard_hide` or an outside tap. A continuity strip appears only when
   pinned tools or saved problems exist, followed by the seven area cards
   (`home-area-$i`) in Tools order. There is no discovery footer. Saved
   problems and favorite modules live in Library; pinned tools live in the
   sidebar Pinned section and the Tools hub Frequently Used strip; Scan and
   Handwrite also remain in the notebook overflow menu (`notebook-overflow`).
2. **Tools** (`tools-page`) — the searchable Tools hub with a locked
   top-to-bottom IA: Search -> Frequently Used (`tools-frequently-used`) ->
   seven horizontal branch chips (Calculus, Differential equations, Linear
   algebra, Geometry, Discrete mathematics, Probability & statistics and 3D
   visualisation; `tools-branch-<id>`) -> branch blurb -> collapsible
   accordion subgroups (`tools-group-<path>`, branch body `tools-body-<id>`)
   -> responsive card grid. One fuzzy search field finds every module in the
   directory. Every reusable workbench appears exactly once in the navigation
   tree. The first subgroup starts expanded, toggling is independent, and a
   search query renders a flat grid (`tools-link-grid`, cards
   `tools-link-<page>`) so matches inside collapsed groups still surface. The
   selected branch is held by the shell (`HomeScreenState`) and restored after
   opening a tool and pressing Back. `geom_conic_properties` and
   `geom_riemann_metric` live under Geometry, not Probability & statistics.
3. **Notebook** (`notebook`) — the shared free-form workspace
   (`_notebookWorkspace`, also the target of Home's Open in Notebook handoff).
   Its sticky tonal toolbar groups `+ Math` / `+ Note`
   (`notebook-add-math`/`notebook-add-note`), Run all, the Variables pill with
   a live definition count (`notebook-variables`), a File menu and an overflow
   menu for Scan, Handwrite, Markdown, Restart, Undo, Clear outputs and
   History. Templates/Saved/Variables/History rows use tonal tap surfaces;
   cell outputs and results expose Copy/Explain quick actions. Cells and
   matrix editors default to plain-text input and can toggle the inline 2D
   editor.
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
  locales at 320 dp and text scales up to 200%), `responsive_matrix_test.dart` (all
  six locales at 360x800 and 1280x800 with RTL/LTR mirroring and overflow
  checks) and `ui_qa_matrix_test.dart` (all six locales across all nine widths,
  including RTL direction and overflow checks) must pass.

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
- Both RTL and LTR layouts must fit every supported locale at every responsive
  width without overflow (`narrow_layout_test.dart`, `responsive_matrix_test.dart`,
  `ui_qa_matrix_test.dart`).

## 10. Tests

| Test | What it protects |
|---|---|
| `app/test/design_components_test.dart` | behaviour: labels, expand/collapse, tap targets, retry callback, skeleton semantics, token values |
| `app/test/design_golden_test.dart` | one golden image of the component gallery (`app/test/goldens/design_system.png`) |
| `app/test/responsive_matrix_test.dart` | 4-tier breakpoints/gutters/fluid type; 360x800 bottom nav + persisted 2D mode; 768x1024 rail + fluid grid; 1280x800 sidebar + full-width grids; 1920x1080/2560x1440 grids beyond 1120 px; all eight palettes switch cleanly; all six locales RTL/LTR at phone/laptop |
| `app/test/workbench_charts_test.dart` | responsive form grid 1/2/3 columns and full-width rows; numbered step rail/disclosure; tinted answer-card header and quick actions; painted coordinate-grid two-pane placeholder; plot toolbar zoom/reset/grid/fullscreen; edge-aware hover readout; 3D camera/fullscreen controls |
| `app/test/ui_qa_matrix_test.dart` | final QA sweep: nine widths `320/360/390/768/1024/1280/1360/1920/2560` render every shell destination; eight palettes plus High Contrast stay valid and WCAG-AA at every width; all six locales keep RTL/LTR direction and fit every width; representative workbenches and 3D pages, chart cards, fullscreen and `SolidPreview` are overflow-free across themes |
| `app/test/contrast_test.dart`, `app/test/theme_switch_test.dart` | WCAG AA contrast on all eight palettes in both modes/high contrast; native tonal surface hierarchy and palette selection |
| `app/test/navigation_test.dart`, `app/test/narrow_layout_test.dart` | 4-tab shell tiers; Tools accordion first-open/toggle/search, branch persistence, Geometry categorization; Settings→About route; 320 dp plus 200% text across all six locales and the responsive width matrix |
| `app/test/library_test.dart` | saved favorites/module bookmarks, full-width phone Library actions without About, Persian saved typography with no forced `SpaceGrotesk` |
| `app/test/two_pane_test.dart` | split starts at 900 dp workbench width (899 stays stacked); split renders a Row with 52/48 flex and a full-height plot slot; left input/result scroll independently of the pinned plot at 1920x1080 and 2560x1440; stable right-pane placeholder pre/post plot; RTL start-side input; shortcuts |
| `app/test/assistant_page_test.dart` | 360x800 pinned composer outside the scrolling list and above `viewInsets`; 1024–1279 modal overlay with unchanged workspace width, docked 400 dp side panel at >= 1280; disabled banner one-tap enable; Model Settings sheet |
| `app/test/settings_groups_test.dart`, `app/test/widget_test.dart` | three Settings sections, palette swatches, restored High contrast/Reduce motion/Copy as LaTeX switches with persistence, pruned/relocated controls, footer-free Home, notebook overflow Scan/Handwrite and Tools/Library discovery, persisted input mode |
| `app/test/ux_matrix_test.dart` | intentional home/workbench/settings goldens at phone/tablet/desktop in light/dark and en/de plus Persian equal card heights |
| `app/test/ui_polish_test.dart` | chrome/navigation, Quick Solve home + notebook overflow actions, desktop workbench graph docking at 1280/1920 with stacked 1024, desktop interaction/surface polish: one-pixel hairlines across all eight palettes, sidebar/Tools branch/tool/header/palette hover+pointer+focus+Enter, ArrowDown+Enter palette selection |
| `app/test/library_notebook_actions_test.dart`, `app/test/solve_home_test.dart`, `app/test/assistant_redesign_test.dart`, `app/test/shell_redesign_test.dart` | shell/sidebar/command palette, Quick Solve hero/keyboard/continuity/areas plus desktop autofocus (mobile stays unfocused), Assistant header/starters/model cards, Tools accordion/Library/Notebook polish |

Verification matrix: all eight themes (`indigo`, `catppuccin`, `dracula`,
`nord`, `gruvbox`, `tokyo_night`, `paper`, `frost`), High Contrast and all six
locales (`en`, `fa`, `de`, `es`, `fr`, `ru`) are exercised across all nine
widths `320/360/390/768/1024/1280/1360/1920/2560` by
`ui_qa_matrix_test.dart`, together with `responsive_matrix_test.dart`,
`narrow_layout_test.dart`, `ui_polish_test.dart`, `theme_switch_test.dart`,
`contrast_test.dart` and `ux_matrix_test.dart`. The colour, contrast and
type-scale pass regenerated all 25 golden images (the component gallery plus
the 24 matrix goldens) after unifying palette contrast, the closed type scale
and math sizes. It kept every key name unchanged, normalised English
spelling/ellipsis copy and lowered the fallback baseline to `de 1827`,
`es 1805`, `fr 1836`, `ru 1791` (7,259 prose strings; 2,351 missing keys per
catalogue, recorded in `docs/i18n_gaps.md`). The component gallery pass
intentionally updated only `app/test/goldens/design_system.png` for the refined
component gallery; the 24 matrix goldens were unchanged.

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
for every solver page. Below `OdeBreakpoints.workbenchSplit` (900 dp of
workbench body width) the input, result and optional plot stack in one reading
order and the workbench uses the full content width. Above that threshold it
renders a `Row`: the input, result and steps share the left 52%, and the right
48% is always the plot slot -- the live plot when supplied or a
`two-pane-plot-placeholder` preview before solving, so pushing a solve never
shifts the layout. The right slot is as tall as the workbench viewport (at
least 320 dp), and `PlotPaneScope` lets `PlotCard`/`MathPlot` stretch their
canvas to that tight height like a graphing workspace instead of leaving a
short card with dead space below. The split always sets
`ResultPlotPaneScope(docked: true)` to drop the redundant Plot tab from the
left result card. The shell computes the same body width (viewport minus
sidebar, rail and horizontal gutters) to decide `workbench-wide-body`; when
split it skips its outer `ListView` and hands the bounded height to the
workbench, whose `two-pane-left-scroll` and `two-pane-right-scroll` scroll
independently; a long derivation scrolls while the plot stays pinned in view
(locked at 1280x800, 1920x1080 and 2560x1440). An embedded instance with
unbounded height keeps the split geometry without owning scroll controllers or
stretching charts; multi-figure topics scroll inside the bounded plot slot.
In RTL the input stays on the start side (right) and the split mirrors.
`1280`, `1920` and `2560` are covered explicitly in `two_pane_test.dart`,
`responsive_matrix_test.dart` and `ui_polish_test.dart`.

Home is the decoupled `SolveHomePage` (`solve-home`); it does not embed the
notebook. The persisted input-mode preference (`input-mode-2d` /
`input-mode-text`, 2D by default everywhere, text stays opt-in) lives in
Settings, and compact phones dock the three-tab `MathKeyboard` only while the
2D editor has focus (`keyboard_hide`/outside tap dismisses it; it is not
mounted while unfocused). The focused 2D caret blinks and disappears when the
editor loses focus. On desktop (Linux/Windows/macOS) Home requests focus for
the active Quick Solve input after the first frame, so typing works
immediately; mobile opens unfocused and only raises the keyboard after a tap.
The dedicated Notebook destination keeps plain-text
cells; each cell can toggle an inline 2D `MathEditorView` (`ui.editor_2d` /
`ui.editor_text` tooltip) without raising the OS keyboard. The Assistant
shares the same pinned-composer contract: a bounded `Column` places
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
- There is no first-run modal. Home opens into the Quick Solve centerpiece
  (`solve-home`) with Scan and Handwrite actions; the dedicated Notebook
  destination starts with an empty first cell and also exposes Scan and
  Handwriting in its overflow menu. Navigation is the four-destination
  adaptive shell from §8b: bottom bar on compact phones, rail on tablets and
  collapsible sidebar on desktop, with Settings and About in the
  header/sidebar/command palette and a searchable Tools hub for every module.

## 10c. Workbench forms, answer cards and interactive charts

Every workbench input and chart shares one responsive language.

- **Forms.** Use `ResponsiveFormGrid` with `ResponsiveFormField` entries;
  mark primary expressions, matrices, pickers and long lists `fullWidth`, and
  leave short numeric inputs to flow one column below 360 dp, two from 360 dp
  and three from 720 dp. `ResponsiveFieldRow` groups short fields. Do not
  hard-code `width` on `LabelledField` or `MatrixInput`; both fill their cell.
- **Answers and steps.** `ResultAnswerCard` paints a start accent rule and a
  tinted header band (`result-answer-header`) with verified badge and quick
  actions (`result-copy-answer`, `result-bookmark`). Result tabs are a pilled,
  horizontally scrolling strip. `StepCard` has a numbered badge and vertical
  rail, a 48 dp header with `expanded` semantics, and an `AnimatedSize` body
  built only while expanded.
- **Workbench placeholder.** The pre-solve `two-pane-plot-placeholder` mirrors
  the chart card frame, header bar and full-height body, painting a coordinate
  grid (`two-pane-plot-placeholder-grid`) and sample curves instead of a blank
  box, keeping the same slot height before and after solving.
- **Chart cards.** `PlotCard` owns the hairline frame, accent header, title or
  formula header, and an end `PlotToolbar` (`plot-zoom-in`, `plot-zoom-out`,
  `plot-reset-view`, `plot-toggle-grid`, `plot-fullscreen`) plus optional
  caller `extra` actions (for example reset-camera). Inline charts use
  responsive height (`responsivePlotHeight`: compact clamps 240–280 dp, >= 1024
  clamps 340–440 dp, mid widths keep the requested height); inside the docked
  desktop plot pane (`PlotPaneScope` with tight height) cards fill the slot
  and their `MathPlot` canvas flexes while legend/caption keep natural height.
  `InteractivePlot` and `ZoomableDiagramCard` follow the same rule.
  `showPlotFullscreen` opens a themed modal that sizes the canvas with
  `fullscreenPlotHeight`.
- **`MathPlot`.** The canvas stays canvas-anchored at the top-left with height
  `widget.height`; wrappers own the card chrome. It supports hover crosshair
  with snapped readout and edge-aware label placement, clickable legend pills
  toggling series, wheel/pinch zoom, drag pan, reset, grid toggle and a
  failure fallback. `MathPlotController` can drive it from a toolbar while
  bare callers let it own an internal controller. Keep the
  `resolvePlotBounds`/`resolvePlotFrame`/`plotTicks`/`plotTickText` contracts
  intact.
- **2.5D and 3D canvases.** `PlotCanvasController` shares zoom/pan state
  between inline and fullscreen 2.5D diagrams. `Mesh3DViewController` shares
  reset/zoom for 3D previews; `Mesh3DView` keeps its conditional reset badge
  (absent before a drag, present after, gone after reset) and 3D wrappers put
  camera/fullscreen controls in the owning card toolbar. `GraphTopologyView`
  keeps a single `CustomPaint` subtree, so its header uses plain `Text` and
  toolbar buttons avoid ink layers (`PlotActionButton`).
- **Tests.** `workbench_charts_test.dart` locks these contracts and
  `ui_qa_matrix_test.dart` sweeps `PlotCard`, `InteractivePlot`,
  `ZoomableDiagramCard` and `SolidPreview` across widths, themes, High
  Contrast and RTL Persian.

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
