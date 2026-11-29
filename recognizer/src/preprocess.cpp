#include "preprocess.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace recog {
namespace {

struct Tap {
    int index;
    double weight;
};

// One row of the resampling matrix as a short tap list (four taps, clamped and
// merged).  Matches _weights() in preprocess_ref.py.
std::vector<Tap> taps(int out_size, int in_size) {
    std::vector<Tap> all;
    all.reserve(static_cast<size_t>(out_size) * 4);
    const double scale = static_cast<double>(in_size) / static_cast<double>(out_size);
    for (int i = 0; i < out_size; ++i) {
        const double centre = (static_cast<double>(i) + 0.5) * scale - 0.5;
        const int base = static_cast<int>(std::floor(centre));
        Tap local[4];
        double total = 0.0;
        for (int k = 0; k < 4; ++k) {
            const int src = base - 1 + k;
            const double x = std::fabs(centre - static_cast<double>(src));
            double c = 0.0;
            if (x <= 1.0) {
                c = 1.5 * x * x * x - 2.5 * x * x + 1.0;
            } else if (x < 2.0) {
                c = -0.5 * x * x * x + 2.5 * x * x - 4.0 * x + 2.0;
            }
            local[k] = {std::min(std::max(src, 0), in_size - 1), c};
            total += c;
        }
        if (total != 0.0) {
            for (const Tap& t : local) all.push_back({t.index, t.weight / total});
        }
    }
    return all;
}

}  // namespace

FloatTensor preprocessImage(const GrayImage& image, int size) {
    const int w = image.width;
    const int h = image.height;
    if (w <= 0 || h <= 0) return {};

    const std::vector<Tap> wx = taps(size, w);
    const std::vector<Tap> wy = taps(size, h);

    // Horizontal pass: h x size, in double for the reference's precision.
    std::vector<double> tmp(static_cast<size_t>(h) * static_cast<size_t>(size), 0.0);
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = image.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(w);
        double* out = tmp.data() + static_cast<size_t>(y) * static_cast<size_t>(size);
        for (int x = 0; x < size; ++x) {
            double acc = 0.0;
            for (int k = 0; k < 4; ++k) {
                const Tap& t = wx[static_cast<size_t>(x) * 4 + static_cast<size_t>(k)];
                acc += static_cast<double>(row[t.index]) * t.weight;
            }
            out[x] = acc;
        }
    }

    // Vertical pass plus the [-1, 1] scaling.
    FloatTensor tensor;
    tensor.shape = {1, 3, size, size};
    const size_t plane = static_cast<size_t>(size) * static_cast<size_t>(size);
    tensor.data.assign(plane * 3, 0.0f);
    std::vector<double> column(static_cast<size_t>(size), 0.0);
    for (int x = 0; x < size; ++x) {
        for (int y = 0; y < size; ++y) {
            double acc = 0.0;
            for (int k = 0; k < 4; ++k) {
                const Tap& t = wy[static_cast<size_t>(y) * 4 + static_cast<size_t>(k)];
                acc += tmp[static_cast<size_t>(t.index) * static_cast<size_t>(size) +
                           static_cast<size_t>(x)] * t.weight;
            }
            const double v = (acc / 255.0 - 0.5) / 0.5;
            const float f = static_cast<float>(v);
            const size_t at = static_cast<size_t>(y) * static_cast<size_t>(size) +
                              static_cast<size_t>(x);
            tensor.data[at] = f;
            tensor.data[plane + at] = f;
            tensor.data[2 * plane + at] = f;
        }
    }
    return tensor;
}

GrayImage grayFromRgb(const uint8_t* rgb, int width, int height, int channels) {
    GrayImage out;
    out.width = width;
    out.height = height;
    out.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 255);
    if (!rgb || channels <= 0) return out;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const uint8_t* px = rgb + (static_cast<size_t>(y) * static_cast<size_t>(width) +
                                       static_cast<size_t>(x)) * static_cast<size_t>(channels);
            // Luma only: dark ink is already near 0, which is the renderer's
            // convention for ink, so no inversion is needed.
            double luma = px[0];
            if (channels >= 3) {
                luma = 0.299 * px[0] + 0.587 * px[1] + 0.114 * px[2];
            }
            // Round, do not truncate: a grayscale pixel that comes back as
            // 127.9999 must stay 128 or the image path drifts from the stroke
            // path by one level.
            out.pixels[static_cast<size_t>(y) * static_cast<size_t>(width) +
                       static_cast<size_t>(x)] =
                static_cast<uint8_t>(std::lround(std::min(255.0, std::max(0.0, luma))));
        }
    }
    return out;
}

}  // namespace recog
