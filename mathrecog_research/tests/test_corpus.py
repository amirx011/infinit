"""The capture format is a contract between the app and the trainer.

`CaptureStore.boardSample` writes flattened strokes (`[x1, y1, x2, y2, ...]`)
because that is what `board_test` pins; the reader must not silently drop them
and leave an empty sample behind.

Run with: python -m unittest discover -s tests
"""

from __future__ import annotations

import json
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "src"))

from corpus import CorpusSample, parse_sample, usable_samples  # noqa: E402


def row(**overrides):
    sample = {
        "v": 1,
        "source": "board",
        "latex": "x^{2}+1",
        "expression": "x^2+1",
        "canvas": [774, 314],
        "strokes": [[150.0, 52.0, 160.0, 73.0, 174.0, 52.0]],
        "typed": [],
    }
    sample.update(overrides)
    return sample


class CorpusFormatTest(unittest.TestCase):
    def test_flattened_strokes_are_read(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "samples.jsonl"
            path.write_text(json.dumps(row()) + "\n", encoding="utf-8")
            samples = usable_samples(path)
        self.assertEqual(len(samples), 1)
        self.assertEqual(
            samples[0].strokes, [[(150.0, 52.0), (160.0, 73.0), (174.0, 52.0)]]
        )

    def test_nested_points_are_still_read(self):
        sample = parse_sample(row(strokes=[[[10, 20], [30, 40]]]))
        self.assertIsInstance(sample, CorpusSample)
        self.assertEqual(sample.strokes, [[(10.0, 20.0), (30.0, 40.0)]])

    def test_odd_flattened_tail_is_dropped(self):
        sample = parse_sample(row(strokes=[[10.0, 20.0, 30.0]]))
        self.assertIsNotNone(sample)
        self.assertEqual(sample.strokes, [[(10.0, 20.0)]])

    def test_samples_with_typed_glyphs_are_not_usable(self):
        sample = parse_sample(row(typed=[{"text": r"\pi", "x": 40, "y": 50}]))
        self.assertFalse(sample.usable)

    def test_empty_label_is_not_usable(self):
        self.assertFalse(parse_sample(row(latex="  ")).usable)


if __name__ == "__main__":
    unittest.main()
