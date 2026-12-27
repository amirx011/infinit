// infinit — delay differential equations: method of steps with RK4 and
// cubic Hermite history interpolation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

namespace {

std::string replaceAll(std::string s, const std::string& from,
                       const std::string& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::string replaceIdentifier(const std::string& s, const std::string& id,
                              const std::string& rep) {
    if (id.empty()) return s;
    auto isIdentChar = [](unsigned char c) {
        return std::isalnum(c) || c == '_';
    };
    std::string out;
    out.reserve(s.size());
    size_t pos = 0;
    while (pos < s.size()) {
        const size_t hit = s.find(id, pos);
        if (hit == std::string::npos) {
            out.append(s, pos, std::string::npos);
            break;
        }
        const bool leftOk =
            (hit == 0) || !isIdentChar(static_cast<unsigned char>(s[hit - 1]));
        const bool rightOk =
            (hit + id.size() == s.size()) ||
            !isIdentChar(static_cast<unsigned char>(s[hit + id.size()]));
        if (leftOk && rightOk) {
            out.append(s, pos, hit - pos);
            out.append(rep);
            pos = hit + id.size();
        } else {
            out.append(s, pos, hit - pos + 1);
            pos = hit + 1;
        }
    }
    return out;
}

} // namespace

Result ddeTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "ode_dde", "t");

    const std::string rawRhs = req.text("rhs", "-yd");
    std::string rhsText = replaceAll(
        replaceAll(replaceAll(rawRhs, "y(t - tau)", "__yd"), "y(t-tau)", "__yd"),
        "y_delay", "__yd");
    rhsText = replaceIdentifier(rhsText, "yd", "__yd");
    const double tau = req.number("tau", 1.0);
    const double t0 = req.number("t0", 0.0);
    const double tend = req.number("tend", req.number("t1", 2.0));
    const int N = clampedInt(req.number("steps_per_tau", req.number("n", 32.0)),
                             1, 4096);
    if (!std::isfinite(tau) || tau <= 0.0 || !std::isfinite(t0) ||
        !std::isfinite(tend) || tend <= t0) {
        failCode(r, "bad_interval");
        return r;
    }

    Ex rhsExpr, historyExpr;
    try {
        rhsExpr = parseExpr(rhsText);
        historyExpr = parseExpr(req.text("history", "1"));
    } catch (const std::exception& e) {
        failFrom(r, e, "dde");
        return r;
    }
    PreparedReal rhsProgram(rhsExpr);
    PreparedReal historyProgram(historyExpr);
    if (!rhsProgram.ok() || !historyProgram.ok()) {
        failCode(r, "bad_expression");
        return r;
    }

    auto evalHistory = [&](double s, bool* ok) {
        historyProgram.set("t", s);
        historyProgram.set("x", s);
        bool localOk = false;
        const double v = historyProgram.eval(&localOk);
        if (ok) *ok = localOk && std::isfinite(v);
        return v;
    };
    auto evalRhs = [&](double t, double y, double yd, bool* ok) {
        rhsProgram.set("t", t);
        rhsProgram.set("x", t);
        rhsProgram.set("y", y);
        rhsProgram.set("__yd", yd);
        rhsProgram.set("y_delay", yd);
        bool localOk = false;
        const double v = rhsProgram.eval(&localOk);
        if (ok) *ok = localOk && std::isfinite(v);
        return v;
    };

    auto solveFor = [&](int stepsPerTau, std::vector<double>& ts,
                        std::vector<double>& ys, std::vector<double>& dys,
                        bool& ok) {
        ok = false;
        ts.clear();
        ys.clear();
        dys.clear();
        const double h = tau / stepsPerTau;
        const int total = static_cast<int>(
            std::ceil((tend - t0) / h - 1e-12));
        ts.reserve(total + 1);
        ys.reserve(total + 1);
        dys.reserve(total + 1);

        auto delayed = [&](double s, bool& good) -> double {
            const double tol = 1e-12 * (1.0 + std::fabs(t0));
            if (s <= t0 + tol) {
                return evalHistory(s, &good);
            }
            const size_t n = ts.size();
            if (n == 0) { good = false; return 0.0; }
            // Locate the bracketing stored nodes.
            size_t j = 0;
            if (s >= ts.back()) {
                j = n > 1 ? n - 2 : 0;
            } else {
                auto it = std::upper_bound(ts.begin(), ts.end(), s);
                j = (it == ts.begin()) ? 0 : static_cast<size_t>(it - ts.begin() - 1);
            }
            if (j + 1 >= n) {
                good = std::fabs(s - ts.back()) <=
                       1e-10 * (1.0 + std::fabs(ts.back()));
                return good ? ys.back() : 0.0;
            }
            const double tL = ts[j], tR = ts[j + 1];
            const double yL = ys[j], yR = ys[j + 1];
            const double dL = dys[j], dR = dys[j + 1];
            if (tR <= tL) {
                good = true;
                return yL;
            }
            const double dt = tR - tL;
            const double u = (s - tL) / dt;
            // Cubic Hermite interpolation.
            const double h00 = (2 * u * u * u) - (3 * u * u) + 1;
            const double h10 = (u * u * u) - (2 * u * u) + u;
            const double h01 = (-2 * u * u * u) + (3 * u * u);
            const double h11 = (u * u * u) - (u * u);
            const double value = h00 * yL + h10 * dt * dL +
                                 h01 * yR + h11 * dt * dR;
            good = std::isfinite(value);
            return value;
        };

        bool hOk = true;
        const double y0 = evalHistory(t0, &hOk);
        if (!hOk) { ok = false; return; }
        bool fOk = true;
        const double yd0 = evalHistory(t0 - tau, &fOk);
        const double der0 = evalRhs(t0, y0, yd0, &fOk);
        if (!fOk) { ok = false; return; }
        ts.push_back(t0);
        ys.push_back(y0);
        dys.push_back(der0);

        double t = t0;
        for (int step = 0; step < total; ++step) {
            const bool last = (step + 1 == total);
            double hstep = h;
            if (last && t + h > tend) hstep = tend - t;
            if (hstep <= 0.0) break;
            const double tn = t;
            const double yn = ys.back();
            bool kOk = true;
            const double yd1 = delayed(tn - tau, kOk);
            if (!kOk) { ok = false; return; }
            const double k1 = evalRhs(tn, yn, yd1, &kOk);
            if (!kOk) { ok = false; return; }
            const double yd2 = delayed(tn + 0.5 * hstep - tau, kOk);
            if (!kOk) { ok = false; return; }
            const double k2 = evalRhs(tn + 0.5 * hstep, yn + 0.5 * hstep * k1,
                                      yd2, &kOk);
            if (!kOk) { ok = false; return; }
            const double yd3 = delayed(tn + 0.5 * hstep - tau, kOk);
            if (!kOk) { ok = false; return; }
            const double k3 = evalRhs(tn + 0.5 * hstep, yn + 0.5 * hstep * k2,
                                      yd3, &kOk);
            if (!kOk) { ok = false; return; }
            const double yd4 = delayed(tn + hstep - tau, kOk);
            if (!kOk) { ok = false; return; }
            const double k4 = evalRhs(tn + hstep, yn + hstep * k3, yd4, &kOk);
            if (!kOk) { ok = false; return; }
            const double yNext = yn + (hstep / 6.0) * (k1 + 2 * k2 + 2 * k3 + k4);
            const double tNext = tn + hstep;
            const double ydNext = delayed(tNext - tau, kOk);
            if (!kOk) { ok = false; return; }
            const double dNext = evalRhs(tNext, yNext, ydNext, &kOk);
            if (!kOk) { ok = false; return; }
            t = tNext;
            ts.push_back(t);
            ys.push_back(yNext);
            dys.push_back(dNext);
        }
        ok = !ts.empty() && std::isfinite(ys.back());
    };

    std::vector<double> ts, ys, dys;
    bool ok = false;
    solveFor(N, ts, ys, dys, ok);
    if (!ok) {
        failCode(r, "integration_failed");
        return r;
    }

    // Check 1: exact first-interval integral for a linear DDE
    // y'(t) = a*y(t - tau).
    bool linearDetected = false;
    double aCoeff = 0.0;
    try {
        std::vector<Ex> coeffs;
        if (polyCoeffs(expand(rhsExpr), "__yd", coeffs) && coeffs.size() == 2) {
            const Ex zeroCheck = simplify(coeffs[0]);
            if (zeroCheck && zeroCheck->isZero()) {
                std::vector<std::string> syms;
                collectSymbols(coeffs[1], syms);
                if (syms.empty()) {
                    bool vOk = false;
                    const double av = evalReal(coeffs[1], {}, &vOk);
                    if (vOk && std::isfinite(av)) {
                        linearDetected = true;
                        aCoeff = av;
                    }
                }
            }
        }
    } catch (...) {}

    if (linearDetected) {
        // Antiderivative A(t) = integral phi(s - tau) ds, symbolic when
        // elementary, otherwise high-order quadrature.
        const Ex sVar = Sym("s");
        Ex phiShift = substitute(historyExpr, "t", Add(sVar, Num(-tau)));
        Ex antider = nullptr;
        try {
            antider = integrate(phiShift, "s");
        } catch (...) { antider = nullptr; }
        const bool symbolicAntider = antider && !hasUnevaluatedIntegral(antider);
        auto integralFromT0 = [&](double t) -> double {
            if (symbolicAntider) {
                bool ok1 = false, ok2 = false;
                const double v1 = evalReal(antider, {{"s", t}}, &ok1);
                const double v0 = evalReal(antider, {{"s", t0}}, &ok2);
                if (ok1 && ok2 && std::isfinite(v1) && std::isfinite(v0))
                    return v1 - v0;
            }
            // Composite Simpson fallback with 512 panels.
            const int panels = 512;
            const double dt = (t - t0) / panels;
            double sum = 0.0;
            for (int i = 0; i <= panels; ++i) {
                bool good = false;
                const double val = evalHistory(t0 + i * dt - tau, &good);
                if (!good) return std::numeric_limits<double>::quiet_NaN();
                const double w = (i == 0 || i == panels) ? 1.0 : (i % 2 ? 4.0 : 2.0);
                sum += w * val;
            }
            return sum * dt / 3.0;
        };
        bool phiOk = false;
        const double phiT0 = evalHistory(t0, &phiOk);
        double maxErr = 0.0;
        bool finite = phiOk;
        const double firstEnd = std::min(tend, t0 + tau);
        for (size_t i = 0; i < ts.size(); ++i) {
            if (ts[i] > firstEnd + 1e-12) break;
            const double integral = integralFromT0(ts[i]);
            if (!std::isfinite(integral)) { finite = false; break; }
            const double exact = phiT0 + aCoeff * integral;
            maxErr = std::max(maxErr, std::fabs(ys[i] - exact));
        }
        const bool exactOk = finite && maxErr <= 1e-6;
        addCheck(r, "check.dde_first_interval", exactOk, "", "",
                 "max |y - y_exact| = " + numStr(maxErr, 3));
    }

    // Check 2: step halving confirms fourth-order convergence.
    std::vector<double> ts2, ys2, dys2, ts4, ys4, dys4;
    bool ok2 = false, ok4 = false;
    solveFor(2 * N, ts2, ys2, dys2, ok2);
    solveFor(4 * N, ts4, ys4, dys4, ok4);
    auto sampleDiff = [](const std::vector<double>& tc,
                         const std::vector<double>& yc,
                         const std::vector<double>& tf,
                         const std::vector<double>& yf, int factor) {
        double maxDiff = 0.0;
        for (size_t i = 0; i < tc.size(); ++i) {
            size_t j = i * static_cast<size_t>(factor);
            if (j >= tf.size()) {
                const bool lastCoarse = (i + 1 == tc.size());
                const bool sameEnd =
                    lastCoarse && !tf.empty() &&
                    std::fabs(tc[i] - tf.back()) <=
                        1e-12 * (1.0 + std::fabs(tc[i]));
                if (!sameEnd) {
                    maxDiff = std::numeric_limits<double>::infinity();
                    break;
                }
                j = tf.size() - 1;
            }
            maxDiff = std::max(maxDiff, std::fabs(yc[i] - yf[j]));
        }
        return maxDiff;
    };
    double eCoarse = std::numeric_limits<double>::infinity();
    double eFine = std::numeric_limits<double>::infinity();
    if (ok2 && ok4) {
        eCoarse = sampleDiff(ts, ys, ts2, ys2, 2);
        eFine = sampleDiff(ts2, ys2, ts4, ys4, 2);
    }
    bool orderOk = false;
    double ratio = 0.0;
    if (std::isfinite(eCoarse) && std::isfinite(eFine)) {
        if (eCoarse <= 1e-11 && eFine <= 1e-11) {
            orderOk = true;  // exact to roundoff for this piecewise polynomial
            ratio = 16.0;
        } else if (eFine > 0.0) {
            ratio = eCoarse / eFine;
            orderOk = ratio >= 8.0 && ratio <= 32.0;
        }
    }
    addCheck(r, "check.dde_step_halving", orderOk, "", "",
             "error ratio = " + numStr(ratio, 3) + ", e_h = " +
                 numStr(eCoarse, 3) + ", e_{h/2} = " + numStr(eFine, 3));

    r.normalized = Sym("y'(t) = " + rawRhs + ", tau = " + numStr(tau));
    r.solution = Sym("y(" + numStr(ts.back()) + ") = " + numStr(ys.back(), 10));
    r.hasNumeric = true;
    r.numericValue = ys.back();
    r.closedForm = false;
    r.numericOnly = true;
    r.method = "method_of_steps_rk4";
    r.numericMethod = "rk4_hermite";
    r.numericSteps = static_cast<int>(ts.size()) - 1;
    r.point = "t=" + numStr(ts.back());
    r.trajectoryX = ts;
    r.trajectoryY.clear();
    r.trajectoryY.reserve(ys.size());
    for (double v : ys) r.trajectoryY.push_back({v});
    addStep(r, "step.title.dde_method_of_steps",
            Sym("y' = " + rawRhs + ", tau = " + numStr(tau) +
                ", t in [" + numStr(t0) + ", " + numStr(tend) + "]"));
    addStep(r, "step.title.dde_step_halving",
            Sym("y(" + numStr(ts.back()) + ") = " + numStr(ys.back(), 10)));
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
