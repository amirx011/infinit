#!/usr/bin/env python3
"""ODE classification audit: run the labeled corpus, write the confusion matrix.

Usage: python3 python/bughunt/classify_ode.py [--lib PATH] [--limit N]

Exit status is non-zero when classification accuracy is below the plan's 95%
gate. Failures are listed with the input, the expected label and what the reader
returned, so each one can be traced to a dispatch rule.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
from collections import Counter, defaultdict

sys.path.insert(0, str(pathlib.Path(__file__).parent))

from harness import DEFAULT_LIB, Engine, run, summarize  # noqa: E402
from ode_corpus import corpus  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "reports" / "ode_classification.md"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--lib", default="")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--timeout", type=float, default=10.0)
    args = ap.parse_args()

    engine = Engine(args.lib or DEFAULT_LIB)
    cases = corpus()
    if args.limit:
        cases = cases[: args.limit]
    outcomes = [run(engine, c, args.timeout) for c in cases]
    stats = summarize(outcomes)

    by_family: dict[str, Counter] = defaultdict(Counter)
    failures = []
    for o in outcomes:
        label = f"{o.case.expect.get('type_id')}/{o.case.expect.get('method')}"
        actual = f"{o.response.get('type_id')}/{o.response.get('method')}"
        if o.status == "pass":
            by_family[o.case.family]["pass"] += 1
        else:
            by_family[o.case.family]["fail"] += 1
            failures.append((o, label, actual))

    lines = [
        "# ODE classification audit",
        "",
        f"Corpus: {stats['total']} equations generated from their construction "
        f"(`python/bughunt/ode_corpus.py`).",
        f"Engine: `{args.lib or 'core/build/lib/libodecore.so'}`.",
        "",
        f"**Accuracy: {stats['pass']}/{stats['total']} = "
        f"{stats['rate'] * 100:.1f}%** (gate: 95%).",
        "",
        "| Family | Cases | Pass | Fail |",
        "|---|---:|---:|---:|",
    ]
    for family in sorted(by_family):
        c = by_family[family]
        total = c["pass"] + c["fail"]
        lines.append(
            f"| {family} | {total} | {c['pass']} | {c['fail']} |"
        )

    lines += ["", "## Confusion matrix (expected → actual)", "",
              "| Expected | Actual | Count |", "|---|---|---:|"]
    matrix: Counter = Counter()
    for o in outcomes:
        expected = f"{o.case.expect.get('type_id')}/{o.case.expect.get('method')}"
        actual = f"{o.response.get('type_id')}/{o.response.get('method')}"
        matrix[(expected, actual)] += 1
    for (expected, actual), count in matrix.most_common():
        mark = "" if expected == actual else " **←**"
        lines.append(f"| {expected}{mark} | {actual} | {count} |")

    if failures:
        lines += ["", "## Failures", "",
                  "| Case | Input | Expected | Actual | Detail |",
                  "|---|---|---|---|---|"]
        for o, label, actual in failures[:200]:
            text = o.case.request.get("input", "")
            detail = o.detail.replace("|", "/")[:160]
            lines.append(
                f"| {o.case.name} | `{text}` | {label} | {actual} | {detail} |"
            )
        if len(failures) > 200:
            lines.append(f"| … | {len(failures) - 200} more | | | |")

    REPORT.parent.mkdir(parents=True, exist_ok=True)
    REPORT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{stats['pass']}/{stats['total']} = {stats['rate'] * 100:.1f}% "
          f"(mean {stats['mean_seconds'] * 1000:.0f} ms)")
    for family in sorted(by_family):
        c = by_family[family]
        total = c["pass"] + c["fail"]
        print(f"  {family:24s} {c['pass']}/{total}")
    print(f"wrote {REPORT}")
    return 0 if stats["rate"] >= 0.95 else 1


if __name__ == "__main__":
    raise SystemExit(main())
