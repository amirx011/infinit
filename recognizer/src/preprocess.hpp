// Model preprocessing: the C++ side of src/preprocess_ref.py.
//
// Cubic (Catmull-Rom, a = -0.5) resampling to 384x384 with half-pixel centres
// and edge clamping, then scaling to [-1, 1] and NCHW with three channels.
// The weights are computed exactly like the Python reference so the two
// implementations agree to floating-point rounding.
#ifndef INFINIT_RECOG_PREPROCESS_HPP
#define INFINIT_RECOG_PREPROCESS_HPP

#include <cstdint>
#include <vector>

#include "render.hpp"

namespace recog {

struct FloatTensor {
    std::vector<float> data;
    std::vector<int64_t> shape;
};

FloatTensor preprocessImage(const GrayImage& image, int size = 384);

// Grayscale image (0 = ink, 255 = paper) from decoded RGB(A) pixels; used by
// the photo entry point so both paths share one pipeline.
GrayImage grayFromRgb(const uint8_t* rgb, int width, int height, int channels);

}  // namespace recog

#endif  // INFINIT_RECOG_PREPROCESS_HPP
