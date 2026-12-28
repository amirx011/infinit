# Agent instructions — infinit

1. `docs/infinit-skill/SKILL.md` — the engineering contract, build/test
   commands and hard rules. Load the matching `references/` file when the task touches it.
2. `docs/infinit-docs/` — archive: casebook, scanner contract, screenshot pipeline.

## Working rules

- Do what the owner asked. Do not keep status, roadmap, next or handoff files:
  `git log` is the record of what changed and why, and `./scripts/common/run_tests.sh`
  is where measured numbers come from.
- Definition of done: `SKILL.md §11`, plus running the affected user journey on the
  Android emulator and on Linux desktop before reporting completion.

## Owner rules

- Builds, packaging and releases only when asked (`SKILL.md §0`).
- Before publishing a release, run `Weekly verification`
  (`.github/workflows/weekly.yml`) and `Sanitizers`
  (`.github/workflows/sanitizers.yml`) on `main` and wait for both to succeed.
- Never move or force-push a published tag. One release per week at most.
- Commit and push only with explicit user permission; do not commit or push proactively.
- Commits: one logical change group, root cause in the message, no drive-by refactors.
- No raw pasted transcripts from other models; summarize a plan in five lines.
- If you download, extract, or generate a file the project does not need, remove
  it; if it is a recurring local artifact, add it to `.gitignore` instead of
  leaving it untracked in the checkout.

## Tool-call & file-editing reliability

- NEVER create or edit files via Shell heredocs or redirection (`cat >`, `cat >>`, `<<'EOF'`, `echo >`). Always use the native file write/edit/patch tool. Reserve Shell for running builds, tests, git, and short commands.
- NEVER emit long sequences of repeated characters, bytes, or tokens inside a tool call (e.g., 40 consecutive zeros, long `0x01, 0x01, ...` arrays, long `===`/`---` banners, or inline base64 blobs). Always construct them programmatically using loops, regexes (e.g., `! "$SHA" =~ ^0+$`), `std::vector::insert(end, N, val)`, or `std::string(N, ch)`.
- Keep every file edit/write tool call small and focused. For large new files, write a compact skeleton first and append sections in separate incremental edits instead of dumping the whole file in one call.
- If a tool call fails with JSON truncation, unparseable arguments, or `unknown finish reason`, do NOT retry the same payload verbatim; immediately split the edit into a smaller call or generate repeated data programmatically.
