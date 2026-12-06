// Parser-guided repair: bounded beam search over the classifier's alternatives.
// The validator here is a stand-in for the Core parser.
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "repair.hpp"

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

void addSymbol(Segmentation* segmentation, std::vector<GlyphMatch>* matches,
               const std::string& label, const Box& box, double score,
               double margin,
               std::vector<std::pair<std::string, double>> alternatives) {
  Symbol symbol;
  symbol.id = static_cast<int>(segmentation->symbols.size());
  symbol.box = box;
  symbol.line = 0;
  segmentation->symbols.push_back(symbol);

  GlyphMatch match;
  match.label = label;
  match.score = score;
  match.margin = margin;
  match.confident = margin >= 0.10;
  if (alternatives.empty()) alternatives.emplace_back(label, score);
  match.alternatives = std::move(alternatives);
  matches->push_back(std::move(match));
}

/// `2l+3=5`: the classifier prefers "l" but "1" is a close second.
void buildAmbiguous(Segmentation* segmentation,
                    std::vector<GlyphMatch>* matches) {
  addSymbol(segmentation, matches, "2", {0, 40, 20, 80}, 0.99, 0.50, {});
  addSymbol(segmentation, matches, "l", {22, 40, 32, 80}, 0.70, 0.03,
            {{"l", 0.70}, {"1", 0.67}});
  addSymbol(segmentation, matches, "+", {36, 50, 56, 62}, 0.99, 0.50, {});
  addSymbol(segmentation, matches, "3", {60, 40, 80, 80}, 0.99, 0.50, {});
  addSymbol(segmentation, matches, "=", {84, 50, 104, 62}, 0.99, 0.50, {});
  addSymbol(segmentation, matches, "5", {108, 40, 128, 80}, 0.99, 0.50, {});
}

/// Returns pre-set matches for known boxes, so the context fixes can be tested
/// without rendering an image. Only the labels the fixes look at are set.
struct ScriptedClassifier final : public ISymbolClassifier {
  struct Entry {
    Box box;
    std::string label;
    std::string runnerUp;
    double score = 0.9;
    double margin = 0.2;
  };
  std::vector<Entry> entries;

  GlyphMatch classify(const GrayImage&, const Box& box) const override {
    for (const Entry& entry : entries) {
      if (entry.box.x0 != box.x0 || entry.box.y0 != box.y0 ||
          entry.box.x1 != box.x1 || entry.box.y1 != box.y1) {
        continue;
      }
      GlyphMatch match;
      match.label = entry.label;
      match.runnerUp = entry.runnerUp;
      match.score = entry.score;
      match.margin = entry.margin;
      match.confident = entry.margin >= 0.10;
      match.alternatives.emplace_back(entry.label, entry.score);
      if (!entry.runnerUp.empty()) {
        match.alternatives.emplace_back(entry.runnerUp,
                                        entry.score - entry.margin);
      }
      return match;
    }
    return {};
  }
};

Segmentation scripted(const std::vector<ScriptedClassifier::Entry>& entries) {
  Segmentation segmentation;
  for (const auto& entry : entries) {
    Symbol symbol;
    symbol.id = static_cast<int>(segmentation.symbols.size());
    symbol.box = entry.box;
    segmentation.symbols.push_back(symbol);
  }
  return segmentation;
}

/// `f'(x)` has the same tall hook as `∫'(x)`. The prime is not an integral
/// bound, so the runner-up f must win.
void testPrimedFunction() {
  ScriptedClassifier classifier;
  classifier.entries = {
      {{30, 53, 93, 150}, "integral", "f", 0.952, 0.036},
      {{97, 29, 107, 47}, "'", "", 0.967, 0.13},
      {{122, 54, 149, 146}, "(", "", 0.987, 0.15},
      {{151, 79, 203, 129}, "x", "", 0.857, 0.23},
      {{208, 54, 235, 145}, ")", "", 0.994, 0.11},
      {{267, 85, 332, 115}, "=", "", 0.833, 0.17},
      {{364, 53, 411, 128}, "2", "", 0.968, 0.25},
      {{413, 79, 465, 129}, "x", "", 0.861, 0.23},
  };
  const Segmentation segmentation = scripted(classifier.entries);
  GrayImage binary(512, 180, 0);
  const std::vector<GlyphMatch> matches =
      classifySymbols(binary, segmentation, classifier);
  check("prime turns an integral sign back into f", matches[0].label == "f",
        matches[0].label);
  const ExpressionReading reading = buildReading(segmentation, matches);
  check("primed function reads as f'(x)", reading.text == "f'(x)=2x",
        reading.text);
}

/// `1/x` at small size: the serif one and a lowercase l are one raster, but a
/// lone numerator over a short bar is the digit.
void testFractionOne() {
  ScriptedClassifier classifier;
  classifier.entries = {
      {{88, 49, 99, 84}, "l", "1", 0.950, 0.034},
      {{79, 88, 110, 94}, "-", "arrow", 0.910, 0.052},
      {{90, 106, 107, 127}, "x", "", 0.940, 0.23},
  };
  const Segmentation segmentation = scripted(classifier.entries);
  GrayImage binary(160, 160, 0);
  const std::vector<GlyphMatch> matches =
      classifySymbols(binary, segmentation, classifier);
  check("lone numerator is the digit one", matches[0].label == "1",
        matches[0].label);
  const ExpressionReading reading = buildReading(segmentation, matches);
  check("fraction reads as 1/x", reading.text == "1/x", reading.text);
}

}  // namespace

int main() {
  Segmentation segmentation;
  std::vector<GlyphMatch> matches;
  buildAmbiguous(&segmentation, &matches);

  const ExpressionReading baseline = buildReading(segmentation, matches);
  check("baseline reads the ambiguous glyph",
        baseline.text == "2l+3=5", baseline.text);

  // Rejecting the baseline is exactly what the repair is for.
  const Validator wantsDigit = [](const std::string& expression,
                                  std::string* error) {
    const bool ok = expression == "21+3=5";
    if (!ok && error != nullptr) *error = "l is not a digit";
    return ok;
  };
  const RepairResult repaired =
      repairReading(segmentation, matches, baseline, wantsDigit);
  check("repair switches to the second choice",
        repaired.best.text == "21+3=5", repaired.best.text);
  check("repair is marked", repaired.repaired);
  check("repair reports a valid parse", repaired.valid);

  // A valid baseline must never be replaced by a costlier guess.
  const Validator acceptsAll = [](const std::string&, std::string*) {
    return true;
  };
  const RepairResult untouched =
      repairReading(segmentation, matches, baseline, acceptsAll);
  check("valid baseline is kept", untouched.best.text == baseline.text,
        untouched.best.text);
  check("valid baseline is not marked repaired", !untouched.repaired);
  check("valid baseline has zero cost", untouched.bestCost == 0.0,
        std::to_string(untouched.bestCost));

  // A zero budget returns the baseline instead of looping.
  RepairOptions noBudget;
  noBudget.maxEvaluations = 1;
  const RepairResult budgeted =
      repairReading(segmentation, matches, baseline, wantsDigit, noBudget);
  check("evaluation budget is respected",
        budgeted.best.text == baseline.text, budgeted.best.text);

  // Alternatives are offered for the correction sheet.
  check("repair offers alternatives", !repaired.candidates.empty(),
        std::to_string(repaired.candidates.size()));

  testPrimedFunction();
  testFractionOne();

  if (failures > 0) {
    std::cout << failures << " failure(s)\n";
    return 1;
  }
  std::cout << "all repair checks passed\n";
  return 0;
}
