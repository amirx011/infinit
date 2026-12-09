// Android latency bench for the scanner-v2 model.
//
// Not shipped, not wired into the app: it answers "how long does one reading
// take on an arm64 Android device" for the greedy decoder the spike settled
// on. The image is pre-resized to the model's 384x384 by the harness, so this
// measures normalize + encoder + decoder and nothing else; image decode and
// resize are cheap and get measured in the app once the engine is wired.
//
//   mfr_bench <encoder.onnx> <decoder.onnx> <image.rgb> [threads] [runs]
//
// Prints JSON with per-stage milliseconds and the token ids, so the harness
// can decode them with the real tokenizer and confirm the reading is sane.

#include <onnxruntime_cxx_api.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

constexpr int kWidth = 384;
constexpr int kHeight = 384;
constexpr int kMaxTokens = 96;
constexpr int64_t kEos = 2;
constexpr int64_t kStart = 2;

double nowMs() {
  using clock = std::chrono::steady_clock;
  return std::chrono::duration<double, std::milli>(clock::now().time_since_epoch()).count();
}

std::vector<uint8_t> readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "cannot open %s\n", path.c_str());
    std::exit(2);
  }
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// RGB uint8, HWC -> NCHW float, rescaled by 1/255 and normalised with 0.5/0.5
// (the model's DeiT preprocessor settings).
std::vector<float> toTensor(const std::vector<uint8_t>& rgb) {
  const size_t plane = static_cast<size_t>(kWidth) * kHeight;
  std::vector<float> out(3 * plane);
  if (rgb.size() < plane * 3) {
    std::fprintf(stderr, "image too short: %zu bytes\n", rgb.size());
    std::exit(2);
  }
  for (size_t i = 0; i < plane; ++i) {
    for (int c = 0; c < 3; ++c) {
      const float v = static_cast<float>(rgb[i * 3 + c]) / 255.0f;
      out[c * plane + i] = (v - 0.5f) / 0.5f;
    }
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(stderr, "usage: %s encoder.onnx decoder.onnx image.rgb [threads] [runs]\n", argv[0]);
    return 2;
  }
  const int threads = argc > 4 ? std::atoi(argv[4]) : 4;
  const int runs = argc > 5 ? std::atoi(argv[5]) : 2;
  const std::string ep = argc > 6 ? argv[6] : "cpu";

  Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "mfr_bench");
  Ort::SessionOptions opts;
  opts.SetIntraOpNumThreads(std::max(1, threads));
  opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
  // Provider names, not the legacy C helpers: the 1.32 shared library no
  // longer exports those, and this Android build ships XNNPACK but not NNAPI.
  if (ep == "xnnpack") {
    opts.AppendExecutionProvider("XNNPACK");
  }

  const double t0 = nowMs();
  Ort::Session encoder(env, argv[1], opts);
  const double loadEncoderMs = nowMs() - t0;
  const double t1 = nowMs();
  Ort::Session decoder(env, argv[2], opts);
  const double loadDecoderMs = nowMs() - t1;

  const std::vector<uint8_t> rgb = readFile(argv[3]);
  std::vector<float> pixels = toTensor(rgb);
  Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
  const std::array<int64_t, 4> imgShape{1, 3, kHeight, kWidth};

  const char* encIn[] = {"pixel_values"};
  const char* encOut[] = {"last_hidden_state"};
  const char* decIn[] = {"input_ids", "encoder_hidden_states"};
  const char* decOut[] = {"logits"};

  std::vector<int64_t> ids{static_cast<int64_t>(kStart)};
  double encodeMs = 0.0;
  double decodeMs = 0.0;
  int tokens = 0;

  for (int run = 0; run < std::max(1, runs); ++run) {
    ids.assign(1, kStart);
    tokens = 0;
    Ort::Value img = Ort::Value::CreateTensor<float>(
        mem, pixels.data(), pixels.size(), imgShape.data(), imgShape.size());

    const double te = nowMs();
    auto encOuts = encoder.Run(Ort::RunOptions{nullptr}, encIn, &img, 1, encOut, 1);
    encodeMs = nowMs() - te;

    const double td = nowMs();
    const auto encShape = encOuts[0].GetTensorTypeAndShapeInfo().GetShape();
    size_t encCount = 1;
    for (auto d : encShape) encCount *= static_cast<size_t>(d);
    for (int step = 0; step < kMaxTokens; ++step) {
      const std::array<int64_t, 2> idShape{1, static_cast<int64_t>(ids.size())};
      Ort::Value idTensor = Ort::Value::CreateTensor<int64_t>(
          mem, ids.data(), ids.size(), idShape.data(), idShape.size());
      Ort::Value encTensor = Ort::Value::CreateTensor<float>(
          mem, encOuts[0].GetTensorMutableData<float>(), encCount, encShape.data(), encShape.size());
      std::array<Ort::Value, 2> inputs{std::move(idTensor), std::move(encTensor)};

      auto outs = decoder.Run(Ort::RunOptions{nullptr}, decIn, inputs.data(), 2, decOut, 1);
      const auto logitsShape = outs[0].GetTensorTypeAndShapeInfo().GetShape();
      const size_t vocab = static_cast<size_t>(logitsShape.back());
      const size_t seq = static_cast<size_t>(logitsShape[1]);
      const float* row = outs[0].GetTensorData<float>() + (seq - 1) * vocab;
      size_t best = 0;
      for (size_t i = 1; i < vocab; ++i) {
        if (row[i] > row[best]) best = i;
      }
      ids.push_back(static_cast<int64_t>(best));
      if (static_cast<int64_t>(best) == kEos) break;
      tokens = step + 1;
    }
    decodeMs = nowMs() - td;
  }

  std::printf("{\"threads\":%d,\"runs\":%d,\"ep\":\"%s\",\"load_encoder_ms\":%.1f,\"load_decoder_ms\":%.1f,",
              threads, std::max(1, runs), ep.c_str(), loadEncoderMs, loadDecoderMs);
  std::printf("\"encode_ms\":%.1f,\"decode_ms\":%.1f,\"tokens\":%d,\"ids\":[", encodeMs, decodeMs,
              tokens);
  for (size_t i = 0; i < ids.size(); ++i) {
    std::printf("%s%lld", i ? "," : "", static_cast<long long>(ids[i]));
  }
  std::printf("]}\n");
  return 0;
}
