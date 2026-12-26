# infinit — UI design system

This document is the contract for the redesigned interface. A screen that
follows it looks like the rest of the app without copying numbers from another
screen. Everything here is implemented in `app/lib/src/` and tested in
`app/test/design_components_test.dart` (behaviour) and
`app/test/design_golden_test.dart` (pixels).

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
except for transparency.

| Role | Meaning | Light | Dark |
|---|---|---|---|
| `background` / `backgroundAlt` | page and page wells | `#F5F7FA` / `#EBEFF5` | `#181818` / `#141414` |
| `card` / `cardAlt` | raised surface / inset surface | `#FFFFFF` / `#F7F9FC` | `#1F1F1F` / `#252526` |
| `line` | borders and dividers | `#E0E6EF` | `#2B2B2B` |
| `text` | primary copy | `#0B1220` | `#ECECEC` |
| `muted` | secondary copy | `#58657A` | `#9A9A9A` |
| `accent` | primary action and selection | palette | palette |
| `success` / `warning` / `info` / `creative` | status and subject tints | see theme | see theme |

Measured contrast on the default `indigo` palette (WCAG 2.1, normal text
needs 4.5:1):

| Pair | Light | Dark |
|---|---|---|
| text on page | 17.3:1 | 15.0:1 |
| muted on page | 5.5:1 | 6.3:1 |
| accent on page | 4.8:1 | 5.5:1 |

There are six named palettes: four dark (`indigo`, `rose`, `catppuccin`,
`emerald`) and two light (`paper`, `frost`). A palette is the single appearance
choice: its native brightness decides whether the app renders light or dark
surfaces, and there is no separate light/dark/system selector. Each palette
owns its native surface hierarchy, text tokens and accents; `indigo` keeps the
Cursor Charcoal dark surfaces. High-contrast mode still overrides both, and
every palette/mode combination is checked for WCAG contrast in
`contrast_test.dart`.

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
(16 x 12), `OdeSpace.pill` (12 x 6), `OdeSpace.chip` (12 x 8),
`OdeSpace.page(width)` (20 vertical, 16 or 24 horizontal).

## 4. Shape, elevation and motion

| Token | Value | Use |
|---|---|---|
| `OdeRadius.xs` | 8 | inline code and skeleton bars |
| `OdeRadius.sm` | 10 | menu items |
| `OdeRadius.md` | 14 | controls, step cards |
| `OdeRadius.lg` | 18 | small panels |
| `OdeRadius.xl` | 20 | cards (`SoftCard`, empty state) |
| `OdeRadius.pill` | 999 | badges and chips |

`OdeElevation.card(dark)` is the only light-mode shadow: 5% ink, 18 px blur,
8 px down. Dark mode uses borders instead of shadows.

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
| `bodySmall` | 12.5 / 400 / 1.6 | captions, hints |
| `labelLarge` | 14 / 600 | buttons |

Persian line heights are deliberately generous (1.6–1.7): Vazirmatn's
descenders and the ZWNJ joins need the room. The text scale setting multiplies
all of this through `MediaQuery.textScaler`; no screen may hard-code a fixed
height around text that can grow.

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
3. **Settings**: the quick-preference row uses `OdeSpace` and scrolls
   horizontally on a phone instead of overflowing.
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

## 10. Tests

| Test | What it protects |
|---|---|
| `app/test/design_components_test.dart` | behaviour: labels, expand/collapse, tap targets, retry callback, skeleton semantics, token values |
| `app/test/design_golden_test.dart` | one golden image of the component gallery (`app/test/goldens/design_system.png`) |

Regenerate the golden only after reviewing the diff:

```bash
cd app
flutter test --update-goldens test/design_golden_test.dart
```

The golden runs on Linux with the bundled fonts, the platform where it was
generated; elsewhere it is skipped rather than compared against a different
rasteriser.

## 10a. The workbench layout and the keyboard

`TwoPaneWorkbench` (`app/lib/src/shared/ux/two_pane.dart`) is the shared wrapper for
every solver page: the problem, the answer and the graph follow each other in
one scroll at every width. A wide window gets the full plot width instead of a
narrow column, and a phone reads the same order without a breakpoint. The name
is kept so the workbench pages do not churn; the split, the draggable divider
and the per-workbench ratio are gone.

The shell header sits above the scroll area, so Back, search and the menu stay
reachable at the bottom of a long solution. Page content scrolls underneath it,
and a drag dismisses the keyboard on a phone.

| Shortcut | Action |
|---|---|
| Ctrl/Cmd + Enter | solve the current problem |
| Ctrl/Cmd + E | focus the input field |
| Ctrl/Cmd + Shift + Backspace | clear the workbench |
| Ctrl/Cmd + K | search the module directory |
| Ctrl/Cmd + , | open settings |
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
  both directions.
- Persian numerals apply to counts and preference labels through `L10n.n`,
  never to formulas or input.
- There is no first-run modal. The home screen explains itself, and the
  header plus the drawer carry navigation: search, settings and home in the
  header; Home, All modules and Settings at the top of the hamburger drawer,
  followed by the module tree. Phones have no bottom dock.

## 11. Adding a component

1. Compose it from the tokens and `context.colors`; do not introduce a number
   that is not on the scale (a one-off 1 px border is fine).
2. Give it a name that says what it is, not where it is used.
3. Add a widget test that covers its states and its narrow-width behaviour.
4. Add it to the golden gallery if it has a visual identity of its own.
5. Add a row to the table in section 6 and, if it introduces a rule, a
   paragraph in the relevant section.
