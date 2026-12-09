// ONNX formula recognizer: image in, LaTeX candidates out.
//
// The graph is a TrOCR-style vision encoder and a decoder that is re-run over
// the whole prefix at every step (the exported model has no past_key_values).
// Greedy decoding is the measured default; a wider beam only serves the review
// sheet's alternatives, because it matched greedy's accuracy at 3.8x the cost.
//
// This class knows nothing about project syntax.  Turning a candidate into an
// expression, kind and parts is the deterministic converter's job, so a model
// spelling change can never silently change an answer.
#ifndef INFINIT_SCAN_ONNX_ENGINE_HPP
#define INFINIT_SCAN_ONNX_ENGINE_HPP

#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "image.hpp"

namespace infinit::scan {

struct FormulaCandidate {
  /// Decoded LaTeX, special tokens removed.
  std::string latex;
  /// Sum of log probabilities.
  double logScore = 0.0;
  /// exp(mean token log probability), in (0, 1].
  double confidence = 0.0;
  std::vector<int> ids;
};

struct FormulaTiming {
  double preprocessMs = 0.0;
  double encodeMs = 0.0;
  double decodeMs = 0.0;
};

struct FormulaOptions {
  /// 1 is greedy.  Values above 1 run a beam of that width for alternatives.
  int topN = 1;
  int maxTokens = 192;
  /// 2 is the measured optimum on the reference Android phone, 4 on desktop.
  int threads = 4;
};

class OnnxFormulaEngine {
 public:
  OnnxFormulaEngine();
  ~OnnxFormulaEngine();
  OnnxFormulaEngine(const OnnxFormulaEngine&) = delete;
  OnnxFormulaEngine& operator=(const OnnxFormulaEngine&) = delete;

  /// `dir` must hold encoder_model.onnx, decoder_model.onnx and vocab.txt.
  bool load(const std::string& dir, int threads, std::string& error);
  bool ready() const;
  const std::string& dir() const;

  std::vector<FormulaCandidate> recognize(
      const GrayImage& image, const FormulaOptions& options,
      FormulaTiming* timing, const std::atomic<bool>* cancel = nullptr);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  bool ready_ = false;
  std::string dir_;
};

/// Searches the usual places for a model directory: $INFINIT_MODEL_DIR, then
/// $MATHRECOG_MODEL_DIR, then models/pix2text-mfr-int8 beside the executable
/// and under the current directory.  Returns an empty string when nothing is
/// found.
std::string findFormulaModelDir();

}  // namespace infinit::scan

#endif  // INFINIT_SCAN_ONNX_ENGINE_HPP
