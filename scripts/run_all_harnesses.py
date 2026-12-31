#!/usr/bin/env python3
"""Run the agent-friendly harnesses and emit one consolidated JSON verdict.

Suites, in order:

  i18n_l0_guard   scripts/harness_i18n_guard.py   L0 leaks, stale allowlist,
                                                  English sentences in catalogues
  mathrecog_eval  scripts/harness_mathrecog_eval.py
                                                  golden recognizer accuracy
  ux_smoke        flutter test test/ux_matrix_test.dart
                  test/narrow_layout_test.dart test/a11y_test.dart
                                                  the automated UX checklist
                                                  (goldens, RTL/LTR layout,
                                                  accessibility semantics)

Every suite runs sequentially so the output order and the files it writes are
deterministic.  A suite that exits 2 (environment/setup) or cannot start is
recorded as SKIP; the overall status is FAIL when any suite fails, PASS when
at least one suite passed and none failed, and SETUP_ERROR when every suite
was skipped.  Reports go to the git-ignored reports/ directory.

Exit codes: 0 pass, 1 suite failure, 2 setup error (nothing could run).
"""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import shutil
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEFAULT_SUMMARY = ROOT / "reports" / "harness_summary.json"


def _find_flutter() -> pathlib.Path | None:
    candidates: list[pathlib.Path] = []
    env = os.environ.get("FLUTTER_BIN")
    if env:
        candidate = pathlib.Path(env)
        candidates += [candidate, candidate / "flutter"]
    which = shutil.which("flutter")
    if which:
        candidates.append(pathlib.Path(which))
    candidates += [
        pathlib.Path.home() / "flutter" / "bin" / "flutter",
        pathlib.Path.home() / "toolchains" / "flutter-sdk" / "bin" / "flutter",
    ]
    for candidate in candidates:
        if candidate.is_file() and os.access(candidate, os.X_OK):
            return candidate
    return None


def _suites(include_ux: bool) -> list[dict]:
    suites: list[dict] = [
        {
            "name": "i18n_l0_guard",
            "cmd": [sys.executable, str(ROOT / "scripts" / "harness_i18n_guard.py")],
            "cwd": ROOT,
            "report": "reports/harness_i18n_report.json",
        },
        {
            "name": "mathrecog_eval",
            "cmd": [
                sys.executable,
                str(ROOT / "scripts" / "harness_mathrecog_eval.py"),
            ],
            "cwd": ROOT,
            "report": "reports/harness_mathrecog_report.json",
        },
    ]
    if include_ux:
        flutter = _find_flutter()
        package_config = ROOT / "app" / ".dart_tool" / "package_config.json"
        if flutter is None:
            suites.append(
                {
                    "name": "ux_smoke",
                    "skip_reason": "Flutter SDK not found (set FLUTTER_BIN)",
                }
            )
        elif not package_config.is_file():
            suites.append(
                {
                    "name": "ux_smoke",
                    "skip_reason": "app/.dart_tool/package_config.json missing; run flutter pub get in app/",
                }
            )
        else:
            env = os.environ.copy()
            onnx_lib = ROOT / "scanner" / "third_party" / "onnxruntime" / "lib"
            if onnx_lib.is_dir():
                current = env.get("LD_LIBRARY_PATH", "")
                env["LD_LIBRARY_PATH"] = (
                    str(onnx_lib) + (f":{current}" if current else "")
                )
            suites.append(
                {
                    "name": "ux_smoke",
                    "cmd": [
                        str(flutter),
                        "test",
                        "--no-pub",
                        "test/ux_matrix_test.dart",
                        "test/narrow_layout_test.dart",
                        "test/a11y_test.dart",
                    ],
                    "cwd": ROOT / "app",
                    "env": env,
                    "report": None,
                }
            )
    return suites


def _run_suite(suite: dict, timeout: float) -> dict:
    result = {
        "name": suite["name"],
        "status": "SKIP",
        "exit_code": None,
        "elapsed_sec": 0.0,
    }
    if "skip_reason" in suite:
        result["detail"] = suite["skip_reason"]
        return result

    result["cmd"] = suite["cmd"]
    start = time.time()
    try:
        proc = subprocess.run(
            suite["cmd"],
            cwd=str(suite["cwd"]),
            env=suite.get("env"),
            capture_output=True,
            text=True,
            timeout=timeout,
        )
        elapsed = round(time.time() - start, 2)
        result["elapsed_sec"] = elapsed
        result["exit_code"] = proc.returncode
        result["stdout_tail"] = proc.stdout[-500:]
        result["stderr_tail"] = proc.stderr[-500:]
        if proc.returncode == 0:
            result["status"] = "PASS"
        elif proc.returncode == 2:
            result["status"] = "SKIP"
            result["detail"] = "environment/setup error (exit code 2)"
        else:
            result["status"] = "FAIL"
    except subprocess.TimeoutExpired as error:
        result["elapsed_sec"] = round(time.time() - start, 2)
        result["status"] = "FAIL"
        result["detail"] = f"timed out after {timeout:.0f}s"
        stdout = error.stdout or ""
        stderr = error.stderr or ""
        if isinstance(stdout, bytes):
            stdout = stdout.decode("utf-8", "replace")
        if isinstance(stderr, bytes):
            stderr = stderr.decode("utf-8", "replace")
        result["stdout_tail"] = stdout[-500:]
        result["stderr_tail"] = stderr[-500:]
    except OSError as error:
        result["status"] = "SKIP"
        result["detail"] = f"could not start: {error}"
    if suite.get("report") is not None:
        result["report"] = suite["report"]
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--skip-ux",
        action="store_true",
        help="run only the fast Python harnesses",
    )
    parser.add_argument(
        "--only",
        action="append",
        default=[],
        help="run only the named suite (repeatable)",
    )
    parser.add_argument(
        "--json-out",
        default=str(DEFAULT_SUMMARY.relative_to(ROOT)),
        help="summary path relative to the repository root, or - for stdout",
    )
    parser.add_argument("--timeout", type=float, default=1800.0)
    parser.add_argument("--quiet", action="store_true")
    args = parser.parse_args()

    if not (ROOT / "python" / "tests" / "test_i18n_guard.py").is_file():
        print("[harness] SETUP ERROR: repository root not found", file=sys.stderr)
        return 2

    suites = _suites(include_ux=not args.skip_ux)
    if args.only:
        wanted = set(args.only)
        suites = [suite for suite in suites if suite["name"] in wanted]
        unknown = wanted - {suite["name"] for suite in suites}
        if unknown:
            print(
                f"[harness] SETUP ERROR: unknown suite(s): {', '.join(sorted(unknown))}",
                file=sys.stderr,
            )
            return 2

    results = []
    for suite in suites:
        result = _run_suite(suite, args.timeout)
        results.append(result)
        if not args.quiet:
            elapsed = f" ({result['elapsed_sec']}s)" if result["exit_code"] is not None else ""
            detail = f" - {result['detail']}" if result.get("detail") else ""
            print(f"[{result['name']}] {result['status']}{elapsed}{detail}")

    passed = sum(1 for result in results if result["status"] == "PASS")
    failed = sum(1 for result in results if result["status"] == "FAIL")
    skipped = sum(1 for result in results if result["status"] == "SKIP")
    if failed:
        overall = "FAIL"
    elif passed:
        overall = "PASS"
    else:
        overall = "SETUP_ERROR"

    summary = {
        "harness": "run_all_harnesses",
        "status": overall,
        "counts": {"pass": passed, "fail": failed, "skip": skipped},
        "suites": results,
    }
    payload = json.dumps(summary, indent=2, ensure_ascii=False) + "\n"
    if args.json_out == "-":
        sys.stdout.write(payload)
    else:
        out_path = pathlib.Path(args.json_out)
        if not out_path.is_absolute():
            out_path = ROOT / out_path
        try:
            out_path.parent.mkdir(parents=True, exist_ok=True)
            out_path.write_text(payload, encoding="utf-8")
        except OSError as error:
            print(f"[harness] SETUP ERROR: cannot write summary: {error}", file=sys.stderr)
            return 2
        if not args.quiet:
            print(f"[harness] Status={overall} | summary: {out_path.relative_to(ROOT)}")

    if overall == "PASS":
        return 0
    return 1 if overall == "FAIL" else 2


if __name__ == "__main__":
    sys.exit(main())
