// C ABI implementation for libmathrecog.
//
// Every entry point returns a freshly allocated JSON string and never lets an
// exception escape: a malformed request produces {"ok":false,...} instead of
// a crash, because the caller is Dart FFI code that cannot catch C++ throws.
#include "mathrecog.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "image_io.hpp"
#include "json_lite.hpp"
#include "model.hpp"
#include "preprocess.hpp"
#include "render.hpp"

#ifndef RECOG_VERSION
#define RECOG_VERSION "1.0.0"
#endif

// The LaTeX converter lives in libodecore (mode "latex"); the recognizer is a
// thin client of it so there is exactly one implementation of the syntax.
extern "C" {
char* ode_solve(const char* request_json);
void ode_free(char* text);
}

namespace {

std::mutex g_mutex;
std::unique_ptr<recog::Model> g_model;
std::string g_modelDir;

char* duplicate(const std::string& text) {
    char* out = static_cast<char*>(std::malloc(text.size() + 1));
    if (!out) return nullptr;
    std::memcpy(out, text.data(), text.size());
    out[text.size()] = '\0';
    return out;
}

char* failure(const std::string& code, const std::string& message) {
    return duplicate("{\"ok\":false,\"error\":" + recog::quote(code) +
                     ",\"message\":" + recog::quote(message) + "}");
}

// ---------------------------------------------------------------- base64 ---
std::vector<uint8_t> decodeBase64(const std::string& in, bool& ok) {
    static int8_t table[256];
    static bool ready = false;
    if (!ready) {
        std::memset(table, -1, sizeof table);
        const char* alphabet =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) table[static_cast<unsigned char>(alphabet[i])] = static_cast<int8_t>(i);
        ready = true;
    }
    std::vector<uint8_t> out;
    out.reserve(in.size() * 3 / 4 + 3);
    int acc = 0;
    int bits = 0;
    ok = true;
    for (char ch : in) {
        if (ch == '=' || ch == '\n' || ch == '\r' || ch == ' ') continue;
        const int v = table[static_cast<unsigned char>(ch)];
        if (v < 0) {
            ok = false;
            return {};
        }
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((acc >> bits) & 0xFF));
        }
    }
    return out;
}

// ------------------------------------------------------- LaTeX conversion ---
struct Converted {
    std::string expr;
    bool parses = false;
};

Converted convertLatex(const std::string& latex) {
    Converted out;
    if (latex.empty()) return out;

    const std::string request = "{\"mode\":\"latex\",\"input\":" + recog::quote(latex) + "}";
    char* raw = ode_solve(request.c_str());
    if (!raw) return out;
    std::string body(raw);
    ode_free(raw);
    try {
        const recog::Json j = recog::JsonReader(body).parse();
        const recog::Json* okField = j.get("ok");
        if (!okField || !okField->boolean) return out;
        out.expr = j.str("expr");
    } catch (const std::exception&) {
        return out;
    }
    if (out.expr.empty()) return out;

    const std::string parseRequest =
        "{\"mode\":\"parse\",\"input\":" + recog::quote(out.expr) + "}";
    char* parseRaw = ode_solve(parseRequest.c_str());
    if (!parseRaw) return out;
    std::string parseBody(parseRaw);
    ode_free(parseRaw);
    try {
        const recog::Json j = recog::JsonReader(parseBody).parse();
        const recog::Json* okField = j.get("ok");
        out.parses = okField && okField->boolean;
    } catch (const std::exception&) {
        out.parses = false;
    }
    return out;
}

// ------------------------------------------------------------ model state ---
bool ensureModel(const std::string& requested, std::string& error) {
    std::string dir = requested.empty() ? recog::findModelDir() : requested;
    if (dir.empty()) {
        error = "no model directory found; set MATHRECOG_MODEL_DIR or install "
                "models/pix2text-mfr-int8";
        return false;
    }
    if (g_model && g_modelDir == dir && g_model->ready()) return true;
    g_model.reset(new recog::Model());
    if (!g_model->load(dir, error)) {
        g_model.reset();
        g_modelDir.clear();
        return false;
    }
    g_modelDir = dir;
    return true;
}

// ------------------------------------------------------------ request bits ---
bool parseStrokes(const recog::Json& request, std::vector<recog::Stroke>& out,
                  std::string& error) {
    const recog::Json* strokes = request.get("strokes");
    if (!strokes || strokes->kind != recog::Json::Array) {
        error = "the request needs a \"strokes\" array";
        return false;
    }
    for (const recog::Json& stroke : strokes->items) {
        if (stroke.kind != recog::Json::Array) {
            error = "each stroke must be an array of points";
            return false;
        }
        recog::Stroke s;
        s.reserve(stroke.items.size());
        for (const recog::Json& point : stroke.items) {
            if (point.kind != recog::Json::Array || point.items.size() < 2) {
                error = "each point must be [x, y] or [x, y, t]";
                return false;
            }
            recog::Point p;
            const double xy[2] = {point.items[0].kind == recog::Json::Number
                                      ? point.items[0].number
                                      : std::nan(""),
                                  point.items[1].kind == recog::Json::Number
                                      ? point.items[1].number
                                      : std::nan("")};
            if (!std::isfinite(xy[0]) || !std::isfinite(xy[1])) {
                error = "stroke coordinates must be finite numbers";
                return false;
            }
            if (std::fabs(xy[0]) > 1e6 || std::fabs(xy[1]) > 1e6) {
                error = "stroke coordinates are out of range (|value| > 1e6)";
                return false;
            }
            p.x = xy[0];
            p.y = xy[1];
            if (point.items.size() > 2 && point.items[2].kind == recog::Json::Number) {
                p.t = point.items[2].number;
            }
            s.push_back(p);
        }
        if (!s.empty()) out.push_back(std::move(s));
    }
    return true;
}

int clampInt(const recog::Json& request, const char* key, int fallback, int lo, int hi) {
    const double v = request.num(key, fallback);
    if (!std::isfinite(v)) return fallback;
    int n = static_cast<int>(v);
    if (n < lo) n = lo;
    if (n > hi) n = hi;
    return n;
}

std::string candidatesJson(const std::vector<recog::Candidate>& candidates,
                           const recog::RecognizeTiming& timing) {
    std::string out = "{\"ok\":true,\"candidates\":[";
    for (size_t i = 0; i < candidates.size(); ++i) {
        if (i) out += ",";
        const Converted conv = convertLatex(candidates[i].latex);
        out += "{\"latex\":" + recog::quote(candidates[i].latex);
        out += ",\"expr\":" + recog::quote(conv.expr);
        out += ",\"score\":" + recog::number(candidates[i].score, 4);
        out += ",\"parses\":";
        out += conv.parses ? "true" : "false";
        out += "}";
    }
    const double total = timing.renderMs + timing.preprocessMs + timing.encodeMs +
                         timing.decodeMs;
    out += "],\"timing_ms\":" + recog::number(total, 1);
    out += ",\"timing\":{\"render_ms\":" + recog::number(timing.renderMs, 1);
    out += ",\"preprocess_ms\":" + recog::number(timing.preprocessMs, 1);
    out += ",\"encode_ms\":" + recog::number(timing.encodeMs, 1);
    out += ",\"decode_ms\":" + recog::number(timing.decodeMs, 1) + "}}";
    return out;
}

}  // namespace

extern "C" {

const char* recog_version(void) { return RECOG_VERSION; }

void recog_free(char* text) { std::free(text); }

char* recog_list_families(void) {
    return duplicate(
        "{\"ok\":true,\"families\":["
        "{\"id\":\"pix2text-mfr\","
        "\"name\":\"Pix2Text formula recognizer\","
        "\"description\":\"TrOCR encoder/decoder, byte-level BPE, 384x384 input\","
        "\"input_size\":384,"
        "\"preprocess\":\"cubic-384-rgb\","
        "\"files\":[\"encoder_model.onnx\",\"decoder_model.onnx\",\"vocab.txt\"]}]}");
}

char* recog_recognize(const char* request_json) {
    try {
        if (!request_json) return failure("bad_request", "empty request");
        recog::Json request;
        try {
            request = recog::JsonReader(request_json).parse();
        } catch (const std::exception& e) {
            return failure("bad_request", e.what());
        }
        if (request.kind != recog::Json::Object) {
            return failure("bad_request", "the request must be a JSON object");
        }

        std::vector<recog::Stroke> strokes;
        std::string error;
        if (!parseStrokes(request, strokes, error)) return failure("bad_request", error);

        bool hasInk = false;
        for (const recog::Stroke& s : strokes) {
            if (s.size() >= 2) hasInk = true;
        }
        if (!hasInk) {
            return failure("empty_input",
                           "at least one stroke needs two points to be recognized");
        }

        recog::RecognizeOptions options;
        options.topN = clampInt(request, "top_n", 3, 1, 5);
        options.maxTokens = clampInt(request, "max_tokens", 96, 8, 256);

        std::lock_guard<std::mutex> guard(g_mutex);
        if (!ensureModel(request.str("model_dir"), error)) {
            return failure("model_not_found", error);
        }
        recog::RecognizeTiming timing;
        const std::vector<recog::Candidate> candidates =
            g_model->recognize(strokes, options, &timing);
        return duplicate(candidatesJson(candidates, timing));
    } catch (const std::exception& e) {
        return failure("internal_error", e.what());
    } catch (...) {
        return failure("internal_error", "unknown failure");
    }
}

char* recog_recognize_image(const char* request_json) {
    try {
        if (!request_json) return failure("bad_request", "empty request");
        recog::Json request;
        try {
            request = recog::JsonReader(request_json).parse();
        } catch (const std::exception& e) {
            return failure("bad_request", e.what());
        }
        if (request.kind != recog::Json::Object) {
            return failure("bad_request", "the request must be a JSON object");
        }

        recog::GrayImage image;
        const recog::Json* pixels = request.get("pixels");
        if (pixels && pixels->kind == recog::Json::Object) {
            const int width = static_cast<int>(pixels->num("width", 0));
            const int height = static_cast<int>(pixels->num("height", 0));
            const int channels = static_cast<int>(pixels->num("channels", 0));
            if (width <= 0 || height <= 0 || (channels != 1 && channels != 3 && channels != 4)) {
                return failure("bad_request", "pixels need width, height and 1/3/4 channels");
            }
            if (static_cast<long long>(width) * height > 6000LL * 6000LL) {
                return failure("bad_request", "the pixel buffer is too large");
            }
            bool ok = false;
            const std::vector<uint8_t> bytes = decodeBase64(pixels->str("base64"), ok);
            if (!ok) return failure("bad_request", "the pixel buffer is not valid base64");
            const size_t need = static_cast<size_t>(width) * static_cast<size_t>(height) *
                                static_cast<size_t>(channels);
            if (bytes.size() != need) {
                return failure("bad_request", "the pixel buffer size does not match "
                                              "width * height * channels");
            }
            image = recog::grayFromRgb(bytes.data(), width, height, channels);
        } else {
            const std::string path = request.str("image");
            if (path.empty()) {
                return failure("bad_request",
                               "give either \"image\" (a path) or \"pixels\"");
            }
            std::string imageError;
            if (!recog::loadImage(path, image, imageError)) {
                return failure("image_unreadable", imageError);
            }
        }

        recog::RecognizeOptions options;
        options.topN = clampInt(request, "top_n", 3, 1, 5);
        options.maxTokens = clampInt(request, "max_tokens", 96, 8, 256);

        std::string error;
        std::lock_guard<std::mutex> guard(g_mutex);
        if (!ensureModel(request.str("model_dir"), error)) {
            return failure("model_not_found", error);
        }
        recog::RecognizeTiming timing;
        const std::vector<recog::Candidate> candidates =
            g_model->recognizeImage(image, options, &timing);
        return duplicate(candidatesJson(candidates, timing));
    } catch (const std::exception& e) {
        return failure("internal_error", e.what());
    } catch (...) {
        return failure("internal_error", "unknown failure");
    }
}

}  // extern "C"
