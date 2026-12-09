// Ink front end: stroke decoding and the clean render the recognizer reads.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "ink.hpp"

extern "C" {
char* scanner_read_ink(const unsigned char* data, std::size_t size);
void scanner_free(char* text);
}

using namespace infinit::scan;

namespace {

int failures = 0;

void check(const std::string& label, bool ok, const std::string& detail = "") {
  std::cout << (ok ? "PASS " : "FAIL ") << label;
  if (!ok) {
    ++failures;
    if (!detail.empty()) std::cout << "   (" << detail << ")";
  }
  std::cout << "\n";
}

struct Stroke {
  std::vector<std::pair<float, float>> points;
};

std::vector<uint8_t> encode(int width, int height,
                            const std::vector<Stroke>& strokes) {
  std::vector<uint8_t> bytes;
  auto putU32 = [&bytes](std::uint32_t value) {
    bytes.resize(bytes.size() + 4);
    std::memcpy(bytes.data() + bytes.size() - 4, &value, 4);
  };
  auto putF32 = [&bytes](float value) {
    bytes.resize(bytes.size() + 4);
    std::memcpy(bytes.data() + bytes.size() - 4, &value, 4);
  };
  putU32(static_cast<std::uint32_t>(width));
  putU32(static_cast<std::uint32_t>(height));
  putU32(static_cast<std::uint32_t>(strokes.size()));
  for (const Stroke& stroke : strokes) {
    putU32(static_cast<std::uint32_t>(stroke.points.size()));
    for (const auto& point : stroke.points) {
      putF32(point.first);
      putF32(point.second);
    }
  }
  return bytes;
}

Stroke line(float x0, float y0, float x1, float y1) {
  Stroke stroke;
  const int steps = 16;
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    stroke.points.emplace_back(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t);
  }
  return stroke;
}

/// Counts pixels darker than `limit`.
int darkPixels(const GrayImage& image, int limit) {
  int count = 0;
  for (uint8_t value : image.pixels) {
    if (value < limit) ++count;
  }
  return count;
}

}  // namespace

int main() {
  const int width = 420;
  const int height = 140;
  const std::vector<Stroke> strokes = {line(40, 70, 120, 70),
                                       line(80, 30, 80, 110)};

  {
    const std::vector<uint8_t> bytes = encode(width, height, strokes);
    const InkDocument document = decodeInk(bytes.data(), bytes.size());
    check("decodes the stroke buffer",
          document.width == width && document.height == height &&
              document.strokes.size() == strokes.size());
    check("computes a stroke box",
          document.strokes[0].box.width() >= 80 &&
              document.strokes[0].box.height() >= 1);
  }

  {
    const InkDocument document =
        decodeInk(encode(width, height, strokes).data(), 0);
    check("rejects an empty buffer",
          document.strokes.empty() && document.width == 0);
  }

  {
    const std::vector<uint8_t> junk = {1, 2, 3};
    const InkDocument document = decodeInk(junk.data(), junk.size());
    check("rejects a truncated buffer", document.strokes.empty());
  }

  {
    const std::vector<uint8_t> bytes = encode(width, height, strokes);
    const GrayImage page = renderInkClean(decodeInk(bytes.data(), bytes.size()));
    check("renders the board size",
          page.width == width && page.height == height);
    check("uses a white page", page.at(5, 5) == 255);
    check("paints the ink dark", page.at(80, 70) < 64);
    check("keeps the stroke wide", darkPixels(page, 128) > 200);
  }

  {
    const InkDocument empty = decodeInk(nullptr, 0);
    const GrayImage page = renderInkClean(empty);
    check("an empty document renders nothing", page.empty());
  }

  {
    char* out = scanner_read_ink(nullptr, 0);
    const std::string json = out != nullptr ? out : "";
    if (out != nullptr) scanner_free(out);
    check("a read without a model reports failure",
          json.find("\"ok\":false") != std::string::npos);
  }

  std::cout << (failures == 0 ? "ok\n" : "failures: " + std::to_string(failures) + "\n");
  return failures == 0 ? 0 : 1;
}
