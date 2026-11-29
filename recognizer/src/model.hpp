// The recognition model: ONNX Runtime sessions, greedy and beam decoding.
//
// Decoding rule: the greedy path is always kept as candidate 0, because that is
// the configuration the accuracy in reports/ was measured with.  The remaining
// candidates come from a beam search of the requested width that runs in the
// same batch, so the alternatives cost no extra decode pass.
#ifndef INFINIT_RECOG_MODEL_HPP
#define INFINIT_RECOG_MODEL_HPP

#include <memory>
#include <string>
#include <vector>

#include "preprocess.hpp"
#include "render.hpp"
#include "tokenizer.hpp"

namespace recog {

struct Candidate {
    std::string latex;
    double score = 0.0;  // geometric mean token probability, (0, 1]
    std::vector<int> ids;
};

struct RecognizeOptions {
    int topN = 3;
    int maxTokens = 96;
    RenderParams render;
};

struct RecognizeTiming {
    double renderMs = 0.0;
    double preprocessMs = 0.0;
    double encodeMs = 0.0;
    double decodeMs = 0.0;
};

class Model {
public:
    Model();
    ~Model();
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    // `dir` must hold encoder_model.onnx, decoder_model.onnx and vocab.txt.
    bool load(const std::string& dir, std::string& error);
    bool ready() const { return ready_; }
    const std::string& dir() const { return dir_; }

    std::vector<Candidate> recognize(const std::vector<Stroke>& strokes,
                                     const RecognizeOptions& options,
                                     RecognizeTiming* timing);
    std::vector<Candidate> recognizeImage(const GrayImage& image,
                                          const RecognizeOptions& options,
                                          RecognizeTiming* timing);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool ready_ = false;
    std::string dir_;
};

// Searches the usual places for a model directory: $MATHRECOG_MODEL_DIR, then
// alongside the shared library, then models/pix2text-mfr-int8 under the
// current directory.  Returns an empty string when nothing is found.
std::string findModelDir();

}  // namespace recog

#endif  // INFINIT_RECOG_MODEL_HPP
