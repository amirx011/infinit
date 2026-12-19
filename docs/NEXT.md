# Next

One objective at a time. Read this, then `docs/STATUS.md`, then the skill.
Work only on the objective below; anything else goes under `Later` in one line.

## Current — M1: prove the product works on a real device

Scope reduced on 2026-12-19 (owner decision): ten device journeys became one smoke
journey plus one manual pass. J2–J5, J8 and J9 only re-tested engine/render logic
that ~2000 automated checks already cover; J6 and J7 overlapped M2/M4 acceptance.
Old list kept in `docs/infinit-docs/roadmap-archive.md`.

Acceptance — each item measured and dated in `docs/STATUS.md`:
1. One smoke journey passes on the Android emulator (`emulator-5554`) and Linux:
   cold start → `limit(sin(x)/x, x->0)` → notebook reload from disk → theme change
   → back navigation. Run `scripts/common/run_journeys.sh linux` then `... android`.
2. Three risky paths walked by hand and screenshotted in `reports/m1/`:
   notebook persistence, scanner confirm-before-insert, settings live update.
3. Windows artifact smoke either runs in the `windows` job of
   `.github/workflows/release.yml` or is recorded as a dated limitation.

Frozen in M1: no new features, no rewrites, no release, no scanner work.

## Later

- M2–M5 candidates: `docs/infinit-docs/roadmap-archive.md` (not an active plan).
- Offline math assistant: `docs/plans/assistant.md` (queued after M1).
