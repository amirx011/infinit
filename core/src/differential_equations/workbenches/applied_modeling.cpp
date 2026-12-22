// infinit — Phase 6 applied modelling workbenches: quadratic drag, nonlinear
// pendulum, harvesting/Allee logistic models, SIR/SEIR, coupled oscillators,
// cascaded tank mixing and Torricelli draining.
// SPDX-License-Identifier: Apache-2.0
#include "workbenches/internal.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

namespace {

void addRaw(Result& r, const std::string& name, bool ok,
            const std::string& detail = "") {
    Check c;
    c.name = name;
    c.ok = ok;
    c.detail = detail;
    r.checks.push_back(std::move(c));
    if (!ok) r.verified = false;
}

std::string fmt(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-13);
}

double evalExpr(const Ex& e, const std::map<std::string, double>& vars,
                bool* okOut = nullptr) {
    bool ok = false;
    const double val = evalReal(e, vars, &ok);
    const double out = ok && std::isfinite(val)
                           ? val
                           : std::numeric_limits<double>::quiet_NaN();
    if (okOut) *okOut = std::isfinite(out);
    return out;
}

std::vector<double> stateAt(const numeric::OdeTrajectory& tr, double t,
                            int dim) {
    if (!tr.ok || tr.t.empty()) return {};
    if (t <= tr.t.front() + 1e-15) return tr.y.front();
    if (t >= tr.t.back() - 1e-15) return tr.y.back();
    auto it = std::lower_bound(tr.t.begin(), tr.t.end(), t);
    const size_t hi = static_cast<size_t>(it - tr.t.begin());
    if (hi == 0) return tr.y.front();
    const size_t lo = hi - 1;
    const double span = tr.t[hi] - tr.t[lo];
    const double w = span > 0.0 ? (t - tr.t[lo]) / span : 0.0;
    std::vector<double> out(dim, 0.0);
    for (int i = 0; i < dim; ++i)
        out[i] = tr.y[lo][i] + w * (tr.y[hi][i] - tr.y[lo][i]);
    return out;
}

std::vector<double> parseNumberTokens(const std::string& raw) {
    std::vector<double> out;
    std::string cur;
    auto flush = [&]() {
        const std::string t = trim(cur);
        cur.clear();
        if (t.empty()) return;
        bool ok = false;
        double v = 0.0;
        try {
            v = evalExpr(parseExpr(t), {}, &ok);
        } catch (const std::exception&) {
            ok = false;
        }
        if (ok) out.push_back(v);
    };
    for (char ch : raw) {
        if (ch == ',' || ch == ';' || ch == ' ' || ch == '\t') flush();
        else cur.push_back(ch);
    }
    flush();
    return out;
}

// ---------------------------------------------------------------- quadratic drag
Result quadraticDrag(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "quadratic_drag", "t");
    const double m = req.number("m", 1.0);
    const double k = req.number("k", 0.2);
    const double g = req.number("g", 9.81);
    const double v0 = req.number("v0", 0.0);
    const double x0 = req.number("x0", 0.0);
    const double t = req.number("t", 3.0);
    if (!std::isfinite(m) || m <= 0.0 || !std::isfinite(k) || k < 0.0 ||
        !std::isfinite(g) || g <= 0.0 || !std::isfinite(v0) || v0 < 0.0 ||
        !std::isfinite(t) || t < 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail =
            "quadratic drag needs m > 0, k >= 0, g > 0, v0 >= 0 and t >= 0";
        return r;
    }
    Ex solution;
    Ex position;
    double numeric = 0.0;
    double xNumeric = 0.0;
    double vt = 0.0;
    if (k == 0.0) {
        solution = Add(numEx(v0), Mul(numEx(g), Sym("t")));
        position = Add(numEx(x0), Add(Mul(numEx(v0), Sym("t")),
                                      Mul(numEx(0.5 * g), Pow(Sym("t"), Num(2)))));
        numeric = v0 + g * t;
        xNumeric = x0 + v0 * t + 0.5 * g * t * t;
        r.normalized = Sym("m v' = m g");
        addStep(r, "step.title.no_drag", Sym("v' = g"),
                "step.note.the_velocity_grows_linearly");
    } else {
        vt = std::sqrt(m * g / k);
        const double a = std::sqrt(k * g / m);
        const double r0 = v0 / vt;
        const double th = std::tanh(a * t);
        const double den = 1.0 + r0 * th;
        if (std::fabs(den) < 1e-14) {
            failCode(r, "bad_arguments");
            return r;
        }
        numeric = vt * (r0 + th) / den;
        const double xarg = std::cosh(a * t) + r0 * std::sinh(a * t);
        xNumeric = xarg > 0.0 ? (m / k) * std::log(xarg) : 0.0;
        xNumeric += x0;
        // v(t) = vt (v0/vt + tanh(a t)) / (1 + (v0/vt) tanh(a t))
        Ex thEx = Fn("tanh", {Mul(numEx(a), Sym("t"))});
        Ex vtEx = numEx(vt);
        solution = Mul(vtEx, Add(numEx(r0), thEx));
        solution = Mul(solution,
                       Pow(Add(Num(1), Mul(numEx(r0), thEx)), Num(-1)));
        solution = simplify(solution);
        Ex xargEx = Add(Fn("cosh", {Mul(numEx(a), Sym("t"))}),
                        Mul(numEx(r0), Fn("sinh", {Mul(numEx(a), Sym("t"))})));
        position = Add(numEx(x0),
                       Mul(numEx(m / k), Fn("ln", {Fn("abs", {xargEx})})));
        position = simplify(position);
        r.normalized = Sym("m v' = m g - k v^2");
        addStep(r, "step.title.state_the_model", Sym("m v' = m g - k v^2"),
                "step.note.gravity_pulls_down_drag_opposes_the_motion");
        addStep(r, "step.title.separate_the_variables",
                Sym("dv/(g - (k/m) v^2) = dt"));
        addStep(r, "step.title.solve_the_separable_equation", solution);
        r.functions.push_back("terminal velocity v_t = sqrt(m g / k) = " + fmt(vt));
        r.functions.push_back("x(t) = x0 + (m/k) ln(cosh(a t) + (v0/vt) sinh(a t)), a = sqrt(k g / m)");
    }
    r.solution = solution;
    r.hasNumeric = true;
    r.numericValue = numeric;
    r.point = "t=" + fmt(t);

    // Numeric integration for an independent agreement check.
    const double a = k > 0.0 ? std::sqrt(k * g / m) : 0.0;
    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        dy.assign(1, g - (k / m) * y[0] * y[0]);
        return std::isfinite(dy[0]);
    };
    numeric::OdeTrajectory tr = numeric::integrateOde(rhs, 0.0, {v0}, t, opt);
    addRaw(r, "the quadratic-drag solution satisfies the ODE",
           tr.ok && std::fabs(numeric - tr.y.back()[0]) <
                       1e-6 * (1.0 + std::fabs(numeric)),
           "analytic v(t) = " + fmt(numeric) +
               ", DOPRI5 v(t) = " + fmt(tr.ok ? tr.y.back()[0] : NAN));
    addRaw(r, "initial velocity matches",
           std::fabs(evalExpr(solution, {{"t", 0.0}}) - v0) <
               1e-9 * (1.0 + std::fabs(v0)),
           "v(0) = " + fmt(evalExpr(solution, {{"t", 0.0}})));
    Ex dsol = simplify(diff(solution, "t"));
    double worst = 0.0;
    bool residualOk = true;
    for (double ts : {0.1, 0.5, 1.0, 2.0}) {
        const double vv = evalExpr(solution, {{"t", ts}});
        const double dv = evalExpr(dsol, {{"t", ts}});
        if (!std::isfinite(vv) || !std::isfinite(dv)) continue;
        const double res = dv - (g - (k / m) * vv * vv);
        worst = std::max(worst, std::fabs(res));
        if (std::fabs(res) > 1e-6 * (1.0 + std::fabs(g))) residualOk = false;
    }
    addRaw(r, "the ODE residual vanishes along the solution", residualOk,
           "max residual = " + fmt(worst, 4));
    if (k > 0.0) {
        const double probeT = 12.0 / a;
        const double lim = evalExpr(solution, {{"t", probeT}});
        addRaw(r, "the velocity approaches the terminal velocity",
               std::isfinite(lim) &&
                   std::fabs(lim - vt) < 1e-6 * (1.0 + vt),
               "v(" + fmt(probeT, 5) + ") = " + fmt(lim) +
                   ", v_t = " + fmt(vt));
        r.functions.push_back("x(" + fmt(t) + ") = " + fmt(xNumeric));
    } else {
        r.functions.push_back("x(" + fmt(t) + ") = " + fmt(xNumeric));
    }
    return r;
}

// ---------------------------------------------------------------- pendulum
Result nonlinearPendulum(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "nonlinear_pendulum", "t");
    const double g = req.number("g", 9.81);
    const double L = req.number("L", 1.0);
    const double theta0 = req.number("theta0", 0.5);
    const double omega0 = req.number("omega0", 0.0);
    const double t = req.number("t", 2.0);
    if (!std::isfinite(g) || g <= 0.0 || !std::isfinite(L) || L <= 0.0 ||
        !std::isfinite(theta0) || !std::isfinite(omega0) ||
        !std::isfinite(t) || t < 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail = "pendulum needs g > 0, L > 0 and t >= 0";
        return r;
    }
    const double w = std::sqrt(g / L);
    const double Tlin = 2.0 * kPi / w;
    const Ex linSol = Add(Mul(numEx(theta0), cosEx(Mul(numEx(w), Sym("t")))),
                          Mul(numEx(omega0 / w), sinEx(Mul(numEx(w), Sym("t")))));
    const double linAtT =
        theta0 * std::cos(w * t) + (omega0 / w) * std::sin(w * t);

    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        dy.assign(2, 0.0);
        dy[0] = y[1];
        dy[1] = -(g / L) * std::sin(y[0]);
        return std::isfinite(dy[0]) && std::isfinite(dy[1]);
    };
    const double T = std::max(t, 3.0 * Tlin);
    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, 0.0, {theta0, omega0}, T, opt);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        r.errorCode = tr.errorCode.empty() ? "bad_arguments" : tr.errorCode;
        r.errorDetail = tr.errorDetail;
        return r;
    }
    const std::vector<double> atT = stateAt(tr, t, 2);
    const double nlAtT = atT.empty() ? NAN : atT[0];
    const double omAtT = atT.size() > 1 ? atT[1] : NAN;

    r.normalized = Sym("theta'' + (g/L) sin(theta) = 0");
    r.solution = Sym("theta_nonlinear(t): DOPRI5 solution of theta'' = -(g/L) sin(theta)");
    r.hasNumeric = true;
    r.numericValue = nlAtT;
    r.point = "t=" + fmt(t);
    r.functions.push_back("linearization: theta'' + (g/L) theta = 0");
    r.functions.push_back("theta_lin(t) = " + toPlain(linSol));
    r.functions.push_back("linear frequency omega = sqrt(g/L) = " + fmt(w));
    r.functions.push_back("linear period T_lin = 2 pi / omega = " + fmt(Tlin));
    r.functions.push_back("DOPRI5 theta(" + fmt(t) + ") = " + fmt(nlAtT));
    r.functions.push_back("DOPRI5 omega(" + fmt(t) + ") = " + fmt(omAtT));
    r.functions.push_back("linear theta_lin(" + fmt(t) + ") = " + fmt(linAtT));
    addStep(r, "step.title.state_the_model",
            Sym("theta'' + (g/L) sin(theta) = 0"));
    addStep(r, "step.title.classify_the_linearization",
            Sym("theta'' + (g/L) theta = 0"),
            "step.hint.classify_the_linearization");
    addStep(r, "step.title.solve_the_linear_equation", linSol);
    addStep(r, "step.title.advance_through_the_interval",
            Sym("theta(t) = " + fmt(nlAtT)));
    addStep(r, "step.title.compare_with_the_nonlinear_field",
            Sym("|theta_nl - theta_lin| = " + fmt(std::fabs(nlAtT - linAtT))));

    addRaw(r, "initial state matches",
           std::fabs(tr.y.front()[0] - theta0) < 1e-12 &&
               std::fabs(tr.y.front()[1] - omega0) < 1e-12,
           "theta(0) = " + fmt(theta0) + ", omega(0) = " + fmt(omega0));
    const double E0 = 0.5 * omega0 * omega0 +
                      (g / L) * (1.0 - std::cos(theta0));
    double maxDrift = 0.0;
    for (const auto& y : tr.y) {
        const double E = 0.5 * y[1] * y[1] + (g / L) * (1.0 - std::cos(y[0]));
        maxDrift = std::max(maxDrift, std::fabs(E - E0));
    }
    addRaw(r, "mechanical energy is conserved", maxDrift < 1e-6 * (1.0 + E0),
           "max energy drift = " + fmt(maxDrift, 4));

    // Small-angle probe: scale the initial state down and verify that the
    // nonlinear solution converges to the linear one.
    const double eps = 1e-3;
    numeric::OdeTrajectory small = numeric::integrateOde(
        rhs, 0.0, {eps * theta0, eps * omega0}, std::max(t, 1e-3), opt);
    const double smallLin = eps * linAtT;
    bool linLimitOk = small.ok;
    if (small.ok) {
        const std::vector<double> sm = stateAt(small, t, 2);
        linLimitOk = !sm.empty() &&
                     std::fabs(sm[0] - smallLin) <
                         1e-5 * (1.0 + std::fabs(smallLin));
    }
    addRaw(r, "small-angle limit reproduces the linear solution", linLimitOk,
           "scaled amplitude eps = " + fmt(eps));

    // Period estimate from zero crossings of a full swing (when there is swing).
    if (std::fabs(theta0) + std::fabs(omega0) > 1e-9) {
        std::vector<double> crossings;
        for (size_t i = 1; i < tr.t.size(); ++i) {
            const double a0 = tr.y[i - 1][0], a1 = tr.y[i][0];
            if (a0 * a1 < 0.0) {
                const double frac = a0 / (a0 - a1);
                crossings.push_back(tr.t[i - 1] + frac * (tr.t[i] - tr.t[i - 1]));
            }
        }
        if (crossings.size() >= 2) {
            const double Tnl = crossings[1] - crossings[0];
            r.functions.push_back("nonlinear half-period from zero crossings = " +
                                  fmt(Tnl));
            if (std::fabs(theta0) >= 0.2) {
                addRaw(r, "nonlinear period is at least the small-angle period",
                       Tnl >= 0.5 * Tlin - 1e-6,
                       "half-period = " + fmt(Tnl) +
                           ", T_lin/2 = " + fmt(0.5 * Tlin));
            }
        }
    }
    return r;
}

// ---------------------------------------------------------------- logistic variants
Result logisticHarvesting(const TopicRequest& req, bool en, bool alleeDefault) {
    (void)en;
    std::string mode = req.text("mode", "");
    if (mode.empty() || mode == "topic")
        mode = alleeDefault ? "allee" : "harvest";
    Result r;
    if (mode == "allee") {
        baseId(r, "topic", "logistic_allee", "t");
        const double rr = req.number("r", 1.0);
        const double K = req.number("K", 100.0);
        const double A = req.number("A", 20.0);
        const double p0 = req.number("P0", 30.0);
        const double t = req.number("t", 8.0);
        if (!std::isfinite(rr) || rr <= 0.0 || !std::isfinite(K) || K <= 0.0 ||
            !std::isfinite(A) || A <= 0.0 || A >= K ||
            !std::isfinite(p0) || p0 < 0.0 || !std::isfinite(t) || t <= 0.0) {
            failCode(r, "bad_arguments");
            r.errorDetail = "Allee model needs 0 < A < K, r > 0 and P0 >= 0";
            return r;
        }
        r.normalized = Sym("P' = r P (1 - P/K) (P/A - 1)");
        r.solution = Sym("P(t): DOPRI5 solution of the Allee model");
        r.hasNumeric = true;
        r.point = "t=" + fmt(t);
        r.functions.push_back("equilibria: P = 0 (stable), P = A = " + fmt(A) +
                              " (unstable threshold), P = K = " + fmt(K) +
                              " (stable)");
        r.functions.push_back("Allee threshold A = " + fmt(A));
        r.functions.push_back("initial population P0 = " + fmt(p0));
        r.functions.push_back("outcome: " +
                              std::string(p0 > A ? "grows towards K"
                                                 : (p0 < A ? "declines to extinction"
                                                           : "at the unstable threshold")));
        addStep(r, "step.title.state_the_model",
                Sym("P' = r P (1 - P/K) (P/A - 1)"));
        addStep(r, "step.title.classify_the_equilibrium",
                Sym("P = 0, P = A, P = K"));
        addStep(r, "step.title.advance_through_the_interval",
                Sym("P(t) = " + fmt(p0)));

        auto f0 = [&](double p) { return rr * p * (1.0 - p / K) * (p / A - 1.0); };
        bool eqOk = true;
        for (double eq : {0.0, A, K})
            if (std::fabs(f0(eq)) > 1e-7 * (1.0 + K)) eqOk = false;
        addRaw(r, "the reported equilibria satisfy P' = 0", eqOk,
               "P = 0, " + fmt(A) + ", " + fmt(K));
        // Stability signs from the linearization.
        const double d0 = -rr;
        const double dA = rr * (1.0 - A / K);
        const double dK = -rr * (K / A - 1.0);
        addRaw(r, "stability signs match the threshold classification",
               d0 < 0.0 && dA > 0.0 && dK < 0.0,
               "f'(0) = " + fmt(d0) + ", f'(A) = " + fmt(dA) +
                   ", f'(K) = " + fmt(dK));

        numeric::OdeNumOptions opt;
        opt.rtol = 1e-10;
        opt.atol = 1e-12;
        numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                                 std::vector<double>& dy) {
            const double p = y[0];
            dy.assign(1, rr * p * (1.0 - p / K) * (p / A - 1.0));
            return std::isfinite(dy[0]);
        };
        double tEnd = t;
        if (p0 < A) {
            // Make sure an extinction event can be reached before tEnd.
            tEnd = std::max(t, 20.0 / rr);
        }
        numeric::OdeTrajectory tr =
            numeric::integrateOde(rhs, 0.0, {p0}, tEnd, opt);
        if (!tr.ok) {
            r.ok = false;
            r.verified = false;
            r.errorCode = tr.errorCode.empty() ? "bad_arguments" : tr.errorCode;
            r.errorDetail = tr.errorDetail;
            return r;
        }
        const std::vector<double> atT = stateAt(tr, t, 1);
        const double val = atT.empty() ? NAN : atT[0];
        r.numericValue = val;
        r.functions.push_back("P(" + fmt(t) + ") = " + fmt(val));
        addRaw(r, "initial population matches",
               std::fabs(tr.y.front()[0] - p0) < 1e-12,
               "P(0) = " + fmt(tr.y.front()[0]));
        addRaw(r, "the trajectory is finite", std::isfinite(val) && tr.ok,
               "P(" + fmt(t) + ") = " + fmt(val));
        // Check the threshold outcome at a long horizon.
        const double Tlong = tEnd;
        const double pLong = tr.y.back()[0];
        bool outcomeOk = true;
        if (p0 > A)
            outcomeOk = pLong > A && pLong <= K * (1.0 + 1e-6);
        else if (p0 < A)
            outcomeOk = pLong < A && pLong >= -1e-6;
        addRaw(r, "the trajectory follows the Allee threshold", outcomeOk,
               "P(" + fmt(Tlong) + ") = " + fmt(pLong));
        // The field is finite along the whole trajectory and its sign
        // follows the Allee threshold: positive above A, negative below A.
        bool okF = true;
        for (const auto& row : tr.y) {
            const double p = row[0];
            const double fv = f0(p);
            if (!std::isfinite(fv)) {
                okF = false;
                break;
            }
            if (p > A + 1e-12 && fv < -1e-12) okF = false;
            if (p < A - 1e-12 && fv > 1e-12) okF = false;
        }
        addRaw(r, "the field sign follows the Allee threshold", okF,
               "checked " + std::to_string(tr.y.size()) + " states");
        return r;
    }

    // Harvesting model: P' = r P (1 - P/K) - H.
    baseId(r, "topic", "logistic_harvesting", "t");
    const double rr = req.number("r", 1.0);
    const double K = req.number("K", 100.0);
    const double p0 = req.number("P0", 50.0);
    const double H = req.number("H", req.number("h", 10.0));
    const double t = req.number("t", 8.0);
    if (!std::isfinite(rr) || rr <= 0.0 || !std::isfinite(K) || K <= 0.0 ||
        !std::isfinite(p0) || p0 < 0.0 || !std::isfinite(H) || H < 0.0 ||
        !std::isfinite(t) || t <= 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail = "harvesting needs r > 0, K > 0, P0 >= 0, H >= 0, t > 0";
        return r;
    }
    const double Hmsy = rr * K / 4.0;
    r.normalized = Sym("P' = r P (1 - P/K) - H");
    r.solution = Sym("P(t): DOPRI5 solution of the harvested logistic model");
    r.hasNumeric = true;
    r.point = "t=" + fmt(t);
    r.functions.push_back("maximum sustainable yield H_msy = r K / 4 = " + fmt(Hmsy));
    addStep(r, "step.title.state_the_model", Sym("P' = r P (1 - P/K) - H"));
    addStep(r, "step.title.compute_the_discriminant",
            Sym("Delta = r^2 - 4 r H / K = " + fmt(rr * rr - 4.0 * rr * H / K)));

    std::vector<double> eqs;
    const double disc = rr * rr - 4.0 * rr * H / K;
    if (disc > 0.0) {
        const double sq = std::sqrt(disc);
        const double p1 = (rr - sq) / (2.0 * rr / K);
        const double p2 = (rr + sq) / (2.0 * rr / K);
        eqs = {p1, p2};
        r.functions.push_back("equilibria: P_- = " + fmt(p1) + " (unstable), P_+ = " +
                              fmt(p2) + " (stable)");
    } else if (std::fabs(disc) <= 1e-12) {
        const double p = K / 2.0;
        eqs = {p};
        r.functions.push_back("double equilibrium at P = K/2 = " + fmt(p) +
                              " (saddle-node at MSY)");
    } else {
        r.functions.push_back("H > H_msy: no positive equilibrium, extinction is inevitable");
    }
    auto f0 = [&](double p) { return rr * p * (1.0 - p / K) - H; };
    bool eqOk = !eqs.empty();
    for (double eq : eqs)
        if (std::fabs(f0(eq)) > 1e-7 * (1.0 + K)) eqOk = false;
    addRaw(r, "reported equilibria satisfy the balance law",
           eqs.empty() ? true : eqOk,
           eqs.empty() ? "none (H exceeds MSY)" : "max residual checked");
    if (eqs.size() == 2) {
        const double d1 = rr * (1.0 - 2.0 * eqs[0] / K);
        const double d2 = rr * (1.0 - 2.0 * eqs[1] / K);
        addRaw(r, "the lower equilibrium is unstable and the upper stable",
               d1 > 0.0 && d2 < 0.0,
               "f'(P_-) = " + fmt(d1) + ", f'(P_+) = " + fmt(d2));
        r.functions.push_back("stable equilibrium P_+ = " + fmt(eqs[1]) +
                              ", unstable P_- = " + fmt(eqs[0]));
    }

    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        const double p = y[0];
        dy.assign(1, rr * p * (1.0 - p / K) - H);
        return std::isfinite(dy[0]);
    };
    std::vector<numeric::EventSpec> events;
    numeric::EventSpec extinct;
    extinct.g = [](double, const std::vector<double>& y) { return y[0]; };
    extinct.direction = -1;
    extinct.terminal = true;
    extinct.name = "extinction";
    events.push_back(extinct);
    numeric::OdeTrajectory tr;
    if (p0 == 0.0) {
        // Already extinct: P(t) stays zero, so there is no ODE step to take.
        tr.ok = true;
        tr.t = {0.0, t};
        tr.y = {{0.0}, {0.0}};
        if (H > 0.0) {
            tr.eventT = {0.0};
            tr.eventY = {{0.0}};
            tr.eventIndex = {0};
            tr.eventName = {"extinction"};
        }
    } else {
        tr = numeric::integrateOde(rhs, 0.0, {p0}, t, opt, events);
    }
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        r.errorCode = tr.errorCode.empty() ? "bad_arguments" : tr.errorCode;
        r.errorDetail = tr.errorDetail;
        return r;
    }
    const double pEnd = tr.y.back()[0];
    const std::vector<double> atT = stateAt(tr, t, 1);
    const double val = tr.eventT.empty() ? (atT.empty() ? NAN : atT[0]) : 0.0;
    r.numericValue = val;
    r.functions.push_back("P(" + fmt(t) + ") = " + fmt(val));
    addRaw(r, "initial population matches",
           std::fabs(tr.y.front()[0] - p0) < 1e-12,
           "P(0) = " + fmt(tr.y.front()[0]));
    if (H > Hmsy) {
        bool extinct = pEnd <= 1e-6;
        double Tcheck = std::max(t, 20.0 / rr);
        double checkEnd = pEnd;
        for (int attempt = 0; !extinct && attempt < 8; ++attempt) {
            numeric::OdeTrajectory extTr =
                numeric::integrateOde(rhs, 0.0, {p0}, Tcheck, opt, events);
            if (!extTr.ok) {
                checkEnd = NAN;
                break;
            }
            checkEnd = extTr.y.back()[0];
            if (!extTr.eventT.empty() || checkEnd <= 1e-6) {
                extinct = true;
                break;
            }
            Tcheck *= 2.0;
        }
        addRaw(r, "the population collapses when H exceeds MSY", extinct,
               "P(" + fmt(Tcheck) + ") = " + fmt(checkEnd));
    } else if (eqs.size() == 2 && p0 > eqs[0]) {
        const double probeT = std::max(t, 40.0 / rr);
        numeric::OdeTrajectory longTr =
            numeric::integrateOde(rhs, 0.0, {p0}, probeT, opt);
        addRaw(r, "the trajectory converges to the stable equilibrium",
               longTr.ok &&
                   std::fabs(longTr.y.back()[0] - eqs[1]) <
                       1e-4 * (1.0 + std::fabs(eqs[1])),
               "P(" + fmt(probeT) + ") = " +
                   fmt(longTr.ok ? longTr.y.back()[0] : NAN) +
                   ", P_+ = " + fmt(eqs[1]));
    }
    return r;
}

// ---------------------------------------------------------------- SIR / SEIR
Result epidemic(const TopicRequest& req, bool en, bool seirDefault) {
    (void)en;
    Result r;
    std::string mode = req.text("mode", "");
    if (mode.empty() || mode == "topic")
        mode = seirDefault ? "seir" : "sir";
    const bool seir = mode == "seir";
    baseId(r, "topic", seir ? "seir" : "sir", "t");
    const double beta = req.number("beta", 0.4);
    const double gamma = req.number("gamma", 0.1);
    const double N = req.number("N", 1000.0);
    const double i0 = req.number("I0", 10.0);
    const double e0 = seir ? req.number("E0", 0.0) : 0.0;
    const double r0init = req.number("R0init", req.number("Rinit", 0.0));
    const double s0Default = N - i0 - e0 - r0init;
    const double s0 = req.number("S0", s0Default);
    const double sigma = req.number("sigma", 0.25);
    const double t = req.number("t", 20.0);
    if (!std::isfinite(beta) || beta <= 0.0 || !std::isfinite(gamma) ||
        gamma <= 0.0 || !std::isfinite(N) || N <= 0.0 ||
        !std::isfinite(s0) || s0 < 0.0 || !std::isfinite(i0) || i0 < 0.0 ||
        !std::isfinite(e0) || e0 < 0.0 || !std::isfinite(r0init) ||
        r0init < 0.0 || !std::isfinite(sigma) || sigma <= 0.0 ||
        !std::isfinite(t) || t <= 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail =
            "epidemic model needs beta, gamma, sigma, N > 0 and non-negative counts";
        return r;
    }
    const double R0 = beta / gamma;
    const double herd = R0 > 1.0 ? 1.0 - 1.0 / R0 : 0.0;
    r.normalized = Sym(seir ? "S' = -beta S I/N, E' = beta S I/N - sigma E, I' = sigma E - gamma I, R' = gamma I"
                             : "S' = -beta S I/N, I' = beta S I/N - gamma I, R' = gamma I");
    r.solution = Sym(seir ? "SEIR epidemic trajectory computed with DOPRI5"
                          : "SIR epidemic trajectory computed with DOPRI5");
    r.hasNumeric = true;
    r.point = "t=" + fmt(t);
    r.functions.push_back("basic reproduction number R0 = beta/gamma = " + fmt(R0));
    if (R0 > 1.0)
        r.functions.push_back("herd immunity threshold 1 - 1/R0 = " + fmt(herd));
    else
        r.functions.push_back("herd immunity threshold: 0 (R0 <= 1)");
    addStep(r, "step.title.state_the_model", r.normalized);
    addStep(r, "step.title.compute_trace_and_determinant",
            Sym("R0 = beta/gamma = " + fmt(R0)));
    if (R0 > 1.0) {
        const double sit = N / R0;
        r.functions.push_back("peak condition S = N/R0 = " + fmt(sit));
    }

    const int dim = seir ? 4 : 3;
    auto unpack = [&](const std::vector<double>& y, double& S, double&E,
                      double& I, double& R) {
        if (seir) {
            S = y[0]; E = y[1]; I = y[2]; R = y[3];
        } else {
            S = y[0]; E = 0.0; I = y[1]; R = y[2];
        }
    };
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        double S, E, I, R;
        unpack(y, S, E, I, R);
        dy.assign(dim, 0.0);
        const double inf = beta * S * I / N;
        if (seir) {
            dy[0] = -inf;
            dy[1] = inf - sigma * E;
            dy[2] = sigma * E - gamma * I;
            dy[3] = gamma * I;
        } else {
            dy[0] = -inf;
            dy[1] = inf - gamma * I;
            dy[2] = gamma * I;
        }
        for (double v : dy)
            if (!std::isfinite(v)) return false;
        return true;
    };
    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    std::vector<numeric::EventSpec> events;
    {
        numeric::EventSpec peak;
        if (seir) {
            peak.g = [=](double, const std::vector<double>& y) {
                return sigma * y[1] - gamma * y[2];
            };
        } else {
            peak.g = [=](double, const std::vector<double>& y) {
                return beta * y[0] / N - gamma;
            };
        }
        peak.direction = -1;
        peak.terminal = false;
        peak.name = "peak";
        events.push_back(peak);
    }
    const double T = std::max(t, 25.0 / gamma);
    std::vector<double> y0;
    if (seir) y0 = {s0, e0, i0, r0init};
    else y0 = {s0, i0, r0init};
    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, 0.0, y0, T, opt, events);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        r.errorCode = tr.errorCode.empty() ? "bad_arguments" : tr.errorCode;
        r.errorDetail = tr.errorDetail;
        return r;
    }
    double S, E, I, R;
    unpack(tr.y.back(), S, E, I, R);
    r.functions.push_back("final state at t = " + fmt(T) + ": S = " + fmt(S) +
                          ", I = " + fmt(I) + ", R = " + fmt(R));
    if (seir)
        r.functions.push_back("E(" + fmt(T) + ") = " + fmt(E));

    // Value at requested time.
    numeric::OdeTrajectory atTr =
        numeric::integrateOde(rhs, 0.0, y0, t, opt);
    double St = 0.0, Et = 0.0, It = 0.0, Rt = 0.0;
    if (atTr.ok) {
        unpack(atTr.y.back(), St, Et, It, Rt);
        std::string stateLine = "state at t = " + fmt(t) + ": S = " + fmt(St);
        if (seir) stateLine += ", E = " + fmt(Et);
        stateLine += ", I = " + fmt(It) + ", R = " + fmt(Rt);
        r.functions.push_back(stateLine);
    }
    r.numericValue = atTr.ok ? It : tr.y.back()[seir ? 2 : 1];

    // Conservation of the total population.
    double maxCons = 0.0;
    for (const auto& row : tr.y) {
        double sum = 0.0;
        for (double v : row) sum += v;
        maxCons = std::max(maxCons, std::fabs(sum - (s0 + e0 + i0 + r0init)));
    }
    addRaw(r, "total population is conserved",
           maxCons < 1e-6 * (1.0 + N),
           "max deviation = " + fmt(maxCons, 4));
    addRaw(r, "initial state matches",
           std::fabs(tr.y.front()[0] - s0) < 1e-12,
           "S(0) = " + fmt(tr.y.front()[0]));

    // Peak infection from the event crossing.
    size_t peakIdx = tr.eventT.size();
    for (size_t i = 0; i < tr.eventT.size(); ++i) {
        if (tr.eventName[i] == "peak") {
            peakIdx = i;
            break;
        }
    }
    if (peakIdx < tr.eventT.size()) {
        double Sp, Ep, Ip, Rp;
        unpack(tr.eventY[peakIdx], Sp, Ep, Ip, Rp);
        r.functions.push_back("peak infection I_max = " + fmt(Ip) +
                              " at t_peak = " + fmt(tr.eventT[peakIdx]));
        const double gAtPeak =
            seir ? sigma * Ep - gamma * Ip : beta * Sp / N - gamma;
        addRaw(r, "the peak event occurs where the infection rate vanishes",
               std::fabs(gAtPeak) < 1e-6 * (1.0 + gamma),
               "g(t_peak) = " + fmt(gAtPeak) +
                   " at t = " + fmt(tr.eventT[peakIdx]));
        if (!seir) {
            addRaw(r, "the peak satisfies S = N/R0",
                   std::fabs(beta * Sp / N - gamma) < 1e-6 * (1.0 + gamma),
                   "S_peak = " + fmt(Sp) + ", N/R0 = " + fmt(N / R0));
        }
        if (R0 > 1.0 && s0 > N / R0) {
            addRaw(r, "an epidemic peak is reached", Ip > i0 || std::fabs(Ip - i0) < 1e-9,
                   "I_max = " + fmt(Ip));
        }
    } else if (R0 <= 1.0 || s0 <= N / R0) {
        addRaw(r, "no epidemic peak: the infection decays",
               tr.eventT.empty(),
               "R0 = " + fmt(R0) + ", S0 = " + fmt(s0));
    }

    // Final-size relation for SIR with no exposed compartment.
    if (!seir && R0 > 1.0 && i0 > 0.0 && s0 > 0.0 && std::fabs(e0) < 1e-15) {
        // S_inf solves I0 + S0 - S_inf = (N/R0) ln(S0/S_inf).
        double lo = 1e-12 * N, hi = s0;
        auto g = [&](double x) {
            return i0 + s0 - x - (N / R0) * std::log(s0 / x);
        };
        // g(hi) = I0 > 0, g(lo) -> -inf, so a positive midpoint moves the
        // upper end of the bracket.
        for (int it = 0; it < 120; ++it) {
            const double mid = 0.5 * (lo + hi);
            if (g(mid) > 0.0) hi = mid;
            else lo = mid;
        }
        const double sinf = 0.5 * (lo + hi);
        r.functions.push_back("final susceptible population S_inf = " + fmt(sinf));
        r.functions.push_back("final size attacked = " + fmt(N - sinf));
        addRaw(r, "the final size satisfies the SIR final-size equation",
               std::fabs(S - sinf) < 2e-4 * (1.0 + N),
               "numeric S = " + fmt(S) + ", final-size root = " + fmt(sinf));
    }
    return r;
}

// ---------------------------------------------------------------- coupled oscillators
Result coupledOscillators(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "coupled_oscillators", "t");
    const double m = req.number("m", 1.0);
    const double k1 = req.number("k1", 1.0);
    const double k2 = req.number("k2", 1.0);
    const double k3 = req.number("k3", 1.0);
    const double x10 = req.number("x10", 1.0);
    const double x20 = req.number("x20", 0.0);
    const double v10 = req.number("v10", 0.0);
    const double v20 = req.number("v20", 0.0);
    const double t = req.number("t", 2.0);
    if (!std::isfinite(m) || m <= 0.0 || !std::isfinite(k1) || k1 < 0.0 ||
        !std::isfinite(k2) || k2 < 0.0 || !std::isfinite(k3) || k3 < 0.0 ||
        !std::isfinite(x10) || !std::isfinite(x20) || !std::isfinite(v10) ||
        !std::isfinite(v20) || !std::isfinite(t) || t < 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail = "coupled oscillators need m > 0 and spring constants >= 0";
        return r;
    }
    const double a = (k1 + k2) / m;
    const double b = -k2 / m;
    const double c = (k2 + k3) / m;
    const double traceA = a + c;
    const double det = a * c - b * b;
    const double disc = traceA * traceA - 4.0 * det;
    if (disc < -1e-12) {
        failCode(r, "bad_arguments");
        r.errorDetail = "stiffness matrix is not positive semi-definite";
        return r;
    }
    const double sq = std::sqrt(std::max(0.0, disc));
    const double lam[2] = {0.5 * (traceA - sq), 0.5 * (traceA + sq)};
    if (lam[0] < -1e-12) {
        failCode(r, "bad_arguments");
        r.errorDetail = "negative eigenvalue: the equilibrium is unstable";
        return r;
    }
    std::vector<std::vector<double>> vecs(2, std::vector<double>(2, 0.0));
    for (int j = 0; j < 2; ++j) {
        if (std::fabs(b) > 1e-14) {
            vecs[j][0] = b;
            vecs[j][1] = lam[j] - a;
        } else if (std::fabs(a - c) <= 1e-14) {
            vecs[j][0] = j == 0 ? 1.0 : 0.0;
            vecs[j][1] = j == 0 ? 0.0 : 1.0;
        } else {
            vecs[j][0] = (std::fabs(lam[j] - a) <= std::fabs(lam[j] - c))
                             ? 1.0 : 0.0;
            vecs[j][1] = 1.0 - vecs[j][0];
        }
        const double norm = std::hypot(vecs[j][0], vecs[j][1]);
        if (norm > 0.0) {
            vecs[j][0] /= norm;
            vecs[j][1] /= norm;
        }
    }
    // Modal amplitudes from initial conditions.
    double q[2] = {0.0, 0.0}, p[2] = {0.0, 0.0};
    for (int j = 0; j < 2; ++j) {
        q[j] = vecs[j][0] * x10 + vecs[j][1] * x20;
        p[j] = vecs[j][0] * v10 + vecs[j][1] * v20;
    }
    auto xAt = [&](double tv, double& x1, double& x2) {
        x1 = 0.0;
        x2 = 0.0;
        for (int j = 0; j < 2; ++j) {
            const double wj = std::sqrt(std::max(0.0, lam[j]));
            double qj;
            if (wj > 1e-12)
                qj = q[j] * std::cos(wj * tv) + (p[j] / wj) * std::sin(wj * tv);
            else
                qj = q[j] + p[j] * tv;
            x1 += vecs[j][0] * qj;
            x2 += vecs[j][1] * qj;
        }
    };
    double x1T = 0.0, x2T = 0.0;
    xAt(t, x1T, x2T);
    r.normalized = Sym("M x'' + K x = 0");
    r.solution = Sym("x(t) = sum_j v_j (a_j cos(omega_j t) + (b_j/omega_j) sin(omega_j t))");
    r.hasNumeric = true;
    r.numericValue = x1T;
    r.point = "t=" + fmt(t);
    for (int j = 0; j < 2; ++j) {
        const double wj = std::sqrt(std::max(0.0, lam[j]));
        r.functions.push_back("mode " + std::to_string(j + 1) + ": omega^2 = " +
                              fmt(lam[j]) + ", omega = " + fmt(wj) +
                              ", eigenvector = (" + fmt(vecs[j][0], 4) + ", " +
                              fmt(vecs[j][1], 4) + ")");
    }
    r.functions.push_back("x1(" + fmt(t) + ") = " + fmt(x1T) +
                          ", x2(" + fmt(t) + ") = " + fmt(x2T));
    addStep(r, "step.title.state_the_model", Sym("M x'' + K x = 0"));
    addStep(r, "step.title.compute_the_jacobian",
            Sym("K/m = [[" + fmt(a) + ", " + fmt(b) + "], [" + fmt(b) + ", " +
                fmt(c) + "]]"));
    addStep(r, "step.title.eigenvalues_and_eigenvectors",
            Sym("omega_1^2 = " + fmt(lam[0]) + ", omega_2^2 = " + fmt(lam[1])));

    // Verify the normal modes: A v_j = lambda_j v_j.
    bool modesOk = true;
    for (int j = 0; j < 2; ++j) {
        const double r1 = a * vecs[j][0] + b * vecs[j][1];
        const double r2 = b * vecs[j][0] + c * vecs[j][1];
        if (std::fabs(r1 - lam[j] * vecs[j][0]) > 1e-10 ||
            std::fabs(r2 - lam[j] * vecs[j][1]) > 1e-10)
            modesOk = false;
    }
    addRaw(r, "the normal-mode vectors satisfy K v = lambda M v", modesOk,
           "eigenvalue residual checked for both modes");

    // Compare with DOPRI5 integration.
    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        dy.assign(4, 0.0);
        dy[0] = y[2];
        dy[1] = y[3];
        dy[2] = -(a * y[0] + b * y[1]);
        dy[3] = -(b * y[0] + c * y[1]);
        for (double v : dy)
            if (!std::isfinite(v)) return false;
        return true;
    };
    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, 0.0, {x10, x20, v10, v20}, t, opt);
    const bool agree = tr.ok && !tr.y.empty() &&
                       std::fabs(tr.y.back()[0] - x1T) <
                           1e-5 * (1.0 + std::fabs(x1T)) &&
                       std::fabs(tr.y.back()[1] - x2T) <
                           1e-5 * (1.0 + std::fabs(x2T));
    addRaw(r, "the modal solution agrees with DOPRI5", agree,
           "DOPRI5 x1 = " + fmt(tr.ok ? tr.y.back()[0] : NAN) +
               ", x2 = " + fmt(tr.ok ? tr.y.back()[1] : NAN));
    addRaw(r, "initial displacement matches",
           std::fabs(tr.ok ? tr.y.front()[0] - x10 : NAN) < 1e-12,
           "x1(0) = " + fmt(x10));

    // Normal-mode test: a pure initial eigenvector stays parallel to itself.
    {
        const double vx = vecs[1][0], vy = vecs[1][1];
        numeric::OdeTrajectory modeTr = numeric::integrateOde(
            rhs, 0.0, {vx, vy, 0.0, 0.0}, t, opt);
        double cross = NAN, scale = 1.0;
        if (modeTr.ok) {
            const double x1 = modeTr.y.back()[0];
            const double x2 = modeTr.y.back()[1];
            cross = std::fabs(x1 * vy - x2 * vx);
            scale = 1.0 + std::hypot(x1, x2);
        }
        addRaw(r, "a pure normal mode stays proportional to its eigenvector",
               modeTr.ok && std::isfinite(cross) && cross < 1e-6 * scale,
               "cross residual = " + fmt(cross));
    }
    return r;
}

// ---------------------------------------------------------------- multi-tank mixing
Result multiTankMixing(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "multi_tank_mixing", "t");
    const int n = clampedInt(req.number("n", 3.0), 2, 6);
    const double V = req.number("V", 100.0);
    const double rate = req.number("r", req.number("rin", 5.0));
    const double cin = req.number("cin", 0.2);
    const double t = req.number("t", 20.0);
    if (!std::isfinite(V) || V <= 0.0 || !std::isfinite(rate) || rate < 0.0 ||
        !std::isfinite(cin) || cin < 0.0 || !std::isfinite(t) || t < 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail = "tank cascade needs V > 0, r >= 0, cin >= 0 and t >= 0";
        return r;
    }
    std::vector<double> q0(n, 0.0);
    bool haveList = false;
    const std::string rawList = req.listText("q0", "");
    if (!rawList.empty()) {
        std::vector<double> parsed = parseNumberTokens(rawList);
        if (static_cast<int>(parsed.size()) == n) {
            q0 = parsed;
            haveList = true;
        }
    }
    if (!haveList) {
        for (int i = 0; i < n; ++i) {
            const std::string key = "q" + std::to_string(i + 1);
            if (i == 0)
                q0[i] = req.number(key, 10.0);
            else
                q0[i] = req.number(key, 0.0);
        }
    }
    for (double q : q0) {
        if (!std::isfinite(q) || q < 0.0) {
            failCode(r, "bad_arguments");
            r.errorDetail = "initial tank amounts must be non-negative";
            return r;
        }
    }
    const double l = rate / V;
    auto yAt = [&](double tv, int i) { // i is 0-based
        const double decay = std::exp(-l * tv);
        double sum = 0.0;
        const double lt = l * tv;
        double term = 1.0;
        for (int k = 0; k <= i; ++k) {
            if (k > 0) term *= lt / static_cast<double>(k);
            sum += term * (q0[i - k] - cin * V);
        }
        return cin * V + decay * sum;
    };
    std::vector<double> qT(n, 0.0);
    for (int i = 0; i < n; ++i) qT[i] = yAt(t, i);
    r.normalized = Sym("Q_i' = (r/V)(Q_{i-1} - Q_i) for i >= 2, Q_1' = r c_in - (r/V) Q_1");
    r.solution = Sym("Q_i(t) = c_in V + e^{-lt} sum_{k=0}^{i-1} (lt)^k/k! (Q_{i-k}(0) - c_in V), l = r/V");
    r.hasNumeric = true;
    r.numericValue = qT.back();
    r.point = "t=" + fmt(t);
    r.functions.push_back("number of tanks: " + std::to_string(n));
    r.functions.push_back(
        rate > 0.0 ? "time constant V/r = " + fmt(V / rate)
                   : std::string("time constant V/r = infinite (no flow)"));
    for (int i = 0; i < n; ++i)
        r.functions.push_back("Q" + std::to_string(i + 1) + "(" + fmt(t) +
                              ") = " + fmt(qT[i]));
    addStep(r, "step.title.state_the_model", r.normalized);
    addStep(r, "step.title.solve_the_linear_equation",
            Sym("Q_i(t) = c_in V + e^{-lt} sum (lt)^k/k! (Q_{i-k}(0) - c_in V)"));

    bool initOk = true;
    for (int i = 0; i < n; ++i) {
        const double q0i = cin * V + (q0[i] - cin * V);
        if (std::fabs(yAt(0.0, i) - q0i) > 1e-10 * (1.0 + q0i)) initOk = false;
    }
    addRaw(r, "initial tank amounts match", initOk,
           "Q_i(0) checked for every tank");

    // DOPRI5 reference.
    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        dy.assign(n, 0.0);
        dy[0] = rate * cin - l * y[0];
        for (int i = 1; i < n; ++i) dy[i] = l * (y[i - 1] - y[i]);
        for (double v : dy)
            if (!std::isfinite(v)) return false;
        return true;
    };
    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, 0.0, q0, t, opt);
    double worst = 0.0;
    if (tr.ok) {
        for (int i = 0; i < n; ++i)
            worst = std::max(worst, std::fabs(tr.y.back()[i] - qT[i]));
    }
    addRaw(r, "the cascade solution agrees with DOPRI5",
           tr.ok && worst < 1e-6 * (1.0 + std::fabs(qT.back())),
           "max difference = " + fmt(worst, 4));

    // Check the ODE residual directly from the analytic formula.
    double worstRes = 0.0;
    bool resOk = true;
    for (double ts : {0.2, 0.7, 1.3}) {
        for (int i = 0; i < n; ++i) {
            const double qv = yAt(ts, i);
            double dq = 0.0;
            if (i == 0) dq = rate * cin - l * qv;
            else dq = l * (yAt(ts, i - 1) - qv);
            const double qnext = yAt(ts + 1e-6, i);
            const double qprev = yAt(ts - 1e-6, i);
            const double numDer = (qnext - qprev) / 2e-6;
            const double err = std::fabs(numDer - dq);
            worstRes = std::max(worstRes, err);
            if (err > 1e-4 * (1.0 + std::fabs(dq))) resOk = false;
        }
    }
    addRaw(r, "the cascade solution satisfies the balance laws", resOk,
           "max numerical residual = " + fmt(worstRes, 4));
    if (rate > 0.0) {
        const double Tlong = std::max(t, 25.0 * V / rate);
        const double eq = cin * V;
        bool eqOk = true;
        double worstEq = 0.0;
        for (int i = 0; i < n; ++i) {
            const double dev = std::fabs(yAt(Tlong, i) - eq);
            worstEq = std::max(worstEq, dev);
            if (dev > 1e-5 * (1.0 + std::fabs(eq))) eqOk = false;
        }
        addRaw(r, "every tank approaches the inflow concentration", eqOk,
               "max deviation from c_in V = " + fmt(worstEq, 4));
    }
    return r;
}

// ---------------------------------------------------------------- Torricelli
Result torricelliTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "torricelli", "t");
    const double A = req.number("A", 1.0);
    const double a = req.number("a", 0.01);
    const double g = req.number("g", 9.81);
    const double h0 = req.number("h0", 1.0);
    const double t = req.number("t", 10.0);
    const double qin = req.number("qin", 0.0);
    if (!std::isfinite(A) || A <= 0.0 || !std::isfinite(a) || a <= 0.0 ||
        !std::isfinite(g) || g <= 0.0 || !std::isfinite(h0) || h0 < 0.0 ||
        !std::isfinite(t) || t < 0.0 || !std::isfinite(qin) || qin < 0.0) {
        failCode(r, "bad_arguments");
        r.errorDetail = "Torricelli needs A, a, g > 0, h0 >= 0, t >= 0, qin >= 0";
        return r;
    }
    r.hasNumeric = true;
    r.point = "t=" + fmt(t);
    const double c = (a / A) * std::sqrt(2.0 * g);
    if (qin == 0.0) {
        const double tEmpty = std::sqrt(2.0 * h0 / g) * A / a;
        double h = 0.0;
        if (h0 > 0.0 && t < tEmpty) {
            const double u = std::sqrt(h0) - 0.5 * c * t;
            h = u * u;
        }
        r.normalized = Sym("A h' = -a sqrt(2 g h)");
        r.solution = Sym("h(t) = (sqrt(h0) - (a/(2A)) sqrt(2 g) t)^2 while t <= t_empty");
        r.numericValue = h;
        r.functions.push_back("drain time t_empty = (A/a) sqrt(2 h0/g) = " + fmt(tEmpty));
        r.functions.push_back("outflow speed sqrt(2 g h)");
        r.functions.push_back("h(" + fmt(t) + ") = " + fmt(h));
        addStep(r, "step.title.state_the_model", Sym("A h' = -a sqrt(2 g h)"));
        addStep(r, "step.title.separate_the_variables",
                Sym("dh/sqrt(h) = -(a/A) sqrt(2 g) dt"));
        addStep(r, "step.title.solve_the_separable_equation",
                Sym("h(t) = (sqrt(h0) - (a/(2A)) sqrt(2 g) t)^2"));
        addStep(r, "step.title.evaluate_the_amount", Sym("h(t) = " + fmt(h)));

        addRaw(r, "initial height matches",
               std::fabs(std::pow(std::max(0.0, std::sqrt(h0)), 2) - h0) <
                   1e-10 * (1.0 + h0),
               "h(0) = " + fmt(h0));
        addRaw(r, "the tank is empty at the computed drain time",
               std::fabs(std::sqrt(h0) - 0.5 * c * tEmpty) < 1e-9 * (1.0 + std::sqrt(h0)),
               "t_empty = " + fmt(tEmpty));
        bool resOk = true;
        double worst = 0.0;
        if (h0 > 0.0) {
            for (double frac : {0.1, 0.4, 0.8}) {
                const double ts = frac * tEmpty;
                const double u = std::sqrt(h0) - 0.5 * c * ts;
                const double hv = u * u;
                const double dh = -c * u;
                const double rhs = -(a / A) * std::sqrt(2.0 * g * hv);
                worst = std::max(worst, std::fabs(dh - rhs));
                if (std::fabs(dh - rhs) > 1e-6 * (1.0 + std::fabs(rhs)))
                    resOk = false;
            }
        }
        addRaw(r, "the height satisfies Torricelli's law", resOk,
               "max residual = " + fmt(worst, 4));
        addRaw(r, "the height stays non-negative",
               h >= -1e-12, "h(" + fmt(t) + ") = " + fmt(h));
        return r;
    }

    // Inflow present: equilibrium height where outflow equals inflow.
    const double hEq = qin * qin / (2.0 * g * a * a);
    r.normalized = Sym("A h' = q_in - a sqrt(2 g h)");
    r.solution = Sym("h(t): DOPRI5 solution of A h' = q_in - a sqrt(2 g h)");
    r.functions.push_back("equilibrium height h* = q_in^2 / (2 g a^2) = " + fmt(hEq));
    addStep(r, "step.title.state_the_model",
            Sym("A h' = q_in - a sqrt(2 g h)"));
    addStep(r, "step.title.classify_the_equilibrium",
            Sym("h* = q_in^2 / (2 g a^2) = " + fmt(hEq)));

    numeric::OdeNumOptions opt;
    opt.rtol = 1e-10;
    opt.atol = 1e-12;
    numeric::RhsFn rhs = [&](double, const std::vector<double>& y,
                             std::vector<double>& dy) {
        const double h = std::max(0.0, y[0]);
        dy.assign(1, (qin - a * std::sqrt(2.0 * g * h)) / A);
        return std::isfinite(dy[0]);
    };
    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, 0.0, {h0}, t, opt);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        r.errorCode = tr.errorCode.empty() ? "bad_arguments" : tr.errorCode;
        r.errorDetail = tr.errorDetail;
        return r;
    }
    const double h = tr.y.back()[0];
    r.numericValue = h;
    r.functions.push_back("h(" + fmt(t) + ") = " + fmt(h));
    addRaw(r, "initial height matches",
           std::fabs(tr.y.front()[0] - h0) < 1e-12,
           "h(0) = " + fmt(h0));
    numeric::OdeTrajectory longTr = numeric::integrateOde(
        rhs, 0.0, {h0}, std::max(t, 80.0 * A * h0 / std::max(qin, 1e-9) + 20.0), opt);
    const double hLong = longTr.ok ? longTr.y.back()[0] : NAN;
    addRaw(r, "the level approaches the equilibrium height",
           longTr.ok && std::fabs(hLong - hEq) < 1e-3 * (1.0 + hEq),
           "h(long) = " + fmt(hLong) + ", h* = " + fmt(hEq));
    addRaw(r, "the level stays non-negative", h >= -1e-9,
           "h(" + fmt(t) + ") = " + fmt(h));
    return r;
}

} // namespace

Result quadraticDragTopic(const TopicRequest& req, bool en) {
    return quadraticDrag(req, en);
}
Result nonlinearPendulumTopic(const TopicRequest& req, bool en) {
    return nonlinearPendulum(req, en);
}
Result logisticHarvestingTopic(const TopicRequest& req, bool en,
                               bool alleeDefault) {
    return logisticHarvesting(req, en, alleeDefault);
}
Result epidemicTopic(const TopicRequest& req, bool en, bool seirDefault) {
    return epidemic(req, en, seirDefault);
}
Result coupledOscillatorsTopic(const TopicRequest& req, bool en) {
    return coupledOscillators(req, en);
}
Result multiTankMixingTopic(const TopicRequest& req, bool en) {
    return multiTankMixing(req, en);
}
Result torricelliTopicPublic(const TopicRequest& req, bool en) {
    return torricelliTopic(req, en);
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
