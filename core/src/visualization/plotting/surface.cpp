// Infinit Lab — function graph and trajectory workbenches: surface implementation.
// SPDX-License-Identifier: Apache-2.0

#include "visualization/plotting/internal.hpp"

namespace ode {

using namespace graph_detail;

bool removableLimit(const Ex& f, const std::string& x, const std::string& y,
                    double xv, double yv, double scale, double& value) {
    static const double dirs[8][2] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}};
    double delta = scale > 0 ? scale : 1.0;
    for (int level = 0; level < 5; ++level) {
        double lo = std::numeric_limits<double>::infinity();
        double hi = -lo;
        double sum = 0.0;
        int good = 0;
        for (const auto& d : dirs) {
            bool ok = false;
            const double v = at2(f, x, xv + d[0] * delta, y, yv + d[1] * delta, &ok);
            if (!ok || !std::isfinite(v)) continue;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
            sum += v;
            ++good;
        }
        if (good >= 6) {
            const double mean = sum / good;
            if (hi - lo <= 1e-3 * (1.0 + std::fabs(mean))) {
                value = mean;
                return true;
            }
        }
        delta *= 0.1;
    }
    return false;
}

SurfaceOutput sampleSurface(const std::string& input, const std::string& x,
                            const std::string& y, double xmin, double xmax, double ymin,
                            double ymax, int nx, int ny) {
    SurfaceOutput out;
    try {
        if (!(xmin < xmax) || !(ymin < ymax)) {
            out.error = "plot.empty_window";
            return out;
        }
        Ex f = parseODEExpr(input, x, nullptr, {x, y, "e", "pi"});
        nx = std::max(8, std::min(nx, 160));
        ny = std::max(8, std::min(ny, 160));
        out.xmin = xmin;
        out.xmax = xmax;
        out.ymin = ymin;
        out.ymax = ymax;
        out.nx = nx;
        out.ny = ny;
        out.zs.reserve((size_t)nx * ny);
        const double step = std::max((xmax - xmin) / std::max(1, nx - 1),
                                     (ymax - ymin) / std::max(1, ny - 1));
        for (int r = 0; r < ny; ++r) {
            const double yv = ymin + (ymax - ymin) * (double)r / (double)(ny - 1);
            for (int c = 0; c < nx; ++c) {
                const double xv = xmin + (xmax - xmin) * (double)c / (double)(nx - 1);
                bool ok = false;
                double zv = at2(f, x, xv, y, yv, &ok);
                if (!ok || !std::isfinite(zv)) {
                    double limit = 0.0;
                    if (removableLimit(f, x, y, xv, yv, step * 1e-2, limit)) {
                        zv = limit;
                        ok = true;
                    }
                }
                out.zs.push_back(ok && std::isfinite(zv) ? zv : kNaN);
            }
        }
        out.ok = true;
    } catch (const std::exception& e) {
        out.error = "plot.failed";
    }
    return out;
}

} // namespace ode
