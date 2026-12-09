#include "image.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

// Decoder and writer definitions live in stb_impl.cpp, which is the only file
// built with -w; this one keeps -Wall -Wextra.
#include "../third_party/stb_image.h"
#include "../third_party/stb_image_write.h"

namespace infinit::scan {

// A negative dimension is a decode failure, not a request for a huge raster.
// Clamping to zero keeps width/height consistent with the empty pixel vector;
// the alternative wrapped through size_t and tried to allocate ~2^64 bytes.
static int clampDimension(int v) { return v > 0 ? v : 0; }

GrayImage::GrayImage(int w, int h, uint8_t fill)
    : width(clampDimension(w)),
      height(clampDimension(h)),
      pixels(static_cast<size_t>(width) * height, fill) {}

RgbImage::RgbImage(int w, int h, uint8_t r, uint8_t g, uint8_t b)
    : width(clampDimension(w)),
      height(clampDimension(h)),
      pixels(static_cast<size_t>(width) * height * 3) {
  for (size_t i = 0; i < pixels.size(); i += 3) {
    pixels[i] = r;
    pixels[i + 1] = g;
    pixels[i + 2] = b;
  }
}

void RgbImage::set(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  if (x < 0 || y < 0 || x >= width || y >= height) return;
  const size_t i = (static_cast<size_t>(y) * width + x) * 3;
  pixels[i] = r;
  pixels[i + 1] = g;
  pixels[i + 2] = b;
}

void RgbImage::rect(int x0, int y0, int x1, int y1, uint8_t r, uint8_t g,
                    uint8_t b, int thickness) {
  if (thickness < 1) thickness = 1;
  for (int t = 0; t < thickness; ++t) {
    for (int x = x0 + t; x <= x1 - t; ++x) {
      set(x, y0 + t, r, g, b);
      set(x, y1 - t, r, g, b);
    }
    for (int y = y0 + t; y <= y1 - t; ++y) {
      set(x0 + t, y, r, g, b);
      set(x1 - t, y, r, g, b);
    }
  }
}

namespace {

uint16_t read16(const uint8_t* p, bool little) {
  return little ? static_cast<uint16_t>(p[0] | (p[1] << 8))
                : static_cast<uint16_t>((p[0] << 8) | p[1]);
}

uint32_t read32(const uint8_t* p, bool little) {
  if (little) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
  }
  return (static_cast<uint32_t>(p[0]) << 24) |
         (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

/// Reads the EXIF orientation tag (0x0112) from a JPEG byte stream. Returns 1
/// when the tag is absent or the data is not a JPEG.
int exifOrientation(const uint8_t* data, size_t size) {
  if (data == nullptr || size < 4 || data[0] != 0xFF || data[1] != 0xD8) {
    return 1;
  }
  size_t offset = 2;
  while (offset + 4 <= size) {
    if (data[offset] != 0xFF) {
      ++offset;
      continue;
    }
    const uint8_t marker = data[offset + 1];
    if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
      offset += 2;
      continue;
    }
    if (marker == 0xD9 || marker == 0xDA) break;
    if (offset + 4 > size) break;
    const size_t length = (static_cast<size_t>(data[offset + 2]) << 8) |
                          data[offset + 3];
    if (length < 2 || offset + 2 + length > size) break;
    const uint8_t* segment = data + offset + 4;
    const size_t segmentSize = length - 2;
    if (marker == 0xE1 && segmentSize >= 6 &&
        std::memcmp(segment, "Exif\0\0", 6) == 0) {
      const uint8_t* tiff = segment + 6;
      const size_t tiffSize = segmentSize - 6;
      if (tiffSize < 8) return 1;
      const bool little = tiff[0] == 'I' && tiff[1] == 'I';
      if (!little && !(tiff[0] == 'M' && tiff[1] == 'M')) return 1;
      const uint32_t ifdOffset = read32(tiff + 4, little);
      // Subtraction form: ifdOffset + 2 wraps for a hostile 0xFFFFFFFF offset.
      if (ifdOffset > tiffSize || tiffSize - ifdOffset < 2) return 1;
      const uint16_t entries = read16(tiff + ifdOffset, little);
      const size_t entriesBytes = tiffSize - ifdOffset - 2;
      for (uint16_t i = 0; i < entries; ++i) {
        // i <= 65535, so i * 12 + 12 cannot overflow; the entry itself must fit.
        if (static_cast<size_t>(i) * 12 + 12 > entriesBytes) break;
        const size_t entry = ifdOffset + 2 + static_cast<size_t>(i) * 12;
        const uint16_t tag = read16(tiff + entry, little);
        if (tag != 0x0112) continue;
        const uint16_t type = read16(tiff + entry + 2, little);
        const uint32_t count = read32(tiff + entry + 4, little);
        if (type != 3 || count < 1) return 1;
        const uint16_t value = read16(tiff + entry + 8, little);
        return value >= 1 && value <= 8 ? value : 1;
      }
      return 1;
    }
    offset += 2 + length;
  }
  return 1;
}

GrayImage applyOrientation(const GrayImage& image, int orientation) {
  if (image.empty() || orientation <= 1 || orientation > 8) return image;
  const int w = image.width;
  const int h = image.height;
  const bool swap = orientation >= 5;
  GrayImage out(swap ? h : w, swap ? w : h, 255);
  for (int y = 0; y < out.height; ++y) {
    for (int x = 0; x < out.width; ++x) {
      int sx = x;
      int sy = y;
      switch (orientation) {
        case 2:
          sx = w - 1 - x;
          break;
        case 3:
          sx = w - 1 - x;
          sy = h - 1 - y;
          break;
        case 4:
          sy = h - 1 - y;
          break;
        case 5:
          sx = y;
          sy = x;
          break;
        case 6:
          sx = y;
          sy = h - 1 - x;
          break;
        case 7:
          sx = w - 1 - y;
          sy = h - 1 - x;
          break;
        case 8:
          sx = w - 1 - y;
          sy = x;
          break;
        default:
          break;
      }
      out.at(x, y) = image.at(sx, sy);
    }
  }
  return out;
}

}  // namespace

GrayImage loadImage(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("cannot open image: " + path);
  }
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)),
                                   std::istreambuf_iterator<char>());
  if (bytes.empty()) {
    throw std::runtime_error("empty image: " + path);
  }
  return decodeImage(bytes.data(), bytes.size());
}

GrayImage decodeImage(const uint8_t* data, size_t size) {
  // stbi takes an int length, and a null or empty buffer would be read anyway.
  if (data == nullptr || size == 0 ||
      size > static_cast<size_t>(std::numeric_limits<int>::max())) {
    throw std::runtime_error("cannot decode image from memory");
  }
  int w = 0;
  int h = 0;
  int channels = 0;
  stbi_uc* pixels = stbi_load_from_memory(data, static_cast<int>(size), &w, &h,
                                          &channels, 1);
  if (pixels == nullptr) {
    throw std::runtime_error("cannot decode image from memory");
  }
  // A decoder that reports a non-positive size decoded nothing; returning an
  // empty image is honest, where GrayImage(-1, -1) would wrap to a huge size.
  if (w <= 0 || h <= 0) {
    stbi_image_free(pixels);
    return GrayImage();
  }
  GrayImage image(w, h);
  std::copy(pixels, pixels + static_cast<size_t>(w) * h, image.pixels.begin());
  stbi_image_free(pixels);
  return applyOrientation(image, exifOrientation(data, size));
}

void savePng(const GrayImage& image, const std::string& path) {
  if (image.empty()) return;
  stbi_write_png(path.c_str(), image.width, image.height, 1,
                 image.pixels.data(), image.width);
}

void savePng(const RgbImage& image, const std::string& path) {
  if (image.width <= 0 || image.height <= 0) return;
  stbi_write_png(path.c_str(), image.width, image.height, 3,
                 image.pixels.data(), image.width * 3);
}

namespace {

void appendPngBytes(void* context, void* data, int size) {
  auto* out = static_cast<std::vector<uint8_t>*>(context);
  const auto* bytes = static_cast<const uint8_t*>(data);
  out->insert(out->end(), bytes, bytes + size);
}

}  // namespace

std::vector<uint8_t> encodePng(const GrayImage& image) {
  std::vector<uint8_t> out;
  if (image.empty()) return out;
  stbi_write_png_to_func(appendPngBytes, &out, image.width, image.height, 1,
                         image.pixels.data(), image.width);
  return out;
}

std::vector<uint8_t> encodePng(const RgbImage& image) {
  std::vector<uint8_t> out;
  if (image.width <= 0 || image.height <= 0) return out;
  stbi_write_png_to_func(appendPngBytes, &out, image.width, image.height, 3,
                         image.pixels.data(), image.width * 3);
  return out;
}

GrayImage downscaleToLongSide(const GrayImage& image, int longSide) {
  if (image.empty()) return image;
  const int longest = std::max(image.width, image.height);
  if (longSide <= 0 || longest <= longSide) return image;
  const double scale = static_cast<double>(longSide) / longest;
  const int w = std::max(1, static_cast<int>(std::lround(image.width * scale)));
  const int h = std::max(1, static_cast<int>(std::lround(image.height * scale)));
  GrayImage out(w, h, 255);
  // Area average: every destination pixel covers the source rectangle it
  // replaces, which avoids the aliasing a point sample would add to thin
  // strokes.
  for (int y = 0; y < h; ++y) {
    const int sy0 = y * image.height / h;
    const int sy1 = std::max(sy0 + 1, (y + 1) * image.height / h);
    for (int x = 0; x < w; ++x) {
      const int sx0 = x * image.width / w;
      const int sx1 = std::max(sx0 + 1, (x + 1) * image.width / w);
      double sum = 0.0;
      int count = 0;
      for (int sy = sy0; sy < sy1; ++sy) {
        for (int sx = sx0; sx < sx1; ++sx) {
          sum += image.at(sx, sy);
          ++count;
        }
      }
      out.at(x, y) = count > 0
                         ? static_cast<uint8_t>(std::lround(sum / count))
                         : image.at(sx0, sy0);
    }
  }
  return out;
}

}  // namespace infinit::scan
