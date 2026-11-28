"""Minimal MathWriting InkML reader (stroke x, y, t) and dataset indexing."""

from __future__ import annotations

import dataclasses
from pathlib import Path
from xml.etree import ElementTree

import numpy as np

INK_NS = "{http://www.w3.org/2003/InkML}"


@dataclasses.dataclass
class Ink:
    strokes: list[np.ndarray]  # each (3, n) -> x, y, t
    annotations: dict[str, str]

    @property
    def label(self) -> str:
        return self.annotations.get("normalizedLabel") or self.annotations.get("label", "")


def read_inkml(path: str | Path) -> Ink:
    root = ElementTree.fromstring(Path(path).read_text())
    strokes: list[np.ndarray] = []
    annotations: dict[str, str] = {}
    for element in root:
        tag = element.tag.removeprefix(INK_NS)
        if tag == "annotation":
            annotations[element.attrib.get("type", "")] = (element.text or "").strip()
        elif tag == "trace":
            xs, ys, ts = [], [], []
            for point in (element.text or "").split(","):
                point = point.strip()
                if not point:
                    continue
                x, y, t = point.split()
                xs.append(float(x))
                ys.append(float(y))
                ts.append(float(t))
            strokes.append(np.array((xs, ys, ts), dtype=np.float64))
    return Ink(strokes=strokes, annotations=annotations)


def list_split(root: str | Path, split: str) -> list[Path]:
    return sorted((Path(root) / split).glob("*.inkml"))
