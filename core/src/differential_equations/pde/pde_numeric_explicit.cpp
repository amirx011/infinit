// infinit — numerical PDE solvers: explicit wave, method-of-lines and Poisson solvers.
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

WaveGridSolution leapfrogWave(const std::function<double(double)>& f,
                              const std::function<double(double)>& g,
                              double c, double L, double T, int nx, int nt) {
    WaveGridSolution out;
    if (!(L > 0.0) || !(T >= 0.0) || nx < 2 || nt < 1 || !(c > 0.0)) {
        out.errorCode = "bad_arguments";
        return out;
    }
    out.nx = nx;
    out.nt = nt;
    out.dx = L / nx;
    out.dt = T / nt;
    out.cfl = c * out.dt / out.dx;
    // Explicit central stepping is unstable above r = 1.
    if (out.cfl > 1.0 + 1e-12 || !std::isfinite(out.cfl)) {
        out.errorCode = "cfl_violation";
        return out;
    }
    out.x.resize(nx + 1);
    for (int j = 0; j <= nx; ++j) out.x[j] = j * out.dx;
    std::vector<double> uOld(nx + 1, 0.0), uNew(nx + 1, 0.0), uMid(nx + 1, 0.0);
    for (int j = 0; j <= nx; ++j) {
        const double fv = f(out.x[j]);
        if (!std::isfinite(fv)) {
            out.errorCode = "evaluation_failed";
            return out;
        }
        uOld[j] = fv;
    }
    uOld[0] = uOld[nx] = 0.0;
    const double r2 = out.cfl * out.cfl;
    // Second-order start at the first time level:
    // u^1_j = u^0_j + dt g(x_j) + (r^2/2)(u^0_{j+1} - 2u^0_j + u^0_{j-1}).
    for (int j = 1; j < nx; ++j) {
        const double gv = g(out.x[j]);
        if (!std::isfinite(gv)) {
            out.errorCode = "evaluation_failed";
            return out;
        }
        uMid[j] = uOld[j] + out.dt * gv +
                  0.5 * r2 * (uOld[j + 1] - 2.0 * uOld[j] + uOld[j - 1]);
    }
    uMid[0] = uMid[nx] = 0.0;
    if (nt == 1) {
        out.u = uMid;
    } else {
        for (int step = 1; step < nt; ++step) {
            for (int j = 1; j < nx; ++j) {
                uNew[j] = 2.0 * uMid[j] - uOld[j] +
                          r2 * (uMid[j + 1] - 2.0 * uMid[j] + uMid[j - 1]);
            }
            uNew[0] = uNew[nx] = 0.0;
            uOld.swap(uMid);
            uMid.swap(uNew);
        }
        out.u = uMid;
    }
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

MolSolution methodOfLines(const std::string& kind,
                          const std::function<double(double)>& f,
                          const std::function<double(double)>& g,
                          double alpha, double c, double L, double T, int nx) {
    MolSolution out;
    if (!(L > 0.0) || !(T >= 0.0) || nx < 2) {
        out.errorCode = "bad_arguments";
        return out;
    }
    out.nx = nx;
    out.dx = L / nx;
    out.x.resize(nx + 1);
    for (int j = 0; j <= nx; ++j) out.x[j] = j * out.dx;
    const int m = nx - 1;
    const double invDx2 = 1.0 / (out.dx * out.dx);
    std::vector<double> y0(m);
    for (int j = 1; j < nx; ++j) {
        const double v = f(out.x[j]);
        if (!std::isfinite(v)) {
            out.errorCode = "evaluation_failed";
            return out;
        }
        y0[j - 1] = v;
    }
    numeric::OdeNumOptions opt;
    opt.rtol = 1e-8;
    opt.atol = 1e-10;
    opt.method = "auto";
    opt.denseSamples = 40;
    numeric::OdeTrajectory tr;
    if (kind == "heat") {
        const double a2 = alpha * alpha;
        auto rhs = [&](double, const std::vector<double>& y, std::vector<double>& dy) {
            dy.assign(m, 0.0);
            for (int j = 0; j < m; ++j) {
                const double left = j == 0 ? 0.0 : y[j - 1];
                const double right = j == m - 1 ? 0.0 : y[j + 1];
                dy[j] = a2 * (left - 2.0 * y[j] + right) * invDx2;
            }
            return true;
        };
        tr = numeric::integrateOde(rhs, 0.0, y0, T, opt);
    } else if (kind == "wave") {
        std::vector<double> state(2 * m, 0.0);
        for (int j = 0; j < m; ++j) state[j] = y0[j];
        if (g) {
            for (int j = 1; j < nx; ++j) {
                const double gv = g(out.x[j]);
                if (!std::isfinite(gv)) {
                    out.errorCode = "evaluation_failed";
                    return out;
                }
                state[m + j - 1] = gv;
            }
        }
        const double c2 = c * c;
        auto rhs = [&](double, const std::vector<double>& y, std::vector<double>& dy) {
            dy.assign(2 * m, 0.0);
            for (int j = 0; j < m; ++j) {
                dy[j] = y[m + j];
                const double left = j == 0 ? 0.0 : y[j - 1];
                const double right = j == m - 1 ? 0.0 : y[j + 1];
                dy[m + j] = c2 * (left - 2.0 * y[j] + right) * invDx2;
            }
            return true;
        };
        tr = numeric::integrateOde(rhs, 0.0, state, T, opt);
    } else {
        out.errorCode = "unsupported_form";
        return out;
    }
    if (!tr.ok) {
        out.errorCode = tr.errorCode.empty() ? "not_evaluable" : tr.errorCode;
        return out;
    }
    out.steps = tr.steps;
    out.method = tr.method;
    out.stiff = tr.stiff;
    out.u.assign(nx + 1, 0.0);
    if (!tr.y.empty()) {
        const auto& last = tr.y.back();
        for (int j = 0; j < m; ++j) out.u[j + 1] = last[j];
    }
    out.ok = true;
    return out;
}

Poisson2DSolution poisson2DFD(const std::function<double(double, double)>& source,
                              double a, double b, int nx, int ny,
                              const std::string& method) {
    Poisson2DSolution out;
    if (!(a > 0.0) || !(b > 0.0) || nx < 2 || ny < 2) {
        out.errorCode = "bad_sides";
        return out;
    }
    const bool useSor = method == "sor";
    if (!useSor && method != "cg") {
        out.errorCode = "unsupported_form";
        return out;
    }
    out.nx = nx;
    out.ny = ny;
    out.method = method;
    const double hx = a / nx, hy = b / ny;
    const double hx2 = hx * hx, hy2 = hy * hy;
    out.x.resize(nx + 1);
    out.y.resize(ny + 1);
    for (int i = 0; i <= nx; ++i) out.x[i] = i * hx;
    for (int j = 0; j <= ny; ++j) out.y[j] = j * hy;
    const int mx = nx - 1, my = ny - 1;
    const int n = mx * my;
    auto idx = [&](int i, int j) { return (i - 1) * my + (j - 1); };
    std::vector<double> rhs(n, 0.0);
    for (int i = 1; i < nx; ++i) {
        for (int j = 1; j < ny; ++j) {
            const double fv = source(out.x[i], out.y[j]);
            if (!std::isfinite(fv)) {
                out.errorCode = "evaluation_failed";
                return out;
            }
            rhs[idx(i, j)] = -fv;  // solve -Delta_h u = -f for Delta u = f
        }
    }
    const double diag = 2.0 / hx2 + 2.0 / hy2;
    const double cx = 1.0 / hx2;
    const double cy = 1.0 / hy2;
    auto applyA = [&](const std::vector<double>& v, std::vector<double>& w) {
        w.assign(n, 0.0);
        for (int i = 1; i < nx; ++i) {
            for (int j = 1; j < ny; ++j) {
                double val = diag * v[idx(i, j)];
                if (i > 1) val -= cx * v[idx(i - 1, j)];
                if (i < nx - 1) val -= cx * v[idx(i + 1, j)];
                if (j > 1) val -= cy * v[idx(i, j - 1)];
                if (j < ny - 1) val -= cy * v[idx(i, j + 1)];
                w[idx(i, j)] = val;
            }
        }
    };
    std::vector<double> sol(n, 0.0);
    int iterations = 0;
    if (useSor) {
        const double omega =
            2.0 / (1.0 + std::sin(kPi / static_cast<double>(std::max(nx, ny))));
        const double tol = 1e-12;
        double maxChange = 0.0;
        for (iterations = 1; iterations <= 20000; ++iterations) {
            maxChange = 0.0;
            for (int i = 1; i < nx; ++i) {
                for (int j = 1; j < ny; ++j) {
                    double sum = rhs[idx(i, j)];
                    if (i > 1) sum += cx * sol[idx(i - 1, j)];
                    if (i < nx - 1) sum += cx * sol[idx(i + 1, j)];
                    if (j > 1) sum += cy * sol[idx(i, j - 1)];
                    if (j < ny - 1) sum += cy * sol[idx(i, j + 1)];
                    const double gs = sum / diag;
                    const double old = sol[idx(i, j)];
                    const double next = old + omega * (gs - old);
                    sol[idx(i, j)] = next;
                    maxChange = std::max(maxChange, std::fabs(next - old));
                }
            }
            if (maxChange < tol) break;
        }
        if (iterations > 20000) {
            out.errorCode = "max_iterations";
            return out;
        }
    } else {
        // Matrix-free conjugate gradients on the symmetric positive definite
        // five-point operator.
        std::vector<double> r = rhs;  // x0 = 0
        std::vector<double> p = r;
        std::vector<double> Ap;
        double rsOld = 0.0;
        for (double v : r) rsOld += v * v;
        const double tol2 = 1e-20 * std::max(1.0, rsOld);
        const double scale = 1.0 + std::sqrt(rsOld);
        for (iterations = 1; iterations <= 20000; ++iterations) {
            if (rsOld <= tol2) { --iterations; break; }
            applyA(p, Ap);
            double pAp = 0.0;
            for (int k = 0; k < n; ++k) pAp += p[k] * Ap[k];
            if (pAp <= 0.0 || !std::isfinite(pAp)) {
                out.errorCode = "singular_matrix";
                return out;
            }
            const double alphaStep = rsOld / pAp;
            for (int k = 0; k < n; ++k) {
                sol[k] += alphaStep * p[k];
                r[k] -= alphaStep * Ap[k];
            }
            double rsNew = 0.0;
            for (double v : r) rsNew += v * v;
            if (std::sqrt(rsNew) <= 1e-12 * scale) {
                rsOld = rsNew;
                break;
            }
            const double beta = rsNew / rsOld;
            for (int k = 0; k < n; ++k) p[k] = r[k] + beta * p[k];
            rsOld = rsNew;
        }
        if (iterations > 20000) {
            out.errorCode = "max_iterations";
            return out;
        }
    }
    out.iterations = iterations;
    out.u.assign(static_cast<std::size_t>(nx + 1) *
                      static_cast<std::size_t>(ny + 1),
                  0.0);
    auto at = [&](int i, int j) -> double& { return out.u[i * (ny + 1) + j]; };
    for (int i = 1; i < nx; ++i)
        for (int j = 1; j < ny; ++j) at(i, j) = sol[idx(i, j)];
    // Discrete residual of -Delta_h u - f.
    double worst = 0.0;
    for (int i = 1; i < nx; ++i) {
        for (int j = 1; j < ny; ++j) {
            const double lap = (at(i + 1, j) - 2.0 * at(i, j) + at(i - 1, j)) / hx2 +
                               (at(i, j + 1) - 2.0 * at(i, j) + at(i, j - 1)) / hy2;
            worst = std::max(worst, std::fabs(-lap - rhs[idx(i, j)]));
        }
    }
    out.residual = worst;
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

Wave2DGridSolution leapfrogWave2D(const std::function<double(double, double)>& f,
                                  const std::function<double(double, double)>& g,
                                  double c, double Lx, double Ly, double T,
                                  int nx, int ny, int nt) {
    Wave2DGridSolution out;
    if (!(Lx > 0.0) || !(Ly > 0.0) || !(T >= 0.0) || nx < 2 || ny < 2 ||
        nt < 1 || !(c > 0.0) || !std::isfinite(c) ||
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
    out.cfl = c * out.dt * std::sqrt(1.0 / (out.dx * out.dx) +
                                     1.0 / (out.dy * out.dy));
    if (out.cfl > 1.0 + 1e-12 || !std::isfinite(out.cfl)) {
        out.errorCode = "cfl_violation";
        return out;
    }
    out.x.resize(nx + 1);
    out.y.resize(ny + 1);
    for (int i = 0; i <= nx; ++i) out.x[i] = i * out.dx;
    for (int j = 0; j <= ny; ++j) out.y[j] = j * out.dy;
    const int stride = ny + 1;
    auto cat = [&](const std::vector<double>& u, int i, int j) -> double {
        if (i < 0 || i > nx || j < 0 || j > ny) return 0.0;
        return u[i * stride + j];
    };
    const std::size_t gridSize =
        static_cast<std::size_t>(nx + 1) * static_cast<std::size_t>(stride);
    std::vector<double> uOld(gridSize, 0.0);
    std::vector<double> uMid(gridSize, 0.0);
    std::vector<double> uNew(gridSize, 0.0);
    for (int i = 1; i < nx; ++i) {
        for (int j = 1; j < ny; ++j) {
            const double fv = f(out.x[i], out.y[j]);
            const double gv = g ? g(out.x[i], out.y[j]) : 0.0;
            if (!std::isfinite(fv) || !std::isfinite(gv)) {
                out.errorCode = "evaluation_failed";
                return out;
            }
            uOld[i * stride + j] = fv;
        }
    }
    const double rx = (c * out.dt / out.dx) * (c * out.dt / out.dx);
    const double ry = (c * out.dt / out.dy) * (c * out.dt / out.dy);
    // Second-order Taylor start for the first time level.
    for (int i = 1; i < nx; ++i) {
        for (int j = 1; j < ny; ++j) {
            const double gv = g ? g(out.x[i], out.y[j]) : 0.0;
            const double u0 = uOld[i * stride + j];
            const double xlap = cat(uOld, i - 1, j) - 2.0 * u0 +
                                cat(uOld, i + 1, j);
            const double ylap = cat(uOld, i, j - 1) - 2.0 * u0 +
                                cat(uOld, i, j + 1);
            uMid[i * stride + j] =
                u0 + out.dt * gv + 0.5 * (rx * xlap + ry * ylap);
        }
    }
    if (nt > 1) {
        for (int step = 1; step < nt; ++step) {
            for (int i = 1; i < nx; ++i) {
                for (int j = 1; j < ny; ++j) {
                    const double um = uMid[i * stride + j];
                    const double xlap = cat(uMid, i - 1, j) - 2.0 * um +
                                        cat(uMid, i + 1, j);
                    const double ylap = cat(uMid, i, j - 1) - 2.0 * um +
                                        cat(uMid, i, j + 1);
                    uNew[i * stride + j] =
                        2.0 * um - uOld[i * stride + j] + rx * xlap + ry * ylap;
                }
            }
            uOld.swap(uMid);
            uMid.swap(uNew);
        }
    }
    out.u = std::move(uMid);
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
