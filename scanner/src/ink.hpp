#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "image.hpp"

namespace infinit::scan {

/// Axis-aligned box in pixel coordinates; x1/y1 are exclusive.
struct Box {
  int x0 = 0;
  int y0 = 0;
  int x1 = 0;
  int y1 = 0;

  int width() const { return x1 - x0; }
  int height() const { return y1 - y0; }
  int area() const { return width() * height(); }
  bool empty() const { return x1 <= x0 || y1 <= y0; }
};

/// One pen point in board pixels. Time is preserved implicitly by stroke order
/// and by the stroke's position in the document.
struct InkPoint {
  float x = 0.0f;
  float y = 0.0f;
};

/// One continuous pen-down to pen-up segment.
struct InkStroke {
  std::vector<InkPoint> points;
  Box box;
};

/// The ink the board collected. `width`/`height` are the board's logical size;
/// the renderer scales nothing, so the caller sends pixels it already drew at.
struct InkDocument {
  int width = 0;
  int height = 0;
  std::vector<InkStroke> strokes;
};

/// Wire format, little endian:
///   uint32 width, uint32 height, uint32 strokeCount,
///   then per stroke: uint32 pointCount, pointCount * (float x, float y).
/// Returns an empty document on malformed input.
InkDocument decodeInk(const uint8_t* data, std::size_t size);

/// Renders the strokes as dark ink on a white page, ready for the recognizer.
/// Stroke width follows the writing size, so a small board and a large board
/// reach the model with comparable pen weight.
GrayImage renderInkClean(const InkDocument& document);

}  // namespace infinit::scan
