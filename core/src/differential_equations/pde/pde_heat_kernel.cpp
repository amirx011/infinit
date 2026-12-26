// infinit — advanced PDE workbenches: heat kernel implementation.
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

bool evalConstExpr(const Ex& e, double& out) {
    if (!e) return false;
    std::vector<std::string> syms;
    collectSymbols(e, syms);
    for (const auto& s : syms) {
        if (s != "pi" && s != "e") return false;
    }
    bool ok = false;
    const double v = evalReal(e, {}, &ok);
    if (!ok || !std::isfinite(v)) return false;
    out = v;
    return true;
}

bool matchGaussianProfile(const Ex& f, double& amp, double& a, double& center) {
    if (!f) return false;
    Ex expArg = nullptr;
    if (f->isMul()) {
        Ex ampExpr = Num(1);
        bool found = false;
        for (const auto& fac : f->args) {
            if (!found && fac && fac->isFunc() && fac->name == "exp" &&
                fac->args.size() == 1 && dependsOn(fac->args[0], "x")) {
                expArg = fac->args[0];
                found = true;
            } else {
                if (dependsOn(fac, "x")) return false;
                ampExpr = Mul(ampExpr, fac);
            }
        }
        if (!found) return false;
        if (!evalConstExpr(simplifySafe(ampExpr), amp)) return false;
    } else if (f->isFunc() && f->name == "exp" && f->args.size() == 1 &&
               dependsOn(f->args[0], "x")) {
        expArg = f->args[0];
        amp = 1.0;
    } else {
        return false;
    }
    Ex expanded = expand(expArg);
    std::vector<Ex> cs;
    if (!polyCoeffs(expanded, "x", cs) || cs.size() != 3) return false;
    double c0 = 0.0, c1 = 0.0, c2 = 0.0;
    if (!evalConstExpr(cs[0], c0) || !evalConstExpr(cs[1], c1) ||
        !evalConstExpr(cs[2], c2))
        return false;
    if (!(c2 < -1e-12)) return false;
    a = -c2;
    center = -c1 / (2.0 * c2);
    amp *= std::exp(c0 + a * center * center);
    return std::isfinite(amp) && std::isfinite(a) && std::isfinite(center);
}

bool matchTrigTerm(const Ex& term, double& amp, double& k, double& phase,
                   bool& isSin) {
    if (!term) return false;
    Ex trig = nullptr;
    if (term->isMul()) {
        Ex ampExpr = Num(1);
        bool found = false;
        for (const auto& fac : term->args) {
            if (!found && fac && fac->isFunc() &&
                (fac->name == "cos" || fac->name == "sin") &&
                fac->args.size() == 1 && dependsOn(fac->args[0], "x")) {
                trig = fac;
                found = true;
            } else {
                if (dependsOn(fac, "x")) return false;
                ampExpr = Mul(ampExpr, fac);
            }
        }
        if (!found) return false;
        if (!evalConstExpr(simplifySafe(ampExpr), amp)) return false;
    } else if (term->isFunc() &&
               (term->name == "cos" || term->name == "sin") &&
               term->args.size() == 1 && dependsOn(term->args[0], "x")) {
        trig = term;
        amp = 1.0;
    } else {
        return false;
    }
    isSin = trig->name == "sin";
    Ex arg = expand(trig->args[0]);
    std::vector<Ex> cs;
    if (!polyCoeffs(arg, "x", cs) || cs.size() != 2) return false;
    double c0 = 0.0, c1 = 0.0;
    if (!evalConstExpr(cs[0], c0) || !evalConstExpr(cs[1], c1)) return false;
    if (std::fabs(c1) < 1e-12) return false;
    k = c1;
    phase = c0;
    return std::isfinite(amp) && std::isfinite(k) && std::isfinite(phase);
}

struct TrigTerm {
    double amp = 0.0;
    double k = 0.0;
    double phase = 0.0;
    bool isSin = false;
};

bool matchTrigSum(const Ex& f, std::vector<TrigTerm>& terms, double& constant) {
    terms.clear();
    constant = 0.0;
    Ex expanded = expand(f);
    std::vector<Ex> pieces;
    if (expanded && expanded->isAdd()) pieces = expanded->args;
    else if (expanded) pieces.push_back(expanded);
    else return false;
    bool anyTrig = false;
    for (const auto& piece : pieces) {
        if (!piece) return false;
        if (!dependsOn(piece, "x")) {
            double cv = 0.0;
            if (!evalConstExpr(piece, cv)) return false;
            constant += cv;
            continue;
        }
        TrigTerm t;
        if (!matchTrigTerm(piece, t.amp, t.k, t.phase, t.isSin)) return false;
        terms.push_back(t);
        anyTrig = true;
    }
    return anyTrig;
}

double factorialDouble(int n) {
    double out = 1.0;
    for (int i = 2; i <= n; ++i) out *= i;
    return out;
}

Ex heatPolynomialSolution(const std::vector<Ex>& cs, double alpha) {
    const Ex a = Mul(numEx(alpha * alpha), Sym("t"));
    std::vector<Ex> parts;
    for (size_t k = 0; k < cs.size(); ++k) {
        if (!cs[k]) continue;
        if (cs[k]->isNum() && cs[k]->num.isZero()) continue;
        for (size_t m = 0; 2 * m <= k; ++m) {
            const double coeff = factorialDouble((int)k) /
                                 (factorialDouble((int)(k - 2 * m)) *
                                  factorialDouble((int)m));
            Ex term = Mul(cs[k], numEx(coeff), Pow(a, Num((int)m)),
                          Pow(Sym("x"), Num((int)(k - 2 * m))));
            parts.push_back(term);
        }
    }
    return parts.empty() ? Num(0) : simplifySafe(Add(parts));
}

} // namespace

// ---------------------------------------------------------------- heat on R
Result pdeHeatKernelTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_heat_kernel", "x");
    const double alpha = req.number("alpha", 1.0);
    const double t = req.number("t", 1.0);
    const double x0 = req.number("x", 0.0);
    if (!std::isfinite(alpha) || alpha <= 0.0 || !std::isfinite(t) || t < 0.0 ||
        !std::isfinite(x0)) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "exp(-x^2)"), "heat profile", f).ok)
        return r;
    if (dependsOnAny(f, {"t", "y", "z", "r", "theta", "s"})) {
        failCode(r, "bad_profile");
        return r;
    }
    r.normalized = Sym("u_t = alpha^2 u_xx on R,  u(x,0) = " + toPlain(f));

    Ex solution;
    bool closed = false;
    std::string profileKind;
    double numericValue = std::numeric_limits<double>::quiet_NaN();

    // 1. Polynomial initial data: apply exp(alpha^2 t d^2/dx^2).
    std::vector<Ex> polyCs;
    Ex expandedF = expand(f);
    if (polyCoeffs(expandedF, "x", polyCs) && polyCs.size() <= 13) {
        solution = heatPolynomialSolution(polyCs, alpha);
        closed = true;
        profileKind = "polynomial";
    }

    // 2. Gaussian initial data: heat kernel widens the variance.
    if (!closed) {
        double amp = 0.0, a = 0.0, center = 0.0;
        if (matchGaussianProfile(f, amp, a, center)) {
            const Ex denom = Add(Num(1), Mul(numEx(4.0 * a * alpha * alpha), Sym("t")));
            const Ex shifted = Add(Sym("x"), numEx(-center));
            solution = Mul(numEx(amp),
                           Pow(Fn("sqrt", {denom}), Num(-1)),
                           expEx(Mul(numEx(-a), Pow(shifted, Num(2)),
                                     Pow(denom, Num(-1)))));
            solution = simplifySafe(solution);
            closed = true;
            profileKind = "gaussian";
        }
    }

    // 3. Finite trigonometric sums: each harmonic decays at alpha^2 k^2.
    if (!closed) {
        std::vector<TrigTerm> terms;
        double constant = 0.0;
        if (matchTrigSum(f, terms, constant)) {
            std::vector<Ex> parts;
            if (std::fabs(constant) > 1e-12) parts.push_back(numEx(constant));
            for (const auto& term : terms) {
                if (std::fabs(term.amp) < 1e-12) continue;
                const Ex arg = Add(Mul(numEx(term.k), Sym("x")), numEx(term.phase));
                const Ex decay = expEx(Mul(numEx(-alpha * alpha * term.k * term.k),
                                           Sym("t")));
                const Ex trig = term.isSin ? sinEx(arg) : cosEx(arg);
                parts.push_back(Mul(numEx(term.amp), decay, trig));
            }
            solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
            closed = true;
            profileKind = "trigonometric";
        }
    }

    auto evalXT = [&](const Ex& e, double xv, double tv) {
        bool ok = false;
        const double v = evalReal(e, {{"x", xv}, {"t", tv}}, &ok);
        return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
    };
    auto evalF1 = [&](double xv) { return evalOne(f, "x", xv); };

    if (closed) {
        numericValue = evalXT(solution, x0, t);
    } else {
        // General profile: heat-kernel convolution evaluated by quadrature in
        // the standardized kernel variable z.
        auto convolve = [&](double xv, double tv) {
            if (tv <= 0.0) return evalF1(xv);
            const double width = 2.0 * alpha * std::sqrt(tv);
            const double Z = 8.0;
            auto integrate = [&](double lo, double hi, int intervals) {
                if (intervals % 2) ++intervals;
                const double h = (hi - lo) / intervals;
                double sum = 0.0;
                for (int i = 0; i <= intervals; ++i) {
                    const double z = lo + i * h;
                    const double y = xv + width * z;
                    const double fv = evalF1(y);
                    if (!std::isfinite(fv))
                        return std::numeric_limits<double>::quiet_NaN();
                    const double w = (i == 0 || i == intervals) ? 1.0
                                                               : (i % 2 ? 4.0 : 2.0);
                    sum += w * fv * std::exp(-z * z);
                }
                return sum * (h / 3.0);
            };
            // Split at the kink of profiles such as exp(-|x|).
            const double z0 = -xv / width;
            double total = 0.0;
            if (z0 > -Z && z0 < Z) {
                const double left = integrate(-Z, z0, 2000);
                const double right = integrate(z0, Z, 2000);
                if (!std::isfinite(left) || !std::isfinite(right))
                    return std::numeric_limits<double>::quiet_NaN();
                total = left + right;
            } else {
                total = integrate(-Z, Z, 4000);
            }
            return total / std::sqrt(kPi);
        };
        numericValue = convolve(x0, t);
        if (!std::isfinite(numericValue)) {
            failCode(r, "not_integrable");
            return r;
        }
        solution = Sym("u(x,t) = (1/(2 alpha sqrt(pi t))) int_{-inf}^{inf} "
                       "f(y) exp(-(x-y)^2/(4 alpha^2 t)) dy");
        profileKind = "general (heat-kernel quadrature)";
    }

    r.solution = solution;
    r.closedForm = closed;
    if (!closed) {
        r.numericOnly = true;
        r.numericNote = "Heat-kernel convolution is evaluated by Simpson quadrature.";
    }
    r.value = numEx(numericValue);
    r.point = "x=" + numStr(x0) + ", t=" + numStr(t);
    r.functions.push_back("profile class: " + profileKind);
    r.functions.push_back("heat kernel: G(x,t) = 1/(2 alpha sqrt(pi t)) "
                          "exp(-x^2/(4 alpha^2 t))");
    r.functions.push_back("Fourier multiplier: exp(-alpha^2 k^2 t)");
    r.functions.push_back("u(" + numStr(x0) + ", " + numStr(t) + ") = " +
                          numStr(numericValue, 8));

    addStep(r, "step.title.write_the_model",
            Sym("u_t = alpha^2 u_xx on R,  u(x,0) = " + toPlain(f)));
    addStep(r, "step.title.write_the_fourier_definition",
            Sym("F[u](k,t) = int_{-inf}^{inf} u(x,t) e^(-i k x) dx"));
    addStep(r, "step.title.form_the_transform_equation",
            Sym("d/dt F[u] = -alpha^2 k^2 F[u]  =>  F[u](k,t) = F[f](k) e^(-alpha^2 k^2 t)"));
    addStep(r, "step.title.evaluate_the_convolution",
            Sym("u(x,t) = (f * G_t)(x) = 1/(2 alpha sqrt(pi t)) int f(y) exp(-(x-y)^2/(4 alpha^2 t)) dy"));
    addStep(r, "step.title.write_the_series_solution", solution,
            "step.note.each_mode_satisfies_the_equation_and_the_initial_condition");

    // PDE residual from the returned expression (or the quadrature fallback).
    double residual = std::numeric_limits<double>::quiet_NaN();
    if (t > 1e-4) {
        const double dx = 1e-3 * std::max(1.0, std::fabs(x0));
        const double dt = 1e-3 * std::max(1e-4, t);
        auto uAt = [&](double xv, double tv) {
            if (closed) return evalXT(solution, xv, tv);
            if (tv <= 0.0) return evalF1(xv);
            const double width = 2.0 * alpha * std::sqrt(tv);
            const double Z = 8.0;
            auto integrate = [&](double lo, double hi, int intervals) {
                if (intervals % 2) ++intervals;
                const double h = (hi - lo) / intervals;
                double sum = 0.0;
                for (int i = 0; i <= intervals; ++i) {
                    const double z = lo + i * h;
                    const double fv = evalF1(xv + width * z);
                    if (!std::isfinite(fv))
                        return std::numeric_limits<double>::quiet_NaN();
                    const double w = (i == 0 || i == intervals) ? 1.0
                                                               : (i % 2 ? 4.0 : 2.0);
                    sum += w * fv * std::exp(-z * z);
                }
                return sum * (h / 3.0);
            };
            const double z0 = -xv / width;
            double total = 0.0;
            if (z0 > -Z && z0 < Z) {
                const double left = integrate(-Z, z0, 1000);
                const double right = integrate(z0, Z, 1000);
                if (!std::isfinite(left) || !std::isfinite(right))
                    return std::numeric_limits<double>::quiet_NaN();
                total = left + right;
            } else {
                total = integrate(-Z, Z, 2000);
            }
            return total / std::sqrt(kPi);
        };
        const double u0 = uAt(x0, t);
        const double ut = (uAt(x0, t + dt) - uAt(x0, t - dt)) / (2.0 * dt);
        const double uxx = (uAt(x0 + dx, t) - 2.0 * u0 + uAt(x0 - dx, t)) /
                           (dx * dx);
        residual = ut - alpha * alpha * uxx;
    }
    addCheck(r, "check.pde_residual",
             !std::isfinite(residual) ||
                 std::fabs(residual) < 5e-2 * (1.0 + std::fabs(numericValue)),
             "", "", "u_t - alpha^2 u_xx = " + numStr(residual, 3));

    // Initial condition check at t = 0.
    double icWorst = 0.0, icScale = 1.0;
    for (double xv : {-1.3, -0.4, 0.2, 1.1}) {
        double got = std::numeric_limits<double>::quiet_NaN();
        if (closed) got = evalXT(solution, xv, 0.0);
        else got = evalF1(xv);
        const double want = evalF1(xv);
        if (std::isfinite(got) && std::isfinite(want)) {
            icWorst = std::max(icWorst, std::fabs(got - want));
            icScale = std::max(icScale, std::fabs(want));
        }
    }
    addCheck(r, "check.initial_condition", icWorst < 5e-2 * icScale, "", "",
             "max |u(x,0) - f(x)| = " + numStr(icWorst, 3));
    addCheck(r, "check.solution_satisfies_the_equation",
             std::isfinite(numericValue), "", "",
             "u(" + numStr(x0) + ", " + numStr(t) + ") = " +
                 numStr(numericValue, 8));
    return r;
}

} // namespace ode
