# Blockers

Items that need the owner and cannot be decided by the agent.

## B-001 — License of the handwriting model (deferred by the owner)

Every handwriting-trained model found is GPL/AGPL, has no license, or is
trained on non-commercial research data (`reports/licenses.md`).

Owner decision on 2026-11-28: *"the license does not matter for now"*. Research
continues with those models; nothing is committed or shipped. This is **not
resolved**: the model choice must be revisited before any release, because the
host app is MIT.

## B-002 — Non-commercial training data (deferred by the owner)

MathWriting is CC-BY-NC-SA 4.0 and CROHME is research-only. Using either for
training or fine-tuning makes the resulting weights non-commercial.

Covered by the same deferral as B-001: usable for research, not shippable
without an explicit decision.

## B-003 — GPU spend (only if a fine-tune is chosen)

A fine-tune needs either cloud GPU time (money) or a local GPU (none on this
machine). No cost estimate is given because no step time has been measured yet.
