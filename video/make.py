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
    # --- ODE opening: Exact answers. Every step. + Verified badge.
    cues += [
        c("tick.wav", 1, -27, -0.15, action="Exact"),
        c("tick.wav", 9, -25, 0.15, action="answers"),
        c("chime.wav", 12, -22, 0.05, action="Verified badge"),
        c("tick.wav", 90, -26, -0.10, action="Every"),
        c("tick.wav", 97, -24, 0.10, action="step"),
    ]
    # --- Graph.
    cues += [
        c("whoosh.wav", 300, -20, 0.0, action="Cut to graph"),
        c("tick.wav", 304, -27, -0.10, action="See"),
        c("tick.wav", 306, -27, 0.0, action="Graph bracket"),
        c("tick.wav", 330, -25, 0.10, action="family"),
    ]
    # --- Matrix.
    cues += [
        c("whoosh.wav", 510, -20, 0.0, action="Cut to matrix"),
        c("tick.wav", 514, -27, -0.10, action="Every"),
        c("tick.wav", 516, -27, 0.0, action="Answer bracket"),
        c("tick.wav", 544, -25, 0.10, action="for"),
        c("step.wav", 600, -22, -0.10, action="Step 1"),
        c("step.wav", 630, -21, 0.10, action="Step 2"),
        c("step.wav", 660, -22, -0.10, action="Step 3"),
        c("chime.wav", 690, -21, 0.10, action="Step 4 check"),
    ]
    # --- 3D curve and surface.
    cues += [
        c("whoosh.wav", 750, -20, 0.0, action="Cut to space curve"),
        c("tick.wav", 754, -27, -0.10, action="Curves"),
        c("tick.wav", 758, -27, 0.0, action="Curve bracket"),
        c("tick.wav", 780, -25, 0.10, action="3D"),
        c("whoosh.wav", 900, -20, 0.0, action="Cut to notebook"),
        c("tick.wav", 903, -27, -0.10, action="A scratchpad"),
        c("tick.wav", 910, -27, 0.0, action="for"),
        c("tick.wav", 920, -26, 0.10, action="exact"),
        c("tick.wav", 928, -25, 0.10, action="math"),
        c("step.wav", 968, -23, -0.05, action="Scroll to results"),
        c("chime.wav", 992, -22, 0.05, action="Exact output"),
    ]
    # --- Settings, offline claim and accent palette.
    cues += [
        c("swish.wav", 1080, -21, 0.0, action="Cut to settings"),
        c("tick.wav", 1084, -26, -0.10, action="Offline"),
        c("chime.wav", 1088, -23, 0.05, action="Stored locally"),
        c("tick.wav", 1109, -26, 0.0, action="No account"),
        c("tick.wav", 1134, -26, 0.10, action="No cloud"),
    ]
    speeds = (1.0, 1.122, 1.26, 1.335, 1.498, 1.682)
    dbs = (-23.0, -22.5, -22.0, -21.5, -21.0, -20.5)
    pans = (-0.3, 0.3, -0.25, 0.25, -0.2, 0.2)
    for i, f in enumerate((1110, 1125, 1140, 1155, 1170, 1185)):
        cues.append(c("pluck.wav", f, dbs[i], pans[i], speed=speeds[i], action=f"Swatch {i + 1}"))
    # --- Workbench triptych.
    cues += [
        c("whoosh.wav", 1320, -20, 0.0, action="Cut to triptych"),
        c("pluck.wav", 1320, -25, -0.35, speed=1.0, action="Panel 1"),
        c("pluck.wav", 1323, -24, 0.0, speed=1.122, action="Panel 2"),
        c("pluck.wav", 1326, -23, 0.35, speed=1.26, action="Panel 3"),
        c("tick.wav", 1322, -26, -0.10, action="One"),
        c("tick.wav", 1340, -26, 0.0, action="exact-math"),
        c("tick.wav", 1356, -25, 0.10, action="workbench"),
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
                "desktop-curve-dark.png", "desktop-surface-dark.png", "desktop-settings-dark.png",
                "desktop-notebook-dark.png", "desktop-notebook-results-dark.png",
            )],
        ]
        st.render(
            film.scene, str(PICTURE),
            seconds=film.SECONDS, width=film.W, height=film.H, fps=film.FPS,
            samples=1, crf=15, cuts=film.CUTS, threads=4,
            cache=BUILD / "cache", chunk=240, inputs=inputs, revision="v2",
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
