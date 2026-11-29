// Deterministic stroke renderer: the C++ side of src/render_df.py.
//
// Every pixel takes its coverage from the distance to the nearest stroke
// segment, so round caps and joins fall out of the distance field and the
// result is identical on every platform (no drawing library involved).
#ifndef INFINIT_RECOG_RENDER_HPP
#define INFINIT_RECOG_RENDER_HPP

#include <cstdint>
#include <vector>

namespace recog {

struct Point {
    double x = 0.0;
    double y = 0.0;
    double t = 0.0;
};

using Stroke = std::vector<Point>;

struct RenderParams {
    int target_height = 128;
    int max_width = 1024;
    int margin = 12;
    double stroke_width = 3.0;
};

struct GrayImage {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;  // row-major, 0 = ink, 255 = paper
};

// Renders strokes to a grayscale image.  Empty input gives the Python
// reference's 128x128 blank page so downstream sizes stay valid.
GrayImage renderStrokes(const std::vector<Stroke>& strokes, const RenderParams& params = {});

}  // namespace recog

#endif  // INFINIT_RECOG_RENDER_HPP
