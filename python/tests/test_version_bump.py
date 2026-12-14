"""The release version carousel in scripts/common/bump_version.py.

Each part after the major counts 0 to 9 and carries, so the sequence is
1.0.9 -> 1.1.0 and 1.9.9 -> 2.0.0, and the build number never goes backwards.
"""

from __future__ import annotations

import contextlib
import importlib.util
import io
import pathlib
import shutil

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "common" / "bump_version.py"

spec = importlib.util.spec_from_file_location("bump_version", SCRIPT)
bump_version = importlib.util.module_from_spec(spec)
assert spec.loader is not None
spec.loader.exec_module(bump_version)


def walk(start, steps):
    major, minor, patch = start
    seen = []
    for _ in range(steps):
        major, minor, patch = bump_version.bump(major, minor, patch)
        seen.append((major, minor, patch))
    return seen


def test_patch_counts_up_to_nine():
    assert walk((1, 0, 0), 3) == [(1, 0, 1), (1, 0, 2), (1, 0, 3)]


def test_patch_carries_into_minor():
    assert walk((1, 0, 8), 2) == [(1, 0, 9), (1, 1, 0)]


def test_minor_carries_into_major():
    assert walk((1, 9, 8), 2) == [(1, 9, 9), (2, 0, 0)]


def test_sequence_matches_the_agreed_order():
    seen = walk((1, 0, 0), 11)
    assert [".".join(map(str, v)) for v in seen] == [
        "1.0.1",
        "1.0.2",
        "1.0.3",
        "1.0.4",
        "1.0.5",
        "1.0.6",
        "1.0.7",
        "1.0.8",
        "1.0.9",
        "1.1.0",
        "1.1.1",
    ]


def test_build_number_grows_with_every_release():
    numbers = [bump_version.build_number(*version) for version in walk((1, 0, 0), 100)]
    assert numbers == sorted(numbers)
    assert len(set(numbers)) == len(numbers)


def test_a_hand_raised_build_number_is_followed_by_a_larger_one():
    # 1.0.9 was renumbered to +112 without changing the name. The formula for
    # 1.1.0 is 110, which Android would reject as a downgrade.
    assert bump_version.next_release(1, 0, 9, 112) == (1, 1, 0, 113)


def test_the_formula_still_wins_when_it_is_ahead():
    assert bump_version.next_release(1, 0, 0, 100) == (1, 0, 1, 101)
    assert bump_version.next_release(1, 0, 8, 108) == (1, 0, 9, 109)


def test_main_prints_only_the_version(tmp_path, monkeypatch):
    """The release workflow captures stdout as the tag name."""
    (tmp_path / "app" / "lib" / "src").mkdir(parents=True)
    (tmp_path / "scripts" / "common").mkdir(parents=True)
    shutil.copy(
        ROOT / "scripts" / "common" / "gen_app_version.sh",
        tmp_path / "scripts" / "common" / "gen_app_version.sh",
    )
    pubspec = tmp_path / "app" / "pubspec.yaml"
    pubspec.write_text("version: 1.0.9+112\n", encoding="utf-8")
    monkeypatch.setattr(bump_version, "ROOT", tmp_path)
    monkeypatch.setattr(bump_version, "PUBSPEC", pubspec)

    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        assert bump_version.main(["bump_version.py"]) == 0

    assert out.getvalue() == "1.1.0\n"
    generated = (tmp_path / "app" / "lib" / "src" / "app_version.dart").read_text(
        encoding="utf-8"
    )
    assert "kAppVersion = '1.1.0'" in generated
    assert "kAppBuildNumber = 113" in generated


def test_packaged_filenames_follow_the_bump(tmp_path, monkeypatch):
    """A stale install example is what check_versions.sh rejects."""
    (tmp_path / "docs").mkdir()
    (tmp_path / "scripts").mkdir()
    (tmp_path / "reports").mkdir()
    guide = tmp_path / "docs" / "guide.md"
    guide.write_text("install infinit-lab-1.1.3-android.apk\n", encoding="utf-8")
    deb = tmp_path / "scripts" / "install.sh"
    deb.write_text("dpkg -i infinit-lab_1.1.3-1_amd64.deb\n", encoding="utf-8")
    frozen = tmp_path / "reports" / "old.md"
    frozen.write_text("infinit-lab-1.1.3-linux-x64.tar.gz\n", encoding="utf-8")
    monkeypatch.setattr(bump_version, "ROOT", tmp_path)

    assert bump_version.rewrite_release_names("1.1.3", "1.1.4") == 2
    assert "infinit-lab-1.1.4-android.apk" in guide.read_text(encoding="utf-8")
    assert "infinit-lab_1.1.4-1_amd64.deb" in deb.read_text(encoding="utf-8")
    assert "1.1.3" in frozen.read_text(encoding="utf-8")


def test_pubspec_is_readable_and_in_the_expected_shape():
    text = (ROOT / "app" / "pubspec.yaml").read_text(encoding="utf-8")
    major, minor, patch, build = bump_version.read_version(text)
    assert 0 <= minor <= 9
    assert 0 <= patch <= 9
    assert build > 0
