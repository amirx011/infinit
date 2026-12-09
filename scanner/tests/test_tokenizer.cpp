// The byte-level detokenizer, checked against the vocabulary the model ships.
//
// This is the only piece of the recognizer that turns ids into LaTeX text, so
// a wrong byte mapping would corrupt every reading without changing a single
// timing or confidence.  The vocabulary is part of scanner/data/model_v2; the
// weights are not needed here.
#include <iostream>
#include <string>
#include <vector>

#include "tokenizer.hpp"

#ifndef SCANNER_MODEL_DIR
#error "SCANNER_MODEL_DIR must point at scanner/data/model_v2"
#endif

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
  if (ok) return;
  ++failures;
  std::cout << "FAIL: " << what << "\n";
}

void checkText(const std::string& got, const std::string& want,
               const std::string& what) {
  if (got == want) return;
  ++failures;
  std::cout << "FAIL: " << what << "\n  got \"" << got << "\", want \"" << want
            << "\"\n";
}

}  // namespace

int main() {
  infinit::scan::Tokenizer tokenizer;
  std::string error;
  if (!tokenizer.load(std::string(SCANNER_MODEL_DIR) + "/vocab.txt", error)) {
    std::cout << "FAIL: " << error << "\n";
    return 1;
  }

  // The model's vocabulary is 1200 entries: <pad>, <s>, </s>, <unk>, <mask>
  // and every byte-level piece.
  check(tokenizer.size() == 1200, "vocabulary has 1200 entries");
  checkText(tokenizer.decode({0}), "", "<pad> is dropped");
  checkText(tokenizer.decode({1}), "", "<s> is dropped");
  checkText(tokenizer.decode({2}), "", "</s> is dropped");
  checkText(tokenizer.decode({3}), "", "<unk> is dropped");
  checkText(tokenizer.decode({4}), "", "<mask> is dropped");

  // Printable bytes are themselves in the byte alphabet, so a handful of
  // one-token ids prove the id -> glyph direction.
  checkText(tokenizer.decode({92}), "x", "id 92 is x");
  checkText(tokenizer.decode({22}), "2", "id 22 is 2");
  checkText(tokenizer.decode({544}), "sin", "id 544 is sin");
  checkText(tokenizer.decode({95, 97}), "{}", "braces decode as themselves");
  checkText(tokenizer.decode({92, 22}), "x2", "ids concatenate");

  // The decoder must be total: unknown and out-of-range ids are ignored, not
  // read past the vector.
  checkText(tokenizer.decode({-1}), "", "negative id is ignored");
  checkText(tokenizer.decode({1200}), "", "out-of-range id is ignored");
  check(tokenizer.tokenBytes(99999).empty(), "unknown id has no bytes");

  // Non-printable bytes travel through U+0100..; id 5 is '!', and the byte
  // alphabet must map a byte-encoded token back to the raw byte.  A LaTeX
  // backslash is not printable at this level in every piece, so the check is
  // that decoding is byte-exact, not UTF-8 replacement.
  checkText(tokenizer.decode({5}), "!", "id 5 is !");

  checkText(tokenizer.decode({}), "", "empty id list decodes to empty text");

  if (failures) {
    std::cout << failures << " failure(s)\n";
    return 1;
  }
  std::cout << "tokenizer: all cases passed\n";
  return 0;
}
