"""Reader and rasteriser for the app's opt-in handwriting corpus.

The app stores one JSON object per line (see `CaptureStore.boardSample`): the
strokes in logical board coordinates, the canvas size, the typed palette
symbols with their anchors, and both the confirmed expression and its LaTeX
label.  This module rebuilds the image the model would have seen so the same
trainer can fine-tune on the device's own distribution.

The board paints black 7-px round-capped strokes on white; `sample_image`
reproduces that.  `preprocess_ref.preprocess` then squashes the result to
384x384, exactly like the shipped pipeline.

Samples that mixed ink with typed palette glyphs are skipped: the glyph is drawn
with the board's text style, and reproducing it needs a font the model never
saw, so a rebuilt image would not match the one the user confirmed.
"""

from __future__ import annotations

import dataclasses
import json
from pathlib import Path

from PIL import Image, ImageDraw

PEN_WIDTH = 7.0
SUPERSAMPLE = 2


@dataclasses.dataclass
class CorpusSample:
    latex: str
    expression: str
    strokes: list[list[tuple[float, float]]]
    width: float
    height: float
    typed: list[dict]
    edited: bool = False
    original_latex: str = ""

    @property
    def usable(self) -> bool:
        """True when the sample can be rebuilt and labelled without guessing."""
        return bool(self.latex.strip()) and bool(self.strokes) and not self.typed


def _strokes(raw: object) -> list[list[tuple[float, float]]]:
    """Parses the app's strokes.

    The writer flattens each stroke to ``[x1, y1, x2, y2, ...]`` to keep the
    JSONL small; the board's in-memory form is ``[[x, y], ...]``.  Accept both
    so an export from either revision reads the same.
    """
    strokes: list[list[tuple[float, float]]] = []
    if not isinstance(raw, list):
        return strokes
    for stroke in raw:
        if not isinstance(stroke, list):
            continue
        if stroke and all(isinstance(v, (int, float)) for v in stroke):
            numbers = [float(v) for v in stroke]
            points = list(zip(numbers[0::2], numbers[1::2]))
        else:
            points = [
                (float(point[0]), float(point[1]))
                for point in stroke
                if isinstance(point, (list, tuple)) and len(point) >= 2
            ]
        if points:
            strokes.append(points)
    return strokes


def parse_sample(row: dict) -> CorpusSample | None:
    try:
        return CorpusSample(
            latex=str(row.get("latex", "")),
            expression=str(row.get("expression", "")),
            strokes=_strokes(row.get("strokes")),
            width=float(row.get("canvas", [0, 0])[0]),
            height=float(row.get("canvas", [0, 0])[1]),
            typed=[item for item in row.get("typed", []) if isinstance(item, dict)],
            edited=bool(row.get("edited", False)),
            original_latex=str(row.get("original_latex", "")),
        )
    except (TypeError, ValueError, IndexError):
        return None


def read_jsonl(path: str | Path) -> list[CorpusSample]:
    """Reads every well-formed sample; a truncated last line is ignored."""
    samples: list[CorpusSample] = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            row = json.loads(line)
        except json.JSONDecodeError:
            continue
        if isinstance(row, dict):
            sample = parse_sample(row)
            if sample is not None:
                samples.append(sample)
    return samples


def sample_image(
    sample: CorpusSample,
    *,
    pen_width: float = PEN_WIDTH,
    supersample: int = SUPERSAMPLE,
) -> Image.Image:
    """Rebuilds the board image: white canvas, black round-capped strokes."""
    width = max(1, int(round(sample.width)))
    height = max(1, int(round(sample.height)))
    ss = max(1, supersample)
    canvas = Image.new("L", (width * ss, height * ss), 255)
    draw = ImageDraw.Draw(canvas)
    line_width = max(1, int(round(pen_width * ss)))
    radius = line_width / 2

    for stroke in sample.strokes:
        points = [(x * ss, y * ss) for x, y in stroke]
        if len(points) == 1:
            x, y = points[0]
            draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=0)
            continue
        draw.line(points, fill=0, width=line_width, joint="curve")
        # Flutter uses StrokeCap.round; PIL only rounds joints, so cap the ends.
        for x, y in (points[0], points[-1]):
            draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=0)

    return canvas.resize((width, height), Image.LANCZOS)


def usable_samples(path: str | Path) -> list[CorpusSample]:
    return [sample for sample in read_jsonl(path) if sample.usable]
