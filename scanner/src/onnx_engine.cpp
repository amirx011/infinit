#include "onnx_engine.hpp"

#include <algorithm>
#include <atomic>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <onnxruntime_cxx_api.h>

#include "tokenizer.hpp"

namespace infinit::scan {
namespace {

constexpr int kStart = 2;  // </s> doubles as the decoder start token
constexpr int kEnd = 2;
constexpr int kPad = 0;
constexpr int kDefaultSize = 384;

double nowMs() {
  using clock = std::chrono::steady_clock;
  return std::chrono::duration<double, std::milli>(
             clock::now().time_since_epoch())
      .count();
}

std::string joinPath(const std::string& a, const std::string& b) {
  if (a.empty()) return b;
  const char last = a.back();
  if (last == '/' || last == '\\') return a + b;
  return a + "/" + b;
}

bool fileExists(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return f.good();
}

struct Tap {
  int index;
  double weight;
};

// One row of the resampling matrix as a short tap list (four taps, clamped and
// merged).  Matches preprocess_ref.py, the reference used by the spike.
std::vector<Tap> taps(int outSize, int inSize) {
  std::vector<Tap> all;
  all.reserve(static_cast<size_t>(outSize) * 4);
  const double scale = static_cast<double>(inSize) / static_cast<double>(outSize);
  for (int i = 0; i < outSize; ++i) {
    const double centre = (static_cast<double>(i) + 0.5) * scale - 0.5;
    const int base = static_cast<int>(std::floor(centre));
    Tap local[4];
    double total = 0.0;
    for (int k = 0; k < 4; ++k) {
      const int src = base - 1 + k;
      const double x = std::fabs(centre - static_cast<double>(src));
      double c = 0.0;
      if (x <= 1.0) {
        c = 1.5 * x * x * x - 2.5 * x * x + 1.0;
      } else if (x < 2.0) {
        c = -0.5 * x * x * x + 2.5 * x * x - 4.0 * x + 2.0;
      }
      local[k] = {std::min(std::max(src, 0), inSize - 1), c};
      total += c;
    }
    if (total != 0.0) {
      for (const Tap& t : local) all.push_back({t.index, t.weight / total});
    } else {
      const int clamped = std::min(std::max(base, 0), inSize - 1);
      all.push_back({clamped, 1.0});
      all.push_back({clamped, 0.0});
      all.push_back({clamped, 0.0});
      all.push_back({clamped, 0.0});
    }
  }
  return all;
}

// Cubic resampling to `size` x `size`, grayscale replicated into three
// channels, then (value/255 - 0.5) / 0.5, the model's own rescale/mean/std.
std::vector<float> preprocess(const GrayImage& image, int size) {
  const int w = image.width;
  const int h = image.height;
  if (w <= 0 || h <= 0 || static_cast<size_t>(w) * h != image.pixels.size()) {
    return {};
  }

  const std::vector<Tap> wx = taps(size, w);
  const std::vector<Tap> wy = taps(size, h);

  std::vector<double> tmp(static_cast<size_t>(h) * static_cast<size_t>(size),
                          0.0);
  for (int y = 0; y < h; ++y) {
    const uint8_t* row =
        image.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(w);
    double* out = tmp.data() + static_cast<size_t>(y) * static_cast<size_t>(size);
    for (int x = 0; x < size; ++x) {
      double acc = 0.0;
      for (int k = 0; k < 4; ++k) {
        const Tap& t = wx[static_cast<size_t>(x) * 4 + static_cast<size_t>(k)];
        acc += static_cast<double>(row[t.index]) * t.weight;
      }
      out[x] = acc;
    }
  }

  const size_t plane = static_cast<size_t>(size) * static_cast<size_t>(size);
  std::vector<float> data(plane * 3, 0.0f);
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      double acc = 0.0;
      for (int k = 0; k < 4; ++k) {
        const Tap& t = wy[static_cast<size_t>(y) * 4 + static_cast<size_t>(k)];
        acc += tmp[static_cast<size_t>(t.index) * static_cast<size_t>(size) +
                   static_cast<size_t>(x)] *
               t.weight;
      }
      const double v = (acc / 255.0 - 0.5) / 0.5;
      const float f = static_cast<float>(v);
      const size_t at = static_cast<size_t>(y) * static_cast<size_t>(size) +
                        static_cast<size_t>(x);
      data[at] = f;
      data[plane + at] = f;
      data[2 * plane + at] = f;
    }
  }
  return data;
}

struct TensorBuf {
  std::vector<float> data;
  std::vector<int64_t> shape;
};

using KvCache = std::vector<TensorBuf>;

struct Beam {
  std::vector<int> ids;
  double logp = 0.0;
  /// Present key/value tensors after this prefix. Empty until the decoder has
  /// run once; shared between candidates that grew from the same parent.
  std::shared_ptr<const KvCache> cache;
};

bool maskedToken(int id, int vocab) {
  return id == kPad || id == 1 /* <s> */ || id == 3 /* <unk> */ ||
         id == 4 /* <mask> */ || id < 0 || id >= vocab;
}

double normalised(const Beam& beam) {
  const double tokens = std::max<size_t>(1, beam.ids.size() - 1);
  return beam.logp / std::pow(tokens, 0.6);
}

// log-softmax of one row; returns the log probability of `picked`.
double stepLogProb(const float* row, int vocab, int picked) {
  float maxValue = -std::numeric_limits<float>::infinity();
  for (int i = 0; i < vocab; ++i) maxValue = std::max(maxValue, row[i]);
  double sum = 0.0;
  for (int i = 0; i < vocab; ++i) {
    sum += std::exp(static_cast<double>(row[i]) - static_cast<double>(maxValue));
  }
  return static_cast<double>(row[picked]) - static_cast<double>(maxValue) -
         std::log(sum);
}

std::string trim(std::string s) {
  size_t b = 0;
  size_t e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

// One environment for the whole process: ORT keeps global thread pools and
// telemetry inside it, and creating a second one per engine instance is both
// wasteful and a source of backend warnings.
Ort::Env& sharedOrtEnv() {
  static Ort::Env env{ORT_LOGGING_LEVEL_WARNING, "infinit-scan"};
  return env;
}

}  // namespace

struct OnnxFormulaEngine::Impl {
  std::unique_ptr<Ort::Session> encoder;
  std::unique_ptr<Ort::Session> decoder;
  Tokenizer tokenizer;

  std::string encoderInput;
  std::string encoderOutput;
  std::string decoderIds;
  std::string decoderHidden;

  // KV cache metadata. `cacheSupported` stays false for a plain
  // decoder_model.onnx, which keeps the original full-prefix path.
  bool cacheSupported = false;
  // The C ABI may step the same loaded engine from more than one thread, so a
  // fallback discovered on one thread must not race a read on another.
  std::atomic<bool> cacheDisabled{false};
  std::string decoderBranch;
  std::vector<std::string> decoderInputNames;
  std::vector<std::string> decoderOutputNames;
  std::vector<std::string> cacheInputNames;
  std::vector<std::string> cacheOutputNames;
  std::vector<bool> cacheIsEncoder;
  std::vector<std::vector<int64_t>> cacheInputShapes;
  std::vector<size_t> cacheOutputIndex;
  size_t logitsOutputIndex = 0;

  int inputSize = kDefaultSize;
  int startId = kStart;
  int endId = kEnd;
  int vocab = 0;

  std::vector<float> encode(const std::vector<float>& pixels, int size,
                            std::vector<int64_t>* shapeOut) {
    Ort::MemoryInfo mem =
        Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    std::array<int64_t, 4> shape{1, 3, size, size};
    Ort::Value input = Ort::Value::CreateTensor<float>(
        mem, const_cast<float*>(pixels.data()), pixels.size(), shape.data(),
        shape.size());
    const char* inNames[] = {encoderInput.c_str()};
    const char* outNames[] = {encoderOutput.c_str()};
    std::vector<Ort::Value> outputs =
        encoder->Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
    if (outputs.empty()) {
      throw std::runtime_error("the encoder produced no output");
    }
    const auto info = outputs[0].GetTensorTypeAndShapeInfo();
    *shapeOut = info.GetShape();
    const float* data = outputs[0].GetTensorData<float>();
    const size_t count = info.GetElementCount();
    return std::vector<float>(data, data + count);
  }

  std::vector<Beam> step(const std::vector<float>& hidden,
                         const std::vector<int64_t>& hiddenShape,
                         const std::vector<Beam>& beams, int width,
                         const std::atomic<bool>* cancel) {
    if (cacheSupported &&
        !cacheDisabled.load(std::memory_order_relaxed)) {
      try {
        return stepCached(hidden, hiddenShape, beams, width, cancel);
      } catch (const std::exception&) {
        // A merged model whose cache shapes differ from the export convention
        // must not break recognition. Disable the cache for this session and
        // let the full-prefix path answer.
        cacheDisabled.store(true, std::memory_order_relaxed);
      }
    }
    return stepFull(hidden, hiddenShape, beams, width, cancel);
  }

  /// Expands the logits of every live beam into its `width` best continuations.
  /// `rowsPerBeam` is the full prefix length without a cache and 1 with one.
  std::vector<Beam> expand(
      const std::vector<Beam>& beams, const float* logits, int rowsPerBeam,
      int width, const std::vector<std::shared_ptr<const KvCache>>& caches) {
    const int batch = static_cast<int>(beams.size());
    struct Scored {
      Beam beam;
      int token = 0;
    };
    std::vector<Scored> candidates;
    candidates.reserve(static_cast<size_t>(batch) * static_cast<size_t>(width));
    for (int r = 0; r < batch; ++r) {
      const float* row =
          logits + (static_cast<size_t>(r) * static_cast<size_t>(rowsPerBeam) +
                    static_cast<size_t>(rowsPerBeam - 1)) *
                       static_cast<size_t>(vocab);
      // Pick the `width` best tokens of this row without a full sort.
      std::vector<int> best;
      best.reserve(static_cast<size_t>(width));
      for (int i = 0; i < width; ++i) best.push_back(-1);
      auto worse = [&](int a, int b) {
        if (a < 0) return true;
        return row[a] < row[b];
      };
      for (int token = 0; token < vocab; ++token) {
        if (maskedToken(token, vocab)) continue;
        // Insertion into a short descending list.
        int at = static_cast<int>(best.size());
        while (at > 0 && worse(best[static_cast<size_t>(at - 1)], token)) --at;
        if (at < static_cast<int>(best.size())) {
          for (int k = static_cast<int>(best.size()) - 1; k > at; --k) {
            best[static_cast<size_t>(k)] = best[static_cast<size_t>(k - 1)];
          }
          best[static_cast<size_t>(at)] = token;
        }
      }
      for (int token : best) {
        if (token < 0) continue;
        Scored s;
        s.beam = beams[static_cast<size_t>(r)];
        s.token = token;
        s.beam.logp += stepLogProb(row, vocab, token);
        s.beam.ids.push_back(token);
        // Every continuation from one parent shares the same prefix cache.
        s.beam.cache = caches.empty() ? nullptr : caches[static_cast<size_t>(r)];
        candidates.push_back(std::move(s));
      }
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const Scored& a, const Scored& b) {
                return normalised(a.beam) > normalised(b.beam);
              });
    std::vector<Beam> next;
    next.reserve(candidates.size());
    for (Scored& candidate : candidates) {
      next.push_back(std::move(candidate.beam));
    }
    return next;
  }

  /// Original path: the whole prefix is sent every step. Works for any
  /// decoder export, cached or not, and is the permanent fallback.
  std::vector<Beam> stepFull(const std::vector<float>& hidden,
                             const std::vector<int64_t>& hiddenShape,
                             const std::vector<Beam>& beams, int width,
                             const std::atomic<bool>* cancel) {
    if (cancel && cancel->load()) return {};
    const int batch = static_cast<int>(beams.size());
    const int length = static_cast<int>(beams.front().ids.size());
    for (const Beam& b : beams) {
      if (static_cast<int>(b.ids.size()) != length) {
        throw std::runtime_error("beam lengths diverged");
      }
    }
    std::vector<int64_t> ids(static_cast<size_t>(batch) *
                             static_cast<size_t>(length));
    for (int r = 0; r < batch; ++r) {
      for (int t = 0; t < length; ++t) {
        ids[static_cast<size_t>(r) * static_cast<size_t>(length) +
            static_cast<size_t>(t)] = beams[static_cast<size_t>(r)].ids[static_cast<size_t>(t)];
      }
    }

    // The decoder recomputes the prefix for every beam, so the encoder state
    // is repeated to match the batch.
    const int64_t seq = hiddenShape.size() > 1 ? hiddenShape[1] : 0;
    const int64_t dim = hiddenShape.size() > 2 ? hiddenShape[2] : 0;
    if (seq <= 0 || dim <= 0) {
      throw std::runtime_error("unexpected encoder output shape");
    }
    std::vector<float> repeated(hidden.size() * static_cast<size_t>(batch));
    for (int r = 0; r < batch; ++r) {
      std::copy(hidden.begin(), hidden.end(),
                repeated.begin() + static_cast<size_t>(r) * hidden.size());
    }

    Ort::MemoryInfo mem =
        Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    std::array<int64_t, 2> idShape{batch, length};
    std::array<int64_t, 3> hiddenTensorShape{batch, seq, dim};
    Ort::Value idTensor = Ort::Value::CreateTensor<int64_t>(
        mem, ids.data(), ids.size(), idShape.data(), idShape.size());
    Ort::Value hiddenTensor = Ort::Value::CreateTensor<float>(
        mem, repeated.data(), repeated.size(), hiddenTensorShape.data(),
        hiddenTensorShape.size());

    const char* inNames[] = {decoderIds.c_str(), decoderHidden.c_str()};
    const char* outNames[] = {decoderOutputNames[logitsOutputIndex].c_str()};
    Ort::Value inputs[] = {std::move(idTensor), std::move(hiddenTensor)};
    std::vector<Ort::Value> outputs =
        decoder->Run(Ort::RunOptions{nullptr}, inNames, inputs, 2, outNames, 1);
    if (outputs.empty()) {
      throw std::runtime_error("the decoder produced no output");
    }
    const auto info = outputs[0].GetTensorTypeAndShapeInfo();
    const std::vector<int64_t> logitsShape = info.GetShape();
    if (logitsShape.size() != 3 ||
        logitsShape[1] != static_cast<int64_t>(length) ||
        logitsShape[2] != static_cast<int64_t>(vocab)) {
      throw std::runtime_error("unexpected decoder output shape");
    }
    return expand(beams, outputs[0].GetTensorData<float>(), length, width, {});
  }

  /// Cached path for `decoder_model_merged.onnx` with `use_cache_branch`:
  /// step 0 sends the prefix and returns `present.*`, later steps send one
  /// token plus `past_key_values.*`, turning the decode from O(T^2) into O(T).
  std::vector<Beam> stepCached(const std::vector<float>& hidden,
                               const std::vector<int64_t>& hiddenShape,
                               const std::vector<Beam>& beams, int width,
                               const std::atomic<bool>* cancel) {
    if (cancel && cancel->load()) return {};
    const int batch = static_cast<int>(beams.size());
    const int length = static_cast<int>(beams.front().ids.size());
    const bool havePast = beams.front().cache != nullptr;
    for (const Beam& b : beams) {
      if (static_cast<int>(b.ids.size()) != length) {
        throw std::runtime_error("beam lengths diverged");
      }
      if ((b.cache != nullptr) != havePast) {
        throw std::runtime_error("beam caches diverged");
      }
    }
    const int tokenCols = havePast ? 1 : length;

    std::vector<int64_t> ids(static_cast<size_t>(batch) *
                             static_cast<size_t>(tokenCols));
    for (int r = 0; r < batch; ++r) {
      if (havePast) {
        ids[static_cast<size_t>(r)] = beams[static_cast<size_t>(r)].ids.back();
      } else {
        for (int t = 0; t < length; ++t) {
          ids[static_cast<size_t>(r) * static_cast<size_t>(length) +
              static_cast<size_t>(t)] =
              beams[static_cast<size_t>(r)].ids[static_cast<size_t>(t)];
        }
      }
    }

    const int64_t seq = hiddenShape.size() > 1 ? hiddenShape[1] : 0;
    const int64_t dim = hiddenShape.size() > 2 ? hiddenShape[2] : 0;
    if (seq <= 0 || dim <= 0) {
      throw std::runtime_error("unexpected encoder output shape");
    }
    std::vector<float> repeated(hidden.size() * static_cast<size_t>(batch));
    for (int r = 0; r < batch; ++r) {
      std::copy(hidden.begin(), hidden.end(),
                repeated.begin() + static_cast<size_t>(r) * hidden.size());
    }

    Ort::MemoryInfo mem =
        Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    std::array<int64_t, 2> idShape{batch, tokenCols};
    std::array<int64_t, 3> hiddenTensorShape{batch, seq, dim};
    Ort::Value idTensor = Ort::Value::CreateTensor<int64_t>(
        mem, ids.data(), ids.size(), idShape.data(), idShape.size());
    Ort::Value hiddenTensor = Ort::Value::CreateTensor<float>(
        mem, repeated.data(), repeated.size(), hiddenTensorShape.data(),
        hiddenTensorShape.size());
    bool useCache = havePast;
    std::array<int64_t, 1> flagShape{1};
    Ort::Value flagTensor = Ort::Value::CreateTensor<bool>(
        mem, &useCache, 1, flagShape.data(), flagShape.size());

    // Backing stores for the past tensors; ORT reads them until Run returns.
    std::vector<std::vector<float>> owned;
    owned.reserve(cacheInputNames.size());
    std::vector<Ort::Value> inputs;
    inputs.reserve(decoderInputNames.size());
    size_t pastSlot = 0;
    for (const std::string& name : decoderInputNames) {
      if (name == decoderIds) {
        inputs.push_back(std::move(idTensor));
      } else if (name == decoderHidden) {
        inputs.push_back(std::move(hiddenTensor));
      } else if (name == decoderBranch) {
        inputs.push_back(std::move(flagTensor));
      } else {
        if (pastSlot >= cacheInputNames.size()) {
          throw std::runtime_error("unexpected decoder cache input");
        }
        std::vector<int64_t> shape = cacheInputShapes[pastSlot];
        shape[0] = batch;
        if (havePast) {
          const TensorBuf& first = beams.front().cache->at(pastSlot);
          const size_t per = first.data.size();
          shape = first.shape;
          shape[0] = batch;
          std::vector<float> buf;
          buf.reserve(per * static_cast<size_t>(batch));
          for (const Beam& b : beams) {
            const TensorBuf& tensor = b.cache->at(pastSlot);
            if (tensor.shape != first.shape || tensor.data.size() != per) {
              throw std::runtime_error("beam cache shapes diverged");
            }
            buf.insert(buf.end(), tensor.data.begin(), tensor.data.end());
          }
          owned.push_back(std::move(buf));
          inputs.push_back(Ort::Value::CreateTensor<float>(
              mem, owned.back().data(), owned.back().size(), shape.data(),
              shape.size()));
        } else {
          shape[2] = 0;
          owned.emplace_back(1, 0.0f);
          inputs.push_back(Ort::Value::CreateTensor<float>(
              mem, owned.back().data(), 0, shape.data(), shape.size()));
        }
        ++pastSlot;
      }
    }
    if (pastSlot != cacheInputNames.size()) {
      throw std::runtime_error("decoder cache inputs missing");
    }

    std::vector<const char*> inPtrs;
    inPtrs.reserve(decoderInputNames.size());
    for (const std::string& name : decoderInputNames) inPtrs.push_back(name.c_str());
    std::vector<const char*> outPtrs;
    outPtrs.reserve(decoderOutputNames.size());
    for (const std::string& name : decoderOutputNames) outPtrs.push_back(name.c_str());

    std::vector<Ort::Value> outputs = decoder->Run(
        Ort::RunOptions{nullptr}, inPtrs.data(), inputs.data(), inputs.size(),
        outPtrs.data(), outPtrs.size());
    if (outputs.size() <= logitsOutputIndex) {
      throw std::runtime_error("the decoder produced no logits");
    }
    const auto logitsInfo =
        outputs[logitsOutputIndex].GetTensorTypeAndShapeInfo();
    const std::vector<int64_t> logitsShape = logitsInfo.GetShape();
    const int rowsPerBeam = havePast ? 1 : length;
    if (logitsShape.size() != 3 ||
        logitsShape[0] != static_cast<int64_t>(batch) ||
        logitsShape[1] != static_cast<int64_t>(rowsPerBeam) ||
        logitsShape[2] != static_cast<int64_t>(vocab)) {
      throw std::runtime_error("unexpected decoder output shape");
    }

    std::vector<std::shared_ptr<const KvCache>> nextCaches(
        static_cast<size_t>(batch));
    for (int r = 0; r < batch; ++r) {
      auto cache = std::make_shared<KvCache>();
      cache->resize(cacheInputNames.size());
      for (size_t slot = 0; slot < cacheInputNames.size(); ++slot) {
        if (havePast && cacheIsEncoder[slot]) {
          // Encoder keys/values never change once step 0 computed them.
          cache->at(slot) = beams[static_cast<size_t>(r)].cache->at(slot);
          continue;
        }
        const size_t outIndex = cacheOutputIndex[slot];
        if (outIndex >= outputs.size()) {
          throw std::runtime_error("the decoder omitted a present tensor");
        }
        const auto info = outputs[outIndex].GetTensorTypeAndShapeInfo();
        TensorBuf tensor;
        tensor.shape = info.GetShape();
        if (tensor.shape.empty() ||
            tensor.shape[0] != static_cast<int64_t>(batch)) {
          throw std::runtime_error("unexpected present tensor shape");
        }
        tensor.shape[0] = 1;
        const size_t per = info.GetElementCount() / static_cast<size_t>(batch);
        const float* data = outputs[outIndex].GetTensorData<float>();
        tensor.data.assign(data + static_cast<size_t>(r) * per,
                           data + static_cast<size_t>(r + 1) * per);
        cache->at(slot) = std::move(tensor);
      }
      nextCaches[static_cast<size_t>(r)] = std::move(cache);
    }

    return expand(beams, outputs[logitsOutputIndex].GetTensorData<float>(),
                  rowsPerBeam, width, nextCaches);
  }
};

OnnxFormulaEngine::OnnxFormulaEngine() = default;
OnnxFormulaEngine::~OnnxFormulaEngine() = default;

bool OnnxFormulaEngine::ready() const { return ready_; }
const std::string& OnnxFormulaEngine::dir() const { return dir_; }

bool OnnxFormulaEngine::load(const std::string& dir, int threads,
                             std::string& error) {
  ready_ = false;
  impl_.reset();
  if (dir.empty()) {
    error = "no model directory given";
    return false;
  }
  const std::string encoderPath = joinPath(dir, "encoder_model.onnx");
  const std::string decoderPath = joinPath(dir, "decoder_model.onnx");
  const std::string vocabPath = joinPath(dir, "vocab.txt");
  for (const std::string* path : {&encoderPath, &decoderPath, &vocabPath}) {
    if (!fileExists(*path)) {
      error = "model file missing: " + *path;
      return false;
    }
  }

  try {
    auto impl = std::make_unique<Impl>();
    if (!impl->tokenizer.load(vocabPath, error)) return false;
    impl->vocab = impl->tokenizer.size();

    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(std::max(1, threads));
    options.SetGraphOptimizationLevel(
        GraphOptimizationLevel::ORT_ENABLE_ALL);
    options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
    impl->encoder = std::make_unique<Ort::Session>(sharedOrtEnv(), encoderPath.c_str(),
                                                   options);
    impl->decoder = std::make_unique<Ort::Session>(sharedOrtEnv(), decoderPath.c_str(),
                                                   options);

    Ort::AllocatorWithDefaultOptions allocator;
    impl->encoderInput =
        impl->encoder->GetInputNameAllocated(0, allocator).get();
    impl->encoderOutput =
        impl->encoder->GetOutputNameAllocated(0, allocator).get();
    const auto inputInfo =
        impl->encoder->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo();
    const std::vector<int64_t> inputShape = inputInfo.GetShape();
    if (inputShape.size() == 4 && inputShape[2] > 0) {
      impl->inputSize = static_cast<int>(inputShape[2]);
    }

    const size_t decoderInputs = impl->decoder->GetInputCount();
    std::vector<std::string> pastNames;
    std::vector<size_t> pastIndices;
    for (size_t i = 0; i < decoderInputs; ++i) {
      const std::string name =
          impl->decoder->GetInputNameAllocated(i, allocator).get();
      impl->decoderInputNames.push_back(name);
      if (name == "input_ids") impl->decoderIds = name;
      if (name == "encoder_hidden_states") impl->decoderHidden = name;
      if (name == "use_cache_branch") impl->decoderBranch = name;
      if (name.rfind("past_key_values.", 0) == 0) {
        pastNames.push_back(name);
        pastIndices.push_back(i);
      }
    }
    if (impl->decoderIds.empty() || impl->decoderHidden.empty()) {
      error = "decoder needs input_ids and encoder_hidden_states";
      return false;
    }
    for (size_t i = 0; i < impl->decoder->GetOutputCount(); ++i) {
      const std::string name =
          impl->decoder->GetOutputNameAllocated(i, allocator).get();
      impl->decoderOutputNames.push_back(name);
      if (name == "logits") impl->logitsOutputIndex = i;
    }
    if (impl->decoderOutputNames.empty()) {
      error = "decoder produced no outputs";
      return false;
    }

    // A merged export advertises `use_cache_branch` and one past/present pair
    // per layer. Anything else keeps the plain full-prefix decoder, so the
    // shipped model is unaffected.
    bool kv = !impl->decoderBranch.empty() && !pastNames.empty();
    const std::string pastPrefix = "past_key_values.";
    for (size_t k = 0; k < pastNames.size() && kv; ++k) {
      const std::string suffix = pastNames[k].substr(pastPrefix.size());
      const std::string want = "present." + suffix;
      size_t at = impl->decoderOutputNames.size();
      for (size_t i = 0; i < impl->decoderOutputNames.size(); ++i) {
        if (impl->decoderOutputNames[i] == want) {
          at = i;
          break;
        }
      }
      if (at == impl->decoderOutputNames.size()) {
        kv = false;
        break;
      }
      const std::vector<int64_t> shape = impl->decoder
                                             ->GetInputTypeInfo(pastIndices[k])
                                             .GetTensorTypeAndShapeInfo()
                                             .GetShape();
      if (shape.size() != 4 || shape[1] <= 0 || shape[3] <= 0) {
        kv = false;
        break;
      }
      impl->cacheInputNames.push_back(pastNames[k]);
      impl->cacheOutputIndex.push_back(at);
      impl->cacheInputShapes.push_back(shape);
      impl->cacheIsEncoder.push_back(suffix.find(".encoder.") !=
                                     std::string::npos);
    }
    impl->cacheSupported = kv;

    impl_ = std::move(impl);
    dir_ = dir;
    ready_ = true;
    return true;
  } catch (const std::exception& e) {
    error = std::string("cannot load the model: ") + e.what();
    impl_.reset();
    return false;
  }
}

std::vector<FormulaCandidate> OnnxFormulaEngine::recognize(
    const GrayImage& image, const FormulaOptions& options,
    FormulaTiming* timing, const std::atomic<bool>* cancel) {
  if (!ready_ || !impl_) return {};
  FormulaTiming local;
  if (!timing) timing = &local;

  const double t0 = nowMs();
  const std::vector<float> pixels = preprocess(image, impl_->inputSize);
  if (pixels.empty()) return {};
  const double t1 = nowMs();
  std::vector<int64_t> hiddenShape;
  const std::vector<float> hidden =
      impl_->encode(pixels, impl_->inputSize, &hiddenShape);
  const double t2 = nowMs();

  const int width = std::max(1, options.topN);
  const int maxTokens = std::max(1, options.maxTokens);
  std::vector<Beam> live{{std::vector<int>{impl_->startId}, 0.0}};
  std::vector<Beam> done;
  try {
    for (int step = 0; step < maxTokens && !live.empty(); ++step) {
      if (cancel && cancel->load()) return {};
      // Keep at most `width` live beams: enough for the requested alternatives
      // and no more, so the extra decode passes buy exactly what is shown.
      std::vector<Beam> next =
          impl_->step(hidden, hiddenShape, live, width, cancel);
      live.clear();
      for (Beam& beam : next) {
        if (static_cast<int>(beam.ids.back()) == impl_->endId) {
          done.push_back(std::move(beam));
        } else if (static_cast<int>(live.size()) < static_cast<size_t>(width)) {
          live.push_back(std::move(beam));
        }
      }
      if (static_cast<int>(done.size()) >= width && !live.empty()) {
        const Beam& bestDone = *std::max_element(
            done.begin(), done.end(),
            [](const Beam& a, const Beam& b) {
              return normalised(a) < normalised(b);
            });
        const Beam& bestLive = *std::max_element(
            live.begin(), live.end(),
            [](const Beam& a, const Beam& b) {
              return normalised(a) < normalised(b);
            });
        if (normalised(bestDone) >= normalised(bestLive)) break;
      }
    }
  } catch (const std::exception&) {
    return {};
  }

  std::vector<Beam> best = done.empty() ? live : done;
  std::sort(best.begin(), best.end(), [](const Beam& a, const Beam& b) {
    return normalised(a) > normalised(b);
  });

  std::vector<FormulaCandidate> out;
  for (const Beam& beam : best) {
    FormulaCandidate candidate;
    candidate.latex = trim(impl_->tokenizer.decode(beam.ids));
    if (candidate.latex.empty()) continue;
    candidate.ids = beam.ids;
    candidate.logScore = beam.logp;
    const double tokens = static_cast<double>(std::max<size_t>(1, beam.ids.size() - 1));
    candidate.confidence = std::exp(std::min(0.0, beam.logp / tokens));
    out.push_back(std::move(candidate));
    if (static_cast<int>(out.size()) >= width) break;
  }

  const double t3 = nowMs();
  timing->preprocessMs = t1 - t0;
  timing->encodeMs = t2 - t1;
  timing->decodeMs = t3 - t2;
  return out;
}

std::string findFormulaModelDir() {
  const char* envs[] = {"INFINIT_MODEL_DIR", "MATHRECOG_MODEL_DIR"};
  for (const char* name : envs) {
    const char* value = std::getenv(name);
    if (value && *value) {
      const std::string dir(value);
      if (fileExists(joinPath(dir, "encoder_model.onnx"))) return dir;
    }
  }
  const char* candidates[] = {
      "models/pix2text-mfr-int8",
      "scanner/data/model_v2",
      "../scanner/data/model_v2",
  };
  for (const char* path : candidates) {
    if (fileExists(joinPath(path, "encoder_model.onnx"))) return path;
  }
  return {};
}

}  // namespace infinit::scan
