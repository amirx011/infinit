# Engine requests from the UI

The rule is: do not change `core/` or the JSON contract. When the interface
needs something the engine does not expose, record it here and ship a graceful
fallback.

## ER-001 — Classify while typing

**Wanted by:** plan §5.3, the “Detected: Linear, constant coefficients
\[Change ▾]” chip under the input.

**Why:** the reader should see how the equation was read before pressing
Solve, and be able to override a wrong reading.

**Today:** `mode: parse` returns a valid `ExView` and `interpreted_as`, but no
ODE family. `type_id` only arrives with a full solve.

**Fallback shipped:** the family chip appears in the answer card after solving.
The live preview shows the parsed form and the re-interpretation note.

**Suggested shape if ever added:** an optional `classification` object in the
parse response, with `type_id`, `confidence` and `alternatives`, and no solve
side effects. Optional, so old clients keep working.
