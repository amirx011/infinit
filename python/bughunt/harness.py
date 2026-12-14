"""Shared pieces of the bug-hunt harness: the native engine and a case runner.

The harness calls the core through the same JSON C ABI the app uses, so a case
that passes here passes in the app. Every case has a time limit; a timeout is a
failure, not a skip.
"""

from __future__ import annotations

import ctypes
import json
import pathlib
import signal
import time
from dataclasses import dataclass, field

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEFAULT_LIB = ROOT / "core" / "build" / "lib" / "libodecore.so"


class Engine:
    def __init__(self, path: pathlib.Path | str = DEFAULT_LIB):
        path = pathlib.Path(path)
        if not path.exists():
            raise SystemExit(
                f"native library not found: {path}\nrun scripts/common/build_core.sh first"
            )
        self.lib = ctypes.CDLL(str(path))
        self.last_request: dict = {}
        self.lib.ode_solve.argtypes = [ctypes.c_char_p]
        self.lib.ode_solve.restype = ctypes.c_void_p
        self.lib.ode_free.argtypes = [ctypes.c_void_p]
        self.lib.ode_free.restype = None

    def call(self, request: dict) -> dict:
        self.last_request = request
        payload = json.dumps(request).encode("utf-8")
        ptr = self.lib.ode_solve(payload)
        if not ptr:
            return {"ok": False, "error": "no response"}
        try:
            return json.loads(ctypes.string_at(ptr).decode("utf-8"))
        finally:
            self.lib.ode_free(ptr)


@dataclass
class Case:
    name: str
    module: str
    request: dict
    expect: dict = field(default_factory=dict)
    family: str = ""


@dataclass
class Outcome:
    case: Case
    response: dict
    status: str  # pass | fail | timeout
    detail: str = ""
    seconds: float = 0.0


class _Timeout(Exception):
    pass


def _alarm(signum, frame):  # noqa: ARG001
    raise _Timeout()


def run(engine: Engine, case: Case, limit: float = 10.0) -> Outcome:
    started = time.time()
    old = signal.signal(signal.SIGALRM, _alarm)
    signal.setitimer(signal.ITIMER_REAL, limit)
    try:
        response = engine.call(case.request)
    except _Timeout:
        return Outcome(case, {}, "timeout", f"no answer within {limit:g}s",
                       time.time() - started)
    finally:
        signal.setitimer(signal.ITIMER_REAL, 0)
        signal.signal(signal.SIGALRM, old)
    seconds = time.time() - started

    expect = case.expect
    problems: list[str] = []
    if "ok" in expect and bool(response.get("ok")) != expect["ok"]:
        problems.append(f"ok={response.get('ok')} want {expect['ok']}")
    for key in ("type_id", "method"):
        want = expect.get(key)
        if want is None:
            continue
        allowed = want if isinstance(want, (list, tuple, set)) else (want,)
        if response.get(key) not in allowed:
            problems.append(
                f"{key}={response.get(key)!r} want {' or '.join(map(str, allowed))}"
            )
    if expect.get("solution_contains"):
        solution = (response.get("solution") or {}).get("plain", "")
        if expect["solution_contains"] not in solution:
            problems.append(f"solution lacks {expect['solution_contains']!r}")
    status = "fail" if problems else "pass"
    return Outcome(case, response, status, "; ".join(problems), seconds)


def summarize(outcomes: list[Outcome]) -> dict:
    total = len(outcomes)
    passed = sum(o.status == "pass" for o in outcomes)
    return {
        "total": total,
        "pass": passed,
        "fail": sum(o.status == "fail" for o in outcomes),
        "timeout": sum(o.status == "timeout" for o in outcomes),
        "rate": passed / total if total else 0.0,
        "mean_seconds": (
            sum(o.seconds for o in outcomes) / total if total else 0.0
        ),
    }
