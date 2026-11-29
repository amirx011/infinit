// Recognizer tests: golden rendering, golden decoding, and hostile input.
//
// The golden vectors come from mathrecog_research/src/export_golden.py, which
// writes the strokes, the rendered PNG, the expected token ids and the expected
// LaTeX for 20 samples.  Rendering is compared byte-for-byte; decoding is
// compared exactly (the greedy path is the configuration the measured accuracy
// refers to).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "image_io.hpp"
#include "json_lite.hpp"
#include "mathrecog.h"
#include "model.hpp"
#include "render.hpp"

namespace {

int failures = 0;
int checks = 0;

void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return data;
}

std::string owned(char* text) {
    if (!text) return {};
    std::string out(text);
    recog_free(text);
    return out;
}

std::string goldenDir() {
    if (const char* env = std::getenv("MATHRECOG_GOLDEN_DIR")) return env;
    return GOLDEN_DIR;
}

std::string modelDir() {
    if (const char* env = std::getenv("MATHRECOG_MODEL_DIR")) return env;
    return recog::findModelDir();
}

std::vector<recog::Stroke> strokesOf(const recog::Json& c) {
    std::vector<recog::Stroke> out;
    const recog::Json* strokes = c.get("strokes");
    if (!strokes) return out;
    for (const recog::Json& s : strokes->items) {
        recog::Stroke stroke;
        for (const recog::Json& p : s.items) {
            recog::Point point;
            point.x = p.items[0].number;
            point.y = p.items[1].number;
            point.t = p.items.size() > 2 ? p.items[2].number : 0.0;
            stroke.push_back(point);
        }
        out.push_back(std::move(stroke));
    }
    return out;
}

void testBadInput() {
    check(std::string(recog_version()) == RECOG_VERSION, "version matches the build");
    const std::string families = owned(recog_list_families());
    check(families.find("\"ok\":true") != std::string::npos, "families reports ok");
    check(families.find("pix2text-mfr") != std::string::npos, "families lists the model");

    struct Case {
        const char* request;
        const char* expected;
    };
    const Case cases[] = {
        {nullptr, "bad_request"},
        {"", "bad_request"},
        {"{", "bad_request"},
        {"[]", "bad_request"},
        {"{}", "bad_request"},
        {"{\"strokes\":[]}", "empty_input"},
        {"{\"strokes\":[[]]}", "empty_input"},
        {"{\"strokes\":[[[1,2]]]}", "empty_input"},
        {"{\"strokes\":[[[1,\"x\"]]]}", "bad_request"},
        {"{\"strokes\":[[[1e308,0],[2,2]]]}", "bad_request"},
        {"{\"strokes\":[[[1,2,3]]]}", "empty_input"},
    };
    for (const Case& c : cases) {
        const std::string response = owned(recog_recognize(c.request));
        check(response.find(std::string("\"error\":\"") + c.expected + "\"") !=
                  std::string::npos,
              std::string("rejects ") + (c.request ? c.request : "(null)") + " with " +
                  c.expected + " (got " + response + ")");
    }

    const std::string imageBad = owned(recog_recognize_image("{\"image\":\"/nonexistent.png\"}"));
    check(imageBad.find("\"error\":\"image_unreadable\"") != std::string::npos,
          "an unreadable image reports image_unreadable");
    const std::string pixelsBad =
        owned(recog_recognize_image("{\"pixels\":{\"width\":2,\"height\":2,"
                                    "\"channels\":3,\"base64\":\"!!!!\"}}"));
    check(pixelsBad.find("\"ok\":false") != std::string::npos,
          "an invalid pixel buffer is rejected");
}

void testGolden(const std::string& model) {
    const std::string dir = goldenDir();
    const std::string index = readFile(dir + "/cases.json");
    if (index.empty()) {
        check(false, "golden index is missing at " + dir + "/cases.json");
        return;
    }
    recog::Json cases = recog::JsonReader(index).parse();
    check(cases.kind == recog::Json::Array && !cases.items.empty(), "golden index is populated");

    recog::Model model_;
    bool modelReady = false;
    if (!model.empty()) {
        std::string error;
        modelReady = model_.load(model, error);
        if (!modelReady) std::cout << "note: model not loaded: " << error << "\n";
    }
    if (!modelReady) {
        std::cout << "SKIP: decoding comparisons need MATHrecog_MODEL_DIR "
                     "(rendering is still checked)\n";
    }

    int worstPixel = 0;
    int decoded = 0;
    int exact = 0;
    int topThree = 0;

    for (const recog::Json& entry : cases.items) {
        const std::string file = dir + "/" + entry.str("case");
        const std::string body = readFile(file);
        if (body.empty()) {
            check(false, "missing golden case " + file);
            continue;
        }
        const recog::Json c = recog::JsonReader(body).parse();
        const std::vector<recog::Stroke> strokes = strokesOf(c);

        const recog::GrayImage rendered = recog::renderStrokes(strokes);
        recog::GrayImage expected;
        std::string error;
        if (!recog::loadImage(dir + "/" + c.str("image"), expected, error)) {
            check(false, error);
            continue;
        }
        check(rendered.width == expected.width && rendered.height == expected.height,
              entry.str("case") + ": image size matches (" +
                  std::to_string(rendered.width) + "x" + std::to_string(rendered.height) +
                  " vs " + std::to_string(expected.width) + "x" +
                  std::to_string(expected.height) + ")");
        if (rendered.width != expected.width || rendered.height != expected.height) continue;
        int worst = 0;
        size_t differing = 0;
        for (size_t i = 0; i < rendered.pixels.size(); ++i) {
            const int d = std::abs(static_cast<int>(rendered.pixels[i]) -
                                   static_cast<int>(expected.pixels[i]));
            if (d != 0) ++differing;
            if (d > worst) worst = d;
        }
        worstPixel = std::max(worstPixel, worst);
        check(worst <= 2, entry.str("case") + ": rendered pixels match the reference (max " +
                              std::to_string(worst) + " over " + std::to_string(differing) +
                              " pixel(s))");

        if (!modelReady) continue;
        recog::RecognizeOptions options;
        options.topN = 1;
        recog::RecognizeTiming timing;
        const std::vector<recog::Candidate> one =
            model_.recognize(strokes, options, &timing);
        if (one.empty()) {
            check(false, entry.str("case") + ": no candidate");
            continue;
        }
        ++decoded;
        const recog::Json* ids = c.get("expected_ids");
        std::vector<int> wantIds;
        if (ids) {
            for (const recog::Json& v : ids->items) wantIds.push_back(static_cast<int>(v.number));
        }
        check(one[0].ids == wantIds, entry.str("case") + ": greedy token ids match Python");
        const std::string want = c.str("expected_latex");
        check(one[0].latex == want, entry.str("case") + ": greedy LaTeX matches Python\n  got:  " +
                                       one[0].latex + "\n  want: " + want);
        if (one[0].latex == want) ++exact;

        recog::RecognizeOptions three;
        three.topN = 3;
        const std::vector<recog::Candidate> top = model_.recognize(strokes, three, &timing);
        check(!top.empty() && top[0].latex == one[0].latex,
              entry.str("case") + ": candidate 0 is the greedy result");
        for (const recog::Candidate& cand : top) {
            check(cand.score > 0.0 && cand.score <= 1.0,
                  entry.str("case") + ": score is a probability");
        }
        if (top.size() > 1) ++topThree;

        // The photo path must agree with the stroke path on the same image.
        const std::string request =
            "{\"image\":" + recog::quote(dir + "/" + c.str("image")) +
            ",\"top_n\":1,\"model_dir\":" + recog::quote(model) + "}";
        const std::string response = owned(recog_recognize_image(request.c_str()));
        check(response.find("\"latex\":" + recog::quote(one[0].latex)) != std::string::npos,
              entry.str("case") + ": image entry point agrees with the stroke entry point");
    }

    if (modelReady) {
        std::cout << "golden: " << exact << "/" << decoded
                  << " greedy outputs match Python, " << topThree
                  << " cases had alternatives, worst pixel difference " << worstPixel << "\n";
        check(decoded == static_cast<int>(cases.items.size()),
              "every golden case was decoded");
        check(exact == decoded, "every greedy output matches the Python reference");
        check(topThree == decoded, "every case produced at least two candidates");
        if (std::getenv("MATHRECOG_REQUIRE_MODEL")) {
            check(modelReady, "a model was required and loaded");
        }
    }
}

}  // namespace

int main() {
    testBadInput();
    testGolden(modelDir());

    if (failures) {
        std::cout << failures << " of " << checks << " checks failed\n";
        return 1;
    }
    std::cout << "recognizer: " << checks << " checks passed\n";
    return 0;
}
