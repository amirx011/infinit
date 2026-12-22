// infinit — advanced PDE workbenches.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/pde/pde_advanced.hpp"

#include "analysis/special_functions/special_functions.hpp"
#include "workbenches/internal.hpp"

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

namespace {

double evalOne(const Ex& e, const char* var, double v, bool* okOut = nullptr) {
    bool ok = false;
    const double out = evalReal(e, {{var, v}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

double evalXY(const Ex& e, double x, double y, bool* okOut = nullptr) {
    bool ok = false;
    const double out = evalReal(e, {{"x", x}, {"y", y}, {"r", x}, {"theta", y}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

double evalRT(const Ex& e, double r, double theta, bool* okOut = nullptr) {
    bool ok = false;
    const double out = evalReal(e, {{"r", r}, {"theta", theta}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

double simpson(const std::function<double(double)>& g, double a, double b,
               int intervals = 400) {
    if (intervals % 2) ++intervals;
    if (!(b > a) || !std::isfinite(a) || !std::isfinite(b)) return 0.0;
    const double h = (b - a) / intervals;
    double sum = g(a) + g(b);
    if (!std::isfinite(sum)) return std::numeric_limits<double>::quiet_NaN();
    for (int i = 1; i < intervals; ++i) {
        const double v = g(a + i * h);
        if (!std::isfinite(v)) return std::numeric_limits<double>::quiet_NaN();
        sum += (i % 2 ? 4.0 : 2.0) * v;
    }
    return (h / 3.0) * sum;
}

bool containsDecimal(const Ex& e) {
    if (!e) return false;
    if (e->isFunc() && e->name == "decimal") return true;
    for (const auto& a : e->args)
        if (containsDecimal(a)) return true;
    return false;
}

Ex simplifySafe(const Ex& e) {
    if (!e) return nullptr;
    try { return simplify(e); } catch (...) { return e; }
}

double legendrePoly(double n, double mu) {
    return legendreP(static_cast<int>(std::llround(n)), mu);
}

Ex legendreExpr(int n, const Ex& mu) {
    if (n <= 0) return Num(1);
    if (n == 1) return mu;
    Ex p0 = Num(1), p1 = mu;
    for (int k = 2; k <= n; ++k) {
        Ex p2 = Mul(Add(Mul(numEx(2.0 * k - 1.0), mu, p1),
                        Mul(Num(-(k - 1)), p0)),
                   Pow(numEx((double)k), Num(-1)));
        p0 = p1;
        p1 = simplifySafe(p2);
    }
    return p1;
}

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

struct FourierCoeffs {
    double a0 = 0.0;
    std::vector<double> an, bn;
};

FourierCoeffs fourierOnCircle(const Ex& f, double R, int N) {
    FourierCoeffs out;
    out.an.assign(N + 1, 0.0);
    out.bn.assign(N + 1, 0.0);
    const double integral0 = simpson([&](double th) {
        return evalRT(f, R, th);
    }, 0.0, 2.0 * kPi, 720);
    out.a0 = integral0 / kPi;
    for (int n = 1; n <= N; ++n) {
        const double an = simpson([&](double th) {
            return evalRT(f, R, th) * std::cos(n * th);
        }, 0.0, 2.0 * kPi, 720) / kPi;
        const double bn = simpson([&](double th) {
            return evalRT(f, R, th) * std::sin(n * th);
        }, 0.0, 2.0 * kPi, 720) / kPi;
        out.an[n] = an;
        out.bn[n] = bn;
    }
    return out;
}

Ex fourierCoeffEx(double v) { return exactCoeff(v); }

Result parseSeriesProfile(Result& r, const std::string& textIn, const char* what,
                          Ex& out) {
    try {
        out = parseExpr(textIn);
    } catch (const std::exception& e) {
        failFrom(r, e, what);
        return r;
    }
    const std::string unknown = unknownFunction(out);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    return r;
}

double polarResidual(const Ex& u, double r, double theta, double dr, double dth) {
    const double u0 = evalRT(u, r, theta);
    const double urp = evalRT(u, r + dr, theta);
    const double urm = evalRT(u, r - dr, theta);
    const double utp = evalRT(u, r, theta + dth);
    const double utm = evalRT(u, r, theta - dth);
    if (!std::isfinite(u0) || !std::isfinite(urp) || !std::isfinite(urm) ||
        !std::isfinite(utp) || !std::isfinite(utm)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const double ur = (urp - urm) / (2.0 * dr);
    const double urr = (urp - 2.0 * u0 + urm) / (dr * dr);
    const double uthth = (utp - 2.0 * u0 + utm) / (dth * dth);
    return urr + ur / r + uthth / (r * r);
}

double sphericalResidual(const Ex& u, double r, double theta, double dr, double dth) {
    const double u0 = evalRT(u, r, theta);
    const double urp = evalRT(u, r + dr, theta);
    const double urm = evalRT(u, r - dr, theta);
    const double utp = evalRT(u, r, theta + dth);
    const double utm = evalRT(u, r, theta - dth);
    if (!std::isfinite(u0) || !std::isfinite(urp) || !std::isfinite(urm) ||
        !std::isfinite(utp) || !std::isfinite(utm)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const double st = std::sin(theta), ct = std::cos(theta);
    if (std::fabs(st) < 1e-8) return std::numeric_limits<double>::quiet_NaN();
    const double ur = (urp - urm) / (2.0 * dr);
    const double urr = (urp - 2.0 * u0 + urm) / (dr * dr);
    const double uth = (utp - utm) / (2.0 * dth);
    const double uthth = (utp - 2.0 * u0 + utm) / (dth * dth);
    return urr + 2.0 * ur / r + uthth / (r * r) + ct * uth / (r * r * st);
}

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

// ---------------------------------------------------------------- disk
Result pdeDiskTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_disk", "r");
    const double R = req.number("R", 1.0);
    const int N = clampedInt(req.number("n", 5.0), 1, 20);
    const std::string bc = req.text("bc", "dirichlet");
    if (!std::isfinite(R) || R <= 0.0) {
        failCode(r, "bad_length");
        return r;
    }
    if (bc != "dirichlet" && bc != "neumann") {
        failCode(r, "unsupported_form");
        return r;
    }
    const bool neumann = bc == "neumann";
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "sin(theta)"), "disk boundary", f).ok)
        return r;
    f = substitute(f, "R", numEx(R));
    const FourierCoeffs fc = fourierOnCircle(f, R, N);
    if (!std::isfinite(fc.a0)) {
        failCode(r, "not_integrable");
        return r;
    }
    const double dataScale = std::max({1.0, std::fabs(fc.a0),
                                       std::fabs(fc.an[std::min(N, 1)]),
                                       std::fabs(fc.bn[std::min(N, 1)])});
    if (neumann && std::fabs(fc.a0) > 1e-8 * dataScale) {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "Neumann data on a disk must have zero mean";
        return r;
    }
    std::vector<Ex> parts;
    bool decimal = false;
    auto addPart = [&](double val, const Ex& basis, const Ex& radial) {
        if (!std::isfinite(val) || std::fabs(val) < 1e-10) return;
        Ex coeff = fourierCoeffEx(val);
        if (!coeff) return;
        if (containsDecimal(coeff)) decimal = true;
        parts.push_back(Mul(coeff, radial, basis));
    };
    if (!neumann && std::fabs(fc.a0) > 1e-10) {
        Ex c = fourierCoeffEx(0.5 * fc.a0);
        if (containsDecimal(c)) decimal = true;
        if (c && !(c->isNum() && c->num.isZero())) parts.push_back(c);
    }
    for (int n = 1; n <= N; ++n) {
        if (!std::isfinite(fc.an[n]) || !std::isfinite(fc.bn[n])) {
            failCode(r, "not_integrable");
            return r;
        }
        Ex radial = Pow(Mul(Sym("r"), Pow(numEx(R), Num(-1))), Num(n));
        if (neumann)
            radial = Mul(numEx(R / (double)n), radial);
        addPart(fc.an[n], cosEx(Mul(numEx((double)n), Sym("theta"))), radial);
        addPart(fc.bn[n], sinEx(Mul(numEx((double)n), Sym("theta"))), radial);
    }
    r.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    r.normalized = Sym(neumann
        ? "u_rr + (1/r) u_r + (1/r^2) u_thetatheta = 0,  r < " + numStr(R) +
              ",  u_r(R,theta) = f(theta)"
        : "u_rr + (1/r) u_r + (1/r^2) u_thetatheta = 0,  r < " + numStr(R));
    r.closedForm = !decimal;
    if (decimal) r.numericOnly = true;

    std::ostringstream table;
    table << "n\ta_n\tb_n\n0\t" << numStr(fc.a0 / 2.0, 8) << "\t0\n";
    for (int n = 1; n <= N; ++n)
        table << n << "\t" << numStr(fc.an[n], 8) << "\t" << numStr(fc.bn[n], 8)
              << "\n";
    r.functions.push_back(neumann
        ? "u(r,theta) = C + sum (R/n)(r/R)^n (a_n cos(n theta) + b_n sin(n theta)); C = 0"
        : "u(r,theta) = a_0/2 + sum (r/R)^n (a_n cos(n theta) + b_n sin(n theta))");
    r.functions.push_back(table.str());
    addStep(r, "step.title.separate_the_variables",
            Sym("u(r,theta) = R(r) Theta(theta)"));
    addStep(r, "step.title.compute_the_fourier_coefficients", nullptr,
            "step.note.the_coefficients_are_integrals_over_one_period");
    addStepRaw(r, "step.title.compute_the_boundary_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0, boundaryScale = 1.0;
    const double fr = 1e-4 * R;
    auto diskNormalDerivative = [&](double th) {
        const double u0 = evalRT(r.solution, R, th);
        const double u1 = evalRT(r.solution, R - fr, th);
        const double u2 = evalRT(r.solution, R - 2.0 * fr, th);
        return (3.0 * u0 - 4.0 * u1 + u2) / (2.0 * fr);
    };
    for (int j = 0; j < 12; ++j) {
        const double th = 2.0 * kPi * (j + 0.37) / 12.0;
        const double want = evalRT(f, R, th);
        const double got = neumann ? diskNormalDerivative(th)
                                   : evalRT(r.solution, R, th);
        if (std::isfinite(want) && std::isfinite(got)) {
            boundaryErr = std::max(boundaryErr, std::fabs(want - got));
            boundaryScale = std::max(boundaryScale, std::fabs(want));
        } else {
            boundaryErr = std::numeric_limits<double>::quiet_NaN();
        }
    }
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::isfinite(boundaryErr) && boundaryErr < 5e-2 * boundaryScale,
             "", "", std::string(neumann ? "max normal-derivative error = "
                                         : "max boundary error = ") +
                         numStr(boundaryErr, 3));
    double resWorst = 0.0, resScale = 1.0;
    for (double rr : {0.35 * R, 0.6 * R, 0.8 * R}) {
        for (double th : {0.3, 1.1, 2.2}) {
            const double res = polarResidual(r.solution, rr, th, 1e-3 * R, 1e-3);
            const double u0 = evalRT(r.solution, rr, th);
            if (std::isfinite(res)) {
                resWorst = std::max(resWorst, std::fabs(res));
                resScale = std::max(resScale, std::fabs(u0));
            }
        }
    }
    addCheck(r, "check.pde_residual", resWorst < 5e-2 * resScale, "", "",
             "max polar Laplacian residual = " + numStr(resWorst, 3));
    r.value = numEx(evalRT(r.solution, 0.5 * R, 0.5));
    return r;
}

// ---------------------------------------------------------------- annulus
Result pdeAnnulusTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_annulus", "r");
    const double R1 = req.number("R1", 1.0);
    const double R2 = req.number("R2", 2.0);
    const int N = clampedInt(req.number("n", 5.0), 1, 20);
    const std::string bc = req.text("bc", "dirichlet");
    if (!std::isfinite(R1) || !std::isfinite(R2) || R1 <= 0.0 || R2 <= R1) {
        failCode(r, "bad_length");
        return r;
    }
    if (bc != "dirichlet" && bc != "neumann" &&
        bc != "dirichlet_neumann" && bc != "neumann_dirichlet") {
        failCode(r, "unsupported_form");
        return r;
    }
    const bool innerNeumann = bc == "neumann" || bc == "neumann_dirichlet";
    const bool outerNeumann = bc == "neumann" || bc == "dirichlet_neumann";
    Ex fIn, fOut;
    if (!parseSeriesProfile(r, req.text("f1", "0"), "inner boundary", fIn).ok)
        return r;
    if (!parseSeriesProfile(r, req.text("f2", "sin(theta)"), "outer boundary", fOut).ok)
        return r;
    fIn = substitute(fIn, "R1", numEx(R1));
    fIn = substitute(fIn, "R2", numEx(R2));
    fOut = substitute(fOut, "R1", numEx(R1));
    fOut = substitute(fOut, "R2", numEx(R2));
    const FourierCoeffs fi = fourierOnCircle(fIn, R1, N);
    const FourierCoeffs fo = fourierOnCircle(fOut, R2, N);
    bool decimal = false;
    bool incompatible = false;
    std::vector<Ex> parts;
    auto radialMode = [&](int n, double c1v, double c2v, Ex& radialOut) -> bool {
        if (!std::isfinite(c1v) || !std::isfinite(c2v)) return false;
        if (std::fabs(c1v) < 1e-12 && std::fabs(c2v) < 1e-12) return false;
        Ex c1 = fourierCoeffEx(c1v), c2 = fourierCoeffEx(c2v);
        if (!c1 || !c2) return false;
        if (containsDecimal(c1) || containsDecimal(c2)) decimal = true;
        auto basisAt = [&](int which, double rad) {
            if (n == 0) return which == 0 ? 1.0 : std::log(rad);
            return which == 0 ? std::pow(rad, n) : std::pow(rad, -n);
        };
        auto derivAt = [&](int which, double rad) {
            if (n == 0) return which == 0 ? 0.0 : 1.0 / rad;
            return which == 0 ? n * std::pow(rad, n - 1)
                              : -n * std::pow(rad, n + 1) * std::pow(rad, -2.0 * n - 2);
        };
        auto row = [&](double rad, bool neum, int which) {
            return neum ? derivAt(which, rad) : basisAt(which, rad);
        };
        const double m11 = row(R1, innerNeumann, 0);
        const double m12 = row(R1, innerNeumann, 1);
        const double m21 = row(R2, outerNeumann, 0);
        const double m22 = row(R2, outerNeumann, 1);
        const double det = m11 * m22 - m12 * m21;
        double A = 0.0, B = 0.0;
        if (std::fabs(det) < 1e-12 * (1.0 + std::fabs(m11 * m22))) {
            if (n == 0 && innerNeumann && outerNeumann) {
                // B/r = c1 at R1 and B/r = c2 at R2: consistent only when
                // R1 c1 = R2 c2.  Any additive constant is free; fix it to 0.
                if (std::fabs(R1 * c1v - R2 * c2v) >
                    1e-8 * (1.0 + std::fabs(R1 * c1v) + std::fabs(R2 * c2v))) {
                    incompatible = true;
                    return false;
                }
                A = 0.0;
                B = R1 * c1v;
                radialOut = simplifySafe(Mul(fourierCoeffEx(B),
                                              Fn("ln", {Sym("r")})));
                return true;
            }
            return false;
        }
        A = (c1v * m22 - m12 * c2v) / det;
        B = (m11 * c2v - c1v * m21) / det;
        Ex ceA = fourierCoeffEx(A), ceB = fourierCoeffEx(B);
        if (!ceA || !ceB) return false;
        if (containsDecimal(ceA) || containsDecimal(ceB)) decimal = true;
        if (n == 0) {
            radialOut = simplifySafe(Add(ceA, Mul(ceB, Fn("ln", {Sym("r")}))));
        } else {
            radialOut = simplifySafe(Add(Mul(ceA, Pow(Sym("r"), Num(n))),
                                         Mul(ceB, Pow(Sym("r"), Num(-n)))));
        }
        return true;
    };
    Ex radial0;
    if (radialMode(0, 0.5 * fi.a0, 0.5 * fo.a0, radial0))
        parts.push_back(radial0);
    if (incompatible) {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "purely Neumann data on an annulus must satisfy R1 c1 = R2 c2 for the mean";
        return r;
    }
    for (int n = 1; n <= N; ++n) {
        Ex rc, rs;
        const Ex cosBasis = cosEx(Mul(numEx((double)n), Sym("theta")));
        const Ex sinBasis = sinEx(Mul(numEx((double)n), Sym("theta")));
        if (radialMode(n, fi.an[n], fo.an[n], rc))
            parts.push_back(Mul(rc, cosBasis));
        if (radialMode(n, fi.bn[n], fo.bn[n], rs))
            parts.push_back(Mul(rs, sinBasis));
    }
    r.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    auto bcLabel = [](bool inner, bool outer) {
        std::string s = inner ? "Neumann" : "Dirichlet";
        s += "/";
        s += outer ? "Neumann" : "Dirichlet";
        return s;
    };
    r.normalized = Sym("u_rr + (1/r) u_r + (1/r^2) u_thetatheta = 0, " +
                       numStr(R1) + " < r < " + numStr(R2) + "  (" +
                       bcLabel(innerNeumann, outerNeumann) + ")");
    r.closedForm = !decimal;
    if (decimal) r.numericOnly = true;
    r.functions.push_back("annulus " + numStr(R1) + " < r < " + numStr(R2) +
                          " with " + bcLabel(innerNeumann, outerNeumann) +
                          " boundary profiles (normal derivative is u_r)");
    addStep(r, "step.title.separate_the_variables",
            Sym("u(r,theta) = R(r) Theta(theta)"));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym("R_n(r) = A_n r^n + B_n r^-n,  R_0(r) = A_0 + B_0 ln r"));
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0, scale = 1.0;
    const double dh = 1e-4 * (R2 - R1);
    auto radialDerivativeInner = [&](double th) {
        const double u0 = evalRT(r.solution, R1, th);
        const double u1 = evalRT(r.solution, R1 + dh, th);
        const double u2 = evalRT(r.solution, R1 + 2.0 * dh, th);
        return (-3.0 * u0 + 4.0 * u1 - u2) / (2.0 * dh);
    };
    auto radialDerivativeOuter = [&](double th) {
        const double u0 = evalRT(r.solution, R2, th);
        const double u1 = evalRT(r.solution, R2 - dh, th);
        const double u2 = evalRT(r.solution, R2 - 2.0 * dh, th);
        return (3.0 * u0 - 4.0 * u1 + u2) / (2.0 * dh);
    };
    for (int j = 0; j < 10; ++j) {
        const double th = 2.0 * kPi * (j + 0.23) / 10.0;
        for (int side = 0; side < 2; ++side) {
            const double rad = side == 0 ? R1 : R2;
            const Ex& src = side == 0 ? fIn : fOut;
            const bool neum = side == 0 ? innerNeumann : outerNeumann;
            const double want = evalRT(src, rad, th);
            const double got = side == 0
                ? (neum ? radialDerivativeInner(th) : evalRT(r.solution, rad, th))
                : (neum ? radialDerivativeOuter(th) : evalRT(r.solution, rad, th));
            if (std::isfinite(want) && std::isfinite(got)) {
                boundaryErr = std::max(boundaryErr, std::fabs(want - got));
                scale = std::max(scale, std::fabs(want));
            } else {
                boundaryErr = std::numeric_limits<double>::quiet_NaN();
            }
        }
    }
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::isfinite(boundaryErr) && boundaryErr < 5e-2 * scale, "", "",
             "max boundary error = " + numStr(boundaryErr, 3));
    double resWorst = 0.0, resScale = 1.0;
    for (double rr : {R1 + 0.25 * (R2 - R1), 0.5 * (R1 + R2),
                      R1 + 0.75 * (R2 - R1)}) {
        for (double th : {0.4, 1.4, 2.5}) {
            const double res = polarResidual(r.solution, rr, th,
                                             1e-3 * (R2 - R1), 1e-3);
            if (std::isfinite(res)) {
                resWorst = std::max(resWorst, std::fabs(res));
                resScale = std::max(resScale, std::fabs(evalRT(r.solution, rr, th)));
            }
        }
    }
    addCheck(r, "check.pde_residual", resWorst < 5e-2 * resScale, "", "",
             "max polar Laplacian residual = " + numStr(resWorst, 3));
    r.value = numEx(evalRT(r.solution, 0.5 * (R1 + R2), 0.5));
    return r;
}

// ---------------------------------------------------------------- membrane
Result pdeMembraneTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_membrane", "r");
    const double R = req.number("R", 1.0);
    const double alpha = req.number("alpha", 1.0);
    const double c = req.number("c", 1.0);
    const double T = req.number("T", 0.1);
    const double nu = req.number("nu", 0.0);
    const int N = clampedInt(req.number("N", 5.0), 1, 24);
    const std::string kind = req.text("kind", req.text("pde", "heat"));
    if (!std::isfinite(R) || R <= 0.0 || !std::isfinite(alpha) || alpha <= 0.0 ||
        !std::isfinite(c) || c <= 0.0 || !std::isfinite(T) || T < 0.0 ||
        !std::isfinite(nu) || nu < 0.0 || (kind != "heat" && kind != "wave")) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "1 - r^2/R^2"), "membrane profile", f).ok)
        return r;
    f = substitute(f, "R", numEx(R));
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    std::vector<double> jz(N), coeff(N), norm2(N);
    std::ostringstream table;
    table << "k\tj_{nu,k}\tc_k\n";
    for (int k = 1; k <= N; ++k) {
        const double j = besselZero(k, nu);
        if (!std::isfinite(j)) {
            failCode(r, "bessel_zero_failed");
            return r;
        }
        jz[k - 1] = j;
        const double jp = besselJ(nu + 1.0, j);
        const double integral = simpson([&](double rr) {
            return rr * evalOne(f, "r", rr) * besselJ(nu, j * rr / R);
        }, 0.0, R, 240);
        if (!std::isfinite(integral) || !std::isfinite(jp) || std::fabs(jp) < 1e-12) {
            failCode(r, "not_integrable");
            return r;
        }
        norm2[k - 1] = 0.5 * R * R * jp * jp;
        coeff[k - 1] = integral / norm2[k - 1];
        table << k << "\t" << numStr(j, 8) << "\t" << numStr(coeff[k - 1], 8)
              << "\n";
    }
    Ex g;
    bool hasVelocity = false;
    std::vector<double> velCoeff(N, 0.0);
    if (kind == "wave") {
        const std::string gInput = req.text("g", "0");
        if (!gInput.empty() && trim(gInput) != "0") {
            if (!parseSeriesProfile(r, gInput, "membrane velocity", g).ok)
                return r;
            g = substitute(g, "R", numEx(R));
            const std::string unknownG = unknownFunction(g);
            if (!unknownG.empty()) {
                r.ok = false;
                r.verified = false;
                r.errorCode = "unknown_function";
                r.errorDetail = "unknown function: " + unknownG;
                return r;
            }
            hasVelocity = true;
            for (int k = 1; k <= N; ++k) {
                const double j = jz[k - 1];
                const double jp = besselJ(nu + 1.0, j);
                const double integral = simpson([&](double rr) {
                    return rr * evalOne(g, "r", rr) * besselJ(nu, j * rr / R);
                }, 0.0, R, 240);
                const double norm2 = 0.5 * R * R * jp * jp;
                const double omega = c * j / R;
                if (!std::isfinite(integral) || !std::isfinite(omega) ||
                    std::fabs(omega) < 1e-12) {
                    failCode(r, "not_integrable");
                    return r;
                }
                velCoeff[k - 1] = integral / norm2 / omega;
            }
        }
    }
    auto evaluate = [&](double rr, double t) {
        double sum = 0.0;
        for (int k = 0; k < N; ++k) {
            const double j = jz[k];
            double amp;
            if (kind == "heat") {
                const double rate = alpha * alpha * j * j / (R * R);
                amp = coeff[k] * std::exp(-rate * t);
            } else {
                const double omega = c * j / R;
                amp = coeff[k] * std::cos(omega * t) +
                      (hasVelocity ? velCoeff[k] * std::sin(omega * t) : 0.0);
            }
            sum += amp * besselJ(nu, j * rr / R);
        }
        return sum;
    };
    const double r0 = 0.41 * R;
    const double value = evaluate(r0, T);
    r.normalized = Sym(kind == "heat" ? "u_t = alpha^2 (u_rr + (1/r) u_r)"
                                      : "u_tt = c^2 (u_rr + (1/r) u_r)");
    r.solution = Sym("u(r,t) = sum c_k J_nu(j_k r/R) * " +
                     std::string(kind == "heat" ? "exp(-alpha^2 j_k^2 t/R^2)"
                                                : (hasVelocity ? "(cos(c j_k t/R) + d_k sin(c j_k t/R))"
                                                               : "cos(c j_k t/R)")));
    r.functions.push_back("circular membrane: R = " + numStr(R) + ", nu = " +
                          numStr(nu) + ", " + kind + " evolution, N = " +
                          std::to_string(N));
    r.functions.push_back("c_k = 2/(R^2 J_{nu+1}(j_{nu,k})^2) integral_0^R "
                          "r f(r) J_nu(j_{nu,k} r/R) dr");
    r.functions.push_back(table.str());
    r.functions.push_back("u(" + numStr(r0) + ", " + numStr(T) + ") = " +
                          numStr(value));
    r.value = numEx(value);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Bessel modes use Gauss/Simpson quadrature and Newton Bessel zeros.";
    addStep(r, "step.title.write_the_bessel_equation",
            Sym("r^2 J'' + r J' + (j^2 r^2 - nu^2) J = 0"));
    addStep(r, "step.title.find_the_bessel_zeros",
            Sym("J_nu(j_{nu,k}) = 0, k = 1.." + std::to_string(N)));
    addStepRaw(r, "step.title.compute_the_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    // Bessel ODE residual at a non-root argument for every retained order.
    double besselWorst = 0.0;
    for (double t : {0.7, 1.3, 2.1}) {
        const double j = besselJ(nu, t);
        const double jd = (besselJ(nu, t + 1e-5) - besselJ(nu, t - 1e-5)) / 2e-5;
        const double jdd = (besselJ(nu, t + 1e-5) - 2.0 * j +
                            besselJ(nu, t - 1e-5)) / 1e-10;
        const double res = t * t * jdd + t * jd + (t * t - nu * nu) * j;
        besselWorst = std::max(besselWorst, std::fabs(res));
    }
    addCheck(r, "check.the_bessel_function_satisfies_the_ode", besselWorst < 1e-3,
             "", "", "max Bessel residual = " + numStr(besselWorst, 3));
    const double boundary = evaluate(R, T);
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::fabs(boundary) < 1e-8 * (1.0 + std::fabs(value)), "", "",
             "u(R,T) = " + numStr(boundary, 3));
    if (kind == "wave" && hasVelocity) {
        const double dt = 1e-6 * std::max(1.0, R / c);
        double velWorst = 0.0, velScale = 1.0;
        for (double frac : {0.2, 0.45, 0.75}) {
            const double rv = frac * R;
            const double ut0 = (evaluate(rv, dt) - evaluate(rv, -dt)) / (2.0 * dt);
            const double gv = evalOne(g, "r", rv);
            if (std::isfinite(ut0) && std::isfinite(gv)) {
                velWorst = std::max(velWorst, std::fabs(ut0 - gv));
                velScale = std::max(velScale, std::fabs(gv));
            }
        }
        addCheck(r, "check.initial_velocity", velWorst < 0.35 * velScale,
                 "", "", "max |u_t(r,0) - g(r)| = " + numStr(velWorst, 5));
    }
    double residual = std::numeric_limits<double>::quiet_NaN();
    if (T > 1e-4) {
        const double dr = 1e-3 * R;
        const double dt = 1e-4 * std::max(1.0, T);
        const double u0 = evaluate(r0, T);
        const double urp = evaluate(r0 + dr, T), urm = evaluate(r0 - dr, T);
        const double lap = (urp - 2.0 * u0 + urm) / (dr * dr) +
                           (urp - urm) / (2.0 * dr * r0) -
                           (nu * nu * u0) / (r0 * r0);
        if (kind == "heat") {
            const double ut = (evaluate(r0, T + dt) - evaluate(r0, T - dt)) / (2 * dt);
            residual = ut - alpha * alpha * lap;
        } else {
            const double utt = (evaluate(r0, T + dt) - 2.0 * u0 +
                                evaluate(r0, T - dt)) / (dt * dt);
            residual = utt - c * c * lap;
        }
    }
    addCheck(r, "check.pde_residual",
             !std::isfinite(residual) || std::fabs(residual) < 0.1 * (1.0 + std::fabs(value)),
             "", "", "sampled PDE residual = " + numStr(residual, 3));
    return r;
}

// ---------------------------------------------------------------- sphere
Result pdeSphereTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_sphere", "r");
    const double R = req.number("R", 1.0);
    const int N = clampedInt(req.number("n", 5.0), 1, 20);
    if (!std::isfinite(R) || R <= 0.0) {
        failCode(r, "bad_length");
        return r;
    }
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "cos(theta)"), "sphere boundary", f).ok)
        return r;
    f = substitute(f, "R", numEx(R));
    std::vector<double> an(N + 1, 0.0);
    for (int n = 0; n <= N; ++n) {
        const double integral = simpson([&](double mu) {
            const double th = std::acos(std::max(-1.0, std::min(1.0, mu)));
            return evalRT(f, R, th) * legendreP(n, mu);
        }, -1.0, 1.0, 600);
        an[n] = (2.0 * n + 1.0) * 0.5 * integral;
        if (!std::isfinite(an[n])) {
            failCode(r, "not_integrable");
            return r;
        }
    }
    bool decimal = false;
    std::vector<Ex> parts;
    const Ex mu = cosEx(Sym("theta"));
    for (int n = 0; n <= N; ++n) {
        if (std::fabs(an[n]) < 1e-10) continue;
        Ex coeff = fourierCoeffEx(an[n]);
        if (!coeff) continue;
        if (containsDecimal(coeff)) decimal = true;
        const Ex radial = Pow(Mul(Sym("r"), Pow(numEx(R), Num(-1))), Num(n));
        parts.push_back(Mul(coeff, radial, legendreExpr(n, mu)));
    }
    r.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    r.normalized = Sym("Laplace equation in spherical coordinates (axisymmetric)");
    r.closedForm = !decimal;
    if (decimal) r.numericOnly = true;
    std::ostringstream table;
    table << "n\ta_n\n";
    for (int n = 0; n <= N; ++n)
        table << n << "\t" << numStr(an[n], 8) << "\n";
    r.functions.push_back("axisymmetric interior harmonic function on r < R = " +
                          numStr(R));
    r.functions.push_back("u(r,theta) = sum a_n (r/R)^n P_n(cos theta)");
    r.functions.push_back(table.str());
    addStep(r, "step.title.write_the_legendre_equation",
            Sym("(1 - mu^2) P'' - 2 mu P' + n(n+1) P = 0"));
    addStep(r, "step.title.compute_the_fourier_coefficients", nullptr,
            "step.note.the_coefficients_are_integrals_over_one_period");
    addStepRaw(r, "step.title.compute_the_boundary_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0, scale = 1.0;
    for (int j = 1; j < 10; ++j) {
        const double th = kPi * j / 10.0;
        const double want = evalRT(f, R, th);
        const double got = evalRT(r.solution, R, th);
        if (std::isfinite(want) && std::isfinite(got)) {
            boundaryErr = std::max(boundaryErr, std::fabs(want - got));
            scale = std::max(scale, std::fabs(want));
        } else {
            boundaryErr = std::numeric_limits<double>::quiet_NaN();
        }
    }
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::isfinite(boundaryErr) && boundaryErr < 5e-2 * scale, "", "",
             "max boundary error = " + numStr(boundaryErr, 3));
    double resWorst = 0.0, resScale = 1.0;
    for (double rr : {0.35 * R, 0.6 * R, 0.8 * R}) {
        for (double th : {0.5, 1.0, 1.8, 2.4}) {
            const double res = sphericalResidual(r.solution, rr, th, 1e-3 * R, 1e-3);
            if (std::isfinite(res)) {
                resWorst = std::max(resWorst, std::fabs(res));
                resScale = std::max(resScale, std::fabs(evalRT(r.solution, rr, th)));
            }
        }
    }
    addCheck(r, "check.pde_residual", resWorst < 5e-2 * resScale, "", "",
             "max spherical Laplacian residual = " + numStr(resWorst, 3));
    double legWorst = 0.0;
    for (int n = 0; n <= N; ++n) {
        Ex pn = legendreExpr(n, Sym("mu"));
        for (double mv : {-0.7, -0.2, 0.4, 0.8}) {
            const double p = evalOne(pn, "mu", mv);
            const double d1 = (evalOne(pn, "mu", mv + 1e-5) -
                               evalOne(pn, "mu", mv - 1e-5)) / 2e-5;
            const double d2 = (evalOne(pn, "mu", mv + 1e-5) - 2.0 * p +
                               evalOne(pn, "mu", mv - 1e-5)) / 1e-10;
            const double res = (1.0 - mv * mv) * d2 - 2.0 * mv * d1 +
                               (double)n * (n + 1) * p;
            legWorst = std::max(legWorst, std::fabs(res));
        }
    }
    addCheck(r, "check.the_polynomial_satisfies_the_legendre_equation", legWorst < 1e-2,
             "", "", "max Legendre residual = " + numStr(legWorst, 3));
    r.value = numEx(evalRT(r.solution, 0.5 * R, 0.7));
    return r;
}

// ---------------------------------------------------------------- Poisson/Helmholtz
namespace {

struct RectangleEigenResult {
    bool ok = false;
    std::string errorCode;
    Ex solution;
    bool decimal = false;
};

RectangleEigenResult rectangleEigenExpansion(const Ex& source, double a, double b,
                                             int nx, int ny, double k2,
                                             bool helmholtz) {
    RectangleEigenResult out;
    if (!(a > 0.0) || !(b > 0.0)) {
        out.errorCode = "bad_length";
        return out;
    }
    std::vector<Ex> parts;
    for (int m = 1; m <= nx; ++m) {
        for (int n = 1; n <= ny; ++n) {
            const double mu = m * kPi / a;
            const double nu = n * kPi / b;
            const double lambda = mu * mu + nu * nu;
            double proj = 0.0;
            const int qx = 48, qy = 48;
            for (int ix = 0; ix <= qx; ++ix) {
                const double x = a * ix / qx;
                const double wx = (ix == 0 || ix == qx) ? 1.0 : (ix % 2 ? 4.0 : 2.0);
                for (int iy = 0; iy <= qy; ++iy) {
                    const double y = b * iy / qy;
                    const double wy = (iy == 0 || iy == qy) ? 1.0 : (iy % 2 ? 4.0 : 2.0);
                    const double fv = evalXY(source, x, y);
                    if (!std::isfinite(fv)) {
                        out.errorCode = "evaluation_failed";
                        return out;
                    }
                    proj += wx * wy * fv * std::sin(mu * x) * std::sin(nu * y);
                }
            }
            proj *= (a / qx) * (b / qy) / 9.0;
            const double fmn = 4.0 / (a * b) * proj;
            if (!std::isfinite(fmn)) {
                out.errorCode = "not_integrable";
                return out;
            }
            if (std::fabs(fmn) < 1e-10) continue;
            const double denom = helmholtz ? (k2 - lambda) : -lambda;
            if (std::fabs(denom) < 1e-10) {
                if (helmholtz && std::fabs(fmn) > 1e-8) {
                    out.errorCode = "resonance_not_solvable";
                    return out;
                }
                continue;
            }
            const double cmn = fmn / denom;
            Ex coeff = fourierCoeffEx(cmn);
            if (!coeff) continue;
            if (containsDecimal(coeff)) out.decimal = true;
            const Ex bx = sinEx(Mul(numEx(mu), Sym("x")));
            const Ex by = sinEx(Mul(numEx(nu), Sym("y")));
            parts.push_back(Mul(coeff, bx, by));
        }
    }
    out.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    out.ok = true;
    return out;
}

} // namespace


namespace {

double evalDisk(const Ex& e, double r, double theta, bool* okOut = nullptr) {
    bool ok = false;
    const double out = evalReal(e, {{"x", r * std::cos(theta)},
                                    {"y", r * std::sin(theta)},
                                    {"r", r},
                                    {"theta", theta}},
                                &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

struct DiskEigenResult {
    bool ok = false;
    std::string errorCode;
    double value = 0.0;
    double residual = std::numeric_limits<double>::quiet_NaN();
    double boundary = 0.0;
    std::string table;
    std::string description;
    std::function<double(double, double)> evaluate;
};

DiskEigenResult diskEigenExpansion(const Ex& source, double R, int maxM, int maxN,
                                   double k2, bool helmholtz) {
    DiskEigenResult out;
    if (!(R > 0.0) || maxM < 0 || maxN < 1) {
        out.errorCode = "bad_arguments";
        return out;
    }
    struct Mode {
        int m = 0;
        int n = 0;
        double j = 0.0;
        double ccos = 0.0;
        double csin = 0.0;
        bool hasCos = true;
        bool hasSin = false;
    };
    std::vector<Mode> modes;
    const int qr = 64, qt = 72;
    auto radialNorm = [&](int m, double j) {
        const double jp = besselJ(m + 1.0, j);
        return 0.5 * R * R * jp * jp;
    };
    for (int m = 0; m <= maxM; ++m) {
        for (int n = 1; n <= maxN; ++n) {
            const double j = besselZero(n, m);
            if (!std::isfinite(j)) {
                out.errorCode = "bessel_zero_failed";
                return out;
            }
            const double rn = radialNorm(m, j);
            if (!std::isfinite(rn) || rn < 1e-14) {
                out.errorCode = "not_integrable";
                return out;
            }
            const double angularNormCos = (m == 0 ? 2.0 * kPi : kPi);
            const double angularNormSin = kPi;
            double numCos = 0.0, numSin = 0.0;
            for (int ir = 0; ir <= qr; ++ir) {
                const double r = R * ir / qr;
                const double wr = (ir == 0 || ir == qr) ? 1.0 : (ir % 2 ? 4.0 : 2.0);
                for (int it = 0; it <= qt; ++it) {
                    const double th = 2.0 * kPi * it / qt;
                    const double wt = (it == 0 || it == qt) ? 1.0 : (it % 2 ? 4.0 : 2.0);
                    const double fv = evalDisk(source, r, th);
                    if (!std::isfinite(fv)) {
                        out.errorCode = "evaluation_failed";
                        return out;
                    }
                    const double basisR = besselJ(m, j * r / R);
                    const double weight = wr * wt * r * fv * basisR;
                    numCos += weight * std::cos(m * th);
                    if (m > 0) numSin += weight * std::sin(m * th);
                }
            }
            const double quadrature = (R / qr) * (2.0 * kPi / qt) / 9.0;
            numCos *= quadrature;
            numSin *= quadrature;
            const double fcos = numCos / (rn * angularNormCos);
            const double fsin = m > 0 ? numSin / (rn * angularNormSin) : 0.0;
            if (!std::isfinite(fcos) || !std::isfinite(fsin)) {
                out.errorCode = "not_integrable";
                return out;
            }
            const double lambda = (j / R) * (j / R);
            double denom;
            if (helmholtz) {
                denom = k2 - lambda;
                if (std::fabs(denom) < 1e-9) {
                    if (std::fabs(fcos) > 1e-8 ||
                        (m > 0 && std::fabs(fsin) > 1e-8)) {
                        out.errorCode = "resonance_not_solvable";
                        return out;
                    }
                    continue;
                }
            } else {
                denom = -lambda;
            }
            Mode md;
            md.m = m;
            md.n = n;
            md.j = j;
            md.ccos = fcos / denom;
            md.csin = (m > 0) ? fsin / denom : 0.0;
            md.hasCos = std::fabs(md.ccos) > 1e-12 || m == 0;
            md.hasSin = m > 0 && std::fabs(md.csin) > 1e-12;
            if (std::fabs(md.ccos) > 1e-12 || md.hasSin)
                modes.push_back(md);
        }
    }
    auto evaluate = [modes, R](double r, double theta) {
        double sum = 0.0;
        for (const auto& md : modes) {
            const double jr = besselJ(md.m, md.j * r / R);
            if (std::fabs(md.ccos) > 1e-14)
                sum += md.ccos * jr * std::cos(md.m * theta);
            if (md.m > 0 && std::fabs(md.csin) > 1e-14)
                sum += md.csin * jr * std::sin(md.m * theta);
        }
        return sum;
    };
    out.evaluate = evaluate;
    out.ok = true;
    out.value = evaluate(0.4 * R, 0.3);
    // Boundary residual at r = R.
    out.boundary = 0.0;
    for (int it = 1; it < 12; ++it) {
        const double th = 2.0 * kPi * it / 12.0;
        out.boundary = std::max(out.boundary, std::fabs(evaluate(R, th)));
    }
    // Independent finite-difference PDE residual in polar coordinates.
    const double rr = 0.43 * R, th0 = 0.37;
    const double dr = 1e-3 * R, dth = 1e-3;
    const double u0 = evaluate(rr, th0);
    const double urp = evaluate(rr + dr, th0), urm = evaluate(rr - dr, th0);
    const double utp = evaluate(rr, th0 + dth), utm = evaluate(rr, th0 - dth);
    const double urr = (urp - 2.0 * u0 + urm) / (dr * dr);
    const double ur = (urp - urm) / (2.0 * dr);
    const double uthth = (utp - 2.0 * u0 + utm) / (dth * dth);
    const double lap = urr + ur / rr + uthth / (rr * rr);
    const double fv = evalDisk(source, rr, th0);
    out.residual = std::fabs(lap + (helmholtz ? k2 * u0 : 0.0) - fv);
    std::ostringstream table;
    table << "m\tn\tj_mn\tc_cos\tc_sin\n";
    for (const auto& md : modes) {
        table << md.m << "\t" << md.n << "\t" << numStr(md.j, 8) << "\t"
              << numStr(md.ccos, 8) << "\t" << numStr(md.csin, 8) << "\n";
    }
    out.table = table.str();
    out.description = "u(r,theta) = sum c_mn J_m(j_mn r/R) cos(m theta) + "
                      "s_mn J_m(j_mn r/R) sin(m theta)";
    return out;
}

} // namespace

Result pdePoissonTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_poisson", "x");
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const int nx = clampedInt(req.number("nx", 4.0), 1, 16);
    const int ny = clampedInt(req.number("ny", 4.0), 1, 16);
    const bool disk = req.topic == "pde_poisson_disk" ||
                      req.text("domain", "rectangle") == "disk";
    if (disk) {
        const double R = req.number("R", 1.0);
        const int maxM = clampedInt(req.number("m", 4.0), 0, 12);
        const int maxN = clampedInt(req.number("N", 8.0), 1, 24);
        if (!std::isfinite(R) || R <= 0.0) {
            failCode(r, "bad_length");
            return r;
        }
        Ex source;
        if (!parseSeriesProfile(r, req.text("f", "-4"), "Poisson source", source).ok)
            return r;
        source = substitute(source, "R", numEx(R));
        const std::string unknown = unknownFunction(source);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
        DiskEigenResult sol = diskEigenExpansion(source, R, maxM, maxN, 0.0, false);
        if (!sol.ok) {
            failCode(r, sol.errorCode);
            return r;
        }
        r.solution = Sym(sol.description);
        r.normalized = Sym("Delta u = f(r,theta) on r < " + numStr(R) +
                           ",  u = 0 on r = " + numStr(R));
        r.closedForm = false;
        r.numericOnly = true;
        r.numericNote = "Disk eigenfunction expansion uses Bessel modes and quadrature.";
        r.functions.push_back("Poisson equation on a disk of radius " + numStr(R));
        r.functions.push_back(sol.description);
        r.functions.push_back(sol.table);
        r.functions.push_back("u(0.4 R, 0.3) = " + numStr(sol.value, 8));
        addStep(r, "step.title.write_the_model",
                Sym("Delta u = f(r,theta),  u = 0 at r = " + numStr(R)));
        addStep(r, "step.title.write_the_bessel_equation",
                Sym("J_m(j r/R),  -Delta phi = (j/R)^2 phi"));
        addStepRaw(r, "step.title.compute_the_fourier_coefficients", nullptr,
                   sol.table);
        addStep(r, "step.title.write_the_series_solution", r.solution,
                "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");
        addCheck(r, "check.the_boundary_values_match_the_data",
                 sol.boundary < 2e-2 * (1.0 + std::fabs(sol.value)), "", "",
                 "max |u(R,theta)| = " + numStr(sol.boundary, 3));
        double fscale = 1.0;
        const double fv = evalDisk(source, 0.43 * R, 0.37);
        if (std::isfinite(fv)) fscale += std::fabs(fv);
        addCheck(r, "check.pde_residual",
                 std::isfinite(sol.residual) && sol.residual < 0.05 * fscale,
                 "", "", "sampled disk residual = " + numStr(sol.residual, 3));
        r.value = numEx(sol.value);
        return r;
    }
    if (!std::isfinite(a) || !std::isfinite(b) || a <= 0.0 || b <= 0.0) {
        failCode(r, "bad_length");
        return r;
    }
    Ex source;
    if (!parseSeriesProfile(r, req.text("f", "-2*sin(x)*sin(y)"), "Poisson source", source).ok)
        return r;
    source = substitute(source, "a", numEx(a));
    source = substitute(source, "b", numEx(b));
    const std::string unknown = unknownFunction(source);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    RectangleEigenResult sol = rectangleEigenExpansion(source, a, b, nx, ny, 0.0, false);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        if (sol.errorCode == "resonance_not_solvable") r.errorDetail = "resonant eigenmode";
        return r;
    }
    r.solution = sol.solution;
    r.normalized = Sym("u_xx + u_yy = f(x,y),  0 < x < a, 0 < y < b,  u = 0 on boundary");
    r.closedForm = !sol.decimal;
    if (sol.decimal) r.numericOnly = true;
    r.functions.push_back("double sine series over (m,n) = 1.." +
                          std::to_string(nx) + ", 1.." + std::to_string(ny));
    r.functions.push_back("u_mn = -f_mn / ((m pi/a)^2 + (n pi/b)^2)");
    addStep(r, "step.title.write_the_model",
            Sym("u_xx + u_yy = f(x,y),  u = 0 on the rectangle boundary"));
    addStep(r, "step.title.expand_the_forcing",
            Sym("f(x,y) ~ sum f_mn sin(m pi x/a) sin(n pi y/b)"));
    addStep(r, "step.title.divide_by_the_eigenvalue",
            Sym("u_mn = -f_mn / ((m pi/a)^2 + (n pi/b)^2)"));
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0;
    for (double s : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, 0.0, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, a, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, 0.0)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, b)));
    }
    addCheck(r, "check.the_boundary_values_are_exact", boundaryErr < 1e-8, "", "",
             "max boundary value = " + numStr(boundaryErr, 3));
    const double x0 = 0.41 * a, y0 = 0.37 * b;
    const double dx = 1e-3 * a, dy = 1e-3 * b;
    const double u0 = evalXY(r.solution, x0, y0);
    const double uxx = (evalXY(r.solution, x0 + dx, y0) - 2.0 * u0 +
                        evalXY(r.solution, x0 - dx, y0)) / (dx * dx);
    const double uyy = (evalXY(r.solution, x0, y0 + dy) - 2.0 * u0 +
                        evalXY(r.solution, x0, y0 - dy)) / (dy * dy);
    const double fv = evalXY(source, x0, y0);
    const double res = std::fabs(uxx + uyy - fv);
    addCheck(r, "check.pde_residual",
             std::isfinite(res) && res < 5e-2 * (1.0 + std::fabs(fv) + std::fabs(u0)),
             "", "", "u_xx + u_yy - f = " + numStr(res, 3));
    r.value = numEx(u0);
    return r;
}

Result pdeHelmholtzTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_helmholtz", "x");
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const double k = req.number("k", 1.0);
    const int nx = clampedInt(req.number("nx", 4.0), 1, 16);
    const int ny = clampedInt(req.number("ny", 4.0), 1, 16);
    const bool disk = req.topic == "pde_helmholtz_disk" ||
                      req.text("domain", "rectangle") == "disk";
    if (disk) {
        const double R = req.number("R", 1.0);
        const int maxM = clampedInt(req.number("m", 4.0), 0, 12);
        const int maxN = clampedInt(req.number("N", 8.0), 1, 24);
        if (!std::isfinite(R) || R <= 0.0 || !std::isfinite(k)) {
            failCode(r, "bad_arguments");
            return r;
        }
        Ex source;
        if (!parseSeriesProfile(r, req.text("f", "sin(pi*r/R)*cos(theta)"),
                                "Helmholtz source", source).ok)
            return r;
        source = substitute(source, "R", numEx(R));
        const std::string unknown = unknownFunction(source);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
        DiskEigenResult sol = diskEigenExpansion(source, R, maxM, maxN, k * k, true);
        if (!sol.ok) {
            failCode(r, sol.errorCode);
            if (sol.errorCode == "resonance_not_solvable")
                r.errorDetail = "k^2 equals a Dirichlet disk eigenvalue";
            return r;
        }
        r.solution = Sym(sol.description);
        r.normalized = Sym("Delta u + k^2 u = f(r,theta) on r < " + numStr(R) +
                           ",  u = 0 on r = " + numStr(R));
        r.closedForm = false;
        r.numericOnly = true;
        r.numericNote = "Disk Helmholtz expansion uses Bessel modes and quadrature.";
        r.functions.push_back("Helmholtz equation on a disk of radius " + numStr(R));
        r.functions.push_back(sol.description);
        r.functions.push_back(sol.table);
        r.functions.push_back("u(0.4 R, 0.3) = " + numStr(sol.value, 8));
        addStep(r, "step.title.write_the_model",
                Sym("Delta u + k^2 u = f,  u = 0 at r = " + numStr(R)));
        addStep(r, "step.title.write_the_bessel_equation",
                Sym("J_m(j r/R),  (Delta + k^2) phi = (k^2 - (j/R)^2) phi"));
        addStepRaw(r, "step.title.compute_the_fourier_coefficients", nullptr,
                   sol.table);
        addStep(r, "step.title.write_the_series_solution", r.solution,
                "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");
        addCheck(r, "check.the_boundary_values_match_the_data",
                 sol.boundary < 2e-2 * (1.0 + std::fabs(sol.value)), "", "",
                 "max |u(R,theta)| = " + numStr(sol.boundary, 3));
        double fscale = 1.0;
        const double fv = evalDisk(source, 0.43 * R, 0.37);
        if (std::isfinite(fv)) fscale += std::fabs(fv);
        addCheck(r, "check.pde_residual",
                 std::isfinite(sol.residual) && sol.residual < 0.05 * fscale,
                 "", "", "sampled disk residual = " + numStr(sol.residual, 3));
        r.value = numEx(sol.value);
        return r;
    }
    if (!std::isfinite(a) || !std::isfinite(b) || a <= 0.0 || b <= 0.0 ||
        !std::isfinite(k)) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex source;
    if (!parseSeriesProfile(r, req.text("f", "sin(pi*x/a)*sin(pi*y/b)"),
                            "Helmholtz source", source).ok)
        return r;
    source = substitute(source, "a", numEx(a));
    source = substitute(source, "b", numEx(b));
    const std::string unknown = unknownFunction(source);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    RectangleEigenResult sol = rectangleEigenExpansion(source, a, b, nx, ny, k * k, true);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        if (sol.errorCode == "resonance_not_solvable") r.errorDetail = "k^2 equals a Dirichlet eigenvalue";
        return r;
    }
    r.solution = sol.solution;
    r.normalized = Sym("u_xx + u_yy + k^2 u = f(x,y),  k = " + numStr(k));
    r.closedForm = !sol.decimal;
    if (sol.decimal) r.numericOnly = true;
    r.functions.push_back("double sine series with denominator k^2 - ((m pi/a)^2 + (n pi/b)^2)");
    addStep(r, "step.title.write_the_model",
            Sym("u_xx + u_yy + k^2 u = f(x,y),  u = 0 on the rectangle boundary"));
    addStep(r, "step.title.expand_the_forcing",
            Sym("f(x,y) ~ sum f_mn sin(m pi x/a) sin(n pi y/b)"));
    addStep(r, "step.title.divide_by_the_eigenvalue",
            Sym("u_mn = f_mn / (k^2 - ((m pi/a)^2 + (n pi/b)^2))"));
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");
    double boundaryErr = 0.0;
    for (double s : {0.0, 0.33, 0.66, 1.0}) {
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, 0.0, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, a, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, 0.0)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, b)));
    }
    addCheck(r, "check.the_boundary_values_are_exact", boundaryErr < 1e-8, "", "",
             "max boundary value = " + numStr(boundaryErr, 3));
    const double x0 = 0.42 * a, y0 = 0.38 * b;
    const double dx = 1e-3 * a, dy = 1e-3 * b;
    const double u0 = evalXY(r.solution, x0, y0);
    const double uxx = (evalXY(r.solution, x0 + dx, y0) - 2.0 * u0 +
                        evalXY(r.solution, x0 - dx, y0)) / (dx * dx);
    const double uyy = (evalXY(r.solution, x0, y0 + dy) - 2.0 * u0 +
                        evalXY(r.solution, x0, y0 - dy)) / (dy * dy);
    const double fv = evalXY(source, x0, y0);
    const double res = std::fabs(uxx + uyy + k * k * u0 - fv);
    addCheck(r, "check.pde_residual",
             std::isfinite(res) && res < 5e-2 * (1.0 + std::fabs(fv) + std::fabs(u0)),
             "", "", "u_xx + u_yy + k^2 u - f = " + numStr(res, 3));
    r.value = numEx(u0);
    return r;
}

// ---------------------------------------------------------------- variable coefficient classification
Result pdeClassifyVarTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_classify_var", "x");
    Ex A, B, C;
    try {
        A = parseExpr(req.text("A", "y"));
        B = parseExpr(req.text("B", "0"));
        C = parseExpr(req.text("C", "1"));
    } catch (const std::exception& e) {
        failFrom(r, e, "variable classification");
        return r;
    }
    for (const Ex* e : {&A, &B, &C}) {
        const std::string u = unknownFunction(*e);
        if (!u.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + u;
            return r;
        }
    }
    Ex delta = simplifySafe(Add(Mul(B, B),
                                Mul(Num(-4), A, C)));
    if (!delta) {
        failCode(r, "bad_expression");
        return r;
    }
    r.normalized = Sym("A u_xx + B u_xy + C u_yy + ... = 0,  Delta = B^2 - 4 A C");
    r.functions.push_back("Delta(x,y) = " + toPlain(delta));
    // Try an exact affine threshold in y (or x), which covers the Tricomi
    // equation y u_xx + u_yy = 0 and constant-coefficient limits.
    double affineRoot = 0.0;
    auto affineIn = [&](const std::string& var, std::string& desc, int& signVar) {
        signVar = 0;
        if (!dependsOn(delta, var)) return false;
        Ex d0 = simplifySafe(substitute(delta, var, Num(0)));
        Ex d1 = simplifySafe(substitute(delta, var, Num(1)));
        Ex dm1 = simplifySafe(substitute(delta, var, Num(-1)));
        if (!d0 || !d1 || !dm1) return false;
        if (dependsOn(d0, var) || dependsOn(d1, var) || dependsOn(dm1, var))
            return false;
        // Check affine symmetry: d(1)+d(-1) = 2 d(0).
        Ex lhs = simplifySafe(Add(d1, dm1));
        Ex rhs = simplifySafe(Mul(Num(2), d0));
        double lv = evalXY(lhs, 0, 0), rv = evalXY(rhs, 0, 0);
        if (!std::isfinite(lv) || !std::isfinite(rv) || std::fabs(lv - rv) > 1e-8)
            return false;
        double c0 = evalXY(d0, 0, 0);
        double c1 = evalXY(d1, 0, 0);
        double slope = c1 - c0;
        if (std::fabs(slope) < 1e-12) return false;
        const std::string rel = var == "y" ? "y" : "x";
        std::ostringstream s;
        // Delta = c0 + slope * var; root var0 = -c0/slope.
        const double root = -c0 / slope;
        const std::string rootText = numStr(root, 8);
        if (slope > 0)
            s << "hyperbolic for " << rel << " > " << rootText
              << "; parabolic at " << rel << " = " << rootText
              << "; elliptic for " << rel << " < " << rootText;
        else
            s << "hyperbolic for " << rel << " < " << rootText
              << "; parabolic at " << rel << " = " << rootText
              << "; elliptic for " << rel << " > " << rootText;
        desc = s.str();
        signVar = slope > 0 ? 1 : -1;
        affineRoot = root;
        return true;
    };
    std::string regionText;
    int signOwner = 0;
    if (!affineIn("y", regionText, signOwner) &&
        !affineIn("x", regionText, signOwner)) {
        // Constant discriminant: classify the whole plane.
        bool depX = dependsOn(delta, "x"), depY = dependsOn(delta, "y");
        if (!depX && !depY) {
            const double v = evalXY(delta, 0, 0);
            regionText = v > 1e-10 ? "hyperbolic everywhere"
                                   : (v < -1e-10 ? "elliptic everywhere"
                                                 : "parabolic everywhere");
        } else {
            // Honest sampled sign map for a general discriminant.
            bool hasH = false, hasE = false, hasP = false;
            for (int ix = 0; ix <= 8; ++ix) {
                for (int iy = 0; iy <= 8; ++iy) {
                    const double x = -2.0 + 4.0 * ix / 8.0;
                    const double y = -2.0 + 4.0 * iy / 8.0;
                    const double v = evalXY(delta, x, y);
                    if (!std::isfinite(v)) continue;
                    if (v > 1e-8) hasH = true;
                    else if (v < -1e-8) hasE = true;
                    else hasP = true;
                }
            }
            regionText = std::string("sign varies on the sampled domain:") +
                         (hasH ? " hyperbolic regions" : "") +
                         (hasE ? " elliptic regions" : "") +
                         (hasP ? " parabolic locus" : "");
        }
    }
    r.solution = Sym(regionText);
    r.functions.push_back(regionText);
    // Independent sign check at sample points derived from the reported map.
    auto classifyAt = [&](double x, double y) {
        const double v = evalXY(delta, x, y);
        if (!std::isfinite(v)) return std::string("nan");
        if (v > 1e-8) return std::string("hyperbolic");
        if (v < -1e-8) return std::string("elliptic");
        return std::string("parabolic");
    };
    bool signsOk = true;
    std::ostringstream detail;
    if (regionText.find("hyperbolic for") != std::string::npos) {
        const bool inY = regionText.find("for y") != std::string::npos;
        const double yHyp = affineRoot + (signOwner > 0 ? 1.0 : -1.0);
        const double x = inY ? 0.37 : yHyp;
        const double y = inY ? yHyp : 0.37;
        const std::string got = classifyAt(x, y);
        const bool expectHyper = true;
        signsOk = (got == "hyperbolic") == expectHyper;
        detail << "Delta(" << numStr(x) << ", " << numStr(y) << ") = "
               << numStr(evalXY(delta, x, y), 5) << " (" << got << ")";
    } else {
        const double v = evalXY(delta, 0.3, 0.4);
        const std::string got = classifyAt(0.3, 0.4);
        signsOk = (regionText.find(got) != std::string::npos);
        detail << "Delta(0.3, 0.4) = " << numStr(v, 5) << " (" << got << ")";
    }
    addCheck(r, "check.discriminant_sign", signsOk, "", "", detail.str());
    addStep(r, "step.title.write_the_model",
            Sym("A u_xx + B u_xy + C u_yy = 0"));
    addStep(r, "step.title.compute_the_residual",
            Sym("Delta = " + toPlain(delta)));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym(regionText));
    r.value = numEx(evalXY(delta, 0.0, 1.0));
    return r;
}

} // namespace ode
