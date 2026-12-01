# Phase 5 — Scan, Ink and models

**Scope:** plan §5.5–5.6 and phase 5 of §12. The pipeline, the native recognizer,
the model store and the shared scan sheet already existed; this phase finishes
the review screen, the handwriting board's correction path and the failure
states. No engine, JSON-contract or recognizer changes.

## Check what we read

The review screen now says what the app actually did and lets the reader narrow
the gap between "recognized" and "correct":

- **Read by** — a small line names the template scanner or the neural model for
  every reading, on both the camera confirmation card and the full review
  screen. The engine field was already in `ScanResult`; the UI showed it only
  for the neural path before.
- **Swipeable alternatives** — whole-expression readings from the model are a
  horizontal strip above the editor instead of a collapsed tile. A long list no
  longer pushes the editor and the primary button off the screen.
- **Low-confidence symbols** — a low score or an unresolved `?` still gets a
  thicker box, and now also carries a small warning icon at the corner. The
  semantics label changes to "Low confidence: {glyph}. Tap to correct." so the
  signal is not colour-only.
- **Primary action** — "Use this" in English and «استفاده از این» in Persian.
- **Rendered above, raw below** — unchanged: LaTeX preview, then the editable
  expression, then the per-line cards for multi-line readings.

## Honest failure states

`_FailedView` gained a title and an optional model action:

- Neither reader produced text → "We couldn't find an expression. Try more
  light or a closer shot." (`scan.result.not_found`) with Retake, Back and
  Enter manually.
- The recognizer package could not load → "Recognition is unavailable", the
  model explanation and an **Open Models** button that pushes
  `ModelManagerPage` with the real `LocalModelRepository`. Previously this was
  a technical exception string with no way forward.
- Slow recognition already shows "This is taking longer than usual." with
  Cancel and Enter manually; it now stays in the same four-stage stepper.

## Camera

The hint now matches the plan: "Hold steady and fill the frame with one
expression." The guide frame, flash toggle, focus ring, pinch zoom and gallery
entry (source sheet) were already present.

## Ink board

- **Per-symbol correction on the board** — a new "Fix symbols" action lists the
  reading's glyphs with their alternatives. Picking one (or typing a different
  symbol) calls `relabel` on the live session, so the boxes, confidence and the
  rest of the expression stay intact. The reading is not re-run from scratch.
- **The fix survives Use** — `HandwritingBoardPage` now returns a `BoardCapture`
  (pixels + reading) instead of bytes alone. When the reading belongs to the
  same strokes, `ScanFlowPage` opens directly on the review screen with that
  reading (`initialReading`), so the correction is not lost to a second
  recognition pass. A stale reading is dropped and recognised normally.
- **Failed recognition** — the live strip now shows "Couldn't read the writing.
  Try one symbol at a time, with a small gap." with a retry action instead of
  silently keeping the previous preview.
- Pen, eraser, undo/redo, clear, scratch-out erase, lasso delete, stylus-only
  mode, guide lines, Fit and the typed quick-symbol row are unchanged.

## Verification

- `flutter analyze --no-pub`: no issues.
- `flutter test --no-pub`: 485 tests pass.
- New review tests: reader label for both engines, low-confidence icon, and the
  horizontal alternatives strip.
- Existing scan, confirmation, camera, router and board tests pass.
- `check_i18n`: OK; every new key is in `en.json` and `fa.json` and listed in
  `reports/i18n_gaps.md`.

## Limits

- **Lasso** deletes the strokes it encloses. Moving a selection would need a
  separate transform mode; the plan marked it optional ("if cheap").
- **Pressure** is not stored. Stylus input is detected for palm rejection and
  stylus-only mode, but strokes keep a single width.
- The neural model remains the fallback by design; handwriting accuracy is
  still the measured 15–20 % exact, so the review step is never skipped.
- Real-device latency for the model manager and the scan pipeline is not
  measured on this host; the report records only what the test suite covers.
