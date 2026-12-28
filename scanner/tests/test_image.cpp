// Image decoder/writer tests: EXIF orientation, hostile inputs, downscaling
// and PNG round-trips.  The baseline JPEG is assembled from standard segments
// so the orientation cases stay self-contained on a machine with no assets.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "image.hpp"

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

void put16(std::vector<uint8_t>& out, uint16_t value, bool little) {
  if (little) {
    out.push_back(static_cast<uint8_t>(value & 0xff));
    out.push_back(static_cast<uint8_t>(value >> 8));
  } else {
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value & 0xff));
  }
}

void put32(std::vector<uint8_t>& out, uint32_t value, bool little) {
  for (int i = 0; i < 4; ++i) {
    const int shift = little ? 8 * i : 24 - 8 * i;
    out.push_back(static_cast<uint8_t>((value >> shift) & 0xff));
  }
}

void appendSegment(std::vector<uint8_t>& jpeg, uint8_t marker,
                   const std::vector<uint8_t>& payload) {
  jpeg.push_back(0xff);
  jpeg.push_back(marker);
  const uint16_t length = static_cast<uint16_t>(payload.size() + 2);
  jpeg.push_back(static_cast<uint8_t>(length >> 8));
  jpeg.push_back(static_cast<uint8_t>(length & 0xff));
  jpeg.insert(jpeg.end(), payload.begin(), payload.end());
}

// Standard luminance AC Huffman symbols from ITU T.81 table K.5.
const uint8_t kAcSymbols[] = {
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0,
    0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
    0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
    0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
    0xf9, 0xfa,
};

std::vector<uint8_t> baseJpeg() {
  std::vector<uint8_t> jpeg = {0xff, 0xd8};  // SOI
  appendSegment(jpeg, 0xe0, {0x4a, 0x46, 0x49, 0x46, 0x00, 0x01,
                             0x01, 0x00, 0x00, 0x01, 0x00, 0x01,
                             0x00, 0x00});
  std::vector<uint8_t> dqt(65, 0x01);  // flat quantisation table
  dqt[0] = 0x00;
  appendSegment(jpeg, 0xdb, dqt);
  // 4x2, one component, 8-bit precision.
  appendSegment(jpeg, 0xc0,
                {0x08, 0x00, 0x02, 0x00, 0x04, 0x01, 0x01, 0x11, 0x00});
  std::vector<uint8_t> dc = {0x00};
  dc.insert(dc.end(), {0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0});
  for (int i = 0; i < 12; ++i) dc.push_back(static_cast<uint8_t>(i));
  appendSegment(jpeg, 0xc4, dc);
  std::vector<uint8_t> ac = {0x10};
  ac.insert(ac.end(), {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d});
  ac.insert(ac.end(), std::begin(kAcSymbols), std::end(kAcSymbols));
  appendSegment(jpeg, 0xc4, ac);
  appendSegment(jpeg, 0xda,
                {0x01, 0x01, 0x00, 0x00, 0x3f, 0x00});
  const uint8_t scan[] = {
      0xfd, 0x9b, 0xff, 0x00, 0x83, 0x7a, 0xbc, 0x1d, 0xe1, 0x1b, 0x8f,
      0xf8, 0x26, 0x7f, 0xc2, 0xf9, 0x6e, 0x3c, 0x2d, 0xe1, 0xc9, 0xe4,
      0x3a, 0xf6, 0xa7, 0x99, 0x26, 0xd0, 0xf4, 0xc9, 0x5c, 0xe7, 0xc3,
      0xbe, 0x12, 0x63, 0x97, 0x7b, 0x56, 0x63, 0x96, 0x66, 0x63, 0x93,
      0xc9, 0x24, 0xf5, 0x26, 0xbf,
  };
  jpeg.insert(jpeg.end(), std::begin(scan), std::end(scan));
  jpeg.push_back(0xff);
  jpeg.push_back(0xd9);  // EOI
  return jpeg;
}

std::vector<uint8_t> exifJpeg(const std::vector<uint8_t>& base, bool little,
                              uint16_t orientation,
                              uint32_t ifdOffset = 8) {
  std::vector<uint8_t> tiff;
  tiff.push_back(little ? 'I' : 'M');
  tiff.push_back(little ? 'I' : 'M');
  put16(tiff, 42, little);
  put32(tiff, ifdOffset, little);
  if (ifdOffset == 8) {
    put16(tiff, 1, little);  // one IFD entry
    put16(tiff, 0x0112, little);
    put16(tiff, 3, little);  // SHORT
    put32(tiff, 1, little);
    put16(tiff, orientation, little);
    put16(tiff, 0, little);
    put32(tiff, 0, little);  // no next IFD
  }
  std::vector<uint8_t> payload = {'E', 'x', 'i', 'f', 0, 0};
  payload.insert(payload.end(), tiff.begin(), tiff.end());
  std::vector<uint8_t> out = {base[0], base[1]};
  appendSegment(out, 0xe1, payload);
  out.insert(out.end(), base.begin() + 2, base.end());
  return out;
}

GrayImage expectedOrientation(const GrayImage& src, int orientation) {
  if (orientation <= 1) return src;
  const int w = src.width;
  const int h = src.height;
  const bool swap = orientation >= 5;
  GrayImage out(swap ? h : w, swap ? w : h, 0);
  for (int y = 0; y < out.height; ++y) {
    for (int x = 0; x < out.width; ++x) {
      int sx = x;
      int sy = y;
      switch (orientation) {
        case 2: sx = w - 1 - x; break;
        case 3: sx = w - 1 - x; sy = h - 1 - y; break;
        case 4: sy = h - 1 - y; break;
        case 5: sx = y; sy = x; break;
        case 6: sx = y; sy = h - 1 - x; break;
        case 7: sx = w - 1 - y; sy = h - 1 - x; break;
        case 8: sx = w - 1 - y; sy = x; break;
        default: break;
      }
      out.at(x, y) = src.at(sx, sy);
    }
  }
  return out;
}

bool sameImage(const GrayImage& a, const GrayImage& b) {
  return a.width == b.width && a.height == b.height && a.pixels == b.pixels;
}

bool hasPngSignature(const std::vector<uint8_t>& bytes) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
  return bytes.size() >= 8 &&
         std::memcmp(bytes.data(), sig, sizeof sig) == 0;
}

void testExifOrientations() {
  const std::vector<uint8_t> base = baseJpeg();
  const GrayImage decoded = decodeImage(base.data(), base.size());
  check("baseline JPEG dimensions", decoded.width == 4 && decoded.height == 2,
        std::to_string(decoded.width) + "x" + std::to_string(decoded.height));
  check("baseline JPEG has distinct pixels",
        decoded.at(0, 0) != decoded.at(1, 0) &&
            decoded.at(1, 0) != decoded.at(2, 0) &&
            decoded.at(2, 0) != decoded.at(3, 0));

  for (bool little : {true, false}) {
    for (uint16_t orientation = 1; orientation <= 8; ++orientation) {
      const std::vector<uint8_t> jpeg =
          exifJpeg(base, little, orientation);
      const GrayImage got = decodeImage(jpeg.data(), jpeg.size());
      const GrayImage want = expectedOrientation(decoded, orientation);
      const std::string label =
          std::string(little ? "II" : "MM") + " orientation " +
          std::to_string(orientation);
      check(label, sameImage(got, want),
            std::to_string(got.width) + "x" + std::to_string(got.height));
    }
  }
}

void testHostileImageInputs() {
  const std::vector<uint8_t> base = baseJpeg();
  const GrayImage decoded = decodeImage(base.data(), base.size());

  {
    const std::vector<uint8_t> jpeg = exifJpeg(base, true, 6, 0xFFFFFFFFu);
    const GrayImage got = decodeImage(jpeg.data(), jpeg.size());
    check("overflowing EXIF IFD offset falls back to identity",
          sameImage(got, decoded));
  }
  {
    const std::vector<uint8_t> jpeg = exifJpeg(base, false, 6, 0xFFFFFFF0u);
    const GrayImage got = decodeImage(jpeg.data(), jpeg.size());
    check("near-overflow EXIF IFD offset falls back to identity",
          sameImage(got, decoded));
  }
  {
    // Truncated APP1: declared length runs past the end of the buffer.
    const std::vector<uint8_t> truncated = {
        0xff, 0xd8, 0xff, 0xe1, 0x00, 0x40, 'E', 'x',
        'i', 'f', 0x00, 0x00, 'I', 'I', 42, 0x00};
    bool threw = false;
    try {
      (void)decodeImage(truncated.data(), truncated.size());
    } catch (const std::runtime_error&) {
      threw = true;
    }
    check("truncated APP1 is rejected without reading past EOF", threw);
  }
  {
    std::vector<uint8_t> corrupt(64);
    for (size_t i = 0; i < corrupt.size(); ++i)
      corrupt[i] = static_cast<uint8_t>((i * 37 + 11) & 0xff);
    bool threw = false;
    try {
      (void)decodeImage(corrupt.data(), corrupt.size());
    } catch (const std::runtime_error&) {
      threw = true;
    }
    check("corrupted image bytes are rejected", threw);
  }
  {
    const std::vector<uint8_t> truncated(base.begin(), base.begin() + 8);
    bool threw = false;
    try {
      (void)decodeImage(truncated.data(), truncated.size());
    } catch (const std::runtime_error&) {
      threw = true;
    }
    check("truncated baseline JPEG is rejected", threw);
  }
  {
    bool threwNull = false;
    try {
      (void)decodeImage(nullptr, 0);
    } catch (const std::runtime_error&) {
      threwNull = true;
    }
    uint8_t dummy = 0;
    bool threwZero = false;
    try {
      (void)decodeImage(&dummy, 0);
    } catch (const std::runtime_error&) {
      threwZero = true;
    }
    check("null image input is rejected", threwNull);
    check("zero-byte image input is rejected", threwZero);
  }
  {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "infinit_scanner_empty_image.png";
    std::ofstream(path, std::ios::binary | std::ios::trunc).close();
    bool threw = false;
    try {
      (void)loadImage(path.string());
    } catch (const std::runtime_error&) {
      threw = true;
    }
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    check("empty image file is rejected", threw);
  }
}

void testDownscaleExtremes() {
  {
    const GrayImage tall(1, 1000, 77);
    const GrayImage d = downscaleToLongSide(tall, 10);
    check("downscale 1x1000 preserves aspect ratio",
          d.width == 1 && d.height == 10,
          std::to_string(d.width) + "x" + std::to_string(d.height));
    bool all = !d.pixels.empty();
    for (uint8_t v : d.pixels) all = all && v == 77;
    check("downscale 1x1000 averages uniformly", all);
    const GrayImage one = downscaleToLongSide(tall, 1);
    check("downscale 1x1000 to 1x1", one.width == 1 && one.height == 1 &&
                                           one.pixels[0] == 77);
    check("downscale never upscales", downscaleToLongSide(tall, 4096).height ==
                                          1000);
  }
  {
    const GrayImage wide(1000, 1, 88);
    const GrayImage d = downscaleToLongSide(wide, 20);
    check("downscale 1000x1 preserves aspect ratio",
          d.width == 20 && d.height == 1,
          std::to_string(d.width) + "x" + std::to_string(d.height));
    bool all = !d.pixels.empty();
    for (uint8_t v : d.pixels) all = all && v == 88;
    check("downscale 1000x1 averages uniformly", all);
    const GrayImage one = downscaleToLongSide(wide, 1);
    check("downscale 1000x1 to 1x1", one.width == 1 && one.height == 1 &&
                                           one.pixels[0] == 88);
  }
  {
    const GrayImage small(3, 2, 5);
    check("non-positive long side is a no-op",
          sameImage(downscaleToLongSide(small, 0), small) &&
              sameImage(downscaleToLongSide(small, -7), small));
    check("small image is returned unchanged",
          sameImage(downscaleToLongSide(small, 10), small));
  }
  {
    const GrayImage empty;
    check("empty image downscale stays empty",
          downscaleToLongSide(empty, 16).empty());
  }
}

void testPngRoundTrip() {
  {
    GrayImage minimal(1, 1, 42);
    const std::vector<uint8_t> png = encodePng(minimal);
    check("minimal PNG has signature", hasPngSignature(png));
    const GrayImage back = decodeImage(png.data(), png.size());
    check("minimal PNG round-trip", sameImage(back, minimal));
  }
  {
    GrayImage image(3, 2, 0);
    const uint8_t values[] = {0, 50, 100, 150, 200, 255};
    image.pixels.assign(std::begin(values), std::end(values));
    const std::vector<uint8_t> png = encodePng(image);
    check("gradient PNG has signature", hasPngSignature(png));
    const GrayImage back = decodeImage(png.data(), png.size());
    check("gradient PNG round-trip", sameImage(back, image));
  }
  {
    const GrayImage source(100, 50, 120);
    const GrayImage scaled = downscaleToLongSide(source, 20);
    const std::vector<uint8_t> png = encodePng(scaled);
    check("downscaled PNG has signature", hasPngSignature(png));
    const GrayImage back = decodeImage(png.data(), png.size());
    check("downscaled PNG round-trip", sameImage(back, scaled));
  }
  {
    const GrayImage empty_gray;
    check("empty gray image encodes to no bytes",
          encodePng(empty_gray).empty());
    const RgbImage empty_rgb;
    check("empty RGB image encodes to no bytes", encodePng(empty_rgb).empty());
    RgbImage rgb(2, 2, 10, 20, 30);
    rgb.set(1, 1, 200, 100, 50);
    const std::vector<uint8_t> png = encodePng(rgb);
    check("RGB PNG has signature", hasPngSignature(png));
    const GrayImage decoded = decodeImage(png.data(), png.size());
    check("RGB PNG decodes to grayscale dimensions",
          decoded.width == 2 && decoded.height == 2);
  }
}

}  // namespace

int main() {
  testExifOrientations();
  testHostileImageInputs();
  testDownscaleExtremes();
  testPngRoundTrip();
  std::cout << (failures == 0 ? "ok\n"
                              : "failures: " + std::to_string(failures) + "\n");
  return failures == 0 ? 0 : 1;
}
