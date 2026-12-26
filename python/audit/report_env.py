"""Environment metadata attached to local performance/audit JSON reports.

Every report records the commit, toolchain and host so a measurement can be
compared across runs without guessing which binary produced it.
"""

from __future__ import annotations

import os
import pathlib
import platform
import subprocess
import sys


ROOT = pathlib.Path(__file__).resolve().parents[2]


def _first_line(command: list[str]) -> str | None:
    try:
        proc = subprocess.run(
            command,
            check=False,
            capture_output=True,
            text=True,
            timeout=10,
        )
    except (OSError, subprocess.SubprocessError):
        return None
    text = (proc.stdout or proc.stderr or "").strip()
    if proc.returncode != 0 or not text:
        return None
    return text.splitlines()[0].strip()


def _commit() -> str | None:
    return _first_line(["git", "-C", str(ROOT), "rev-parse", "HEAD"])


def _dirty() -> bool | None:
    try:
        proc = subprocess.run(
            ["git", "-C", str(ROOT), "status", "--porcelain"],
            check=False,
            capture_output=True,
            text=True,
            timeout=10,
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if proc.returncode != 0:
        return None
    return bool(proc.stdout.strip())


def _cpu() -> str | None:
    cpuinfo = pathlib.Path("/proc/cpuinfo")
    if cpuinfo.is_file():
        for line in cpuinfo.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.lower().startswith("model name") and ":" in line:
                return line.split(":", 1)[1].strip()
    return platform.processor() or platform.machine() or None


def _compiler(name: str) -> str | None:
    return _first_line([name, "--version"])


def _build_type() -> str:
    return os.environ.get("BUILD_TYPE") or "Release"


def collect_env() -> dict[str, object]:
    return {
        "commit": _commit(),
        "dirty_worktree": _dirty(),
        "compiler": {
            "cxx": _compiler("c++") or _compiler("clang++") or _compiler("g++"),
            "c": _compiler("cc") or _compiler("clang") or _compiler("gcc"),
        },
        "build_type": _build_type(),
        "cpu": _cpu(),
        "os": platform.platform(),
        "machine": platform.machine(),
        "python": sys.version.split()[0],
    }
