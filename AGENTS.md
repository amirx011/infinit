# Agent instructions — infinit

Read these in order before doing anything:

1. `docs/NEXT.md` — the one current objective and its acceptance list.
2. `docs/STATUS.md` — measured state: HEAD, gates, what is broken, next three tasks.
3. `~/.agents/skills/infinit-lab-skill/SKILL.md` — the engineering contract, build/test
   commands and hard rules. Load the matching `references/` file when the task touches it.
4. `docs/infinit-docs/` — archive: casebook, scanner contract, screenshot pipeline,
   M1 journey notes, M2–M5 candidates.

## Scope discipline

- Work only on the **current objective** in `docs/NEXT.md`. Do not start the next one.
- A request outside it: say so in one line, add it to `Later`, and do not implement it
  unless the owner explicitly overrides.
- Do not mark an objective done until every acceptance item is measured and dated in
  `docs/STATUS.md`.

## Definition of done

`SKILL.md §11` is the fixed list. On top of it: run the affected user journey on the
Android emulator and on Linux desktop before reporting completion.

## Owner rules

- Builds, packaging and releases only when asked (`SKILL.md §0`).
- Never move or force-push a published tag. One release per week at most.
- Commits: one logical change group, root cause in the message, no drive-by refactors.
- Replies: Persian prose, English for code, paths, identifiers and commit messages.
- No raw pasted transcripts from other models; summarize a plan into `docs/plans/` in five
  lines.

## Handoff

End a long session by updating `docs/STATUS.md` — what is done, what is next, the exact
command to verify, and the files touched. Change `docs/NEXT.md` only when the objective
itself changes. A new session must be able to resume from those two files alone.
