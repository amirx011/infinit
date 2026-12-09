#include "ink.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace infinit::scan {
namespace {

constexpr int kMaxWidth = 4096;
constexpr int kMaxHeight = 4096;
constexpr int kMaxStrokes = 600;
constexpr int kMaxPointsPerStroke = 4096;

/// Reads one little-endian word. Returns false on a short buffer instead of
/// yielding 0, so a truncated stream is rejected rather than decoded as zeros.
bool readU32(const uint8_t*& cursor, const uint8_t* end, std::uint32_t* value) {
  if (cursor == nullptr || end == nullptr || cursor > end ||
      static_cast<std::size_t>(end - cursor) < 4) {
    return false;
  }
  std::memcpy(value, cursor, sizeof(*value));
  cursor += 4;
  return true;
}

bool readF32(const uint8_t*& cursor, const uint8_t* end, float* value) {
  if (cursor == nullptr || end == nullptr || cursor > end ||
      static_cast<std::size_t>(end - cursor) < 4) {
    return false;
  }
  std::memcpy(value, cursor, sizeof(*value));
  cursor += 4;
  return true;
}

/// Soft black disc: the edge is blended so the model sees a pen-like stroke
/// instead of a jagged bitmap.
void paintDisc(GrayImage& image, double cx, double cy, double radius) {
  const int x0 = std::max(0, static_cast<int>(std::floor(cx - radius)) - 1);
  const int y0 = std::max(0, static_cast<int>(std::floor(cy - radius)) - 1);
  const int x1 = std::min(image.width - 1, static_cast<int>(std::ceil(cx + radius)) + 1);
  const int y1 = std::min(image.height - 1, static_cast<int>(std::ceil(cy + radius)) + 1);
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      const double dx = (x + 0.5) - cx;
      const double dy = (y + 0.5) - cy;
      const double distance = std::sqrt(dx * dx + dy * dy);
      const double coverage =
          std::clamp(radius + 0.5 - distance, 0.0, 1.0);
      if (coverage <= 0.0) continue;
      const double value =
          image.at(x, y) * (1.0 - coverage);
      image.at(x, y) = static_cast<uint8_t>(std::lround(value));
    }
  }
}

}  // namespace

InkDocument decodeInk(const uint8_t* data, std::size_t size) {
  InkDocument document;
  if (data == nullptr || size < 12) return document;
  const uint8_t* cursor = data;
  const uint8_t* end = data + size;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::uint32_t strokeCount = 0;
  if (!readU32(cursor, end, &width) || !readU32(cursor, end, &height) ||
      !readU32(cursor, end, &strokeCount)) {
    return InkDocument{};
  }
  if (width == 0 || height == 0 || width > kMaxWidth || height > kMaxHeight ||
      strokeCount > kMaxStrokes) {
    return document;
  }
  document.width = static_cast<int>(width);
  document.height = static_cast<int>(height);
  document.strokes.reserve(strokeCount);
  for (std::uint32_t s = 0; s < strokeCount; ++s) {
    std::uint32_t pointCount = 0;
    if (!readU32(cursor, end, &pointCount)) return InkDocument{};
    if (pointCount > kMaxPointsPerStroke) return InkDocument{};
    InkStroke stroke;
    stroke.points.reserve(pointCount);
    for (std::uint32_t p = 0; p < pointCount; ++p) {
      InkPoint point;
      if (!readF32(cursor, end, &point.x) || !readF32(cursor, end, &point.y)) {
        return InkDocument{};
      }
      if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        return InkDocument{};
      }
      point.x = std::clamp(point.x, 0.0f, static_cast<float>(document.width));
      point.y = std::clamp(point.y, 0.0f, static_cast<float>(document.height));
      stroke.points.push_back(point);
    }
    if (stroke.points.empty()) continue;
    float x0 = stroke.points.front().x;
    float y0 = stroke.points.front().y;
    float x1 = x0;
    float y1 = y0;
    for (const InkPoint& point : stroke.points) {
      x0 = std::min(x0, point.x);
      y0 = std::min(y0, point.y);
      x1 = std::max(x1, point.x);
      y1 = std::max(y1, point.y);
    }
    stroke.box = Box{static_cast<int>(std::floor(x0)),
                     static_cast<int>(std::floor(y0)),
                     static_cast<int>(std::ceil(x1)) + 1,
                     static_cast<int>(std::ceil(y1)) + 1};
    document.strokes.push_back(std::move(stroke));
  }
  return document;
}

GrayImage renderInkClean(const InkDocument& document) {
  GrayImage out(document.width, document.height, 255);
  if (out.empty() || document.strokes.empty()) return out;

  // Pen width matters: a hairline skeleton reads like a different symbol.
  // Scale the stroke with the writing itself (median stroke size) instead of
  // the page, which is what makes a small board and a large one comparable.
  std::vector<double> sizes;
  sizes.reserve(document.strokes.size());
  for (const InkStroke& stroke : document.strokes) {
    const int size = std::max(stroke.box.height(), stroke.box.width());
    if (size > 2) sizes.push_back(size);
  }
  double medianSize = document.height / 22.0;
  if (!sizes.empty()) {
    std::sort(sizes.begin(), sizes.end());
    medianSize = sizes[sizes.size() / 2];
  }
  const double radius = std::max(
      1.0, std::min(medianSize / 16.0, std::max(1.5, document.height / 80.0)));

  for (const InkStroke& stroke : document.strokes) {
    if (stroke.points.empty()) continue;
    if (stroke.points.size() == 1) {
      paintDisc(out, stroke.points[0].x, stroke.points[0].y, radius);
      continue;
    }
    for (size_t i = 1; i < stroke.points.size(); ++i) {
      const InkPoint& a = stroke.points[i - 1];
      const InkPoint& b = stroke.points[i];
      const double dx = static_cast<double>(b.x) - a.x;
      const double dy = static_cast<double>(b.y) - a.y;
      const double length = std::sqrt(dx * dx + dy * dy);
      const double step = std::max(0.5, radius / 2.0);
      const int stamps = std::max(1, static_cast<int>(std::ceil(length / step)));
      for (int s = 0; s <= stamps; ++s) {
        const double t = static_cast<double>(s) / stamps;
        paintDisc(out, a.x + dx * t, a.y + dy * t, radius);
      }
    }
  }
  return out;
}

}  // namespace infinit::scan
