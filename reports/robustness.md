# Cross-cutting robustness — Phase 4

Phase 4 is not about a single workbench. It asks one question of every entry
point: can malformed, oversized or adversarial input make the engine crash,
hang, answer differently on a second run, or answer differently in Persian?

Four harnesses answer it, all driving the same shared library through the JSON
C ABI:

* `python/bughunt/fuzz_api.py` — forks a child per case and classifies the exit
  status, so a crash or a hang is observed instead of killing the run. Three
  families: `json` (raw bytes, malformed JSON, odd Unicode, huge numbers,
  deeply nested input), `expression` (mutated and random expressions through
  the solve/derivative/integral/limit/series/taylor modes) and `topic` (random
  parameters and texts for every topic name).
* `python/bughunt/robustness.py determinism` — runs each request twice and
  compares the JSON apart from `time_ms`.
* `python/bughunt/robustness.py parity` — runs each request in English and
  Persian and compares everything that is not text (numbers, math strings,
  check outcomes).
* `python/bughunt/robustness.py timeouts` — adversarial parameter combinations
  under a deadline.

The corpora of phases 1–3 are run again under AddressSanitizer and
UndefinedBehaviorSanitizer, because a wrong answer and a silent out-of-bounds
write are different failures.

## Measured results

Release build (`core/build`):

| check | cases | result |
|---|---|---|
| `fuzz_api.py` family `json` | 2 500 | 2 500 pass, 0 crashes, 0 hangs |
| `fuzz_api.py` family `expression` | 2 500 | 2 500 pass, 0 crashes, 0 hangs |
| `fuzz_api.py` family `topic` | 2 436 | 2 436 pass, 0 crashes, 0 hangs |
| `robustness.py determinism` | 127 | 0 mismatches |
| `robustness.py parity` | 127 | 0 math differences, 0 text differences |
| `robustness.py timeouts` | 25 | 0 problems, 1 slow (informational) |

The `topic` family stopped at its 1 500 s time box (2 436 of 2 500 generated
cases); the remaining 64 were never sent, so the count is reported as it ran
rather than as a pass rate over the whole set.

ASan + UBSan build (`core/build-asan`, clang):

| check | cases | result |
|---|---|---|
| `ctest` | 269 | 269 pass, 0 sanitizer reports |
| `fuzz_api.py` family `json` | 400 | 400 pass |
| `fuzz_api.py` family `expression` | 400 | 400 pass |
| `fuzz_api.py` family `topic` | 348 | 348 pass |
| `linalg_hunt.py` (100 per feature) | 3 125 | 3 125 pass, 0 failures |
| `calculus_hunt.py` (50 per feature) | 850 | 850 pass, 0 failures |
| `topic_hunt.py` (20 per feature) | 1 340 | 1 340 pass, 0 failures |

The full corpora (31 000 linear-algebra, 17 000 calculus, 13 400 topic cases)
were run on the release build; the sanitizer runs are sampled at 100, 50 and 20
cases per feature. ASan makes every allocation several times more expensive, so
a sampled run is what fits the phase budget; the sampling is stated rather than
implied.

gcc's sanitizer runtime is broken on this machine (`/usr/lib64/libasan.so.8.0.0`
is missing), so the sanitizer build uses clang:

```
CC=clang CXX=clang++ cmake -S core -B core/build-asan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined" \
  -DCMAKE_SHARED_LINKER_FLAGS="-fsanitize=address,undefined"
```

and the Python harness preloads the matching runtime:

```
LD_PRELOAD=/usr/lib/clang/23/lib/x86_64-redhat-linux-gnu/libclang_rt.asan.so \
ASAN_OPTIONS=detect_leaks=0:abort_on_error=0 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=0
```

`detect_leaks=0` because the harness intentionally keeps the library loaded for
the whole run; the engine frees every response (`ode_free`).

The per-case deadline is a property of the harness, not of the engine. Under
ASan a 0.65 s release answer takes 21 s, so the sanitizer runs use a longer
deadline (`--limit 90` for `calculus_hunt.py`, 120 s for the fuzzer). The
release runs keep the 10 s and 20 s defaults that model the app's own budget.

## The slow case

`chaos_attractor` with `tmax = 200, h = 0.001` (200 000 RK4 steps for the orbit
plus the same number again for the twin orbits) takes 3.65 s. It is bounded and
correct, so the timeout check reports it as slow, not as a failure. Every
integrator already refuses a step count above 400 000 (`tmax / h > 400000` is
`bad_arguments`), so the worst case is known in advance.

`bvp_nonhomogeneous` at `N = 300` takes 0.68 s on the release build: it forms a
dense 299×299 matrix and runs a symmetric eigensolver. Under ASan the same
request takes 44 s, which is instrumentation cost, not extra work — the
fuzzer's 30 s deadline flags it (ROB-014).

## Bugs found and fixed

Each bug has a regression test in `core/test/test_regression.cpp`,
`core/test/test_topic_regressions.cpp` or `core/test/test_latex_conv.cpp`.

### ROB-001 — deeply nested LaTeX overflowed the parser stack

*Symptom.* `{"mode":"latex","input":"\\frac{" × 20 000}` killed the process
(SIGSEGV). *Cause.* `Parser::parseExpr`/`parseUnary` recurse once per group and
nothing bounded the depth. *Fix.* `Parser::kMaxNesting = 300` with a
`DepthGuard`; deeper input is refused as `bad_latex` ("nesting too deep"). 99
nested `\frac` still convert, 150 do not.

### ROB-002 — `y'' = c` recursed until the stack ran out

*Symptom.* `solve("y'' = c")` segfaulted; so did `y'' + c = 0`, `y'' + y3 = 0`
and `z'' = 1`. *Cause.* `dependsOn` treats `y''` as an independent jet variable,
so the dependent-variable scan found only `c` on the right-hand side and chose
`c` as the dependent variable. The missing-`y` reduction then replaced nothing,
and `solveODE` called itself with the same equation. *Fix.* `derivativeBase` in
`parse.cpp` returns the base of the outermost derivative and both branches of
`parseWith` prefer it. As a second line of defence, a reduction that returns the
expression unchanged now refuses with `ode.f16` instead of recursing.

### ROB-003 — a numeric parameter past 2^63 was undefined behaviour

*Symptom.* `transcendental` with `a = 2^63-1` crashed (SIGSEGV under ASan);
`falling_body` with `k = 2^63-1` and `fourier_transform` with `w = 1e308` were
flagged by UBSan. *Cause.* `Rational::fromDouble` cast a `double` to `long long`
without a range check. *Fix.* Values at or above 9e18 raise `OverflowError`,
which the API reports as `integer_overflow`; values between 2^53 and 9e18 are
exact integers and are kept. `norm`, unary minus and `abs` use the same check
(`negatedOrThrow`), and the gcd runs in unsigned arithmetic so `INT64_MIN`
cannot overflow it.

### ROB-004 — `llround` on an out-of-range double

*Symptom.* UBSan at `exactCentre`, `snap` and `smartNum` for parameters near
1e308. *Cause.* `std::llround` is undefined outside the int64 range. *Fix.* the
candidate is range-checked in double arithmetic before the cast; a value that
large is not a small rational multiple and falls through to the decimal form.

### ROB-005 — the C ABI could return invalid UTF-8

*Symptom.* `{"mode":"limit","x":"in\xf4","f":"∞"}` produced a document whose
`variable` field held the raw invalid byte; `jsonDecode` on the client raised.
*Cause.* parsing is byte-oriented, so an echoed field can carry whatever the
request carried. *Fix.* every response passes through `sanitizeUtf8`, which
replaces each invalid byte with U+FFFD.

### ROB-006 — a successful numeric fallback kept the earlier error code

*Symptom.* `ok = true` with `error_code = "ode.f7"`. *Cause.*
`tryNumericSecondOrder` set the success fields but never cleared the code the
failed symbolic attempt had written. *Fix.* success clears `errorCode`,
`errorParams` and `errorDetail`.

### ROB-007 — `INT64_MIN` broke negation and magnitude

*Symptom.* UBSan in `Rational::norm`, `Rational::abs`, `divisors` and the LaTeX
number printer; `std::__detail::__abs_r` asserted on `LLONG_MIN`. *Cause.*
`-n` and `std::llabs(n)` are undefined when `n == INT64_MIN`. *Fix.*
`negatedOrThrow` refuses, `divisors` returns an empty list (no rational roots),
and the magnitude is computed in unsigned arithmetic.

### ROB-008 — a coded engine error was flattened into `ode.f18`

*Symptom.* A too-long input reported `ode.f18` ("analysis error") instead of
`too_long`. *Cause.* `EngineError` derives from `std::runtime_error`, and the
generic handler ran first. *Fix.* `solveODE` catches `EngineError` before
`std::exception` and keeps its code, with the detail as `p0`.

### ROB-009 — the periodic wrap looped forever for a huge argument

*Symptom.* `fourier_convergence` with `x0 = 1e308` never returned.
*Cause.* `while (x > L) x -= 2 * L` cannot make progress once `|x|` is large
enough that subtracting 2L is lost to rounding. *Fix.* `wrapPeriodic` reduces
with `std::fmod` and one correction; the three sites in `pde_series.cpp` use it.

### ROB-010 — a ten-thousand-entry matrix was parsed before being refused

*Symptom.* `linalg_det` with 10 001 numbers took 0.4 s on the release build and
11 s under ASan, then answered `linalg_too_large`. *Cause.* the size check ran
after the whole matrix had been parsed. *Fix.* the row and column limits are
checked while the matrix is built, so the cost is proportional to the limit
(0.0015 s for the same request).

### ROB-011 — an integer parameter outside the int range

*Symptom.* `N = 1e18` reached `(int)std::lround(...)`, which is undefined
behaviour and can wrap into a bogus loop bound. *Fix.* `clampedInt` rounds in
double arithmetic and clamps to the caller's range before the cast; every
workbench that takes an integer parameter uses it, and every integrator's step
count is computed the same way.

### ROB-012 — a square-root simplification overflowed

*Symptom.* UBSan at `core/src/expr.cpp:308` (`r.n * r.d`) for
`sqrt(9223372036854775807/2)`; a nearby `powRatInt` candidate could also
overflow for a radicand near the int64 limit. *Cause.* the factor extraction
multiplied without a range check. *Fix.* the extraction only runs when the
product fits, and a candidate root whose power overflows simply does not match.

### ROB-013 — the Taylor refusal replaced the real reason

*Symptom.* `transcendental` with `a = 2^63-1` reported "no Taylor expansion
about a = 9.22337e+18" instead of the overflow that actually happened.
*Cause.* the refusal unconditionally overwrote `errorDetail`. *Fix.* the
underlying detail is kept when there is one. The first version of this fix then
dropped the explanation for a refusal that had no detail of its own
(`x^2 ln x` about `a = 0`, `singular`), which the ASan topic sample caught: the
point message is the fallback when the detail is empty.

### ROB-014 — a bounded case is slow under ASan

`bvp_nonhomogeneous` at `N = 300` is 0.68 s on the release build and 44 s under
ASan; the fuzzer's 30 s deadline reports it. Not a bug: the work is bounded by
`N` (clamped to 8–300) and the release build answers well inside the app's
budget. The ASan fuzz run uses a 120 s deadline for this reason.

### ROB-015 — the eighth derivative of a nested quotient was unbounded

*Symptom.* `derivative` of a nested `sinh`/`cos` quotient took 0.64 s at order
2, 5.2 s at order 6 and 42.9 s at order 8; the result text grows from 739
characters to 1 MB. *Cause.* the loop differentiates and simplifies once per
order and the expression grows by roughly an order of magnitude each time; the
order cap of 10 only bounds the count, not the work. *Fix.* after each order the
node count is checked against 5 000 and a larger tree is refused with
`too_complex` ("the derivative is too large to display"). The pathological case
now refuses in 0.7 s and ordinary derivatives are untouched (`x^5 + sin(x)e^x`
at order 5 takes 10 ms).

## Not verified

* The corpora under ASan are sampled (100/50/20 per feature), not full. The
  full runs are on the release build.
* Concurrency: the C ABI has no shared mutable state, but no threaded stress
  test was run.
* The Flutter side was checked by the widget tests of phase 3; no sanitizer
  build of the app was made.
* Windows and Android sanitizer builds were not attempted; only the Linux x86-64
  build was measured.

## Phase 6 follow-up — a hang the bounded session found

### ROB-016 — an implicit derivative had no size bound

The 30-minute ASan session stopped making progress at iteration 22,908 and was
still running 17 minutes later. The payload on disk was
`{"mode":"derivative","input":"y' =sin(x*y)","order":10}`.

The explicit derivative path refuses a tree larger than 5,000 nodes after every
order (ROB-015); the implicit path total-differentiates `-F_x/F_y` and grows by
about an order of magnitude per step with no check. Order 4 returned an 83 KB
expression, order 6 did not return in 8 s, and the release build did not return
in 30 s.

Fix: the implicit loop now applies the same 5,000-node bound and refuses with
`too_complex` (BUG-023). A regression in `test_calculus.cpp` pins the refusal
and the untouched ordinary case. The fuzz driver also has a per-call watchdog
now, so the next hang costs one iteration instead of the session.

**Correction to the session log.** The first session's log records
`exit=143` because the process was stopped by hand; it produced no iteration
count. The second session runs the rebuilt library from a fixed seed and
reports its own count.
