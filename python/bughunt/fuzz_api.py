#!/usr/bin/env python3
"""Fuzz the JSON C ABI and the expression parser.

The engine is a shared library, so a crash takes the whole process down.  Each
case therefore runs in a forked child: the parent classifies the exit status
and can kill a case that runs past its deadline.

    python3 python/bughunt/fuzz_api.py --cases 400 --seconds 60
    python3 python/bughunt/fuzz_api.py --lib core/build-asan/lib/libodecore.so

Every case must either return a JSON document or be refused with an error code;
a signal, a timeout or an exception is a bug and is reported with its input.
"""
from __future__ import annotations

import argparse
import ctypes
import json
import os
import pathlib
import random
import signal
import sys
import time
import traceback

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from harness import Engine  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "reports" / "robustness_fuzz.json"

TOPICS = [
    "growth_decay", "cooling", "logistic", "mixing", "spring_mass",
    "damped_oscillation", "circuit", "falling_body", "euler", "heun", "rk4",
    "multistep", "error_convergence", "linear_system", "linear_solve",
    "linalg_rank", "linalg_det", "linalg_inverse", "linalg_lu", "linalg_span",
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
    "fourier_even_odd", "fourier_convergence", "damped_oscillation",
]

EXPR_TOKENS = [
    "x", "y", "t", "n", "s", "1", "2", "3", "0", "9", "12", "1/3", "2.5",
    "+", "-", "*", "/", "^", "(", ")", ",", " ", "sin", "cos", "tan", "exp",
    "ln", "log", "sqrt", "abs", "sinh", "cosh", "pi", "e", "u", "c", "C",
    "∞", "×", "÷", "−", "π", "√", "²", "³", "'", "\"", "\\", "[", "]", "{",
    "}", ";", "=", "<", ">", "!", "%", "&", "|", "~", "`", "\t", "\n",
]

# Inputs that stress the parser's shape rather than its token set.
STRUCTURAL = [
    "",
    " ",
    "(" * 2000 + "x" + ")" * 2000,
    "(" * 2000,
    "x" + "+" * 5000 + "1",
    "-" * 5000 + "x",
    "9^9^9^9",
    "9^(9^9)",
    "2^100000",
    "1/0",
    "0^0",
    "0^(-1)",
    "9" * 1000,
    "1." + "9" * 1000,
    "1e999999",
    "x" * 10000,
    "sin(" * 500 + "x" + ")" * 500,
    "sqrt(-1)",
    "ln(0)",
    "ln(-1)",
    "abs(x)^(1/2)",
    "x!!",
    "1/2/3/4/5/6/7/8/9/10",
    "diff(x^2,x,1000)",
    "integral(x^x,x)",
    "sum(1/n^2,n,1,100000)",
    "matrix(1,2;3,4)^1000",
    "exp(exp(exp(exp(x))))",
    "\u200b\u200cx\u200b",
    "x\u0000y",
    "\ufeffx",
    "𝕩",
    "⁨x⁩",
]


def _raw_call(engine: Engine, payload: bytes):
    ptr = engine.lib.ode_solve(payload)
    if not ptr:
        raise RuntimeError("ode_solve returned NULL")
    try:
        return json.loads(ctypes.string_at(ptr).decode("utf-8"))
    finally:
        engine.lib.ode_free(ptr)


def _run(engine: Engine, payload) -> str:
    """Return 'ok', 'refused' or raise for a Python-level failure."""
    if isinstance(payload, (dict, list)):
        payload = json.dumps(payload).encode("utf-8")
    if isinstance(payload, str):
        payload = payload.encode("utf-8")
    response = _raw_call(engine, payload)
    if not isinstance(response, dict):
        return "not-an-object"
    if response.get("ok"):
        return "ok"
    if not response.get("error_code"):
        return "refused-without-code"
    return "refused"


def _fork_case(engine: Engine, payload, timeout: float):
    """Run one case in a child; return (status, detail)."""
    pid = os.fork()
    if pid == 0:  # child
        try:
            signal.alarm(0)
            _run(engine, payload)
            os._exit(0)
        except BaseException:  # noqa: BLE001 - reported by the parent
            os._exit(3)
    deadline = time.monotonic() + timeout
    status = None
    while True:
        done, status = os.waitpid(pid, os.WNOHANG)
        if done:
            break
        if time.monotonic() > deadline:
            try:
                os.kill(pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            os.waitpid(pid, 0)
            return "timeout", f"{timeout:g}s"
        time.sleep(0.002)
    if os.WIFSIGNALED(status):
        return "crash", f"signal {os.WTERMSIG(status)}"
    code = os.WEXITSTATUS(status)
    if code == 0:
        return "pass", ""
    if code == 3:
        return "exception", "python exception in the call"
    return "exit", f"exit status {code}"


def json_cases(rng: random.Random, count: int):
    base = [
        b"", b" ", b"\n", b"{}", b"[]", b"null", b"0", b'"x"', b"true",
        b"{" * 20000, b"[" * 20000, b"{" * 20000 + b"}" * 20000,
        b'{"mode":', b'{"mode":"solve","input":""}',
        b'{"mode":null}', b'{"mode":123}', b'{"mode":"nope"}',
        b'{"mode":"solve"}',
        b'{"mode":"solve","input":"x","lang":"xx"}',
        b'{"mode":"solve","input":"x","lang":null}',
        b'{"mode":"solve","input":"\\u00ff\\u0000"}',
        b'{"mode":"solve","input":"\xff\xfe"}',
        b'{"mode":"topic","topic":""}',
        b'{"mode":"topic","topic":"linalg_det","matrix":"1,2;3"}',
        b'{"mode":"topic","topic":"linalg_det","matrix":"[[[["}',
        b'{"mode":"solve","input":"x","extra":' + b"9" * 5000 + b"}",
        b'{"mode":"solve","input":"x","input":"y"}',
        b'{"mode":"solve","input":"x","n":1e400}',
        b'{"mode":"solve","input":"x","n":-1e400}',
        b'{"mode":"solve","input":"x","n":1e-400}',
        b'{"mode":"solve","input":"x","n":true}',
        b'{"mode":"solve","input":"x","n":[1,2]}',
        b'{"mode":"solve","input":"x","n":{"a":1}}',
        b'{"mode":"solve","input":"x","n":"1e999"}',
        b'{"mode":"solve","input":"' + b"x+" * 200000 + b'x"}',
        b'{"mode":"solve","input":"' + b"(" * 20000 + b"x" + b")" * 20000 + b'"}',
        b'{"mode":"topic","topic":"linalg_det","matrix":"' + b"1," * 10000 + b'1"}',
        b'{"mode":"latex","input":"' + b"\\\\frac{" * 5000 + b"x" + b"}{y}" * 5000 + b'"}',
        b'{"mode":"latex","input":"\\\\"}',
        b'{"mode":"latex","input":"$\\\\sqrt{"}',
    ]
    cases = list(base)
    modes = ["solve", "topic", "latex", "derivative", "integral", "limit",
             "series", "ode_classify", ""]
    keys = ["input", "expr", "f", "matrix", "rhs", "topic", "mode", "lang",
            "x", "n", "terms", "order", "var"]
    while len(cases) < count:
        mode = rng.choice(modes)
        request = {"mode": mode}
        for _ in range(rng.randint(0, 4)):
            request[rng.choice(keys)] = rng.choice([
                "", "x", "1/0", "[[1,2],[3,4]]", "0 1; -2 -3",
                "9^9^9^9", "x^2", "\u221e", -1, 0, 1, 1e308, -1e308,
                None, True, [], {}, [1, 2], {"a": 1}, "NaN", "inf",
            ])
        text = json.dumps(request, ensure_ascii=False).encode("utf-8")
        if rng.random() < 0.2:  # corrupt one byte
            position = rng.randrange(len(text)) if text else 0
            if text:
                text = (text[:position] +
                        bytes([rng.randrange(256)]) + text[position + 1:])
        cases.append(text)
    return cases


def expr_cases(rng: random.Random, count: int):
    seeds = [
        "x^2 - 5*x + 6", "sin(x)*cos(x)", "exp(-x^2)", "ln(x)/x",
        "1/(x^2 + 1)", "sqrt(1 - x^2)", "x^3 - 3*x + 1", "tan(x)",
        "1/(x - 1)^2", "e^(-2*x)*sin(3*x)", "y'' + y = 0", "x^2*y' = y",
        "sum(1/n^2, n, 1, 10)", "integral(1/x, x)", "limit(sin(x)/x, x, 0)",
    ]
    cases = [{"mode": "solve", "input": text} for text in STRUCTURAL]
    cases += [{"mode": "solve", "input": text} for text in seeds]
    cases += [{"mode": "derivative", "input": text, "order": 2} for text in seeds]
    cases += [{"mode": "integral", "input": text} for text in seeds]
    while len(cases) < count:
        if rng.random() < 0.35:
            text = rng.choice(seeds)
            cut = rng.randrange(1, len(text) + 1)
            text = text[:cut] + rng.choice(EXPR_TOKENS) + text[cut:]
            if rng.random() < 0.4:
                position = rng.randrange(len(text))
                text = text[:position] + text[position:]
        else:
            text = "".join(rng.choice(EXPR_TOKENS)
                           for _ in range(rng.randint(1, 40)))
        mode = rng.choice(["solve", "derivative", "integral", "limit",
                           "series", "taylor", "simplify"])
        request = {"mode": mode, "input": text}
        if mode == "limit":
            request.update({"var": "x", "point": rng.choice(["0", "1", "inf"])})
        if mode == "taylor":
            request.update({"var": "x", "point": 0, "order": rng.randint(0, 8)})
        cases.append(request)
    return cases


def topic_cases(rng: random.Random, count: int):
    numbers = [0, -1, 1, 2, -2, 0.5, 1e-8, 1e8, 1e308, -1e308, 1e-308,
               1e15, 2**31 - 1, -(2**31), 2**63 - 1, 12345.678]
    texts = ["", "x", "x^2", "1/x", "sin(x)", "0", "1, 2; 3, 4",
             "[[1,2],[3,4]]", "1 2; 3 4", "1/x^2", "e^x", "9^9^9",
             "x" * 200, "1,2,3", "bessel", "legendre", "lorenz", "heat",
             "nope", " ", "-1", "1/0", "pi", "inf", "nan"]
    cases = []
    for topic in TOPICS:
        for _ in range(max(1, count // len(TOPICS))):
            request = {"mode": "topic", "topic": topic, "lang": "en"}
            for _ in range(rng.randint(0, 4)):
                key = rng.choice(["matrix", "rhs", "vectors", "basis",
                                  "vector", "f", "g", "p", "q", "input",
                                  "coeffs", "family", "system", "method",
                                  "bc", "exact", "technique", "target"])
                request[key] = rng.choice(texts)
            for _ in range(rng.randint(0, 3)):
                key = rng.choice(["n", "N", "a", "b", "x0", "y0", "z0",
                                  "tmax", "h", "L", "K", "nu", "terms",
                                  "order", "alpha", "beta", "power", "m",
                                  "c", "k", "f0", "w", "v0", "x1", "y1"])
                request[key] = rng.choice(numbers)
            cases.append(request)
    return cases[:count]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--lib", default="")
    parser.add_argument("--cases", type=int, default=400,
                        help="cases per family (json, expression, topic)")
    parser.add_argument("--seconds", type=float, default=120.0,
                        help="time box for the whole run")
    parser.add_argument("--timeout", type=float, default=5.0,
                        help="deadline for a single case")
    parser.add_argument("--seed", type=int, default=20261129)
    parser.add_argument("--json", default=str(REPORT))
    args = parser.parse_args()

    engine = Engine(args.lib) if args.lib else Engine()

    rng = random.Random(args.seed)
    families = {
        "json": json_cases(rng, args.cases),
        "expression": expr_cases(rng, args.cases),
        "topic": topic_cases(rng, args.cases),
    }

    started = time.monotonic()
    summary = {"seed": args.seed, "timeout": args.timeout,
               "seconds_budget": args.seconds, "families": {},
               "problems": []}
    for name, cases in families.items():
        counts = {}
        failures = []
        for index, payload in enumerate(cases):
            if time.monotonic() - started > args.seconds:
                counts["skipped"] = len(cases) - index
                break
            status, detail = _fork_case(engine, payload, args.timeout)
            counts[status] = counts.get(status, 0) + 1
            if status not in ("pass", "ok", "refused"):
                if isinstance(payload, bytes):
                    label = payload.decode("utf-8", "backslashreplace")
                else:
                    label = json.dumps(payload, ensure_ascii=False)
                failures.append({"status": status, "detail": detail,
                                 "input": label[:2000]})
        summary["families"][name] = {"cases": len(cases), "outcomes": counts,
                                     "failures": failures}
        summary["problems"].extend(failures)
        print(f"{name:<12} {len(cases):>6} cases  " +
              "  ".join(f"{k}={v}" for k, v in sorted(counts.items())),
              flush=True)
        for failure in failures[:5]:
            print(f"    ! {failure['status']}: {failure['detail']} | "
                  f"{failure['input'][:160]!r}", flush=True)

    summary["wall_seconds"] = round(time.monotonic() - started, 1)
    summary["problems_count"] = len(summary["problems"])
    out = pathlib.Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(summary, indent=1) + "\n")
    print(f"wrote {args.json}")
    return 1 if summary["problems"] else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
    except Exception:  # noqa: BLE001
        traceback.print_exc()
        sys.exit(2)
