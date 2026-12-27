# Verification policy

Concise rules for trustworthy mathematical verification, refusal soundness and
performance reporting. `./scripts/common/run_tests.sh` is the source of truth
for measured counts and `git log` records changes; this page states policy only.

## Independent validation

- Never treat the C++ engine, `sympy`, `scipy`, `networkx` or `statsmodels` as
  an infallible oracle. Prefer a second, independent formulation: direct
  substitution into the original equation, residual evaluation, structural
  invariants (orthogonality, conservation, rank, normalization), or
  high-precision numerical checks.
- Validation compares against the original problem, not the engine's own
  intermediate text. Parser/algebra tests check semantic equivalence and
  round-trip invariants.
- When an oracle and the core disagree without a decisive proof, label the
  case `ORACLE_UNCERTAIN` instead of failing blindly or discarding it. Preserve
  the input, assumptions, seed/tolerance and core/oracle versions in the
  report under git-ignored `reports/` for mathematical review.

## Domain tolerances

Use condition-aware tolerances rather than one global epsilon:

| Domain | Check | Tolerance / rule |
|---|---|---|
| Linear algebra | Matrix reconstruction, residuals `||A x - b||`, `||Q^T Q - I||` | Relative to matrix norm and condition number; exact rational checks use zero residual |
| ODE / BVP / PDE | Residual after substitution, initial/boundary conditions | Scale with `max(1, |target|)` and sample domain; singular samples are skipped explicitly, never silently treated as agreement |
| Calculus / limits | Symbolic difference or high-precision sample difference | Symbolic zero preferred; numeric sampling uses the caller's domain and tolerance |
| Discrete / probability / statistics | Exact identities, integer counts, moment bounds | Exact comparison for counts; statistical checks use finite-sample correction and cross-check independent libraries |
| Geometry | Distance/orientation/containment and rigid-transform invariants | Scale-relative tolerance on coordinates; orientation sign checked exactly where possible |

Every skip must carry an explicit reason (missing secret/asset/SDK or
platform), remain visible in logs, and be classified by
`scripts/audit/verification_inventory.py`.

## Exact-First and refusal soundness

- Unsupported or non-closed-form inputs must return `closed_form = false` with
  a stable diagnostic code (for example `ode.f16` or `ode.f19`), never a silent
  unrequested numerical guess.
- Validator statuses exposed by `core/include/infinit_assistant_core.h` map to
  triage as follows: `VERIFIED` (accepted), `MISMATCH` (`WRONG_CORE_ANSWER` or
  `NUMERICAL_INSTABILITY` depending on conditioning),
  `UNVERIFIED` (`ORACLE_UNCERTAIN` or `UNSOUND_REFUSAL` when the input is in
  the supported contract), `INVALID_INPUT` (`INVALID_TEST`/malformed request),
  `CORE_ERROR` (`CORE_ERROR`/cancellation failure).
- FFI entry points (`ode_free`, `calc_kernel_free_string`,
  `infinit_free_result`, bridge allocations) are verified under LSan with
  `ASAN_OPTIONS=detect_leaks=1` in the dedicated leak-check step.

## Property-based and metamorphic checks

Generated checks use fixed seeds, deterministic generators, explicit
preconditions and replayable failure artifacts (seed, input, expected
relation). A failure is reproducible from its recorded seed and input alone.
Add the minimal reproducer as a permanent regression test.

## Performance reporting

Google Benchmark (`ODE_BUILD_BENCHMARKS`, default `OFF`; required by
`run_tests.sh`, Phase 5 and Weekly CI) and the existing performance scripts
measure runtime only. They are not correctness gates: report JSON under
`reports/` with commit, compiler, build type, CPU and OS metadata, and do not
add noisy timing thresholds to manual CI. New dependencies stay pinned by
commit/SHA-256 and recorded in `docs/compliance/third_party_manifest.json`.
