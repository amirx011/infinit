
## D-014 — `method` is additive, `type_id` stays
The UI needs the method name, but the classification (`linear_cc`,
`reduction_missing_y`) is already consumed by tests and the app. `method` is a
new additive field with a stable vocabulary (docs/ode_method_selection.md);
`type_id` keeps its meaning.

## D-015 — Non-elementary integrals are kept, not approximated
Variation of parameters now returns the exact `Integral(...)` node with
`closed_form=false` instead of refusing the equation. The candidate is verified
through the algebraic `u_i'` system, which is equivalent by the theorem, so an
unverified answer is still never shown.

## D-016 — Ambiguous classifications accept both methods
Some equations are correctly solved by two documented methods (a Bernoulli
equation that is also separable, `x y' + y = x^3` that is also exact). The
corpus accepts both and the reader keeps its documented order; this is recorded
in `reports/ode_classification.md`, not hidden.
