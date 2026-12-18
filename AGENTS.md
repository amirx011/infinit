# Agent instructions — infinit

Read these in order before doing anything:

1. `docs/ROADMAP.md` — the current milestone and its acceptance list.
2. `~/.agents/skills/infinit-lab-skill/SKILL.md` — the engineering contract, build/test
   commands and hard rules. Load the matching `references/` file when the task touches it.
3. `docs/infinit-docs/` — archive: casebook, scanner contract, screenshot pipeline.

## Milestone discipline

- Work only inside the **current milestone** in `docs/ROADMAP.md`. Do not start the next one.
- A request outside the current milestone: say so in one line, add it to the roadmap's
  `Later` list, and do not implement it unless the owner explicitly overrides.
- Do not mark a milestone done until every acceptance item is measured and dated in
  `docs/STATUS.md` (create it in M1).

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

End a long session by writing the state to `docs/STATUS.md` (or the roadmap if it changed):
what is done, what is next, the exact command to verify, and the files touched. A new session
must be able to resume from that file alone.
