#!/usr/bin/env python3
"""Run the committed scanner corpus against the on-device core.

Two halves, two questions:

  typed.jsonl      50 project-syntax inputs.  Does the exact solver return the
                   recorded answer, root set or explicit refusal?
  rendered/        50 LaTeX pages, each as a clean render and a photo-like
                   variant.  Does the INT8 recognizer recover the formula, and
                   when it does, does the solver reach a correct value?

The recognizer is the same ONNX reader the app ships; this script only wires
the C ABI.  It needs the ONNX Runtime shared library on LD_LIBRARY_PATH and a
core built with INFINIT_WITH_ONNX:

    LD_LIBRARY_PATH=scanner/third_party/onnxruntime/lib \\
        python3 scanner/tools/run_corpus.py [--report FILE]

The report is Markdown so a measured run can be committed and diffed.
"""

from __future__ import annotations

import argparse
import ctypes
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORPUS = ROOT / "scanner" / "corpus"
RENDERED = CORPUS / "rendered"
MODEL = ROOT / "scanner" / "data" / "model_v2"
DEFAULT_REPORT = ROOT / "reports" / "scanner_corpus.md"


class Core:
    def __init__(self, library: pathlib.Path) -> None:
        self.lib = ctypes.CDLL(str(library))
        self.lib.ode_solve.restype = ctypes.c_void_p
        self.lib.ode_solve.argtypes = [ctypes.c_char_p]
        self.lib.ode_free.argtypes = [ctypes.c_void_p]
        self.lib.scanner_model_load.argtypes = [ctypes.c_char_p, ctypes.c_int]
        self.lib.scanner_model_load.restype = ctypes.c_int
        self.lib.scanner_read_neural.restype = ctypes.c_void_p
        self.lib.scanner_read_neural.argtypes = [
            ctypes.c_char_p,
            ctypes.c_size_t,
            ctypes.c_int,
        ]
        self.lib.scanner_free.argtypes = [ctypes.c_void_p]
        if self.lib.scanner_model_load(str(MODEL).encode(), 4) != 1:
            raise SystemExit("could not load the ONNX recognizer")

    def solve(self, text: str) -> dict:
        request = json.dumps(
            {"mode": "general", "input": text, "x": "x", "lang": "en"}
        ).encode()
        pointer = self.lib.ode_solve(request)
        try:
            return json.loads(ctypes.cast(pointer, ctypes.c_char_p).value.decode())
        finally:
            self.lib.ode_free(pointer)

    def read(self, image: bytes, top_n: int = 3) -> dict:
        pointer = self.lib.scanner_read_neural(image, len(image), top_n)
        try:
            return json.loads(ctypes.cast(pointer, ctypes.c_char_p).value.decode())
        finally:
            self.lib.scanner_free(pointer)


def _result_signature(result: dict) -> str:
    """A comparable description of what the solver returned."""
    if not result.get("ok"):
        return f"error:{result.get('error_code') or 'unknown'}"
    roots = sorted(root.get("plain", "") for root in result.get("roots") or [])
    if roots:
        return "roots:" + ",".join(roots)
    solution = (result.get("solution") or {}).get("plain")
    return "solution:" + (solution or "")


def run_typed(core: Core) -> tuple[list[dict], int]:
    rows: list[dict] = []
    passed = 0
    for line in (CORPUS / "typed.jsonl").read_text(encoding="utf-8").splitlines():
        case = json.loads(line)
        result = core.solve(case["input"])
        expect = case["expect"]
        problems: list[str] = []
        if "solution" in expect:
            solution = (result.get("solution") or {}).get("plain")
            if solution != expect["solution"]:
                problems.append(f"solution {solution!r} != {expect['solution']!r}")
        if "roots" in expect:
            roots = sorted(root.get("plain") for root in result.get("roots") or [])
            if roots != sorted(expect["roots"]):
                problems.append(f"roots {roots} != {sorted(expect['roots'])}")
        if expect.get("ok") is False:
            if result.get("ok") or result.get("error_code") != expect.get("error"):
                problems.append(
                    f"expected {expect.get('error')}, got "
                    f"{result.get('error_code') or 'a value'}"
                )
        if not problems:
            passed += 1
        rows.append(
            {
                "id": case["id"],
                "input": case["input"],
                "ok": not problems,
                "detail": "; ".join(problems)
                or _result_signature(result),
            }
        )
    return rows, passed


def run_rendered(core: Core) -> tuple[list[dict], dict]:
    rows: list[dict] = []
    totals = {
        "clean_read": 0,
        "photo_read": 0,
        "clean_exact": 0,
        "photo_exact": 0,
        "clean_solve": 0,
        "photo_solve": 0,
    }
    cases = [
        json.loads(line)
        for line in (RENDERED / "manifest.jsonl").read_text(encoding="utf-8").splitlines()
    ]
    for case in cases:
        reference = core.solve(case["expect_text"])
        reference_signature = _result_signature(reference)
        row = {
            "id": case["id"],
            "latex": case["latex"],
            "expect_text": case["expect_text"],
        }
        for variant in ("clean", "photo"):
            suffix = "" if variant == "clean" else "_photo"
            image = (RENDERED / f"{case['id']}{suffix}.png").read_bytes()
            # If the recognizer cannot be decoded at all, record the error and
            # keep going: a hard crash in one page must not hide the others.
            try:
                reading = core.read(image)
            except Exception as error:  # noqa: BLE001 - report, never abort
                reading = {"error": str(error)}
            text = (reading.get("expression") or "").strip()
            exact = text == case["expect_text"]
            computed = None
            if text:
                try:
                    computed = _result_signature(core.solve(text))
                except Exception as error:  # noqa: BLE001
                    computed = f"crash:{error}"
            if variant == "clean":
                totals["clean_read"] += 1 if text else 0
                totals["clean_exact"] += 1 if exact else 0
                totals["clean_solve"] += 1 if computed == reference_signature else 0
            else:
                totals["photo_read"] += 1 if text else 0
                totals["photo_exact"] += 1 if exact else 0
                totals["photo_solve"] += 1 if computed == reference_signature else 0
            row[variant] = {
                "read": text,
                "exact": exact,
                "computed": computed,
                "expected": reference_signature,
                "error": reading.get("error"),
            }
        rows.append(row)
    return rows, totals


def write_report(
    path: pathlib.Path,
    typed: list[dict],
    typed_passed: int,
    rendered: list[dict],
    totals: dict,
) -> None:
    total = len(typed)
    rendered_total = len(rendered)
    lines = [
        "# Scanner corpus, measured",
        "",
        "Generated by `scripts/common/run_corpus.sh` from `scanner/corpus/`. The typed",
        "half is the exact solver; the rendered half is the on-device INT8",
        "recognizer followed by the same solver. Numbers are what this machine",
        "measured, not a target.",
        "",
        "## Typed solver cases",
        "",
        f"{typed_passed} / {total} exact.",
        "",
        "## Rendered pages",
        "",
        f"{rendered_total} formulas, each as a clean render and a photo-like variant.",
        "",
        "| pass | clean | photo |",
        "| --- | --- | --- |",
        f"| text recognized | {totals['clean_read']} / {rendered_total} | "
        f"{totals['photo_read']} / {rendered_total} |",
        f"| text matches the source exactly | {totals['clean_exact']} / {rendered_total} | "
        f"{totals['photo_exact']} / {rendered_total} |",
        f"| solved value matches the source | {totals['clean_solve']} / {rendered_total} | "
        f"{totals['photo_solve']} / {rendered_total} |",
        "",
        "## Misses",
        "",
    ]
    misses = [
        row
        for row in rendered
        if not (row["clean"]["exact"] and row["photo"]["exact"])
        or row["clean"]["computed"] != row["clean"]["expected"]
        or row["photo"]["computed"] != row["photo"]["expected"]
    ]
    if not misses:
        lines.append("None on this corpus.")
    else:
        lines += [
            "| id | source | variant | read | solved | expected |",
            "| --- | --- | --- | --- | --- | --- |",
        ]
        for row in misses:
            for variant in ("clean", "photo"):
                entry = row[variant]
                if (
                    entry["exact"]
                    and entry["computed"] == entry["expected"]
                ):
                    continue
                read = (entry["read"] or entry["error"] or "—").replace("|", "\\|")
                lines.append(
                    f"| {row['id']} | `{row['expect_text']}` | {variant} | "
                    f"`{read}` | {entry['computed']} | {entry['expected']} |"
                )
    lines.append("")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--library",
        type=pathlib.Path,
        default=ROOT / "core" / "build" / "lib" / "libodecore.so",
    )
    parser.add_argument("--report", type=pathlib.Path, default=DEFAULT_REPORT)
    parser.add_argument(
        "--json-out",
        type=pathlib.Path,
        default=None,
        help="also write the per-case readings as JSON for harnesses and agents",
    )
    args = parser.parse_args()

    core = Core(args.library)
    typed, typed_passed = run_typed(core)
    rendered, totals = run_rendered(core)
    write_report(args.report, typed, typed_passed, rendered, totals)
    if args.json_out is not None:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(
            json.dumps(
                {"typed": typed, "rendered": rendered, "totals": totals},
                indent=2,
                ensure_ascii=False,
            )
            + "\n",
            encoding="utf-8",
        )

    total = len(typed)
    print(f"typed: {typed_passed} / {total}")
    print(
        "clean: "
        f"{totals['clean_exact']} exact, {totals['clean_solve']} solved "
        f"of {len(rendered)}"
    )
    print(
        "photo: "
        f"{totals['photo_exact']} exact, {totals['photo_solve']} solved "
        f"of {len(rendered)}"
    )
    print(f"report: {args.report}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
