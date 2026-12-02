#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif

#include "model.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(_WIN32)
// windows.h defines min() and max() as macros, which turns every
// std::max/std::min below into a syntax error. Keep the standard ones.
#define NOMINMAX 1
#define WIN32_LEAN_AND_MEAN 1
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <onnxruntime_cxx_api.h>

namespace recog {
namespace {

constexpr int kStart = 2;  // </s> doubles as the decoder start token
constexpr int kEnd = 2;
constexpr int kPad = 0;

double nowMs() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(clock::now().time_since_epoch()).count();
}

bool fileExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

std::string joinPath(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    const char last = a.back();
    if (last == '/' || last == '\\') return a + b;
    return a + "/" + b;
}

#if defined(_WIN32)
std::wstring toWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), n);
    out.pop_back();
    return out;
}
#endif

std::string trim(const std::string& in) {
    size_t b = 0;
    size_t e = in.size();
    while (b < e && (in[b] == ' ' || in[b] == '\t' || in[b] == '\n' || in[b] == '\r')) ++b;
    while (e > b && (in[e - 1] == ' ' || in[e - 1] == '\t' || in[e - 1] == '\n' ||
                     in[e - 1] == '\r')) {
        --e;
    }
    return in.substr(b, e - b);
}

bool tokenIsMasked(int id) {
    return id == kPad || id == 1 /* <s> */ || id == 3 /* <unk> */ ||
           id == 4 /* <mask> */;
}

struct Beam {
    std::vector<int> ids;
    double logp = 0.0;
};

}  // namespace

struct Model::Impl {
    Ort::Env env{ORT_LOGGING_LEVEL_WARNING, "mathrecog"};
    std::unique_ptr<Ort::Session> encoder;
    std::unique_ptr<Ort::Session> decoder;
    Tokenizer tokenizer;

    std::string encInputName;
    std::string encOutputName;
    std::string decIdsName;
    std::string decHiddenName;
    std::string decOutputName;

    int vocab = 0;
    int inputSize = 384;
    int64_t hiddenLen = 0;
    int64_t hiddenDim = 0;

    // Runs the encoder and returns the hidden states, flattened.
    std::vector<float> encode(const FloatTensor& pixels) {
        Ort::MemoryInfo mem =
            Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        std::array<int64_t, 4> shape{pixels.shape[0], pixels.shape[1],
                                     pixels.shape[2], pixels.shape[3]};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            mem, const_cast<float*>(pixels.data.data()), pixels.data.size(),
            shape.data(), shape.size());

        const char* inNames[] = {encInputName.c_str()};
        const char* outNames[] = {encOutputName.c_str()};
        std::vector<Ort::Value> outputs =
            encoder->Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
        if (outputs.empty()) throw std::runtime_error("encoder produced no output");

        auto info = outputs[0].GetTensorTypeAndShapeInfo();
        const std::vector<int64_t> dims = info.GetShape();
        if (dims.size() != 3) throw std::runtime_error("encoder output is not 3-D");
        hiddenLen = dims[1];
        hiddenDim = dims[2];
        const float* data = outputs[0].GetTensorData<float>();
        const size_t count = static_cast<size_t>(hiddenLen) * static_cast<size_t>(hiddenDim);
        return std::vector<float>(data, data + count);
    }

    // Log-softmax of the last decoder position, for each row of the batch.
    void decoderLogProbs(const std::vector<std::vector<int>>& sequences,
                         const std::vector<float>& hidden, std::vector<float>& out) {
        const int batch = static_cast<int>(sequences.size());
        const int len = static_cast<int>(sequences[0].size());
        std::vector<int64_t> ids(static_cast<size_t>(batch) * static_cast<size_t>(len), kPad);
        for (int b = 0; b < batch; ++b) {
            for (int i = 0; i < len; ++i) {
                ids[static_cast<size_t>(b) * static_cast<size_t>(len) +
                    static_cast<size_t>(i)] = sequences[static_cast<size_t>(b)][static_cast<size_t>(i)];
            }
        }

        const size_t hiddenPlane =
            static_cast<size_t>(hiddenLen) * static_cast<size_t>(hiddenDim);
        std::vector<float> hiddenBatch(hiddenPlane * static_cast<size_t>(batch));
        for (int b = 0; b < batch; ++b) {
            std::memcpy(hiddenBatch.data() + hiddenPlane * static_cast<size_t>(b),
                        hidden.data(), hiddenPlane * sizeof(float));
        }

        Ort::MemoryInfo mem =
            Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        std::array<int64_t, 2> idShape{batch, len};
        std::array<int64_t, 3> hiddenShape{batch, hiddenLen, hiddenDim};
        Ort::Value idTensor = Ort::Value::CreateTensor<int64_t>(
            mem, ids.data(), ids.size(), idShape.data(), idShape.size());
        Ort::Value hiddenTensor = Ort::Value::CreateTensor<float>(
            mem, hiddenBatch.data(), hiddenBatch.size(), hiddenShape.data(),
            hiddenShape.size());

        const char* inNames[] = {decIdsName.c_str(), decHiddenName.c_str()};
        Ort::Value inputs[] = {std::move(idTensor), std::move(hiddenTensor)};
        const char* outNames[] = {decOutputName.c_str()};
        std::vector<Ort::Value> outputs =
            decoder->Run(Ort::RunOptions{nullptr}, inNames, inputs, 2, outNames, 1);
        if (outputs.empty()) throw std::runtime_error("decoder produced no output");

        auto info = outputs[0].GetTensorTypeAndShapeInfo();
        const std::vector<int64_t> dims = info.GetShape();
        if (dims.size() != 3 || dims[0] != batch || dims[2] != vocab) {
            throw std::runtime_error("decoder output has an unexpected shape");
        }
        const int64_t steps = dims[1];
        const float* logits = outputs[0].GetTensorData<float>();

        out.assign(static_cast<size_t>(batch) * static_cast<size_t>(vocab), 0.0f);
        for (int b = 0; b < batch; ++b) {
            const float* row = logits +
                (static_cast<int64_t>(b) * steps + (steps - 1)) * static_cast<int64_t>(vocab);
            float maxv = -std::numeric_limits<float>::infinity();
            for (int v = 0; v < vocab; ++v) maxv = std::max(maxv, row[v]);
            double total = 0.0;
            for (int v = 0; v < vocab; ++v) total += std::exp(static_cast<double>(row[v] - maxv));
            const double logZ = std::log(total);
            float* dst = out.data() + static_cast<size_t>(b) * static_cast<size_t>(vocab);
            for (int v = 0; v < vocab; ++v) {
                dst[v] = static_cast<float>(static_cast<double>(row[v] - maxv) - logZ);
            }
        }
    }

    // Beam search over the decoder.  width == 1 is plain greedy decoding and
    // reproduces the Python harness exactly (same batch of one), which is what
    // the measured accuracy refers to.
    std::vector<Beam> decode(const std::vector<float>& hidden, int width, int maxTokens) {
        struct Live {
            std::vector<int> ids;
            double logp = 0.0;
        };
        struct Exp {
            int row = 0;
            int token = 0;
            double score = 0.0;
        };

        width = std::max(1, std::min(width, 8));
        std::vector<Live> live;
        live.push_back({{kStart}, 0.0});
        std::vector<Beam> finished;
        std::vector<float> probs;
        std::vector<Exp> all;
        std::vector<Exp> selected;

        for (int step = 0; step < maxTokens && !live.empty(); ++step) {
            std::vector<std::vector<int>> sequences;
            sequences.reserve(live.size());
            for (const Live& b : live) sequences.push_back(b.ids);
            decoderLogProbs(sequences, hidden, probs);

            all.clear();
            for (size_t row = 0; row < live.size(); ++row) {
                const float* rowProbs = probs.data() + row * static_cast<size_t>(vocab);
                Exp best[8];
                int bestCount = 0;
                for (int v = 0; v < vocab; ++v) {
                    if (tokenIsMasked(v)) continue;
                    const double score = live[row].logp + static_cast<double>(rowProbs[v]);
                    if (bestCount < width) {
                        best[bestCount++] = {static_cast<int>(row), v, score};
                    } else if (score > best[width - 1].score) {
                        best[width - 1] = {static_cast<int>(row), v, score};
                    } else {
                        continue;
                    }
                    // Keep the small array sorted, best first.
                    for (int k = bestCount - 1; k > 0 && best[k].score > best[k - 1].score; --k) {
                        std::swap(best[k], best[k - 1]);
                    }
                }
                for (int k = 0; k < bestCount; ++k) all.push_back(best[k]);
            }

            std::sort(all.begin(), all.end(),
                      [](const Exp& a, const Exp& b) { return a.score > b.score; });
            selected.clear();
            for (const Exp& e : all) {
                if (static_cast<int>(selected.size()) >= width) break;
                selected.push_back(e);
            }

            std::vector<Live> next;
            for (const Exp& e : selected) {
                const Live& src = live[static_cast<size_t>(e.row)];
                if (e.token == kEnd) {
                    Beam done;
                    done.ids = src.ids;
                    done.logp = e.score;
                    finished.push_back(std::move(done));
                    continue;
                }
                Live nb;
                nb.ids = src.ids;
                nb.ids.push_back(e.token);
                nb.logp = e.score;
                next.push_back(std::move(nb));
            }
            live = std::move(next);
        }

        for (const Live& b : live) {
            Beam open;
            open.ids = b.ids;
            open.logp = b.logp;
            finished.push_back(std::move(open));
        }

        std::stable_sort(finished.begin(), finished.end(), [](const Beam& a, const Beam& b) {
            return normalised(a) > normalised(b);
        });
        return finished;
    }

    static double normalised(const Beam& b) {
        const double n = static_cast<double>(std::max<size_t>(1, b.ids.size()));
        return std::exp(b.logp / n);
    }
};

Model::Model() : impl_(new Impl()) {}

Model::~Model() = default;

bool Model::load(const std::string& dir, std::string& error) {
    ready_ = false;
    dir_ = dir;
    if (!impl_) impl_.reset(new Impl());
    Impl& m = *impl_;

    const std::string encoderPath = joinPath(dir, "encoder_model.onnx");
    const std::string decoderPath = joinPath(dir, "decoder_model.onnx");
    const std::string vocabPath = joinPath(dir, "vocab.txt");
    for (const std::string* p : {&encoderPath, &decoderPath, &vocabPath}) {
        if (!fileExists(*p)) {
            error = "missing model file: " + *p;
            return false;
        }
    }
    if (!m.tokenizer.load(vocabPath, error)) return false;
    m.vocab = m.tokenizer.size();

    try {
        Ort::SessionOptions options;
        options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
#if defined(_WIN32)
        const std::wstring encW = toWide(encoderPath);
        const std::wstring decW = toWide(decoderPath);
        m.encoder.reset(new Ort::Session(m.env, encW.c_str(), options));
        m.decoder.reset(new Ort::Session(m.env, decW.c_str(), options));
#else
        m.encoder.reset(new Ort::Session(m.env, encoderPath.c_str(), options));
        m.decoder.reset(new Ort::Session(m.env, decoderPath.c_str(), options));
#endif
    } catch (const std::exception& e) {
        error = std::string("cannot load the ONNX sessions: ") + e.what();
        return false;
    }

    try {
        Ort::AllocatorWithDefaultOptions alloc;
        m.encInputName = m.encoder->GetInputNameAllocated(0, alloc).get();
        m.encOutputName = m.encoder->GetOutputNameAllocated(0, alloc).get();
        m.decIdsName = m.decoder->GetInputNameAllocated(0, alloc).get();
        m.decHiddenName = m.decoder->GetInputNameAllocated(1, alloc).get();
        m.decOutputName = m.decoder->GetOutputNameAllocated(0, alloc).get();
        const std::vector<int64_t> shape =
            m.encoder->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        if (shape.size() == 4 && shape[2] > 0) m.inputSize = static_cast<int>(shape[2]);
    } catch (const std::exception& e) {
        error = std::string("cannot read the ONNX model interface: ") + e.what();
        return false;
    }

    ready_ = true;
    return true;
}

std::vector<Candidate> Model::recognizeImage(const GrayImage& image,
                                             const RecognizeOptions& options,
                                             RecognizeTiming* timing) {
    if (!ready_) throw std::runtime_error("model is not loaded");
    Impl& m = *impl_;
    RecognizeTiming local;

    double t0 = nowMs();
    FloatTensor pixels = preprocessImage(image, m.inputSize);
    double t1 = nowMs();
    local.preprocessMs = t1 - t0;

    std::vector<float> hidden = m.encode(pixels);
    double t2 = nowMs();
    local.encodeMs = t2 - t1;

    const int width = std::max(1, options.topN);
    // Candidate 0 is a separate batch-of-one greedy pass.  A batched decoder
    // run can differ from a single-row run in the last bit, and with an int8
    // model that is enough to flip a token, so the measured configuration is
    // decoded on its own.
    std::vector<Beam> beams = m.decode(hidden, 1, options.maxTokens);
    if (width > 1) {
        std::vector<Beam> alternatives = m.decode(hidden, width, options.maxTokens);
        for (Beam& b : alternatives) beams.push_back(std::move(b));
    }
    double t3 = nowMs();
    local.decodeMs = t3 - t2;

    std::vector<Candidate> out;
    std::vector<std::string> seen;
    for (const Beam& b : beams) {
        Candidate c;
        // Drop the decoder start token: candidates expose only generated ids,
        // which is what the Python harness stores as expected_ids.
        if (!b.ids.empty()) c.ids.assign(b.ids.begin() + 1, b.ids.end());
        c.latex = trim(m.tokenizer.decode(c.ids));
        c.score = Impl::normalised(b);
        bool duplicate = false;
        for (const std::string& s : seen) {
            if (s == c.latex) duplicate = true;
        }
        if (duplicate) continue;
        seen.push_back(c.latex);
        out.push_back(std::move(c));
        if (static_cast<int>(out.size()) >= width) break;
    }
    if (timing) *timing = local;
    return out;
}

std::vector<Candidate> Model::recognize(const std::vector<Stroke>& strokes,
                                        const RecognizeOptions& options,
                                        RecognizeTiming* timing) {
    if (!ready_) throw std::runtime_error("model is not loaded");
    double t0 = nowMs();
    GrayImage image = renderStrokes(strokes, options.render);
    double t1 = nowMs();
    RecognizeTiming local;
    std::vector<Candidate> out = recognizeImage(image, options, &local);
    local.renderMs = t1 - t0;
    if (timing) *timing = local;
    return out;
}

std::string findModelDir() {
    std::vector<std::string> candidates;
    if (const char* env = std::getenv("MATHRECOG_MODEL_DIR")) candidates.push_back(env);

#if !defined(_WIN32)
    Dl_info info;
    if (dladdr(reinterpret_cast<void*>(&findModelDir), &info) != 0 && info.dli_fname) {
        const std::string lib(info.dli_fname);
        const size_t slash = lib.find_last_of('/');
        if (slash != std::string::npos) {
            const std::string base = lib.substr(0, slash);
            candidates.push_back(base + "/models/pix2text-mfr-int8");
            candidates.push_back(base + "/../models/pix2text-mfr-int8");
            candidates.push_back(base + "/../share/infinit/models/pix2text-mfr-int8");
        }
    }
#endif
    candidates.push_back("models/pix2text-mfr-int8");
    candidates.push_back("mathrecog_research/models/pix2text-mfr-int8");
    candidates.push_back("../mathrecog_research/models/pix2text-mfr-int8");

    for (const std::string& dir : candidates) {
        if (dir.empty()) continue;
        if (fileExists(joinPath(dir, "encoder_model.onnx")) &&
            fileExists(joinPath(dir, "decoder_model.onnx")) &&
            fileExists(joinPath(dir, "vocab.txt"))) {
            return dir;
        }
    }
    return {};
}

}  // namespace recog
