#!/usr/bin/env python3
"""Cross-cutting checks: determinism, language parity and bounded time.

    python3 python/bughunt/robustness.py determinism
    python3 python/bughunt/robustness.py parity
    python3 python/bughunt/robustness.py timeouts

`determinism` runs every request twice and compares the JSON apart from
`time_ms`.  `parity` runs it in English and Persian and compares the parts that
are not text (the numbers, the math strings, the check outcomes).  `timeouts`
sends adversarial input and requires an answer within the deadline.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from harness import Engine  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "reports" / "robustness.json"

TOPICS = [
    "growth_decay", "cooling", "logistic", "mixing", "spring_mass",
    "circuit", "falling_body", "euler", "heun", "rk4", "multistep",
    "error_convergence", "linear_system", "linear_solve", "linalg_rank",
    "linalg_det", "linalg_inverse", "linalg_lu", "linalg_span",
    "linalg_independence", "linalg_basis", "linalg_coordinates",
    "linalg_change_basis", "linalg_subspace", "linalg_projection",
    "linalg_gram_schmidt", "linalg_qr", "linalg_least_squares",
    "linalg_diagonalize", "linalg_power", "linalg_orthogonal_complement",
    "linalg_graph", "linalg_fft", "linalg_similarity", "linalg_matrix_exp",
    "linalg_positive_definite", "linalg_svd", "linalg_norm",
    "linalg_power_iteration", "linalg_qr_algorithm", "linalg_iterative",
    "linalg_lp", "linalg_game", "linalg_symmetric", "phase_portrait",
    "system_fundamental", "critical_points", "liapunov", "ode_classify",
    "ode_solve", "bvp_occurrence", "impulse", "discontinuous_forcing",
    "laplace", "inverse_laplace", "fourier_series", "fourier_transform",
    "heat", "wave", "laplace_pde", "pde_classify", "pde_first_order",
    "pde_characteristics", "sturm_liouville", "series_power",
    "series_singular_points", "series_frobenius", "special_legendre",
    "special_bessel", "euler_equations", "taylor", "integral", "derivative",
    "limit", "series", "behaviour", "envelope", "orthogonal", "wronskian",
    "optimize", "mvt", "continuity", "tangent", "integral_apps",
    "integral_nonelementary", "partial", "lhopital", "bvp_two_point",
    "local_linearization", "competing_species", "bessel_series",
    "orthogonal_series", "heat_other_bc", "system_rk4", "ode_stiff",
    "matrix_eigen", "ode_linear", "pde_separation", "system_theory",
    "system_complex_eigen", "system_repeated", "system_nonhomogeneous",
    "transcendental", "integration_techniques", "limit_cycle",
    "chaos_attractor", "sturm_liouville_singular", "heat_derivation",
    "wave_derivation", "bvp_nonhomogeneous", "convolution", "dft",
    "fourier_even_odd", "fourier_convergence",
]

SOLVE_INPUTS = [
    "x^2 - 5*x + 6 = 0", "y' = y/x", "y'' + y = 0", "y' = x^2 + y^2",
    "sin(x)*cos(x)", "1/(x^2 + 1)", "y' = y*(1 - y)", "x^2*y'' + x*y' + y = 0",
    "y' = 2*x*y", "y'' - 3*y' + 2*y = exp(x)",
]

# Requests that stress a bound rather than a value: long series, high orders,
# big matrices, pathological nesting.  Each must answer inside the deadline.
ADVERSARIAL = [
    {"mode": "solve", "input": "y' = y", "order": 1},
    {"mode": "solve", "input": "x^2 - 5*x + 6", "n": 1e9},
    {"mode": "solve", "input": "x+" * 20000 + "1"},
    {"mode": "solve", "input": "(" * 150 + "x" + ")" * 150},
    {"mode": "solve", "input": "sin(" * 150 + "x" + ")" * 150},
    {"mode": "solve", "input": "x^1000 + x^999"},
    {"mode": "derivative", "input": "x^200", "order": 200},
    {"mode": "derivative", "input": "sin(x)^50", "order": 6},
    {"mode": "integral", "input": "x^x"},
    {"mode": "integral", "input": "exp(-x^2)"},
    {"mode": "integral", "input": "1/(x^8 + 1)"},
    {"mode": "series", "input": "1/(n^2 + 1)", "n": 1, "terms": 100},
    {"mode": "taylor", "input": "exp(sin(x))", "order": 20},
    {"mode": "latex", "input": "\\frac{" * 120 + "x" + "}{y}" * 120},
    {"mode": "topic", "topic": "fourier_series", "f": "x^3", "n": 60},
    {"mode": "topic", "topic": "heat", "f": "x*(1-x)", "N": 80},
    {"mode": "topic", "topic": "wave", "f": "x*(1-x)", "N": 80},
    {"mode": "topic", "topic": "sturm_liouville", "N": 300},
    {"mode": "topic", "topic": "linalg_matrix_exp",
     "matrix": "1, 2, 3, 4, 5, 6; 0, 1, 2, 3, 4, 5; 0, 0, 1, 2, 3, 4; "
               "0, 0, 0, 1, 2, 3; 0, 0, 0, 0, 1, 2; 0, 0, 0, 0, 0, 1",
     "power": 1000},
    {"mode": "topic", "topic": "linalg_det",
     "matrix": "9, 8, 7, 6, 5, 4; 8, 9, 8, 7, 6, 5; 7, 8, 9, 8, 7, 6; "
               "6, 7, 8, 9, 8, 7; 5, 6, 7, 8, 9, 8; 4, 5, 6, 7, 8, 9"},
    {"mode": "topic", "topic": "series_frobenius", "terms": 14,
     "p": "-1/(2*x)", "q": "(1+x)/(2*x^2)"},
    {"mode": "topic", "topic": "chaos_attractor", "tmax": 200, "h": 0.001},
    {"mode": "topic", "topic": "limit_cycle", "tmax": 500, "h": 0.001},
    {"mode": "topic", "topic": "bvp_nonhomogeneous", "N": 400},
    {"mode": "topic", "topic": "orthogonal_series", "N": 100},
]

TEXT_KEYS = {
    "note", "numeric_note", "error_detail", "error", "type_en", "type_fa",
    "functions", "functions_latex", "interpreted_as", "interpreted_as_latex",
    "point_label", "assumptions", "warnings", "steps", "sketch", "laws",
    "numeric_rhs", "numeric_rhs_latex", "application", "discontinuity",
    "family", "method", "type_id", "error_code", "mode", "engine", "variable",
    "series_verdict", "series_test", "discontinuity", "side", "point",
    "point_latex", "trajectory_mode",
}


def requests() -> list[dict]:
    out = [{"mode": "topic", "topic": topic, "lang": "en"} for topic in TOPICS]
    out += [{"mode": "solve", "input": text, "lang": "en"} for text in SOLVE_INPUTS]
    out += [{"mode": "latex", "input": r"\frac{x^2 + 1}{\sqrt{y}}", "lang": "en"}]
    out += [{"mode": "topic", "topic": "linalg_det",
             "matrix": "2, 1; 1, -1", "lang": "en"}]
    out += [{"mode": "topic", "topic": "spring_mass", "m": 2, "c": 0.5, "k": 3,
             "y0": 1, "v0": 0, "lang": "en"}]
    return out


def strip_time(value):
    if isinstance(value, dict):
        return {k: strip_time(v) for k, v in value.items() if k != "time_ms"}
    if isinstance(value, list):
        return [strip_time(v) for v in value]
    return value


def diff(a, b, path="") -> list[tuple[str, object, object]]:
    if type(a) is not type(b):
        return [(path, a, b)]
    if isinstance(a, dict):
        out = []
        for key in sorted(set(a) | set(b)):
            if key == "time_ms":
                continue
            out += diff(a.get(key), b.get(key), f"{path}.{key}" if path else key)
        return out
    if isinstance(a, list):
        if len(a) != len(b):
            return [(path, f"len {len(a)}", f"len {len(b)}")]
        out = []
        for index, (x, y) in enumerate(zip(a, b)):
            out += diff(x, y, f"{path}[{index}]")
        return out
    if a != b:
        return [(path, a, b)]
    return []


def is_text(path: str) -> bool:
    parts = path.replace("[", ".").replace("]", "").split(".")
    return any(part in TEXT_KEYS for part in parts)


def determinism(engine: Engine, args) -> dict:
    mismatches = []
    for request in requests():
        first = strip_time(engine.call(request))
        second = strip_time(engine.call(request))
        if first != second:
            mismatches.append({"request": request,
                               "differences": diff(first, second)[:10]})
    return {"cases": len(requests()), "mismatches": mismatches}


def parity(engine: Engine, args) -> dict:
    math_differences = []
    text_differences = 0
    cases = 0
    for request in requests():
        english = engine.call({**request, "lang": "en"})
        persian = engine.call({**request, "lang": "fa"})
        cases += 1
        for path, left, right in diff(strip_time(english), strip_time(persian)):
            if is_text(path):
                text_differences += 1
            else:
                math_differences.append({"request": request, "path": path,
                                         "en": left, "fa": right})
    return {"cases": cases, "text_differences": text_differences,
            "math_differences": math_differences}


def _child(payload: bytes, lib: str) -> subprocess.CompletedProcess:
    code = (
        "import ctypes, json, sys\n"
        f"lib = ctypes.CDLL({lib!r})\n"
        "lib.ode_solve.argtypes=[ctypes.c_char_p]\n"
        "lib.ode_solve.restype=ctypes.c_void_p\n"
        "lib.ode_free.argtypes=[ctypes.c_void_p]\n"
        "payload = sys.stdin.buffer.read()\n"
        "ptr = lib.ode_solve(payload)\n"
        "if ptr:\n"
        "    json.loads(ctypes.string_at(ptr)); lib.ode_free(ptr)\n"
        "    print('ok')\n"
    )
    return subprocess.run([sys.executable, "-c", code], input=payload,
                          capture_output=True, timeout=600)


def timeouts(engine: Engine, args) -> dict:
    lib = args.lib or str(ROOT / "core" / "build" / "lib" / "libodecore.so")
    slow = []
    notes = []
    for request in ADVERSARIAL:
        payload = json.dumps(request).encode("utf-8")
        started = time.monotonic()
        try:
            proc = _child(payload, lib)
        except subprocess.TimeoutExpired:
            slow.append({"request": request, "seconds": args.deadline,
                         "status": "timeout"})
            continue
        elapsed = time.monotonic() - started
        if proc.returncode != 0:
            slow.append({"request": request, "seconds": round(elapsed, 2),
                         "status": f"exit {proc.returncode}",
                         "stderr": proc.stderr.decode("utf-8", "replace")[:400]})
        elif elapsed > args.slow:
            # Bounded but expensive (a 200 000-step integration, say).  This is
            # information, not a failure: the deadline check below is the gate.
            notes.append({"request": request, "seconds": round(elapsed, 2)})
        if elapsed > args.deadline:
            slow.append({"request": request, "seconds": round(elapsed, 2),
                         "status": "over deadline"})
    return {"cases": len(ADVERSARIAL), "slow_threshold": args.slow,
            "deadline": args.deadline, "problems": slow, "slow": notes}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("check", choices=["determinism", "parity", "timeouts",
                                          "all"])
    parser.add_argument("--lib", default="")
    parser.add_argument("--slow", type=float, default=3.0,
                        help="report a case slower than this")
    parser.add_argument("--deadline", type=float, default=20.0)
    parser.add_argument("--json", default=str(REPORT))
    args = parser.parse_args()

    engine = Engine(args.lib) if args.lib else Engine()
    report = {"slow_threshold": args.slow, "deadline": args.deadline}
    checks = ["determinism", "parity", "timeouts"] if args.check == "all" \
        else [args.check]
    for check in checks:
        started = time.monotonic()
        result = globals()[check](engine, args)
        result["wall_seconds"] = round(time.monotonic() - started, 1)
        report[check] = result
        if check == "determinism":
            print(f"determinism  {result['cases']} cases  "
                  f"{len(result['mismatches'])} mismatches")
            for item in result["mismatches"][:5]:
                print(f"    ! {item['request']} {item['differences'][:2]}")
        elif check == "parity":
            print(f"parity       {result['cases']} cases  "
                  f"{len(result['math_differences'])} math differences, "
                  f"{result['text_differences']} text differences")
            for item in result["math_differences"][:8]:
                print(f"    ! {item['path']}: en={item['en']!r} "
                      f"fa={item['fa']!r} | {item['request']}")
        else:
            print(f"timeouts     {result['cases']} cases  "
                  f"{len(result['problems'])} problems, "
                  f"{len(result['slow'])} slow (informational)")
            for item in result["problems"]:
                print(f"    ! {item['status']} {item['seconds']}s | "
                      f"{json.dumps(item['request'])[:120]}")
            for item in result["slow"]:
                print(f"    ~ slow {item['seconds']}s | "
                      f"{json.dumps(item['request'])[:120]}")

    out = pathlib.Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=1) + "\n")
    print(f"wrote {args.json}")
    problems = (len(report.get("determinism", {}).get("mismatches", [])) +
                len(report.get("parity", {}).get("math_differences", [])) +
                len(report.get("timeouts", {}).get("problems", [])))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
