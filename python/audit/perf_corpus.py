"""Time every solve in the fixed corpora and write the slowest twenty.

The timings are wall-clock around
one `ode_solve` call through the same ctypes bridge the app's tests use.  The
first call is a warm-up and is not counted; each case is then run three times
and the median is reported, so a scheduler hiccup cannot decide the table.

Run:  python3 python/audit/perf_corpus.py
"""

from __future__ import annotations

import json
import pathlib
import statistics
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python" / "bughunt"))
sys.path.insert(0, str(ROOT / "python" / "audit"))

from harness import Engine  # noqa: E402
from report_env import collect_env  # noqa: E402


def requests() -> list[tuple[str, dict]]:
    cases: list[tuple[str, dict]] = []
    corpus = json.loads((ROOT / "testdata" / "corpus.json").read_text(encoding="utf-8"))
    for entry in corpus:
        cases.append(
            (entry["input"], {"mode": "ode", "input": entry["input"], "lang": "en"})
        )
    brief = json.loads(
        (ROOT / "testdata" / "brief_cases.json").read_text(encoding="utf-8")
    )
    for entry in brief:
        request = dict(entry["request"])
        request.setdefault("lang", "en")
        cases.append((entry["id"], request))
    return cases


def main() -> int:
    engine = Engine()
    cases = requests()
    engine.call({"mode": "ode", "input": "y' = y", "lang": "en"})  # warm-up

    rows: list[tuple[float, str, str, bool]] = []
    failures = 0
    for label, request in cases:
        samples: list[float] = []
        response = {}
        for _ in range(3):
            start = time.perf_counter()
            response = engine.call(dict(request))
            samples.append((time.perf_counter() - start) * 1000.0)
        ok = bool(response.get("ok"))
        if not ok:
            failures += 1
        rows.append((statistics.median(samples), label, request["mode"], ok))

    rows.sort(reverse=True)
    slowest = rows[:20]
    total = sum(row[0] for row in rows)

    env = collect_env()
    lines = [
        "# Solve timings on the fixed corpora",
        "",
        f"- Cases: {len(rows)} ({failures} returned an explicit failure)",
        f"- Median of three runs per case, after one warm-up call",
        f"- Total for one run of every case: {total:.0f} ms",
        f"- Slowest case: {rows[0][0]:.1f} ms",
        "",
        "| # | ms | mode | input / case |",
        "|---|---|---|---|",
    ]
    for index, (ms, label, mode, _ok) in enumerate(slowest, 1):
        safe = label.replace("|", "\\|")
        lines.append(f"| {index} | {ms:.1f} | {mode} | `{safe}` |")
    lines.append("")
    lines.append(
        f"Host: {env.get('os') or 'unknown'} ({env.get('machine') or 'unknown'}), "
        f"{env.get('build_type')} `libodecore`; the Python ctypes bridge adds call "
        "overhead to every row."
    )
    lines.append("")
    lines.append(
        "The app never solves on the UI thread: `native_engine.dart` wraps every "
        "call in `Isolate.run`, so the slowest corpus case above "
        f"({rows[0][0]:.1f} ms) cannot stall a frame. The debug-build widget "
        "solve and scroll timings are measured separately in `reports/ux_perf.md` "
        "by `app/tool/ux_perf_test.dart`."
    )

    reports = ROOT / "reports"
    reports.mkdir(parents=True, exist_ok=True)
    (reports / "perf_solves.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    (reports / "perf_solves.json").write_text(
        json.dumps(
            {
                "schema_version": "1.0",
                "generator": "python/audit/perf_corpus.py",
                "env": env,
                "summary": {
                    "cases": len(rows),
                    "failures": failures,
                    "runs_per_case": 3,
                    "warmup_calls": 1,
                    "total_ms": round(total, 3),
                    "slowest_ms": round(rows[0][0], 3),
                },
                "slowest": [
                    {"ms": round(ms, 3), "case": label, "mode": mode}
                    for ms, label, mode, _ok in slowest
                ],
                "cases": [
                    {
                        "ms": round(ms, 3),
                        "case": label,
                        "mode": mode,
                        "ok": ok,
                    }
                    for ms, label, mode, ok in rows
                ],
            },
            ensure_ascii=False,
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    print("\n".join(lines[:12]))
    print(f"wrote reports/perf_solves.md ({len(rows)} cases, {failures} failures)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
