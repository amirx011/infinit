# Media refresh — 2026-12-18 (outside M1, owner override)

Archived 2026-12-19 from the old `docs/STATUS.md`; this is history, not current state.

Done:

- Refreshed `docs/images/overview.png`, `docs/images/mobile.png` and
  `docs/images/github/*.png` from the real widget-tree captures with
  `FLUTTER_SDK=/home/RooTx/flutter bash scripts/common/regenerate_github_images.sh`
  (14 capture tests passed). Added a real Notebook capture
  (`desktop-notebook-dark.png`, plus a scrolled results plate) and the
  `11-desktop-notebook-dark.png` gallery image.
- Built the 30-second English desktop film from the real desktop captures in
  `docs/store/captures/en-extra/`, with kinetic type, an original synthesized
  score and synced sound design. The `video` folder was moved out of the
  repository to `~/videos/` (`infinit-30s.mp4`, sources and proof there).
  Final cut timeline: 0–5 s Notebook (expanded derivative step, inline plot,
  integral `1/3` and limit `1`); 5–10 s ODE answer → solution path steps;
  10–13.5 s direction field; 13.5–17.5 s determinant with steps 1–4; 17.5–22 s
  exactly three 3D shots (space curve, Gaussian-curvature surface, implicit
  saddle); 22–26 s probability and statistics (normal CDF graph, solution path
  steps 1–2, descriptive statistics); 26–30 s end card. The settings shot and
  triptych were removed. New real captures added to
  `app/test/store_screens_test.dart` (`'English desktop stats extras'`,
  `'English desktop notebook steps'`). Source: `~/videos/film.py`,
  `~/videos/audio.py`, `~/videos/make.py`, `~/videos/preview.py`,
  `~/videos/edit.json`.

Measured on the delivered file:

- ffprobe: 30.000 s, 1800 frames, 1920×1080 progressive 60 fps, H.264 yuv420p
  bt709/tv, AAC stereo 48 kHz; full decode OK.
- `review.py` (`--web --auto --launch --html --cues --edit`): no errors;
  Rec.709 tags OK; 55 cues checked, all within ±4 frames; 26.0 s product/action;
  clear script 1312 frames (21.87 s); loudness −14.4 LUFS, true peak −1.6 dBTP.
- `tempo.py`: median changed area 1.2%; flagged slow passages are the two
  readability holds (direction field 5.0–8.4 s, probability/statistics
  22.4–25.9 s) and the stationary end card.
- `listen.py`: listening-room guide generated for the cues. Direct listening
  was not possible on this host; the score and mix were checked by levels,
  spectrum, cue contacts and mono/stereo probes.

Rebuild: `python3 ~/videos/make.py --picture` after picture/source edits
(`--audio` only for score changes; cached parts under `~/videos/build/`).
