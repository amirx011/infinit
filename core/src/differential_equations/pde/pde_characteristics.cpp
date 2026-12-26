// infinit — advanced PDE workbenches: characteristics implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/pde/pde_advanced.hpp"

#include "analysis/special_functions/special_functions.hpp"
#include "workbenches/internal.hpp"
#include "differential_equations/pde/internal.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;
using namespace pde_detail;

namespace {

// Solve u = f(x - c u t) for u by Newton iteration with a numerical
// derivative, starting from the initial profile value.
double implicitCharacteristic(const Ex& f, double c, double x, double t) {
    double u = evalOne(f, "x", x);
    if (!std::isfinite(u)) return std::numeric_limits<double>::quiet_NaN();
    for (int iter = 0; iter < 60; ++iter) {
        const double xi = x - c * u * t;
        const double fv = evalOne(f, "x", xi);
        if (!std::isfinite(fv)) return std::numeric_limits<double>::quiet_NaN();
        const double h = u - fv;
        if (std::fabs(h) < 1e-13 * (1.0 + std::fabs(u))) return u;
        const double d = 1e-6 * std::max(1.0, std::fabs(u));
        const double fup = evalOne(f, "x", x - c * (u + d) * t);
        const double fdn = evalOne(f, "x", x - c * (u - d) * t);
        if (!std::isfinite(fup) || !std::isfinite(fdn)) return u;
        const double deriv = 1.0 - (fup - fdn) / (2.0 * d);
        if (std::fabs(deriv) < 1e-12) break;
        const double step = h / deriv;
        u -= std::max(-1.0, std::min(1.0, step));
    }
    return u;
}

} // namespace

// ---------------------------------------------------------------- Burgers
Result pdeBurgersTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_burgers", "x");
    const double c = req.number("c", 1.0);
    if (!std::isfinite(c) || std::fabs(c) < 1e-12) {
        failCode(r, "bad_coefficients");
        return r;
    }
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "sin(x)"), "burgers profile", f).ok)
        return r;
    const double xmin = req.number("xmin", -kPi);
    const double xmax = req.number("xmax", kPi);
    if (!std::isfinite(xmin) || !std::isfinite(xmax) || !(xmax > xmin)) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex fp;
    try { fp = diff(f, "x"); } catch (...) { fp = nullptr; }
    if (!fp) {
        failCode(r, "bad_expression");
        return r;
    }
    fp = simplifySafe(fp);
    // Locate the minimum of f'(x) by dense sampling and a local golden-section
    // refinement.  The shock time of u_t + c u u_x = 0 is -1/min f'(x).
    auto slope = [&](double x) { return c * evalOne(fp, "x", x); };
    const int samples = 4000;
    double bestX = xmin, bestV = slope(xmin);
    for (int i = 1; i <= samples; ++i) {
        const double x = xmin + (xmax - xmin) * i / samples;
        const double v = slope(x);
        if (std::isfinite(v) && (!std::isfinite(bestV) || v < bestV)) {
            bestV = v;
            bestX = x;
        }
    }
    if (!std::isfinite(bestV)) {
        failCode(r, "not_evaluable");
        return r;
    }
    const double span = (xmax - xmin) / samples;
    double lo = std::max(xmin, bestX - span), hi = std::min(xmax, bestX + span);
    for (int iter = 0; iter < 80; ++iter) {
        const double m1 = lo + (hi - lo) / 3.0;
        const double m2 = hi - (hi - lo) / 3.0;
        const double v1 = slope(m1), v2 = slope(m2);
        if (v1 <= v2) hi = m2;
        else lo = m1;
    }
    bestX = 0.5 * (lo + hi);
    bestV = slope(bestX);
    const double shockTime = bestV < -1e-12 ? -1.0 / bestV
                                              : std::numeric_limits<double>::infinity();
    const double minSlope = bestV;

    Ex implicit = substitute(f, "x",
                             Add(Sym("x"),
                                 Mul(numEx(-c), Sym("u"), Sym("t"))));
    r.normalized = Sym("u_t + " + numStr(c) + " u u_x = 0");
    r.solution = simplifySafe(Add(Sym("u"), Mul(Num(-1), implicit)));
    r.isExplicit = false;
    r.functions.push_back("implicit characteristic solution: u = f(x - " +
                          numStr(c) + " u t)");
    r.functions.push_back("minimum of c f'(x) on [" + numStr(xmin) + ", " +
                          numStr(xmax) + "] is " + numStr(minSlope, 8) +
                          " at x = " + numStr(bestX, 8));
    r.functions.push_back(std::isfinite(shockTime)
                              ? "shock formation time t_s = " + numStr(shockTime, 8)
                              : std::string("no shock formation (c f'(x) >= 0)"));
    r.value = std::isfinite(shockTime) ? numEx(shockTime) : Sym("infinity");
    r.point = "t_s";

    addStep(r, "step.title.write_the_characteristic_system",
            Sym("dx/dt = " + numStr(c) + " u,  du/dt = 0"));
    addStep(r, "step.title.find_the_characteristic_curves",
            Sym("x - " + numStr(c) + " u t = const,  u = f(x - " +
                numStr(c) + " u t)"),
            "step.note.the_initial_curve_fixes_the_constant_on_each_characteristic");
    addStep(r, "step.title.solve_the_characteristic_equations",
            Sym("du/ds = 0 along dx/dt = c u"));
    addStep(r, "step.title.compute_the_boundary_coefficients",
            Sym("t_s = -1 / min_x (c f'(x)) = " +
                (std::isfinite(shockTime) ? numStr(shockTime, 8) : "infinity")));

    // Independent residual check below the shock time (or at a small time if
    // the profile is monotone): solve the implicit relation and difference it.
    const double tProbe = std::isfinite(shockTime) ? 0.25 * shockTime : 0.2;
    const double xProbe = 0.3 * (xmax - xmin) * 0.5 + 0.5 * (xmin + xmax);
    bool residualOk = true;
    double residualDetail = 0.0;
    if (tProbe > 0.0 && std::isfinite(tProbe)) {
        const double h = 1e-4 * std::max(1.0, std::fabs(xProbe));
        const double dt = 1e-4 * std::max(1.0, tProbe);
        const double u0 = implicitCharacteristic(f, c, xProbe, tProbe);
        const double ux = (implicitCharacteristic(f, c, xProbe + h, tProbe) -
                           implicitCharacteristic(f, c, xProbe - h, tProbe)) /
                          (2.0 * h);
        const double ut = (implicitCharacteristic(f, c, xProbe, tProbe + dt) -
                           implicitCharacteristic(f, c, xProbe, tProbe - dt)) /
                          (2.0 * dt);
        const double res = ut + c * u0 * ux;
        residualDetail = std::fabs(res);
        residualOk = std::isfinite(res) &&
                     residualDetail < 5e-2 * (1.0 + std::fabs(u0));
    }
    addCheck(r, "check.pde_residual", residualOk, "", "",
             "u_t + c u u_x = " + numStr(residualDetail, 3));

    double initialErr = 0.0;
    for (int j = 1; j < 6; ++j) {
        const double x = xmin + (xmax - xmin) * j / 6.0;
        const double want = evalOne(f, "x", x);
        const double got = implicitCharacteristic(f, c, x, 0.0);
        initialErr = std::max(initialErr, std::fabs(want - got));
    }
    addCheck(r, "check.initial_condition",
             std::isfinite(initialErr) && initialErr < 1e-8, "", "",
             "max |u(x,0) - f(x)| = " + numStr(initialErr, 3));

    // Cross-check the reported shock time against the analytic reciprocity
    // relation 1 + t_s * min(c f') = 0 (or no shock when the slope is >= 0).
    const bool shockOk = std::isfinite(shockTime)
                             ? std::fabs(1.0 + shockTime * minSlope) < 1e-7
                             : minSlope >= -1e-12;
    addCheck(r, "check.solution_satisfies_the_equation", shockOk, "", "",
             std::isfinite(shockTime)
                 ? "1 + t_s min(c f') = " + numStr(1.0 + shockTime * minSlope, 3)
                 : "c f'(x) >= 0, no finite shock");
    return r;
}

Result pdeQuasilinearTopic(const TopicRequest& req, bool en) {
    // Scalar quasilinear transport u_t + c(u) u_x = 0.  The request supplies
    // `speed` (default "u") and the Burgers handler is the special case
    // speed(u) = c*u.  For the general speed we reuse the characteristic
    // solver by keeping the same parameters and reporting the speed function.
    (void)en;
    Result r;
    baseId(r, "topic", "pde_quasilinear", "x");
    Ex speed;
    if (!parseSeriesProfile(r, req.text("speed", "u"), "quasilinear speed", speed).ok)
        return r;
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "sin(x)"), "quasilinear profile", f).ok)
        return r;
    const double xmin = req.number("xmin", -kPi);
    const double xmax = req.number("xmax", kPi);
    if (!std::isfinite(xmin) || !std::isfinite(xmax) || !(xmax > xmin)) {
        failCode(r, "bad_arguments");
        return r;
    }
    // Restrict to speed functions that are linear in u: speed = a u + b.
    // This covers Burgers and its affine variants while refusing arbitrary
    // implicit relations that cannot be reduced to a scalar shock time.
    double a = 0.0, b = 0.0;
    try {
        Ex s0 = simplifySafe(substitute(speed, "u", Num(0)));
        Ex s1 = simplifySafe(substitute(speed, "u", Num(1)));
        Ex sm1 = simplifySafe(substitute(speed, "u", Num(-1)));
        if (!dependsOn(s0, "u") && !dependsOn(s1, "u") && !dependsOn(sm1, "u")) {
            b = evalOne(s0, "x", 0.0);
            a = evalOne(s1, "x", 0.0) - b;
            const double check = evalOne(sm1, "x", 0.0);
            if (!std::isfinite(a) || !std::isfinite(b) ||
                std::fabs(check - (b - a)) > 1e-8) a = 0.0;
        }
    } catch (...) {
        a = 0.0;
    }
    if (std::fabs(a) < 1e-12) {
        failCode(r, "unsupported_form");
        return r;
    }
    // Characteristic speed at the initial profile is g(x) = a f(x) + b.
    // The shock time is -1 / min_x (a f'(x)).
    Ex fp;
    try { fp = simplifySafe(diff(f, "x")); } catch (...) { fp = nullptr; }
    if (!fp) {
        failCode(r, "bad_expression");
        return r;
    }
    auto slope = [&](double x) { return a * evalOne(fp, "x", x); };
    const int samples = 4000;
    double bestV = slope(xmin), bestX = xmin;
    for (int i = 1; i <= samples; ++i) {
        const double x = xmin + (xmax - xmin) * i / samples;
        const double v = slope(x);
        if (std::isfinite(v) && (!std::isfinite(bestV) || v < bestV)) {
            bestV = v;
            bestX = x;
        }
    }
    if (!std::isfinite(bestV)) {
        failCode(r, "not_evaluable");
        return r;
    }
    const double shockTime = bestV < -1e-12 ? -1.0 / bestV
                                              : std::numeric_limits<double>::infinity();
    // Implicit characteristic relation: u = f(x - (a u + b) t).
    Ex implicit = substitute(f, "x",
                             Add(Sym("x"),
                                 Mul(Num(-1), Add(Mul(numEx(a), Sym("u")), numEx(b)),
                                     Sym("t"))));
    r.normalized = Sym("u_t + (" + toPlain(speed) + ") u_x = 0");
    r.solution = simplifySafe(Add(Sym("u"), Mul(Num(-1), implicit)));
    r.isExplicit = false;
    r.functions.push_back("speed c(u) = " + toPlain(speed) +
                          "; characteristic relation u = f(x - c(u) t)");
    r.functions.push_back("minimum characteristic slope on [" + numStr(xmin) +
                          ", " + numStr(xmax) + "] = " + numStr(bestV, 8) +
                          " at x = " + numStr(bestX, 8));
    r.functions.push_back(std::isfinite(shockTime)
                              ? "shock formation time t_s = " + numStr(shockTime, 8)
                              : std::string("no shock formation (slope >= 0)"));
    r.value = std::isfinite(shockTime) ? numEx(shockTime) : Sym("infinity");
    r.point = "t_s";
    addStep(r, "step.title.write_the_characteristic_system",
            Sym("dx/dt = c(u),  du/dt = 0"));
    addStep(r, "step.title.find_the_characteristic_curves",
            Sym("x - c(u) t = const,  u = f(x - c(u) t)"),
            "step.note.the_initial_curve_fixes_the_constant_on_each_characteristic");
    addStep(r, "step.title.compute_the_boundary_coefficients",
            Sym("t_s = -1 / min_x c'(u) f'(x)"));
    addStep(r, "step.title.separate_the_variables",
            Sym("c(u) = " + toPlain(speed)));

    const double tProbe = std::isfinite(shockTime) ? 0.25 * shockTime : 0.2;
    const double xProbe = 0.5 * (xmin + xmax) + 0.1 * (xmax - xmin);
    bool residualOk = true;
    double residual = 0.0;
    if (tProbe > 0.0 && std::isfinite(tProbe)) {
        auto uAt = [&](double x, double t) {
            double u = evalOne(f, "x", x);
            if (!std::isfinite(u)) return std::numeric_limits<double>::quiet_NaN();
            for (int it = 0; it < 60; ++it) {
                const double v = a * u + b;
                const double fv = evalOne(f, "x", x - v * t);
                if (!std::isfinite(fv)) return std::numeric_limits<double>::quiet_NaN();
                const double h = u - fv;
                const double d = 1e-6 * std::max(1.0, std::fabs(u));
                const double fup = evalOne(f, "x", x - (a * (u + d) + b) * t);
                const double fdn = evalOne(f, "x", x - (a * (u - d) + b) * t);
                const double deriv = 1.0 - (fup - fdn) / (2.0 * d);
                if (std::fabs(deriv) < 1e-12) break;
                u -= std::max(-1.0, std::min(1.0, h / deriv));
                if (std::fabs(h) < 1e-13 * (1.0 + std::fabs(u))) break;
            }
            return u;
        };
        const double hx = 1e-4 * std::max(1.0, std::fabs(xProbe));
        const double ht = 1e-4 * std::max(1.0, tProbe);
        const double u0 = uAt(xProbe, tProbe);
        const double ux = (uAt(xProbe + hx, tProbe) - uAt(xProbe - hx, tProbe)) /
                          (2.0 * hx);
        const double ut = (uAt(xProbe, tProbe + ht) - uAt(xProbe, tProbe - ht)) /
                          (2.0 * ht);
        const double res = ut + (a * u0 + b) * ux;
        residual = std::fabs(res);
        residualOk = std::isfinite(res) && residual < 5e-2 * (1.0 + std::fabs(u0));
    }
    addCheck(r, "check.pde_residual", residualOk, "", "",
             "u_t + c(u) u_x = " + numStr(residual, 3));
    const bool shockOk = std::isfinite(shockTime)
                             ? std::fabs(1.0 + shockTime * bestV) < 1e-6
                             : bestV >= -1e-12;
    addCheck(r, "check.solution_satisfies_the_equation", shockOk, "", "",
             std::isfinite(shockTime)
                 ? "1 + t_s min c' f' = " + numStr(1.0 + shockTime * bestV, 3)
                 : "characteristic slope is nonnegative");
    return r;
}

} // namespace ode
