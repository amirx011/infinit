// Infinit Lab — function graph and trajectory workbenches: helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "visualization/plotting/internal.hpp"

namespace ode {

using namespace graph_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace graph_detail {

Ex withConstants(const Ex& e, const std::map<std::string, double>& constants) {
    Ex out = e;
    for (const auto& kv : constants) {
        if (!std::isfinite(kv.second)) continue;
        out = substitute(out, kv.first, Num(Rational::fromDouble(kv.second)));
    }
    return out;
}

double at(const Ex& f, const std::string& x, double xv, bool* okp) {
    std::map<std::string, double> vars;
    vars[x] = xv;
    return evalReal(f, vars, okp);
}

double at2(const Ex& f, const std::string& x, double xv, const std::string& y, double yv,
           bool* okp) {
    std::map<std::string, double> vars;
    vars[x] = xv;
    vars[y] = yv;
    return evalReal(f, vars, okp);
}

bool finiteValue(double v) { return std::isfinite(v); }

bool containsTrigFunc(const Ex& e) {
    if (!e) return false;
    if (e->kind == Kind::Func &&
        (e->name == "sin" || e->name == "cos" || e->name == "tan" ||
         e->name == "cot" || e->name == "sec" || e->name == "csc"))
        return true;
    for (const auto& a : e->args)
        if (containsTrigFunc(a)) return true;
    return false;
}

void collectTraits(const Ex& e, Traits& t) {
    if (!e) return;
    if (e->kind == Kind::Pow) {
        if (e->args.size() == 2 && e->args[1]->isNum() && e->args[1]->num.n < 0) {
            t.rational = true;
            // 1/cos and 1/sin are sec and csc: trigonometric singularities.
            if (containsTrigFunc(e->args[0])) t.trigonometric = true;
        }
        if (e->args.size() == 2 && e->args[1]->isNum() && !e->args[1]->num.isInt()) {
            t.root = true;
        }
    }
    if (e->kind == Kind::Func) {
        if (e->name == "sqrt") t.root = true;
        if (e->name == "ln" || e->name == "log") t.logarithm = true;
        if (e->name == "tan" || e->name == "cot" || e->name == "sec" || e->name == "csc") {
            t.trigonometric = true;
        }
    }
    for (const auto& a : e->args) collectTraits(a, t);
}

std::string classify(const Traits& t) {
    // A reciprocal of a trig factor (sec, 1/cos, 1/tan, …) is trigonometric,
    // not rational, even though it is written as a negative power.
    if (t.trigonometric && !t.root && !t.logarithm) return "trigonometric";
    if (t.rational && (t.root || t.logarithm)) return "mixed";
    if (t.rational) return "rational";
    if (t.root) return "root";
    if (t.logarithm) return "logarithm";
    if (t.trigonometric) return "trigonometric";
    return "polynomial";
}

// Bisects between a valid and an invalid x. Returns the boundary estimate.
double refineBoundary(const Ex& f, const std::string& x, double good, double bad) {
    for (int i = 0; i < 60; ++i) {
        const double mid = 0.5 * (good + bad);
        bool ok = false;
        at(f, x, mid, &ok);
        if (ok) {
            good = mid;
        } else {
            bad = mid;
        }
        if (std::fabs(bad - good) <= 1e-12 * std::max(1.0, std::fabs(mid))) break;
    }
    return 0.5 * (good + bad);
}

bool definedAt(const Ex& f, const std::string& x, double xv) {
    bool ok = false;
    at(f, x, xv, &ok);
    return ok;
}

// Numeric limit at a finite singular point from one side.
double sideLimit(const Ex& f, const std::string& x, double point, double dir, bool* okp) {
    const double scale = std::max(1.0, std::fabs(point));
    double last = kNaN;
    for (int i = 0; i < 6; ++i) {
        const double d = scale * std::pow(10.0, -3.0 - 0.5 * i);
        bool ok = false;
        const double v = at(f, x, point + dir * d, &ok);
        if (!ok) {
            *okp = false;
            return kNaN;
        }
        last = v;
    }
    *okp = true;
    return last;
}

bool divergesAt(const Ex& f, const std::string& x, double point, double dir, int* sign) {
    const double scale = std::max(1.0, std::fabs(point));
    double v[5];
    for (int i = 0; i < 5; ++i) {
        const double d = scale * std::pow(10.0, -3.0 - 1.0 * i);
        bool ok = false;
        v[i] = at(f, x, point + dir * d, &ok);
        if (!ok || !std::isfinite(v[i])) return false;
    }
    const double d1 = std::fabs(v[1] - v[0]);
    const double d4 = std::fabs(v[4] - v[3]);
    if (std::fabs(v[4]) < 1e3 && d4 < d1 * 0.5) return false;
    bool grows = true;
    for (int i = 1; i < 5; ++i) {
        if (!(std::fabs(v[i]) > std::fabs(v[i - 1]) * 1.05)) grows = false;
    }
    if (grows && std::fabs(v[4]) > std::fabs(v[0]) * 1.2) {
        if (sign) *sign = v[4] < 0 ? -1 : 1;
        return true;
    }
    for (int i = 1; i < 5; ++i) {
        if (std::fabs(v[i]) > 1e3 && std::fabs(v[i]) > std::fabs(v[i - 1]) * 3.0) {
            if (sign) *sign = v[i] < 0 ? -1 : 1;
            return true;
        }
    }
    return false;
}

// Tends to infinity at an infinite edge? `dir` is +1 for +∞.
bool divergesAtInfinity(const Ex& f, const std::string& x, double edge, double dir, int* sign) {
    const double base = std::max(1.0, std::fabs(edge));
    double v[5];
    for (int i = 0; i < 5; ++i) {
        bool ok = false;
        v[i] = at(f, x, dir * base * std::pow(3.0, i + 1), &ok);
        if (!ok || !std::isfinite(v[i])) {
            // Overflow or an undefined far value. On an unbounded domain a
            // finite predecessor that could not be extended means growth.
            if (i > 0 && std::isfinite(v[i - 1])) {
                if (sign) *sign = v[i - 1] < 0 ? -1 : 1;
                return true;
            }
            return false;
        }
    }
    // Settling to a finite value is not divergence.
    const double d1 = std::fabs(v[1] - v[0]);
    const double d4 = std::fabs(v[4] - v[3]);
    if (d4 < d1 * 0.5) return false;
    bool grows = true;
    bool shrinks = true;
    for (int i = 1; i < 5; ++i) {
        if (!(std::fabs(v[i]) > std::fabs(v[i - 1]))) grows = false;
        if (!(std::fabs(v[i]) < std::fabs(v[i - 1]))) shrinks = false;
    }
    if (grows) {
        if (sign) *sign = v[4] < 0 ? -1 : 1;
        return true;
    }
    if (shrinks) return false;
    // Explosive growth that is not strictly monotone (e.g. oscillating with a
    // growing envelope) still diverges.
    for (int i = 1; i < 5; ++i) {
        if (std::fabs(v[i]) > 1e3 && std::fabs(v[i]) > std::fabs(v[i - 1]) * 3.0) {
            if (sign) *sign = v[i] < 0 ? -1 : 1;
            return true;
        }
    }
    return false;
}

double tailLimit(const Ex& f, const std::string& x, double edge, double dir, bool* finiteOut) {
    const double base = std::max(1.0, std::fabs(edge));
    bool ok = false;
    const double v1 = at(f, x, dir * base * 32.0, &ok);
    if (!ok || !std::isfinite(v1)) {
        *finiteOut = false;
        return kNaN;
    }
    const double v2 = at(f, x, dir * base * 1024.0, &ok);
    if (!ok || !std::isfinite(v2)) {
        *finiteOut = false;
        return kNaN;
    }
    if (std::fabs(v2) > 1e7) {
        *finiteOut = false;
        return kNaN;
    }
    // A tail that decays geometrically toward zero converges even though the
    // absolute gap test below can be too coarse for small values.
    if (std::fabs(v2) < 0.1 && std::fabs(v2) < 0.5 * std::fabs(v1)) {
        *finiteOut = true;
        return 0.0;
    }
    if (std::fabs(v2 - v1) <=
        1e-2 * std::max(1e-12, std::max(std::fabs(v1), std::fabs(v2)))) {
        *finiteOut = true;
        return v2;
    }
    *finiteOut = false;
    return kNaN;
}

} // namespace graph_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
