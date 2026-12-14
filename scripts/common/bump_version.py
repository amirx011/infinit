#!/usr/bin/env python3
"""Move app/pubspec.yaml to the next release version.

The version line looks like ``MAJOR.MINOR.PATCH+BUILD``.  Both parts after the
major count 0 to 9 and carry, so a release sequence runs

    1.0.9 -> 1.1.0 -> 1.1.9 -> 1.2.0 ... 1.9.9 -> 2.0.0 -> 2.0.1

The build number normally mirrors the same three fields (major * 100 + minor *
10 + patch).  A hand-raised build number, such as the 1.0.9+112 hotfix, must
still be followed by a larger one, so the next release uses whichever is
greater: the formula or the current build plus one.  Android therefore always
receives an installable update.

    python3 scripts/common/bump_version.py            # write the next version
    python3 scripts/common/bump_version.py --dry-run  # print it, change nothing
    python3 scripts/common/bump_version.py --show     # print the current one
"""

from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
PUBSPEC = ROOT / "app" / "pubspec.yaml"

VERSION_RE = re.compile(r"^version:\s*(\d+)\.(\d+)\.(\d+)\+(\d+)\s*$", re.MULTILINE)


def read_version(text: str) -> tuple[int, int, int, int]:
    match = VERSION_RE.search(text)
    if not match:
        raise SystemExit(
            "app/pubspec.yaml has no 'version: MAJOR.MINOR.PATCH+BUILD' line."
        )
    return tuple(int(part) for part in match.groups())  # type: ignore[return-value]


def bump(major: int, minor: int, patch: int) -> tuple[int, int, int]:
    patch += 1
    if patch > 9:
        patch = 0
        minor += 1
    if minor > 9:
        minor = 0
        major += 1
    return major, minor, patch


def build_number(major: int, minor: int, patch: int) -> int:
    return major * 100 + minor * 10 + patch


def next_release(
    major: int, minor: int, patch: int, build: int
) -> tuple[int, int, int, int]:
    """Return the next version and a build number that is strictly larger."""
    new_major, new_minor, new_patch = bump(major, minor, patch)
    code = max(build_number(new_major, new_minor, new_patch), build + 1)
    return new_major, new_minor, new_patch, code


TEXT_SUFFIXES = {".md", ".sh", ".txt"}
SKIP_DIRS = {".git", "build", "reports", "mathrecog_research", ".dart_tool"}


def rewrite_release_names(old: str, new: str) -> int:
    """Move packaged filenames in docs and scripts to the new version.

    The install helpers and the emulator guide print real asset names such as
    ``infinit-lab-1.1.3-linux-x64.tar.gz``.  ``check_versions.sh`` rejects a
    stale name, so the bump has to move them in the same commit.
    """
    changed = 0
    for path in ROOT.rglob("*"):
        if not path.is_file() or path.suffix not in TEXT_SUFFIXES:
            continue
        if any(part in SKIP_DIRS for part in path.parts):
            continue
        text = path.read_text(encoding="utf-8", errors="ignore")
        updated = text.replace(f"infinit-lab-{old}", f"infinit-lab-{new}")
        updated = updated.replace(f"infinit-lab_{old}", f"infinit-lab_{new}")
        if updated != text:
            path.write_text(updated, encoding="utf-8")
            changed += 1
    return changed


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true", help="print, do not write")
    parser.add_argument("--show", action="store_true", help="print the current version")
    args = parser.parse_args(argv[1:])

    text = PUBSPEC.read_text(encoding="utf-8")
    major, minor, patch, build = read_version(text)
    if args.show:
        print(f"{major}.{minor}.{patch}")
        return 0

    new_major, new_minor, new_patch, code = next_release(
        major, minor, patch, build
    )
    version = f"{new_major}.{new_minor}.{new_patch}"

    if not args.dry_run:
        updated = VERSION_RE.sub(f"version: {version}+{code}", text, count=1)
        PUBSPEC.write_text(updated, encoding="utf-8")
        # app/lib/src/app_version.dart mirrors the pubspec; regenerate it in the
        # same step so the About screen cannot drift from the package.  The
        # generator's confirmation goes to stderr: callers capture this
        # script's stdout as the version string.
        subprocess.run(
            ["bash", str(ROOT / "scripts" / "common" / "gen_app_version.sh")],
            check=True,
            stdout=sys.stderr,
        )
        moved = rewrite_release_names(f"{major}.{minor}.{patch}", version)
        if moved:
            print(f"updated packaged file names in {moved} file(s)", file=sys.stderr)

    print(version)
    if args.dry_run:
        print(f"(dry run, build number would be {code})", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
