// C ABI for the app: image or ink strokes in, one JSON reading out.
//
// Every reading runs through the ONNX formula recognizer and the deterministic
// LaTeX converter in the core.  Strings returned here are allocated with
// malloc and released with scanner_free.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "camera.hpp"
#include "image.hpp"
#include "ink.hpp"

#ifdef INFINIT_WITH_ONNX
#include "onnx_engine.hpp"
#endif
#ifdef INFINIT_SCANNER_HAS_ODECORE
#include "foundation/presentation/latex_doc.hpp"
#endif

namespace {

/// Parser callback injected by the host. Kept for ABI compatibility; the
/// converter is now the only parse oracle, so it is accepted and ignored.
using ScannerValidator = int (*)(const char* expression, const char** error);

struct ScannerContext {
  std::atomic<ScannerValidator> validator{nullptr};
  std::atomic<bool> cancelled{false};
  /// 0 idle, 1 preparing, 3 recognizing, 6 done.
  std::atomic<int> stage{0};
#ifdef INFINIT_WITH_ONNX
  std::mutex formulaMutex;
  std::shared_ptr<infinit::scan::OnnxFormulaEngine> formulaEngine;
  std::string formulaError;
#endif
};

/// Leaked on purpose: a detached camera thread may still query the stage while
/// the process is shutting down, and a static object would already be gone.
ScannerContext& defaultContext() {
  static ScannerContext* context = new ScannerContext();
  return *context;
}

bool cancelled() {
  return defaultContext().cancelled.load(std::memory_order_relaxed);
}

void setStage(int stage) {
  defaultContext().stage.store(stage, std::memory_order_relaxed);
}

struct StageGuard {
  bool keep = false;
  StageGuard() = default;
  StageGuard(const StageGuard&) = delete;
  StageGuard& operator=(const StageGuard&) = delete;
  ~StageGuard() {
    if (!keep) setStage(0);
  }
};

std::string escape(const std::string& text) {
  std::string out;
  out.reserve(text.size() + 8);
  for (char c : text) {
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          static const char* hex = "0123456789abcdef";
          out += "\\u00";
          out += hex[(c >> 4) & 0xF];
          out += hex[c & 0xF];
        } else {
          out += c;
        }
    }
  }
  return out;
}

char* duplicate(const std::string& text) {
  auto* out = static_cast<char*>(std::malloc(text.size() + 1));
  if (out == nullptr) return nullptr;
  std::memcpy(out, text.c_str(), text.size() + 1);
  return out;
}

std::string errorJson(const std::string& message,
                      const std::string& status = "failed") {
  return "{\"ok\":false,\"status\":\"" + status + "\",\"error\":\"" +
         escape(message) + "\"}";
}

double safeDouble(double value, double fallback = 0.0) {
  return std::isfinite(value) ? value : fallback;
}

#ifdef INFINIT_WITH_ONNX

void setFormulaError(const std::string& message) {
  std::lock_guard<std::mutex> lock(defaultContext().formulaMutex);
  defaultContext().formulaError = message;
}

std::shared_ptr<infinit::scan::OnnxFormulaEngine> formulaSnapshot() {
  std::lock_guard<std::mutex> lock(defaultContext().formulaMutex);
  return defaultContext().formulaEngine;
}

std::string formulaError() {
  std::lock_guard<std::mutex> lock(defaultContext().formulaMutex);
  return defaultContext().formulaError;
}

#endif

/// One neural reading of an already decoded image. `top_n` 1 is greedy (the
/// measured default), above 1 adds beam alternatives for the review sheet.
char* readImage(const infinit::scan::GrayImage& image, int top_n) {
  StageGuard stage;
#ifdef INFINIT_WITH_ONNX
#ifndef INFINIT_SCANNER_HAS_ODECORE
  return duplicate(errorJson("this build has no LaTeX document converter"));
#else
  if (image.empty()) return duplicate(errorJson("decoded image is empty"));
  if (cancelled()) {
    return duplicate(errorJson("cancelled: before preprocessing", "cancelled"));
  }
  auto engine = formulaSnapshot();
  if (!engine || !engine->ready()) {
    const std::string loadError = formulaError();
    return duplicate(
        errorJson(loadError.empty() ? "model_unavailable: load the recognizer first"
                                    : loadError));
  }
  try {
    setStage(3);
    infinit::scan::FormulaOptions options;
    options.topN = top_n > 0 ? top_n : 1;
    infinit::scan::FormulaTiming timing;
    const std::vector<infinit::scan::FormulaCandidate> candidates =
        engine->recognize(image, options, &timing, &defaultContext().cancelled);
    if (cancelled()) {
      return duplicate(errorJson("cancelled: after recognition", "cancelled"));
    }
    if (candidates.empty()) {
      return duplicate(errorJson("no_reading: the recognizer returned no tokens"));
    }

    struct Converted {
      infinit::scan::FormulaCandidate candidate;
      ode::LatexDocument document;
    };
    std::vector<Converted> converted;
    converted.reserve(candidates.size());
    for (const auto& candidate : candidates) {
      Converted entry;
      entry.candidate = candidate;
      entry.document = ode::latexToDocument(candidate.latex);
      converted.push_back(std::move(entry));
    }
    const Converted& first = converted.front();

    std::string json;
    json.reserve(2048 + first.candidate.latex.size());
    json += "{\"ok\":true";
    json += first.document.ok ? ",\"status\":\"ok\"" : ",\"status\":\"partial\"";
    json += ",\"session\":0";
    json += ",\"expression\":\"";
    json += escape(first.document.ok ? first.document.expression : std::string());
    json += "\",\"latex\":\"";
    json += escape(first.document.latex.empty() ? first.candidate.latex
                                                : first.document.latex);
    json += "\",\"kind\":\"";
    json += escape(first.document.ok ? first.document.kind : std::string("expression"));
    json += "\",\"parse_valid\":";
    json += first.document.ok ? "true" : "false";
    json += ",\"repaired\":false,\"overrides\":{},\"error\":";
    if (first.document.ok) {
      json += "null";
    } else {
      json += "\"" + escape(first.document.error) + "\"";
    }
    json += ",\"parts\":{";
    if (first.document.ok) {
      for (size_t i = 0; i < first.document.parts.size(); ++i) {
        if (i) json += ',';
        json += "\"" + escape(first.document.parts[i].first) + "\":\"" +
                escape(first.document.parts[i].second) + "\"";
      }
    }
    json += "},\"confidence\":";
    json += std::to_string(safeDouble(first.candidate.confidence));
    json += ",\"engine\":\"onnx\"";
    json += ",\"skewDegrees\":0,\"binarization\":\"none\",\"profile\":\"photo\"";
    json += ",\"width\":" + std::to_string(image.width);
    json += ",\"height\":" + std::to_string(image.height);
    json += ",\"symbols\":0,\"glyphs\":[],\"relations\":[]";

    json += ",\"lines\":[";
    if (first.document.ok) {
      for (size_t i = 0; i < first.document.lines.size(); ++i) {
        if (i) json += ',';
        json += "\"" + escape(first.document.lines[i]) + "\"";
      }
    }
    json += "]";

    json += ",\"warnings\":[";
    if (!first.document.ok) {
      json += "\"" + escape(first.document.error) + "\"";
    }
    json += "]";

    json += ",\"alternatives\":[";
    // A beam often explores branches that decode to the same reading, sometimes
    // with different spacing.  Compare the converted result, not the raw
    // LaTeX, so the review strip never shows two identical buttons.
    auto candidateKey = [](const Converted& entry) {
      if (!entry.document.ok) {
        return std::string("\x1finvalid:") + entry.candidate.latex;
      }
      return std::string("\x1f") + entry.document.kind + "\x1f" +
             entry.document.expression;
    };
    std::vector<std::string> seen;
    seen.push_back(candidateKey(first));
    bool firstAlternative = true;
    for (size_t i = 1; i < converted.size(); ++i) {
      const Converted& entry = converted[i];
      const std::string key = candidateKey(entry);
      if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
        continue;
      }
      seen.push_back(key);
      if (!firstAlternative) json += ',';
      firstAlternative = false;
      json += "{\"expression\":\"" +
              escape(entry.document.ok ? entry.document.expression : std::string()) +
              "\",\"latex\":\"" + escape(entry.candidate.latex) +
              "\",\"cost\":" +
              std::to_string(safeDouble(1.0 - entry.candidate.confidence)) +
              ",\"valid\":" + (entry.document.ok ? "true" : "false");
      if (entry.document.ok) {
        json += ",\"kind\":\"" + escape(entry.document.kind) + "\"";
        json += ",\"parts\":{";
        for (size_t p = 0; p < entry.document.parts.size(); ++p) {
          if (p) json += ',';
          json += "\"" + escape(entry.document.parts[p].first) + "\":\"" +
                  escape(entry.document.parts[p].second) + "\"";
        }
        json += "}";
      }
      json += ",\"error\":";
      json += entry.document.ok ? "null" : "\"" + escape(entry.document.error) + "\"";
      json += "}";
    }
    json += "]";

    json += ",\"timing_ms\":{\"preprocess\":";
    json += std::to_string(safeDouble(timing.preprocessMs));
    json += ",\"segment\":0,\"classify\":";
    json += std::to_string(safeDouble(timing.encodeMs));
    json += ",\"structure\":0,\"repair\":0,\"encode\":";
    json += std::to_string(safeDouble(timing.encodeMs));
    json += ",\"decode\":";
    json += std::to_string(safeDouble(timing.decodeMs));
    json += "}}";

    setStage(6);
    stage.keep = true;
    return duplicate(json);
  } catch (const std::exception& error) {
    return duplicate(errorJson(error.what()));
  } catch (...) {
    return duplicate(errorJson("unexpected native scanner error"));
  }
#endif  // INFINIT_SCANNER_HAS_ODECORE
#else
  (void)image;
  (void)top_n;
  return duplicate(errorJson("built without ONNX Runtime"));
#endif  // INFINIT_WITH_ONNX
}

char* readEncoded(const uint8_t* data, std::size_t size, int top_n) {
  if (data == nullptr || size == 0) {
    return duplicate(errorJson("no image bytes were given"));
  }
  try {
    setStage(1);
    return readImage(infinit::scan::decodeImage(data, size), top_n);
  } catch (const std::exception& error) {
    setStage(0);
    return duplicate(errorJson(error.what()));
  } catch (...) {
    setStage(0);
    return duplicate(errorJson("unexpected native scanner error"));
  }
}

char* unavailableSession() {
  return duplicate(errorJson(
      "the correction session API was removed with the classical reader"));
}

}  // namespace

extern "C" {

void* scanner_create() { return new (std::nothrow) ScannerContext(); }

void scanner_destroy(void* handle) {
  auto* context = static_cast<ScannerContext*>(handle);
  if (context == nullptr || context == &defaultContext()) return;
  delete context;
}

/// Accepted for ABI compatibility; the LaTeX converter is the only oracle now.
void scanner_set_validator(ScannerValidator validate) {
  defaultContext().validator.store(validate, std::memory_order_release);
}

void scanner_cancel() {
  defaultContext().cancelled.store(true, std::memory_order_relaxed);
}

int scanner_stage() {
  return defaultContext().stage.load(std::memory_order_relaxed);
}

/// The recognizer replaces the template bank; the app still asks whether the
/// scanner is ready before its first read.
int scanner_bank_loaded() {
#ifdef INFINIT_WITH_ONNX
  auto engine = formulaSnapshot();
  return engine && engine->ready() ? 1 : 0;
#else
  return 0;
#endif
}

int scanner_load_templates(const uint8_t* data, std::size_t size) {
  (void)data;
  (void)size;
  return 1;
}

int scanner_load_prototypes(const uint8_t* data, std::size_t size) {
  (void)data;
  (void)size;
  return 1;
}

int scanner_add_prototype(const char* label, const uint8_t* png,
                          std::size_t size) {
  (void)label;
  (void)png;
  (void)size;
  return 0;
}

std::size_t scanner_prototype_count() { return 0; }

int scanner_set_handwriting_mode(int enabled) {
  (void)enabled;
  return 1;
}

uint8_t* scanner_export_prototypes(std::size_t* out_size) {
  if (out_size != nullptr) *out_size = 0;
  return nullptr;
}

void scanner_free_bytes(uint8_t* data) { std::free(data); }

/// Reads one image through the recognizer.
char* scanner_read(const uint8_t* data, std::size_t size) {
  defaultContext().cancelled.store(false, std::memory_order_relaxed);
  return readEncoded(data, size, 1);
}

/// Overrides belonged to the per-glyph classifier; the recognizer's review
/// alternatives replace them, so the map is accepted and ignored.
char* scanner_read_with_overrides(const uint8_t* data, std::size_t size,
                                  const char* overrides_json) {
  (void)overrides_json;
  return scanner_read(data, size);
}

char* scanner_read_ink_with_overrides(const uint8_t* data, std::size_t size,
                                      const char* overrides_json);

char* scanner_read_ink(const uint8_t* data, std::size_t size) {
  return scanner_read_ink_with_overrides(data, size, nullptr);
}

/// Renders the strokes onto a clean white page and reads that image with the
/// same model the camera path uses.
char* scanner_read_ink_with_overrides(const uint8_t* data, std::size_t size,
                                      const char* overrides_json) {
  (void)overrides_json;
  defaultContext().cancelled.store(false, std::memory_order_relaxed);
  if (data == nullptr || size == 0) {
    setStage(0);
    return duplicate(errorJson("empty writing area"));
  }
  try {
    const infinit::scan::InkDocument document =
        infinit::scan::decodeInk(data, size);
    if (document.strokes.empty()) {
      setStage(0);
      return duplicate(errorJson("the writing area is empty"));
    }
    return readImage(infinit::scan::renderInkClean(document), 1);
  } catch (const std::exception& error) {
    setStage(0);
    return duplicate(errorJson(error.what()));
  } catch (...) {
    setStage(0);
    return duplicate(errorJson("unexpected native scanner error"));
  }
}

std::uint64_t scanner_open_ink_session(const uint8_t* data, std::size_t size) {
  (void)data;
  (void)size;
  return 0;
}

std::uint64_t scanner_open_session(const uint8_t* data, std::size_t size) {
  (void)data;
  (void)size;
  return 0;
}

char* scanner_session_read(std::uint64_t id) {
  (void)id;
  return unavailableSession();
}

char* scanner_session_relabel(std::uint64_t id, const char* overrides_json) {
  (void)id;
  (void)overrides_json;
  return unavailableSession();
}

char* scanner_session_relation(std::uint64_t id, int symbol, const char* kind,
                               const char* target) {
  (void)id;
  (void)symbol;
  (void)kind;
  (void)target;
  return unavailableSession();
}

char* scanner_session_merge(std::uint64_t id, int first, int second) {
  (void)id;
  (void)first;
  (void)second;
  return unavailableSession();
}

char* scanner_session_split(std::uint64_t id, int symbol) {
  (void)id;
  (void)symbol;
  return unavailableSession();
}

void scanner_close_session(std::uint64_t id) { (void)id; }
void scanner_release_session(std::uint64_t id) { (void)id; }
void scanner_finalize_session(void* token) { (void)token; }

void scanner_free(char* text) { std::free(text); }

uint8_t* scanner_debug_stage(const uint8_t* data, std::size_t size,
                             const char* stage, std::size_t* out_length) {
  (void)data;
  (void)size;
  (void)stage;
  if (out_length != nullptr) *out_length = 0;
  return nullptr;
}

int scanner_add_ink_prototype(const char* label, const uint8_t* data,
                              std::size_t size) {
  (void)label;
  (void)data;
  (void)size;
  return 0;
}

int scanner_load_ink_prototypes(const uint8_t* data, std::size_t size) {
  (void)data;
  (void)size;
  return 1;
}

std::size_t scanner_ink_prototype_count() { return 0; }

void scanner_clear_ink_prototypes() {}

uint8_t* scanner_export_ink_prototypes(std::size_t* out_length) {
  if (out_length != nullptr) *out_length = 0;
  return nullptr;
}

char* scanner_read_handwriting(const uint8_t* data, std::size_t size) {
  return scanner_read(data, size);
}

int scanner_camera_available() {
  return infinit::scan::cameraSupported() ? 1 : 0;
}

int scanner_camera_start(int max_long_side) {
  std::string error;
  return infinit::scan::cameraStart(max_long_side > 0 ? max_long_side : 1280,
                                    &error)
             ? 1
             : 0;
}

void scanner_camera_stop() { infinit::scan::cameraStop(); }

int scanner_camera_running() {
  return infinit::scan::cameraRunning() ? 1 : 0;
}

int scanner_camera_width() { return infinit::scan::cameraWidth(); }

int scanner_camera_height() { return infinit::scan::cameraHeight(); }

int32_t scanner_camera_frame(uint8_t* out, int32_t capacity) {
  if (out == nullptr || capacity <= 0) return -1;
  return static_cast<int32_t>(
      infinit::scan::cameraCopyFrame(out, static_cast<std::size_t>(capacity)));
}

int32_t scanner_camera_frame_capacity() {
  return static_cast<int32_t>(infinit::scan::cameraFrameCapacity());
}

/// Returns a malloc-duplicated copy of the last camera error. The caller owns
/// the string and releases it with scanner_free(); an empty string is valid
/// when the feed is healthy.
char* scanner_camera_error() {
  const std::string message = infinit::scan::cameraError();
  return duplicate(message);
}

/// Loads the recognizer from `dir` (encoder_model.onnx, decoder_model.onnx,
/// vocab.txt). Returns 1 on success. `threads` 0 means the platform default:
/// 2 on Android, 4 elsewhere.
int scanner_model_load(const char* dir, int threads) {
#ifdef INFINIT_WITH_ONNX
  try {
    const std::string path =
        dir != nullptr && *dir != '\0'
            ? std::string(dir)
            : infinit::scan::findFormulaModelDir();
    if (path.empty()) {
      setFormulaError("no model directory found");
      return 0;
    }
#if defined(__ANDROID__)
    const int defaultThreads = 2;
#else
    const int defaultThreads = 4;
#endif
    auto engine = std::make_shared<infinit::scan::OnnxFormulaEngine>();
    std::string error;
    if (!engine->load(path, threads > 0 ? threads : defaultThreads, error)) {
      setFormulaError(error.empty() ? "cannot load the model" : error);
      return 0;
    }
    {
      std::lock_guard<std::mutex> lock(defaultContext().formulaMutex);
      defaultContext().formulaEngine = std::move(engine);
      defaultContext().formulaError.clear();
    }
    return 1;
  } catch (const std::exception& error) {
    try {
      setFormulaError(std::string("cannot load the model: ") + error.what());
    } catch (...) {
    }
    return 0;
  } catch (...) {
    try {
      setFormulaError("unexpected native scanner error");
    } catch (...) {
    }
    return 0;
  }
#else
  (void)dir;
  (void)threads;
  return 0;
#endif
}

char* scanner_model_info() {
#ifdef INFINIT_WITH_ONNX
  try {
    auto engine = formulaSnapshot();
    std::string json = "{\"loaded\":";
    json += engine && engine->ready() ? "true" : "false";
    json += ",\"dir\":\"";
    json += escape(engine ? engine->dir() : std::string());
    json += "\",\"error\":\"";
    json += escape(formulaError());
    json += "\"}";
    return duplicate(json);
  } catch (const std::exception& error) {
    return duplicate(errorJson(error.what()));
  } catch (...) {
    return duplicate(errorJson("unexpected native scanner error"));
  }
#else
  return duplicate(
      "{\"loaded\":false,\"dir\":\"\",\"error\":\"built without ONNX Runtime\"}");
#endif
}

char* scanner_read_neural(const uint8_t* data, std::size_t size, int top_n) {
  defaultContext().cancelled.store(false, std::memory_order_relaxed);
  return readEncoded(data, size, top_n);
}

const char* scanner_version() { return "infinit-scanner 0.3.0"; }

}  // extern "C"
