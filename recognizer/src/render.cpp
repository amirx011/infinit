#include "render.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace recog {
namespace {

struct Seg {
    double ax, ay, bx, by;
};

}  // namespace

GrayImage renderStrokes(const std::vector<Stroke>& strokes, const RenderParams& params) {
    GrayImage out;
    std::vector<const Stroke*> usable;
    for (const Stroke& s : strokes) {
        if (s.size() >= 2) usable.push_back(&s);
    }
    if (usable.empty()) {
        out.width = params.target_height;
        out.height = params.target_height;
        out.pixels.assign(static_cast<size_t>(out.width) * static_cast<size_t>(out.height), 255);
        return out;
    }

    double xmin = std::numeric_limits<double>::infinity();
    double ymin = xmin;
    double xmax = -xmin;
    double ymax = -xmin;
    for (const Stroke* s : usable) {
        for (const Point& p : *s) {
            xmin = std::min(xmin, p.x);
            ymin = std::min(ymin, p.y);
            xmax = std::max(xmax, p.x);
            ymax = std::max(ymax, p.y);
        }
    }
    const double w = std::max(xmax - xmin, 1.0);
    const double h = std::max(ymax - ymin, 1.0);

    double scale = params.target_height / h;
    if (w * scale > params.max_width) scale = params.max_width / w;

    // Python uses round(), i.e. half-to-even; nearbyint with the default mode
    // matches it.
    const int limit = params.max_width + 2 * params.margin;
    out.width = static_cast<int>(std::nearbyint(w * scale)) + 2 * params.margin;
    out.height = static_cast<int>(std::nearbyint(h * scale)) + 2 * params.margin;
    // A degenerate or hostile input must never ask for an absurd allocation.
    out.width = std::min(std::max(out.width, 1), limit);
    out.height = std::min(std::max(out.height, 1), limit);
    const size_t n = static_cast<size_t>(out.width) * static_cast<size_t>(out.height);

    std::vector<double> dist(n, std::numeric_limits<double>::infinity());

    std::vector<Seg> segs;
    std::vector<std::pair<double, double>> dots;
    for (const Stroke* s : usable) {
        if (s->size() == 1) {
            dots.emplace_back(((*s)[0].x - xmin) * scale + params.margin,
                              ((*s)[0].y - ymin) * scale + params.margin);
            continue;
        }
        for (size_t k = 0; k + 1 < s->size(); ++k) {
            const Point& a = (*s)[k];
            const Point& b = (*s)[k + 1];
            segs.push_back({(a.x - xmin) * scale + params.margin,
                            (a.y - ymin) * scale + params.margin,
                            (b.x - xmin) * scale + params.margin,
                            (b.y - ymin) * scale + params.margin});
        }
    }

    const double half = params.stroke_width / 2.0;
    const double reach = half + 1.5;

    for (const Seg& s : segs) {
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min(s.ax, s.bx) - reach)));
        const int x1 = std::min(out.width,
                                static_cast<int>(std::ceil(std::max(s.ax, s.bx) + reach)) + 1);
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min(s.ay, s.by) - reach)));
        const int y1 = std::min(out.height,
                                static_cast<int>(std::ceil(std::max(s.ay, s.by) + reach)) + 1);
        if (x1 <= x0 || y1 <= y0) continue;
        const double dx = s.bx - s.ax;
        const double dy = s.by - s.ay;
        const double len2 = dx * dx + dy * dy;
        for (int y = y0; y < y1; ++y) {
            const double py = (static_cast<double>(y) + 0.5) - s.ay;
            double* row = dist.data() + static_cast<size_t>(y) * static_cast<size_t>(out.width);
            for (int x = x0; x < x1; ++x) {
                const double px = (static_cast<double>(x) + 0.5) - s.ax;
                double t = 0.0;
                if (len2 > 1e-12) {
                    t = (px * dx + py * dy) / len2;
                    t = std::min(1.0, std::max(0.0, t));
                }
                const double qx = px - t * dx;
                const double qy = py - t * dy;
                const double d = std::sqrt(qx * qx + qy * qy);
                if (d < row[x]) row[x] = d;
            }
        }
    }

    for (const auto& d : dots) {
        const int x0 = std::max(0, static_cast<int>(std::floor(d.first - reach)));
        const int x1 = std::min(out.width, static_cast<int>(std::ceil(d.first + reach)) + 1);
        const int y0 = std::max(0, static_cast<int>(std::floor(d.second - reach)));
        const int y1 = std::min(out.height, static_cast<int>(std::ceil(d.second + reach)) + 1);
        if (x1 <= x0 || y1 <= y0) continue;
        for (int y = y0; y < y1; ++y) {
            const double py = (static_cast<double>(y) + 0.5) - d.second;
            double* row = dist.data() + static_cast<size_t>(y) * static_cast<size_t>(out.width);
            for (int x = x0; x < x1; ++x) {
                const double px = (static_cast<double>(x) + 0.5) - d.first;
                const double dd = std::sqrt(px * px + py * py);
                if (dd < row[x]) row[x] = dd;
            }
        }
    }

    out.pixels.resize(n);
    for (size_t k = 0; k < n; ++k) {
        double coverage = half + 0.5 - dist[k];
        coverage = std::min(1.0, std::max(0.0, coverage));
        const double field = 1.0 - coverage;  // 0 = ink
        const double scaled = field * 255.0 + 0.5;
        out.pixels[k] = static_cast<uint8_t>(std::min(255.0, std::max(0.0, scaled)));
    }
    return out;
}

}  // namespace recog
