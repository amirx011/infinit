# Phase 3 — Solve and Result

**Scope:** plan §5.3 (input) and §5.4 (result). No engine or JSON changes.

## What changed

### Input

- **Tabbed math keypad.** The flat wall of keys is now five tabs — Numbers,
  Functions, Calculus, Symbols, Letters — so `sin` and `√` are one tap away on
  a phone instead of a scroll away. The keypad still opens on Numbers.
- **Long-press alternates.** A key can carry a second insertion:
  `^` → `^()`, `√` → `abs()`, `sin` → `asin()`, `tan` → `atan()`, `ln` → `log()`,
  `y′` → `y″`, `y″` → `y‴`, `π` → `∞`, `+` → `−`, `x` → `t`, `y` → `z`.
  The alternate is exposed to screen readers as the key's hint.
- **Ctrl/Cmd+L** focuses the expression field, next to the existing
  Ctrl/Cmd+E. Enter still solves (`onSubmitted`), Ctrl/Cmd+Enter still solves
  from anywhere in the workbench.

### Result

- **Steps · Graph · Families**, one segmented control under the answer.
  - *Steps* is the default. The answer card, method badge and actions stay
    above the control, so the answer is never pushed below the fold.
  - *Graph* is built only when selected; the direction field / curve plot used
    to be laid out on every result.
  - *Families* exists only when the engine named another form, returned a
    family branch, or found a singular solution. The segment is not shown
    empty.
- **Verification is the last node of the timeline** — “Check by
  substitution” — instead of a separate card below the steps. Warnings and
  assumptions keep their own card under it.
- **Exact vs approximate is impossible to blur.** A `numeric_only` answer now
  gets an “Approximate (RK4)” badge on the answer card, a warning-coloured
  card border, no Verified badge, and a one-line note above the graph saying
  the curves are numerical. The existing “Numerical solution” block and its
  RK4 note stay inside the card.

## A plan assumption that did not survive contact

Plan line 42 says the parser needs explicit multiplication (“`2*x`, not
`2x`”) and §5.3 asks for a one-tap `2x → 2*x` fix. The engine does not need
it. Measured against the bundled engine:

```
2x            -> ok=true  interpreted_as=2*x
2(x+1)        -> ok=true  interpreted_as=2*(x + 1)
(x+1)(x-1)    -> ok=true  interpreted_as=(x - 1)*(x + 1)
2x(x+1)       -> ok=true  interpreted_as=2*x*(x + 1)
```

The parser accepts juxtaposition and reports the rewrite in
`interpreted_as`, which the live preview already displays. No UI fix was
added: a “did you mean” correction for a failure that cannot happen would be
dead code and a false claim. `test/native_engine_test.dart` now pins this
behaviour so the question is not reopened from the stale plan text.

## Deliberately not done

- **Detected-family chip before solving.** The plan wants “Detected: Linear,
  constant coefficients \[Change ▾]” under the input. `mode: parse` returns a
  parsed expression but no ODE family; classifying requires a full solve.
  The family chip stays in the answer card after solving. Request recorded in
  `docs/ui/engine-requests.md`; no engine change made.
- **Per-solve exact/decimal toggle.** Decimal places are a global setting
  today. A per-solve switch would need a contract field the engine does not
  have, so the existing setting is the fallback.

## Verification

- `flutter analyze --no-pub`: no issues.
- `flutter test --no-pub`: 478 tests pass (475 before phase 3, plus the new
  keypad, long-press and implicit-multiplication tests).
- Updated tests: `math_input_test.dart` (tabs, alternates),
  `native_engine_test.dart` (juxtaposition), `results_experience_test.dart`
  (step cards exclude the always-open verification node),
  `widget_test.dart` (graph tab, Families segment, integral plan under Steps).
- No golden changed: the keypad is hidden until requested and the result
  matrix golden captures the empty answer pane.

## Known limits

- Long-press on a key is a pointer gesture; there is no keyboard equivalent yet
  for inserting an alternate.
- The Families segment lists names and branches. Per-family derivations are
  not attached because the result JSON carries one method's steps, not a
  derivation per family.
