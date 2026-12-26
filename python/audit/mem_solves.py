"""Run 1,000 mixed solves and sample the process RSS.

A single long-lived process calls the
same ctypes bridge the app uses.  RSS after every 100 calls decides whether a
per-request allocation survives the call.  The first sample is taken after a
warm-up so the library is mapped.

Run:  python3 python/audit/mem_solves.py
"""

from __future__ import annotations

import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python" / "bughunt"))
sys.path.insert(0, str(ROOT / "python" / "audit"))

from harness import Engine  # noqa: E402
from report_env import collect_env  # noqa: E402

REQUESTS = [
    {"mode": "ode", "input": "y' = y", "lang": "en"},
    {"mode": "ode", "input": "y'' + y = 1/x", "lang": "en"},
    {"mode": "ode", "input": "y'' + 3y' + 2y = ln(x)", "lang": "fa"},
    {"mode": "integral", "input": "x^2*sin(x)"},
    {"mode": "derivative", "input": "x^3*sin(x)", "order": 2},
    {"mode": "wronskian", "functions": ["sin(x)", "cos(x)"]},
    {"mode": "field", "input": "y' = x - y", "cols": 21, "rows": 21, "curves": 4},
    {"mode": "topic", "topic": "fourier_series", "f": "x^2", "L": 3.141592653589793, "n": 5},
    {"mode": "ode", "input": "y' = sin(x*y)", "lang": "en"},
    {"mode": "latex", "input": "\\frac{x}{2}"},
]


def rss_kb() -> int:
    for line in pathlib.Path("/proc/self/status").read_text().splitlines():
        if line.startswith("VmRSS:"):
            return int(line.split()[1])
    return 0


def main() -> int:
    engine = Engine()
    engine.call(dict(REQUESTS[0]))  # warm-up maps the library

    before = rss_kb()
    samples: list[int] = []
    for run in range(1, 1001):
        engine.call(dict(REQUESTS[run % len(REQUESTS)]))
        if run % 100 == 0:
            samples.append(rss_kb())

    peak = max(samples)
    growth = peak - before
    steady = peak - samples[0] if samples else 0
    lines = [
        "# 1,000 solves: resident memory",
        "",
        f"- RSS after warm-up: {before} KiB",
        f"- Peak RSS during the loop: {peak} KiB",
        f"- Peak growth from warm-up: {growth} KiB",
        f"- Growth after the first 100 calls: {steady} KiB",
        f"- Samples (every 100 calls): {', '.join(str(v) for v in samples)}",
        "",
        "The first sample absorbs lazy initialisation inside the solver, so the",
        "steady figure is the leak signal: a per-request leak of 4 KiB would add",
        "about 3,600 KiB over the remaining 900 calls. The loop mixes ODE,",
        "integral, derivative, Wronskian, direction field, a topic and a rejected",
        "equation.",
    ]
    reports = ROOT / "reports"
    reports.mkdir(parents=True, exist_ok=True)
    (reports / "memory_solves.md").write_text(
        "\n".join(lines) + "\n", encoding="utf-8"
    )
    (reports / "memory_solves.json").write_text(
        json.dumps(
            {
                "schema_version": "1.0",
                "generator": "python/audit/mem_solves.py",
                "env": collect_env(),
                "summary": {
                    "calls": 1000,
                    "warmup_calls": 1,
                    "sample_interval": 100,
                    "before_kb": before,
                    "peak_kb": peak,
                    "growth_kb": growth,
                    "steady_kb": steady,
                },
                "measurements": {
                    "before_kb": before,
                    "peak_kb": peak,
                    "growth_kb": growth,
                    "steady_kb": steady,
                    "samples_kb": samples,
                },
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
