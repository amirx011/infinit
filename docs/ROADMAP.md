# infinit — Roadmap

Owner: RooTx · Created: 2026-12-17 · Baseline: `v1.1.6` (10 assets), ~423 commits, ~162k LOC,
845 Flutter tests, 277 C++ tests.

Rule of the roadmap: **one milestone at a time.** A milestone is closed only when its
acceptance list is green and dated in `docs/STATUS.md`. New ideas go to the "Later" list
at the bottom, not into the current milestone.

---

## M1 — Baseline and proof of life (week 1)

**Goal:** replace "the tests pass" with "the product works on a real device".

**Do**
- Freeze: no new features, no rewrites, no release during M1.
- Write `docs/STATUS.md`: current tag, version, build commands, all gates with **measured**
  output, known broken items, open regressions.
- Turn the 10 user journeys below into scripted tests (Flutter `integration_test` on the
  Android emulator + Linux desktop; install/smoke scripts for release artifacts).
- Every bug found by hand in the last sessions becomes a regression test before it is fixed.

**The 10 journeys (must pass on Android emulator and Linux desktop)**
1. Cold start → home opens on the notebook, no crash.
2. `limit(sin(x)/x, x->0)` gives 1 with steps.
3. `log(100, 10)`, `ln(e^3)` solve.
4. `det([[1,2,3],[4,5,6],[7,8,10]])` gives −3 with steps.
5. `y'' - 10y' + 25y = 2sin(x)+cos(x)` shows the undetermined-coefficients system, solves it,
   and the final answer matches substitution.
6. Notebook: create 3 cells (ODE, integral, matrix), run all, reload from disk, values survive;
   export md / json / txt; re-import.
7. Scan/photo → detect → confirmation card → insert into the active cell; never inserts without
   pressing Insert.
8. Back navigation from a module returns to the previous page, not home.
9. Settings: theme, language, typography — changes apply without restart/freeze.
10. Release artifact smoke: install from the published package, launch, solve journey 2,
    close. Repeat per platform package.

**Acceptance**
- One command runs journeys 1–9 and prints pass/fail with screenshots.
- 10/10 on Android emulator and Linux; Windows smoke recorded in `docs/STATUS.md`.
- All gates green from a clean checkout (`./scripts/run_tests.sh`).
- `docs/STATUS.md` dated and contains only measured numbers.

**Out of scope:** new topics, new scanner work, UI redesigns, packaging changes.

---

## M2 — Notebook is the product (weeks 2–3)

**Goal:** the notebook is the main workspace and never loses work.

**Do**
- Verify and fix cell execution, cross-cell variables and `Out[n]`, run-all / run-stale,
  error diagnostics in the cell, undo, delete/reorder, templates, single-cell download,
  markdown/LaTeX export.
- Persistence: atomic save, recovery after kill, migration from old storage.
- Performance: 50-cell notebook stays responsive on the emulator.

**Acceptance**
- 20 scripted notebooks covering ODE, Laplace, integrals, matrices, eigenvalues, limits,
  discrete math, statistics, geometry — all run from an empty profile.
- Every result is either `verified` exact or a named refusal; no wrong answers.
- Export → import round-trip is byte-stable for Markdown and JSON.
- Kill the app mid-edit: reopening restores the notebook.
- All journeys from M1 still pass.

---

## M3 — Universal solver coverage and honesty (weeks 3–4)

**Goal:** "type anything and it classifies and solves it", with zero silent wrong answers.

**Do**
- Freeze a 200-case acceptance suite with independent oracles (SymPy / RK45), stored in the
  repo with expected outcomes.
- Cover: limits, log/ln, functions, equations, derivatives, integrals, matrices (det, inverse,
  rank, eigen, LU/QR/SVD/Cholesky, least squares), ODE (order 1–n), PDE, probability/statistics.
- Each new method gets step text in all 6 locales and a regression test.

**Acceptance**
- 0 wrong answers on the 200-case suite (refusals are allowed and named).
- Every refusal has an error code and a readable message.
- `>= 95%` solved on the suite; the remaining `<= 5%` have an explicit reason and a follow-up
  entry, not silence.

---

## M4 — Scanner: one decision, measured (week 5)

**Goal:** stop the rewrites and measure one pipeline.

**Do**
- Write ADR-001: classical vs model, decision, cost to reverse. Pick one and freeze it for
  two releases.
- Fixed 100-image benchmark manifest (printed + handwritten), reproducible command, before /
  after numbers.
- Confirm-before-insert on every platform; emulator camera E2E test.

**Acceptance**
- Benchmark runs from a clean checkout and prints exact-match %, top-1 %, and failure list.
- Target agreed before work starts (suggested: `>= 90%` exact top-1 on printed, `>= 80%` on
  handwriting) — miss is reported, not hidden.
- 0 inserts without pressing Insert.

---

## M5 — Release engineering and cleanup (week 6 and continuous)

**Goal:** a release means "installed and ran on a clean machine".

**Do**
- Release checklist: gates → tag → workflow → download every asset → install → launch →
  solve one problem → verify SHA256SUMS.
- Tag policy: tags are immutable; at most one release per week; release notes in English.
- Cleanup: one README, skill under 1000 lines, archive in `docs/infinit-docs/`,
  delete stale plan files.

**Acceptance**
- Every published asset installs and solves on its platform (or the limitation is stated).
- No tag was moved or force-pushed in the last four weeks.
- README matches the app store/current screens.

---

## Continuous rules (apply to every milestone)

1. **Resume message after a limit** uses three lines, not "ادامه بده":
   `State: <what is done, where>` / `Next: <one concrete task>` / `Done when: <acceptance>`.
2. **No raw pasted transcripts** from other models. Summarize any plan into 5 lines in
   `docs/plans/` and delete the dump.
3. **Architecture questions:** ask for options without revealing yours, and ask "which option
   would you reject, and why". Compare on cost to reverse, not elegance.
4. **One big rewrite per month maximum**, and only with a one-page ADR.
5. **Every fix ships with a regression test** and one casebook line (symptom → cause → fix).
6. **Skills are working memory under 1000 lines**; history and long contracts go to
   `docs/infinit-docs/`.
7. **Session hygiene:** start a new session after ~2 hours or after 3 compactions; open it with
   the handoff block (state / next / done when / relevant files).
8. **Definition of done** is the fixed 14-item list in `SKILL.md §11`, plus a manual pass of the
   affected journey on the emulator.

---

## Later (not now)

- New topics or polish passes.
- Rebrand decisions, language changes.
- Desktop-only features beyond the current workbenches.
- Anything that changes a contract (JSON/C ABI/classification) without an ADR.
- Done outside M1 (owner override, 2026-12-18): refreshed English GitHub/hero
  screenshots and the 30-second desktop product film under `video/`.
- Offline math-reasoning assistant (`assistant/` llama.cpp + Flutter
  `MathOrchestrator`); proposed 2026-12-18, queued **after M1** (owner
  decision). FetchContent pinned tarball + SHA-256 with local cache fallback
  under `third_party/llama.cpp`; model TBD; Android `arm64-v8a` + `x86_64`.
  Summary in `docs/plans/assistant.md`.
