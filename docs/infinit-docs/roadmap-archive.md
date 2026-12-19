# Roadmap archive

Archived 2026-12-19. The original `docs/ROADMAP.md` (created 2026-12-17) held five
milestones written before any gate was measured. Within 48 hours M1's acceptance
duplicated M2 (export/import round-trip) and M4 (confirm-before-insert), and media
work needed an owner override. The active fence is now `docs/NEXT.md`.

Nothing below is an active plan. It is kept only as a candidate list of problems,
ordered by cost to reverse.

## M2 — Notebook is the product

Goal: the notebook is the main workspace and never loses work.

- Verify cell execution, cross-cell variables and `Out[n]`, run-all / run-stale,
  error diagnostics in the cell, undo, delete/reorder, templates, single-cell
  download, markdown/LaTeX export.
- Persistence: atomic save, recovery after kill, migration from old storage.
- Performance: 50-cell notebook stays responsive on the emulator.

Candidate acceptance:
- 20 scripted notebooks covering ODE, Laplace, integrals, matrices, eigenvalues,
  limits, discrete math, statistics, geometry — all run from an empty profile.
- Every result is either `verified` exact or a named refusal; no wrong answers.
- Export → import round-trip is byte-stable for Markdown and JSON.
- Kill the app mid-edit: reopening restores the notebook.

## M3 — Universal solver coverage and honesty

Goal: "type anything and it classifies and solves it", with zero silent wrong answers.

- Freeze a 200-case acceptance suite with independent oracles (SymPy / RK45),
  stored in the repo with expected outcomes.
- Cover: limits, log/ln, functions, equations, derivatives, integrals, matrices
  (det, inverse, rank, eigen, LU/QR/SVD/Cholesky, least squares), ODE (order 1–n),
  PDE, probability/statistics.
- Each new method gets step text in all 6 locales and a regression test.

Candidate acceptance:
- 0 wrong answers on the 200-case suite (refusals are allowed and named).
- Every refusal has an error code and a readable message.
- `>= 95%` solved; the remaining `<= 5%` have an explicit reason and a follow-up
  entry, not silence.

## M4 — Scanner: one decision, measured

Goal: stop the rewrites and measure one pipeline.

- Write ADR-001: classical vs model, decision, cost to reverse. Pick one and
  freeze it for two releases.
- Fixed 100-image benchmark manifest (printed + handwritten), reproducible
  command, before / after numbers.
- Confirm-before-insert on every platform; emulator camera E2E test.

Candidate acceptance:
- Benchmark runs from a clean checkout and prints exact-match %, top-1 %, and
  failure list.
- Target agreed before work starts (suggested: `>= 90%` exact top-1 on printed,
  `>= 80%` on handwriting) — miss is reported, not hidden.
- 0 inserts without pressing Insert.

## M5 — Release engineering and cleanup

Goal: a release means "installed and ran on a clean machine".

- Release checklist: gates → tag → workflow → download every asset → install →
  launch → solve one problem → verify SHA256SUMS.
- Tag policy: tags are immutable; at most one release per week; release notes in
  English.
- Cleanup: one README, skill under 1000 lines, archive in `docs/infinit-docs/`,
  delete stale plan files.

Candidate acceptance:
- Every published asset installs and solves on its platform (or the limitation
  is stated).
- No tag was moved or force-pushed in the last four weeks.
- README matches the app store/current screens.

## Continuous rules (still apply, kept verbatim from the roadmap)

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
8. **Definition of done** is the fixed list in `SKILL.md §11`, plus a manual pass of the
   affected journey on the emulator.

## Original "Later" list (closed)

- New topics or polish passes.
- Rebrand decisions, language changes.
- Desktop-only features beyond the current workbenches.
- Anything that changes a contract (JSON/C ABI/classification) without an ADR.
- Done outside M1 (owner override, 2026-12-18): refreshed English GitHub/hero
  screenshots and the 30-second desktop product film under `~/videos/`.
- Offline math-reasoning assistant: now tracked in `docs/plans/assistant.md`.
