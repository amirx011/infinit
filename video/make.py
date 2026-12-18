"""Build video/infinit-30s.mp4 from the scene, score and sound design.

    python3 video/make.py            # full build (reuses cached picture parts)
    python3 video/make.py --picture  # only re-render the H.264 picture
    python3 video/make.py --audio    # re-synthesize score and effects

Picture: video/build/picture.mp4 (resumable cache in video/build/cache).
Delivery: video/infinit-30s.mp4, -14.5 LUFS, stereo 48 kHz AAC.
"""
from __future__ import annotations

import argparse
import shutil
import sys
import wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(Path.home() / ".agents/skills/cinetic-studio/scripts"))

import stage as st  # noqa: E402
import film  # noqa: E402
import audio  # noqa: E402

BUILD = HERE / "build"
PICTURE = BUILD / "picture.mp4"
DELIVERY = HERE / "infinit-30s.mp4"


def wav_length(path: Path) -> float:
    with wave.open(str(path), "rb") as f:
        return f.getnframes() / f.getframerate()


def make_cues():
    B = BUILD

    def c(name, frame, db, pan=0.0, speed=1.0, action=""):
        p = B / name
        return st.Cue(str(p), frame, 0.0, 0.0, wav_length(p), db, action=action, pan=pan, speed=speed)

    cues = []
    # --- Differential equations: exact answer and solution path.
    cues += [
        c("tick.wav", 1, -27, -0.15, action="Differential"),
        c("tick.wav", 9, -25, 0.15, action="equations"),
        c("chime.wav", 12, -22, 0.05, action="Verified badge"),
        c("tick.wav", 90, -26, -0.10, action="Every"),
        c("tick.wav", 98, -24, 0.10, action="step"),
        c("step.wav", 127, -23, 0.0, action="Solution path"),
    ]
    # --- Differential equations: direction field.
    cues += [
        c("whoosh.wav", 300, -20, 0.0, action="Cut to graph"),
        c("tick.wav", 304, -27, -0.10, action="See"),
        c("tick.wav", 306, -27, 0.0, action="Graph bracket"),
        c("tick.wav", 330, -25, 0.10, action="family"),
    ]
    # --- Linear algebra: determinant and row-reduction steps.
    cues += [
        c("whoosh.wav", 510, -20, 0.0, action="Cut to linear algebra"),
        c("tick.wav", 514, -27, -0.10, action="Linear"),
        c("tick.wav", 516, -27, 0.0, action="Answer bracket"),
        c("tick.wav", 521, -26, 0.10, action="algebra"),
        c("tick.wav", 533, -26, 0.0, action="step"),
        c("tick.wav", 550, -24, 0.10, action="step by step"),
        c("step.wav", 600, -22, -0.10, action="Step 1"),
        c("step.wav", 630, -21, 0.10, action="Step 2"),
        c("step.wav", 660, -22, -0.10, action="Step 3"),
        c("chime.wav", 690, -21, 0.10, action="Step 4 check"),
    ]
    # --- Geometry: exactly three 3D figures.
    cues += [
        c("whoosh.wav", 750, -20, 0.0, action="Cut to space curve"),
        c("tick.wav", 754, -27, -0.10, action="Geometry"),
        c("tick.wav", 760, -27, 0.0, action="in"),
        c("tick.wav", 780, -25, 0.10, action="three dimensions"),
        c("swish.wav", 840, -22, 0.10, action="Curvature surface"),
        c("tick.wav", 846, -26, 0.10, action="Gaussian curvature"),
        c("swish.wav", 930, -22, -0.10, action="Implicit saddle"),
        c("tick.wav", 936, -26, -0.10, action="Implicit surface"),
    ]
    # --- Notebook: steps, inline plot, exact integral and limit outputs.
    cues += [
        c("whoosh.wav", 1020, -20, 0.0, action="Cut to notebook"),
        c("tick.wav", 1023, -27, -0.10, action="Exact"),
        c("tick.wav", 1030, -26, 0.0, action="math"),
        c("tick.wav", 1043, -26, 0.10, action="step"),
        c("tick.wav", 1049, -26, -0.05, action="by"),
        c("tick.wav", 1055, -24, 0.10, action="step"),
        c("step.wav", 1058, -22, 0.0, action="Differentiate exactly"),
        c("swish.wav", 1110, -21, -0.10, action="Cut to inline plot"),
        c("tick.wav", 1115, -26, 0.0, action="Inline plot"),
        c("swish.wav", 1200, -21, 0.10, action="Cut to integral and limit"),
        c("step.wav", 1212, -22, -0.10, action="Integral output"),
        c("chime.wav", 1252, -22, 0.10, action="Limit output"),
    ]
    # --- Probability and statistics: graph, solution path, descriptive stats.
    cues += [
        c("whoosh.wav", 1320, -20, 0.0, action="Cut to probability and statistics"),
        c("pluck.wav", 1320, -25, -0.30, speed=1.0, action="Probability panel"),
        c("pluck.wav", 1326, -24, 0.20, speed=1.122, action="Solution path panel"),
        c("pluck.wav", 1332, -23, 0.35, speed=1.26, action="Statistics panel"),
        c("tick.wav", 1323, -27, -0.10, action="Probability"),
        c("tick.wav", 1333, -26, 0.0, action="Statistics"),
        c("tick.wav", 1354, -26, -0.10, action="Every"),
        c("tick.wav", 1363, -25, 0.10, action="step"),
        c("step.wav", 1350, -22, 0.0, action="Step one highlighted"),
        c("step.wav", 1405, -21, 0.0, action="Step two checked"),
        c("chime.wav", 1418, -22, 0.10, action="Valid probability"),
    ]
    # --- End card.
    cues += [
        c("whoosh.wav", 1560, -23, 0.0, action="Cut to end card"),
        c("impact.wav", 1560, -8.5, 0.0, action="Brand mark and name"),
        c("tick.wav", 1606, -25, -0.10, action="Tagline"),
        c("tick.wav", 1645, -25, 0.10, action="Platforms"),
    ]
    return cues


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--audio", action="store_true", help="re-synthesize music and sfx")
    ap.add_argument("--picture", action="store_true", help="re-render the picture")
    args = ap.parse_args()
    BUILD.mkdir(exist_ok=True)

    need_audio = args.audio or not (BUILD / "music.wav").exists()
    if not need_audio:
        for name in ("tick.wav", "step.wav", "whoosh.wav", "swish.wav", "chime.wav",
                     "pluck.wav", "impact.wav"):
            if not (BUILD / name).exists():
                need_audio = True
                break
    if need_audio:
        print("synthesizing score and effects...", flush=True)
        audio.sfx()
        audio.write("music.wav", audio.build_bed())

    if args.picture or not PICTURE.exists():
        if PICTURE.exists():
            PICTURE.unlink()
        print("rendering picture...", flush=True)
        inputs = [
            HERE / "film.py",
            film.FONT,
            str(film.MARK),
            *[film.CAP / n for n in (
                "desktop-result-dark.png", "desktop-graph-dark.png", "desktop-matrix-dark.png",
                "desktop-curve-bow-dark.png", "desktop-surface-curvature-dark.png",
                "desktop-implicit-saddle-dark.png",
                "desktop-notebook-steps-top-dark.png", "desktop-notebook-plot-dark.png",
                "desktop-notebook-results-a-dark.png",
                "desktop-prob-normal-graph-dark.png", "desktop-prob-normal-result-dark.png",
                "desktop-stats-describe-dark.png",
            )],
        ]
        st.render(
            film.scene, str(PICTURE),
            seconds=film.SECONDS, width=film.W, height=film.H, fps=film.FPS,
            samples=1, crf=15, cuts=film.CUTS, threads=4,
            cache=BUILD / "cache", chunk=240, inputs=inputs, revision="v3",
        )
        print("picture ready:", PICTURE, flush=True)

    cues = make_cues()
    staged = BUILD / "delivery.mp4"
    log = BUILD / "cues.json"
    for p in (staged, log):
        if p.exists():
            p.unlink()
    print("mixing audio and finishing...", flush=True)
    st.finish(
        str(PICTURE), str(staged), seconds=film.SECONDS, fps=film.FPS,
        bed=(str(BUILD / "music.wav"), 0.0), cues=cues, fade=0.45, lufs=-14.5, log=str(log),
    )
    shutil.move(str(staged), str(DELIVERY))
    print("delivered:", DELIVERY, flush=True)


if __name__ == "__main__":
    main()
