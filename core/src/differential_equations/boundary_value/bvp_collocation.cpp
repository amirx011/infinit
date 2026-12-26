// infinit — advanced boundary value problems: collocation and finite-difference workbench.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/boundary_value/bvp.hpp"

#include "differential_equations/boundary_value/internal.hpp"
#include "differential_equations/numerical/ode_numeric.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace bvp_detail;

namespace {

// ---------------------------------------------------------------- collocation
struct GridSolution {
    bool ok = false;
    std::vector<double> x, y, p;
    double residual = 0.0;
    double bcResidual = 0.0;
};

bool collocationSolve(const SecondOrderData& d, const CompiledRhs& f,
                      int N, GridSolution& out) {
    out = GridSolution{};
    if (N < 3) return false;
    const int n = N + 1;
    const int m = 2 * n;
    const double h = (d.b - d.a) / N;
    std::vector<double> U(m, 0.0);

    double slopeGuess = 0.0;
    if (std::fabs(d.beta2) < 1e-15)
        slopeGuess = (d.gamma2 / d.alpha2 - d.ya) / (d.b - d.a);
    for (int i = 0; i < n; ++i) {
        const double xi = d.a + i * h;
        U[i] = d.ya + slopeGuess * (xi - d.a);
        U[n + i] = slopeGuess;
    }

    auto residual = [&](const std::vector<double>& V, std::vector<double>& G,
                        bool* evaluationOk) -> bool {
        if (evaluationOk) *evaluationOk = true;
        G.assign(m, 0.0);
        auto Y = [&](int i) { return V[i]; };
        auto P = [&](int i) { return V[n + i]; };
        G[0] = V[0] - d.ya;
        for (int i = 0; i < N; ++i) {
            const double xi = d.a + i * h;
            const double xip = xi + h;
            const double xm = xi + 0.5 * h;
            double fi = 0.0, fip = 0.0, fmid = 0.0;
            if (!f.eval("x", xi, Y(i), P(i), fi) ||
                !f.eval("x", xip, Y(i + 1), P(i + 1), fip)) {
                if (evaluationOk) *evaluationOk = false;
                return false;
            }
            const double ymid = 0.5 * (Y(i) + Y(i + 1)) +
                                h / 8.0 * (P(i) - P(i + 1));
            const double pmid = 0.5 * (P(i) + P(i + 1)) +
                                h / 8.0 * (fi - fip);
            if (!f.eval("x", xm, ymid, pmid, fmid)) {
                if (evaluationOk) *evaluationOk = false;
                return false;
            }
            G[1 + 2 * i] =
                Y(i + 1) - Y(i) -
                h / 6.0 * (P(i) + 4.0 * pmid + P(i + 1));
            G[2 + 2 * i] =
                P(i + 1) - P(i) -
                h / 6.0 * (fi + 4.0 * fmid + fip);
        }
        G[m - 1] = d.alpha2 * Y(N) + d.beta2 * P(N) - d.gamma2;
        return true;
    };

    std::vector<double> G;
    bool converged = false;
    for (int iter = 0; iter < 30; ++iter) {
        if (!residual(U, G, nullptr)) return false;
        double norm = 0.0;
        for (double v : G) norm = std::max(norm, std::fabs(v));
        if (norm < 1e-9 * (1.0 + std::fabs(d.ya) + std::fabs(d.gamma2))) {
            converged = true;
            break;
        }
        std::vector<std::vector<double>> J(m, std::vector<double>(m, 0.0));
        for (int j = 0; j < m; ++j) {
            const double step = 1e-6 * std::max(1.0, std::fabs(U[j]));
            std::vector<double> Gp, Gm, Up = U, Um = U;
            Up[j] += step;
            Um[j] -= step;
            bool okp = residual(Up, Gp, nullptr);
            bool okm = residual(Um, Gm, nullptr);
            if (okp && okm) {
                for (int i = 0; i < m; ++i)
                    J[i][j] = (Gp[i] - Gm[i]) / (2.0 * step);
            } else if (okp) {
                for (int i = 0; i < m; ++i)
                    J[i][j] = (Gp[i] - G[i]) / step;
            } else {
                return false;
            }
        }
        std::vector<double> rhs(m);
        for (int i = 0; i < m; ++i) rhs[i] = -G[i];
        std::vector<double> delta;
        if (!numeric::denseSolve(J, rhs, delta) || (int)delta.size() != m)
            return false;
        double alpha = 1.0;
        bool accepted = false;
        std::vector<double> trial = U, Gtrial;
        for (int ls = 0; ls < 14; ++ls) {
            for (int i = 0; i < m; ++i) trial[i] = U[i] + alpha * delta[i];
            if (residual(trial, Gtrial, nullptr)) {
                double newNorm = 0.0;
                for (double v : Gtrial) newNorm = std::max(newNorm, std::fabs(v));
                if (std::isfinite(newNorm) && newNorm < norm) {
                    U = trial;
                    accepted = true;
                    break;
                }
            }
            alpha *= 0.5;
        }
        if (!accepted) return false;
    }
    if (!converged) {
        if (!residual(U, G, nullptr)) return false;
        double norm = 0.0;
        for (double v : G) norm = std::max(norm, std::fabs(v));
        if (norm >= 1e-8 * (1.0 + std::fabs(d.ya) + std::fabs(d.gamma2)))
            return false;
    }

    out.x.resize(n);
    out.y.resize(n);
    out.p.resize(n);
    for (int i = 0; i < n; ++i) {
        out.x[i] = d.a + i * h;
        out.y[i] = U[i];
        out.p[i] = U[n + i];
    }
    out.residual = 0.0;
    for (double v : G) out.residual = std::max(out.residual, std::fabs(v));
    out.bcResidual = std::max(std::fabs(out.y[0] - d.ya),
                              std::fabs(d.alpha2 * out.y[N] +
                                        d.beta2 * out.p[N] - d.gamma2));
    out.ok = true;
    return true;
}

bool finiteDifferenceBvpSolve(const SecondOrderData& d, const CompiledRhs& f,
                              int N, GridSolution& out) {
    out = GridSolution{};
    if (N < 4) return false;
    const int n = N + 1;
    const double h = (d.b - d.a) / N;
    std::vector<double> y(n, 0.0);
    double slope = 0.0;
    if (std::fabs(d.beta2) < 1e-15)
        slope = (d.gamma2 / d.alpha2 - d.ya) / (d.b - d.a);
    for (int i = 0; i < n; ++i) y[i] = d.ya + slope * (d.a + i * h - d.a);
    // Unknowns are y_1 .. y_N.
    auto residual = [&](const std::vector<double>& v, std::vector<double>& G) {
        G.assign(N, 0.0);
        auto at = [&](int i) { return i == 0 ? d.ya : v[i - 1]; };
        for (int i = 1; i < N; ++i) {
            const double xi = d.a + i * h;
            const double d1 = (at(i + 1) - at(i - 1)) / (2.0 * h);
            const double d2 = (at(i + 1) - 2.0 * at(i) + at(i - 1)) / (h * h);
            double fv = 0.0;
            if (!f.eval("x", xi, at(i), d1, fv)) return false;
            G[i - 1] = d2 - fv;
        }
        const double dRight =
            (3.0 * at(N) - 4.0 * at(N - 1) + at(N - 2)) / (2.0 * h);
        G[N - 1] = d.alpha2 * at(N) + d.beta2 * dRight - d.gamma2;
        return true;
    };
    std::vector<double> v(y.begin() + 1, y.end()), G;
    bool converged = false;
    for (int iter = 0; iter < 30; ++iter) {
        if (!residual(v, G)) return false;
        double norm = 0.0;
        for (double z : G) norm = std::max(norm, std::fabs(z));
        if (norm < 1e-9 * (1.0 + std::fabs(d.ya) + std::fabs(d.gamma2))) {
            converged = true;
            break;
        }
        std::vector<std::vector<double>> J(N, std::vector<double>(N, 0.0));
        for (int j = 0; j < N; ++j) {
            const double step = 1e-6 * std::max(1.0, std::fabs(v[j]));
            std::vector<double> vp = v, vm = v, Gp, Gm;
            vp[j] += step;
            vm[j] -= step;
            bool okp = residual(vp, Gp), okm = residual(vm, Gm);
            if (okp && okm) {
                for (int i = 0; i < N; ++i)
                    J[i][j] = (Gp[i] - Gm[i]) / (2.0 * step);
            } else if (okp) {
                for (int i = 0; i < N; ++i)
                    J[i][j] = (Gp[i] - G[i]) / step;
            } else {
                return false;
            }
        }
        std::vector<double> rhs(N), delta;
        for (int i = 0; i < N; ++i) rhs[i] = -G[i];
        if (!numeric::denseSolve(J, rhs, delta) || (int)delta.size() != N)
            return false;
        double alpha = 1.0;
        bool accepted = false;
        std::vector<double> vt(N), Gt;
        for (int ls = 0; ls < 14; ++ls) {
            for (int i = 0; i < N; ++i) vt[i] = v[i] + alpha * delta[i];
            if (residual(vt, Gt)) {
                double newNorm = 0.0;
                for (double z : Gt) newNorm = std::max(newNorm, std::fabs(z));
                if (std::isfinite(newNorm) && newNorm < norm) {
                    v = vt;
                    accepted = true;
                    break;
                }
            }
            alpha *= 0.5;
        }
        if (!accepted) return false;
    }
    if (!converged) {
        if (!residual(v, G)) return false;
        double norm = 0.0;
        for (double z : G) norm = std::max(norm, std::fabs(z));
        if (norm >= 1e-8 * (1.0 + std::fabs(d.ya) + std::fabs(d.gamma2)))
            return false;
    }
    out.x.resize(n);
    out.y.resize(n);
    out.p.resize(n);
    out.x[0] = d.a;
    out.y[0] = d.ya;
    for (int i = 1; i <= N; ++i) {
        out.x[i] = d.a + i * h;
        out.y[i] = v[i - 1];
    }
    for (int i = 0; i < n; ++i) {
        if (i == 0)
            out.p[i] = (-3.0 * out.y[0] + 4.0 * out.y[1] - out.y[2]) /
                       (2.0 * h);
        else if (i == N)
            out.p[i] = (3.0 * out.y[N] - 4.0 * out.y[N - 1] + out.y[N - 2]) /
                       (2.0 * h);
        else
            out.p[i] = (out.y[i + 1] - out.y[i - 1]) / (2.0 * h);
    }
    out.residual = 0.0;
    for (double z : G) out.residual = std::max(out.residual, std::fabs(z));
    out.bcResidual = std::max(std::fabs(out.y[0] - d.ya),
                              std::fabs(d.alpha2 * out.y[N] +
                                        d.beta2 * out.p[N] - d.gamma2));
    out.ok = true;
    return true;
}

Result bvpCollocation(const TopicRequest& req) {
    Result r;
    baseId(r, "bvp_collocation", "x");
    SecondOrderData d;
    if (!readSecondOrderData(req, r, d)) return r;
    const int N = clampedInt(req.number("N", 30.0), 4, 60);

    CompiledRhs f;
    if (!f.build(d.rhs, d.dep, "x")) {
        failCode(r, "evaluation_failed");
        r.errorDetail = "could not compile the right-hand side";
        return r;
    }

    GridSolution coarse, medium, fine;
    const bool usedCollocation =
        collocationSolve(d, f, N, coarse) &&
        collocationSolve(d, f, 2 * N, medium) &&
        collocationSolve(d, f, 4 * N, fine);
    std::string method = "3-stage Lobatto IIIa collocation (Hermite–Simpson)";
    if (!usedCollocation) {
        const bool fallbackOk =
            finiteDifferenceBvpSolve(d, f, N, coarse) &&
            finiteDifferenceBvpSolve(d, f, 2 * N, medium) &&
            finiteDifferenceBvpSolve(d, f, 4 * N, fine);
        method = "second-order finite-difference Newton fallback";
        if (!fallbackOk) {
            failCode(r, "newton_not_converged");
            r.errorDetail = "neither collocation nor the finite-difference fallback converged";
            return r;
        }
    }

    auto maxDiff = [](const GridSolution& c, const GridSolution& f) {
        double worst = 0.0;
        for (size_t i = 0; i < c.y.size(); ++i) {
            const size_t j = i * 2;
            if (j >= f.y.size()) break;
            worst = std::max(worst, std::fabs(c.y[i] - f.y[j]));
        }
        return worst;
    };
    const double e1 = maxDiff(coarse, medium);
    const double e2 = maxDiff(medium, fine);
    const bool gridConverged = e1 < 1e-10;
    const double order =
        (e1 > 1e-13 && e2 > 1e-13) ? std::log2(e1 / e2) : 0.0;
    const std::string orderText =
        gridConverged
            ? "the refined grids agree (|y_N - y_2N| = " + numStr(e1, 3) +
                  "), so the order is below round-off"
            : "observed convergence order = " + numStr(order, 3);

    const int nOut = (int)medium.y.size();
    const double hOut = (d.b - d.a) / (nOut - 1);
    double residual = 0.0;
    double rhsScale = 1.0;
    // Fourth-order central differences for y' and y'' so an accurate
    // fourth-order Lobatto IIIa solution is not penalized by O(h^2)
    // truncation error on coarse grids (N = 4..8).
    for (int i = 2; i + 2 < nOut; ++i) {
        const double ypp =
            (-medium.y[i - 2] + 16.0 * medium.y[i - 1] -
             30.0 * medium.y[i] + 16.0 * medium.y[i + 1] -
             medium.y[i + 2]) /
            (12.0 * hOut * hOut);
        const double yp =
            (medium.y[i - 2] - 8.0 * medium.y[i - 1] +
             8.0 * medium.y[i + 1] - medium.y[i + 2]) /
            (12.0 * hOut);
        double rhsVal = 0.0;
        if (!numeric::symbolicRhsResidual(d.rhs, "x", d.dep, 2, medium.x[i],
                                          {medium.y[i], yp}, rhsVal)) {
            failCode(r, "evaluation_failed");
            return r;
        }
        rhsScale = std::max(rhsScale, std::fabs(rhsVal));
        residual = std::max(residual, std::fabs(ypp - rhsVal));
    }
    const bool residualOk = std::isfinite(residual) &&
                            residual < 5e-3 * rhsScale;
    const bool bcOk = medium.bcResidual < 1e-7 * (1.0 + std::fabs(d.gamma2) +
                                                  std::fabs(d.ya));
    const bool orderOk =
        gridConverged || (usedCollocation ? std::fabs(order - 4.0) < 0.8
                                          : std::fabs(order - 2.0) < 0.6);

    std::ostringstream table;
    table << "i\tx\ty\ty'\n";
    const int stride = std::max(1, (nOut - 1) / 20);
    for (int i = 0; i < nOut; i += stride)
        table << i << "\t" << numStr(medium.x[i]) << "\t"
              << numStr(medium.y[i]) << "\t" << numStr(medium.p[i]) << "\n";
    if ((nOut - 1) % stride != 0)
        table << nOut - 1 << "\t" << numStr(medium.x.back()) << "\t"
              << numStr(medium.y.back()) << "\t" << numStr(medium.p.back())
              << "\n";

    r.functions.push_back("equation: y'' = " + toPlain(d.rhs));
    r.functions.push_back("boundary conditions: " + secondOrderBcText(d));
    r.functions.push_back("method: " + method);
    r.functions.push_back("grid: N = " + std::to_string(N) + " (refined to " +
                          std::to_string(2 * N) + " and " +
                          std::to_string(4 * N) + ")");
    r.functions.push_back(orderText);
    r.functions.push_back("collocation residual = " +
                          numStr(medium.residual, 3));
    r.functions.push_back("ODE residual = " + numStr(residual, 3));
    r.functions.push_back("boundary-condition residual = " +
                          numStr(medium.bcResidual, 3));
    r.value = numEx(medium.y[nOut / 2]);
    r.solution = Sym("y(x) on the collocation grid (numerical)");
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "The missing initial slope is solved with the boundary "
                    "conditions; the methods above are numerical, and the "
                    "equation and boundary residuals are reported.";

    addStep(r, "step.title.discretize_the_interval",
            Sym("x_i = a + i h,  h = (b-a)/N,  N = " + std::to_string(N)));
    addStep(r, "step.title.write_the_collocation_equations",
            Sym("z_{i+1} - z_i = h/6 (F_i + 4 F_{i+1/2} + F_{i+1}),  "
                "z_{i+1/2} = (z_i + z_{i+1})/2 + h/8 (F_i - F_{i+1})"));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym(secondOrderBcText(d)));
    addStep(r, "step.title.solve_the_nonlinear_system",
            Sym("Newton iteration on the Hermite collocation equations"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());
    addStep(r, "step.title.estimate_the_convergence_order",
            Sym(gridConverged ? orderText
                              : "p ~ log2(|y_N - y_2N| / |y_2N - y_4N|) = " +
                                    numStr(order, 3)));

    addCheck(r, "check.the_boundary_conditions_hold", bcOk, "", "",
             "max boundary residual = " + numStr(medium.bcResidual, 3));
    addCheck(r, "check.the_collocation_residual_is_small",
             medium.residual < 1e-6, "", "",
             "collocation residual = " + numStr(medium.residual, 3));
    addCheck(r, "check.the_discrete_residual_is_small", residualOk, "", "",
             "max ODE residual = " + numStr(residual, 3));
    addCheck(r, usedCollocation ? "check.the_observed_order_is_close_to_four"
                                : "check.the_observed_order_is_close_to_two",
             orderOk, "", "",
             gridConverged ? orderText : "order = " + numStr(order, 3));
    return r;
}

}  // namespace

Result bvpCollocationTopic(const TopicRequest& req) { return bvpCollocation(req); }

}  // namespace ode
