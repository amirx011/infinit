// Runs the ONNX formula recognizer on image files, outside the app.
//
//   mfr_engine <model_dir> <image>... [--top N] [--threads N]
//
// Prints one TSV row per image: path, timing, then "latex<TAB>confidence" for
// each candidate.  The spike in scanner/tools/mfr_spike/ is the Python
// reference; this tool exists to prove the C++ path gives the same readings.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

#include "image.hpp"
#include "onnx_engine.hpp"
#include "stb_image.h"

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr,
                 "usage: %s <model_dir> <image>... [--top N] [--threads N]\n",
                 argv[0]);
    return 2;
  }
  const std::string dir = argv[1];
  int top = 1;
  int threads = 4;
  std::vector<std::string> images;
  for (int i = 2; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--top" && i + 1 < argc) {
      top = std::atoi(argv[++i]);
    } else if (arg == "--threads" && i + 1 < argc) {
      threads = std::atoi(argv[++i]);
    } else {
      images.push_back(arg);
    }
  }
  if (images.empty()) {
    std::fprintf(stderr, "no images given\n");
    return 2;
  }

  infinit::scan::OnnxFormulaEngine engine;
  std::string error;
  if (!engine.load(dir, threads, error)) {
    std::fprintf(stderr, "model: %s\n", error.c_str());
    return 1;
  }

  int failed = 0;
  for (const std::string& path : images) {
    try {
      int width = 0;
      int height = 0;
      int channels = 0;
      unsigned char* raw = stbi_load(path.c_str(), &width, &height, &channels, 0);
      if (!raw || width <= 0 || height <= 0) {
        std::printf("%s\tERROR\tcannot decode\n", path.c_str());
        ++failed;
        continue;
      }
      infinit::scan::GrayImage image;
      image.width = width;
      image.height = height;
      image.pixels.assign(static_cast<size_t>(width) * height, 255);
      for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
          const unsigned char* px =
              raw + (static_cast<size_t>(y) * width + x) * channels;
          double luma = px[0];
          if (channels >= 3) {
            luma = 0.299 * px[0] + 0.587 * px[1] + 0.114 * px[2];
          }
          image.at(x, y) = static_cast<uint8_t>(
              std::min(255.0, std::max(0.0, luma + 0.5)));
        }
      }
      stbi_image_free(raw);
      infinit::scan::FormulaOptions options;
      options.topN = top;
      options.threads = threads;
      infinit::scan::FormulaTiming timing;
      const std::vector<infinit::scan::FormulaCandidate> candidates =
          engine.recognize(image, options, &timing);
      std::printf("%s\t%d\t%d\t%.1f\t%.1f\t%.1f", path.c_str(), image.width, image.height,
                  timing.preprocessMs, timing.encodeMs, timing.decodeMs);
      for (const auto& candidate : candidates) {
        std::printf("\t%.4f\t%s", candidate.confidence, candidate.latex.c_str());
      }
      std::printf("\n");
      if (candidates.empty()) ++failed;
    } catch (const std::exception& e) {
      std::printf("%s\tERROR\t%s\n", path.c_str(), e.what());
      ++failed;
    }
  }
  return failed ? 1 : 0;
}
