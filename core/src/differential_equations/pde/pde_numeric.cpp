// infinit — numerical PDE solvers: Crank–Nicolson heat, leapfrog wave,
// method of lines and the 2D five-point Poisson solver.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/pde/pde_numeric.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"
#include "workbenches/internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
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

namespace {

bool thomasSolve(const std::vector<double>& lower, std::vector<double> diag,
                 const std::vector<double>& upper, std::vector<double> rhs,
                 std::vector<double>& out) {
    const size_t n = diag.size();
    if (n == 0) { out.clear(); return true; }
    for (size_t i = 1; i < n; ++i) {
        if (std::fabs(diag[i - 1]) < 1e-300) return false;
        const double w = lower[i - 1] / diag[i - 1];
        diag[i] -= w * upper[i - 1];
        rhs[i] -= w * rhs[i - 1];
    }
    if (std::fabs(diag[n - 1]) < 1e-300) return false;
    out.assign(n, 0.0);
    out[n - 1] = rhs[n - 1] / diag[n - 1];
    for (size_t i = n - 1; i > 0; --i) {
        out[i - 1] = (rhs[i - 1] - upper[i - 1] * out[i]) / diag[i - 1];
    }
    return true;
}


} // namespace

HeatGridSolution crankNicolsonHeat(const std::function<double(double)>& initial,
                                   const std::function<double(double, double)>& source,
                                   double alpha, double L, double T, int nx, int nt,
                                   double gLeft, double gRight) {
    HeatGridSolution out;
    if (!(L > 0.0) || !(T >= 0.0) || nx < 2 || nt < 1 || !std::isfinite(alpha) ||
        alpha < 0.0) {
        out.errorCode = "bad_arguments";
        return out;
    }
    out.nx = nx;
    out.nt = nt;
    out.dx = L / nx;
    out.dt = nt > 0 ? T / nt : T;
    out.x.resize(nx + 1);
    std::vector<double> u(nx + 1);
    for (int j = 0; j <= nx; ++j) {
        out.x[j] = j * out.dx;
        bool ok = false;
        const double v = initial(out.x[j]);
        if (!std::isfinite(v)) {
            out.errorCode = "evaluation_failed";
            return out;
        }
        (void)ok;
        u[j] = v;
    }
    u[0] = gLeft;
    u[nx] = gRight;

    const int m = nx - 1;
    const double r = alpha * alpha * out.dt / (2.0 * out.dx * out.dx);
    const double invDx2 = 1.0 / (out.dx * out.dx);
    const double alpha2 = alpha * alpha;
    std::vector<double> lower(std::max(0, m - 1), -r), upper(std::max(0, m - 1), -r);
    std::vector<double> diag(m, 1.0 + 2.0 * r);
    for (int step = 0; step < nt; ++step) {
        const double tOld = step * out.dt;
        const double tNew = (step + 1) * out.dt;
        std::vector<double> rhs(m, 0.0);
        for (int j = 1; j < nx; ++j) {
            const double qOld = source ? source(out.x[j], tOld) : 0.0;
            const double qNew = source ? source(out.x[j], tNew) : 0.0;
            if ((source && (!std::isfinite(qOld) || !std::isfinite(qNew)))) {
                out.errorCode = "evaluation_failed";
                return out;
            }
            rhs[j - 1] = r * u[j - 1] + (1.0 - 2.0 * r) * u[j] + r * u[j + 1] +
                         0.5 * out.dt * (qOld + qNew);
        }
        rhs[0] += r * gLeft;
        rhs[m - 1] += r * gRight;
        std::vector<double> next;
        if (!thomasSolve(lower, diag, upper, rhs, next)) {
            out.errorCode = "singular_matrix";
            return out;
        }
        for (int j = 1; j < nx; ++j) u[j] = next[j - 1];
        u[0] = gLeft;
        u[nx] = gRight;
    }
    out.u = u;
    out.maxAbs = 0.0;
    out.l2 = 0.0;
    for (double v : u) {
        if (!std::isfinite(v)) {
            out.errorCode = "not_evaluable";
            return out;
        }
        out.maxAbs = std::max(out.maxAbs, std::fabs(v));
        out.l2 += v * v;
    }
    out.l2 = std::sqrt(out.l2 * out.dx);
    (void)alpha2;
    (void)invDx2;
    out.ok = true;
    return out;
}


Heat2DGridSolution adiHeat2D(const std::function<double(double, double)>& initial,
                             double alpha, double Lx, double Ly, double T,
                             int nx, int ny, int nt) {
    Heat2DGridSolution out;
    if (!(Lx > 0.0) || !(Ly > 0.0) || !(T >= 0.0) || nx < 2 || ny < 2 ||
        nt < 1 || !std::isfinite(alpha) || alpha < 0.0 ||
        !std::isfinite(Lx) || !std::isfinite(Ly) || !std::isfinite(T)) {
        out.errorCode = "bad_arguments";
        return out;
    }
    out.nx = nx;
    out.ny = ny;
    out.nt = nt;
    out.dx = Lx / nx;
    out.dy = Ly / ny;
    out.dt = T / nt;
    out.x.resize(nx + 1);
    out.y.resize(ny + 1);
    for (int i = 0; i <= nx; ++i) out.x[i] = i * out.dx;
    for (int j = 0; j <= ny; ++j) out.y[j] = j * out.dy;
    const int stride = ny + 1;
    auto at = [&](std::vector<double>& u, int i, int j) -> double& {
        return u[i * stride + j];
    };
    auto cat = [&](const std::vector<double>& u, int i, int j) -> double {
        if (i < 0 || i > nx || j < 0 || j > ny) return 0.0;
        return u[i * stride + j];
    };
    std::vector<double> u(static_cast<std::size_t>(nx + 1) *
                              static_cast<std::size_t>(stride),
                          0.0);
    for (int i = 1; i < nx; ++i) {
        for (int j = 1; j < ny; ++j) {
            const double fv = initial(out.x[i], out.y[j]);
            if (!std::isfinite(fv)) {
                out.errorCode = "evaluation_failed";
                return out;
            }
            at(u, i, j) = fv;
        }
    }
    const double alpha2 = alpha * alpha;
    const double rx = alpha2 * out.dt / (out.dx * out.dx);
    const double ry = alpha2 * out.dt / (out.dy * out.dy);
    const int mx = nx - 1, my = ny - 1;
    std::vector<double> lowerX(std::max(0, mx - 1), -0.5 * rx);
    std::vector<double> upperX(std::max(0, mx - 1), -0.5 * rx);
    std::vector<double> lowerY(std::max(0, my - 1), -0.5 * ry);
    std::vector<double> upperY(std::max(0, my - 1), -0.5 * ry);
    std::vector<double> diagX(mx, 1.0 + rx);
    std::vector<double> diagY(my, 1.0 + ry);
    std::vector<double> mid(static_cast<std::size_t>(nx + 1) *
                                static_cast<std::size_t>(stride),
                            0.0);
    for (int step = 0; step < nt; ++step) {
        // First half step: implicit in x, explicit in y.
        for (int j = 1; j < ny; ++j) {
            std::vector<double> rhs(mx, 0.0);
            for (int i = 1; i < nx; ++i) {
                const double val = at(u, i, j);
                const double ylap = cat(u, i, j - 1) - 2.0 * val +
                                    cat(u, i, j + 1);
                rhs[i - 1] = val + 0.5 * ry * ylap;
            }
            std::vector<double> sol;
            if (!thomasSolve(lowerX, diagX, upperX, rhs, sol)) {
                out.errorCode = "singular_matrix";
                return out;
            }
            for (int i = 1; i < nx; ++i) at(mid, i, j) = sol[i - 1];
        }
        // Second half step: implicit in y, explicit in x.
        for (int i = 1; i < nx; ++i) {
            std::vector<double> rhs(my, 0.0);
            for (int j = 1; j < ny; ++j) {
                const double val = at(mid, i, j);
                const double xlap = cat(mid, i - 1, j) - 2.0 * val +
                                    cat(mid, i + 1, j);
                rhs[j - 1] = val + 0.5 * rx * xlap;
            }
            std::vector<double> sol;
            if (!thomasSolve(lowerY, diagY, upperY, rhs, sol)) {
                out.errorCode = "singular_matrix";
                return out;
            }
            for (int j = 1; j < ny; ++j) at(u, i, j) = sol[j - 1];
        }
    }
    out.u = std::move(u);
    out.maxAbs = 0.0;
    for (double v : out.u) {
        if (!std::isfinite(v)) {
            out.errorCode = "not_evaluable";
            return out;
        }
        out.maxAbs = std::max(out.maxAbs, std::fabs(v));
    }
    out.ok = true;
    return out;
}


#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
