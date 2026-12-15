// Infinit Lab — function graph and trajectory workbenches: field_and_trajectory implementation.
// SPDX-License-Identifier: Apache-2.0

#include "visualization/plotting/internal.hpp"

namespace ode {

using namespace graph_detail;

FieldOutput analyseField(const std::string& input, const std::string& x, const std::string& y,
                         double xmin, double xmax, double ymin, double ymax, int cols,
                         int rows, int curveCount,
                         const std::vector<std::pair<double, double>>& ics) {
    FieldOutput out;
    try {
        if (!(xmin < xmax) || !(ymin < ymax)) {
            out.error = "plot.empty_window";
            return out;
        }
        std::string dep;
        Ex F = parseODEExpr(input, x, &dep, {x, y, "c"});
        const std::string depVar = dep.empty() ? y : dep;
        Ex slope;
        std::string why;
        // A bare expression with no derivative and no '=' is the right-hand
        // side itself: `y - x^2 + 1` means y' = y - x^2 + 1.  An actual
        // equation still has to be solved for y'.
        const bool bareRhs = input.find('=') == std::string::npos && !hasDerivative(F);
        if (bareRhs) {
            slope = simplify(F);
        } else if (extractSlope(F, x, depVar, slope, why) != SlopeResult::Ok) {
            out.error = "plot.unsupported_form";
            return out;
        }
        // A quadratic in y' has two solution branches (Clairaut and Lagrange
        // belong here). Keeping both branches numerically and following the
        // nearest one stops a trajectory from jumping between sheets.
        SlopeFunction field(slope, nullptr, nullptr, nullptr, x, depVar);
        Ex marker = Sym("__p");
        Ex G = substituteSubexpr(F, Deriv(Sym(depVar), x, 1), marker);
        std::vector<Ex> cs;
        const bool quadratic = polyCoeffs(expand(G), "__p", cs) && cs.size() == 3 &&
                               !cs[2]->isZero();
        if (quadratic) {
            field = SlopeFunction(nullptr, cs[2], cs[1], cs[0], x, depVar);
            out.rhs = "(" + toPretty(cs[2]) + ")(y′)² + (" + toPretty(cs[1]) + ")y′ + (" +
                      toPretty(cs[0]) + ") = 0";
        } else {
            out.rhs = toPretty(slope);
        }
        out.xmin = xmin;
        out.xmax = xmax;
        out.ymin = ymin;
        out.ymax = ymax;
        cols = std::max(4, std::min(cols, 61));
        rows = std::max(4, std::min(rows, 61));
        out.cols = cols;
        out.rows = rows;

        out.slopes.reserve((size_t)cols * rows);
        for (int r = 0; r < rows; ++r) {
            const double yv = ymin + (ymax - ymin) * (double)r / (double)(rows - 1);
            for (int c = 0; c < cols; ++c) {
                const double xv = xmin + (xmax - xmin) * (double)c / (double)(cols - 1);
                bool ok = false;
                const double m = field.at(xv, yv, 0, &ok);
                out.slopes.push_back(ok && std::isfinite(m) ? m : kNaN);
            }
        }

        std::vector<std::pair<double, double>> seeds = ics;
        curveCount = std::max(0, std::min(curveCount, 9));
        if (seeds.empty() && curveCount > 0) {
            const double xMid = 0.5 * (xmin + xmax);
            for (int i = 0; i < curveCount; ++i) {
                const double t = (double)(i + 1) / (double)(curveCount + 1);
                seeds.emplace_back(xMid, ymin + (ymax - ymin) * t);
            }
        }
        const double yLimit = std::max(std::fabs(ymin), std::fabs(ymax)) * 3.0 + 8.0;
        for (const auto& seed : seeds) {
            FieldCurve curve;
            curve.icX = seed.first;
            curve.icY = seed.second;
            integrateTrajectory(field, seed.first, seed.second, xmax, curve, yLimit);
            if (curve.ok) {
                FieldCurve back;
                integrateTrajectory(field, seed.first, seed.second, xmin, back, yLimit);
                if (back.ok) {
                    for (size_t i = 1; i < back.xs.size(); ++i) {
                        curve.xs.push_back(back.xs[i]);
                        curve.ys.push_back(back.ys[i]);
                    }
                    std::vector<size_t> order(curve.xs.size());
                    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
                    std::sort(order.begin(), order.end(),
                              [&](size_t a, size_t b) { return curve.xs[a] < curve.xs[b]; });
                    std::vector<double> sx;
                    std::vector<double> sy;
                    sx.reserve(order.size());
                    sy.reserve(order.size());
                    for (size_t idx : order) {
                        sx.push_back(curve.xs[idx]);
                        sy.push_back(curve.ys[idx]);
                    }
                    curve.xs.swap(sx);
                    curve.ys.swap(sy);
                }
                out.curves.push_back(curve);
            }
        }
        out.ok = true;
    } catch (const std::exception& e) {
        out.error = "plot.failed";
    }
    return out;
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace graph_detail {

// Highest derivative order of `dep` with respect to `x` in the expression.
int maxDerivativeOrder(const Ex& e, const std::string& dep, const std::string& x) {
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(dep) && e->args[1]->isSym(x)) {
        return derivOrder(e);
    }
    int best = 0;
    for (const auto& a : e->args) best = std::max(best, maxDerivativeOrder(a, dep, x));
    return best;
}

} // namespace graph_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

TrajectoryOutput analyseTrajectory(const std::string& input, const std::string& x,
                                   const std::string& y, double xmin, double xmax,
                                   int curveCount,
                                   const std::vector<TrajectorySeed>& seedsIn) {
    TrajectoryOutput out;
    try {
        if (!(xmin < xmax)) {
            out.error = "plot.empty_window";
            return out;
        }
        std::string dep;
        Ex F = parseODEExpr(input, x, &dep, {x, y, "c"});
        const std::string depVar = dep.empty() ? y : dep;
        const int order = maxDerivativeOrder(F, depVar, x);
        if (order < 2 || order > 6) {
            out.error = "plot.numeric_order";
            return out;
        }
        out.order = order;

        Ex marker = Sym("__q");
        Ex G = substituteSubexpr(F, Deriv(Sym(depVar), x, order), marker);
        std::vector<Ex> cs;
        if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2 || cs[1]->isZero()) {
            out.error = "plot.linear_requirement";
            return out;
        }
        Ex rhs = simplify(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));

        // Replace y', y'', ... with the state variables of the first-order system.
        Ex rhsState = rhs;
        for (int k = 1; k < order; ++k) {
            rhsState = substituteSubexpr(rhsState, Deriv(Sym(depVar), x, k),
                                         Sym("__d" + std::to_string(k)));
        }
        if (maxDerivativeOrder(rhsState, depVar, x) > 0) {
            out.error = "plot.isolate_derivative";
            return out;
        }
        out.rhs = toPlain(rhs);
        out.xmin = xmin;
        out.xmax = xmax;

        auto system = [&](double xv, const std::vector<double>& z,
                          std::vector<double>& dz) -> bool {
            dz.assign((size_t)order, 0.0);
            for (int i = 0; i + 1 < order; ++i) dz[(size_t)i] = z[(size_t)i + 1];
            std::map<std::string, double> vars;
            vars[x] = xv;
            vars[depVar] = z[0];
            for (int k = 1; k < order; ++k) vars["__d" + std::to_string(k)] = z[(size_t)k];
            bool ok = false;
            const double top = evalReal(rhsState, vars, &ok);
            if (!ok || !std::isfinite(top)) return false;
            dz[(size_t)order - 1] = top;
            return true;
        };

        const int steps = 360;
        const double stateLimit = 1e6;
        auto integrate = [&](const TrajectorySeed& seed, double xEnd, FieldCurve& curve) {
            const double h = (xEnd - seed.x0) / (double)steps;
            if (!std::isfinite(h) || h == 0) return;
            std::vector<double> z((size_t)order, 0.0);
            z[0] = seed.y0;
            if (order >= 2) z[1] = seed.v0;
            double xv = seed.x0;
            curve.xs.push_back(xv);
            curve.ys.push_back(z[0]);
            std::vector<double> k1, k2, k3, k4, tmp;
            for (int i = 0; i < steps; ++i) {
                if (!system(xv, z, k1)) break;
                tmp.resize((size_t)order);
                for (int j = 0; j < order; ++j) tmp[(size_t)j] = z[(size_t)j] + 0.5 * h * k1[(size_t)j];
                if (!system(xv + h / 2, tmp, k2)) break;
                for (int j = 0; j < order; ++j) tmp[(size_t)j] = z[(size_t)j] + 0.5 * h * k2[(size_t)j];
                if (!system(xv + h / 2, tmp, k3)) break;
                for (int j = 0; j < order; ++j) tmp[(size_t)j] = z[(size_t)j] + h * k3[(size_t)j];
                if (!system(xv + h, tmp, k4)) break;
                bool finite = true;
                for (int j = 0; j < order; ++j) {
                    z[(size_t)j] += h * (k1[(size_t)j] + 2 * k2[(size_t)j] +
                                         2 * k3[(size_t)j] + k4[(size_t)j]) /
                                    6.0;
                    if (!std::isfinite(z[(size_t)j]) || std::fabs(z[(size_t)j]) > stateLimit) {
                        finite = false;
                        break;
                    }
                }
                if (!finite) break;
                xv += h;
                curve.xs.push_back(xv);
                curve.ys.push_back(z[0]);
            }
            curve.ok = curve.xs.size() > 1;
        };

        std::vector<TrajectorySeed> seeds = seedsIn;
        curveCount = std::max(1, std::min(curveCount, 12));
        if (seeds.empty()) {
            const double xMid = 0.5 * (xmin + xmax);
            for (int i = 0; i < curveCount; ++i) {
                const double t = (double)(i + 1) / (double)(curveCount + 1);
                seeds.push_back({xMid, -2.0 + 4.0 * t, 0.0});
            }
            // A few slopes make the two-parameter family visible instead of a
            // stack of parallel translates.
            seeds.push_back({xMid, 0.0, 1.5});
            seeds.push_back({xMid, 0.0, -1.5});
        }

        for (const auto& seed : seeds) {
            FieldCurve curve;
            curve.icX = seed.x0;
            curve.icY = seed.y0;
            integrate(seed, xmax, curve);
            if (curve.ok) {
                FieldCurve back;
                integrate(seed, xmin, back);
                if (back.ok) {
                    for (size_t i = 1; i < back.xs.size(); ++i) {
                        curve.xs.push_back(back.xs[i]);
                        curve.ys.push_back(back.ys[i]);
                    }
                    std::vector<size_t> orderIdx(curve.xs.size());
                    for (size_t i = 0; i < orderIdx.size(); ++i) orderIdx[i] = i;
                    std::sort(orderIdx.begin(), orderIdx.end(),
                              [&](size_t a, size_t b) { return curve.xs[a] < curve.xs[b]; });
                    std::vector<double> sx;
                    std::vector<double> sy;
                    sx.reserve(orderIdx.size());
                    sy.reserve(orderIdx.size());
                    for (size_t idx : orderIdx) {
                        sx.push_back(curve.xs[idx]);
                        sy.push_back(curve.ys[idx]);
                    }
                    curve.xs.swap(sx);
                    curve.ys.swap(sy);
                }
                out.curves.push_back(curve);
            }
        }
        out.ok = !out.curves.empty();
        if (!out.ok && out.error.empty()) {
            out.error = "plot.domain_exit";
        }
    } catch (const std::exception& e) {
        out.error = "plot.failed";
    }
    return out;
}

// A point that falls exactly on a removable singularity (sin(r)/r at the
// origin, for example) evaluates to NaN, which would leave a hole in an
// otherwise smooth surface.  Probe a shrinking neighbourhood in several
// directions and adopt the common limit when all probes agree.

} // namespace ode
