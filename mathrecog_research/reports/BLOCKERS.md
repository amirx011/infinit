# Blockers

Items that need the owner and cannot be decided by the agent.

## B-001 — No permissively licensed handwriting model

Every handwriting-trained model found is GPL/AGPL, has no license, or is
trained on non-commercial research data (`reports/licenses.md`). The measured
permissive model reaches 18% ExpRate on handwriting versus 83% printed.

Needed: a decision between (a) accepting a model with unclear terms,
(b) paying for a fine-tune, (c) narrowing the feature scope, or (d) collecting
in-house samples first. See `reports/spike_findings.md` for the cost of each.

## B-002 — Non-commercial training data

MathWriting is CC-BY-NC-SA 4.0 and CROHME is research-only. Using either for
training or fine-tuning makes the resulting weights non-commercial, which
conflicts with the MIT app until the owner accepts it explicitly.

Needed: written acceptance of NC terms, or in-house data collection.

## B-003 — GPU spend (only if option b is chosen)

A fine-tune needs either cloud GPU time (money) or a local GPU (none on this
machine). No cost estimate is given because no step time has been measured yet.
