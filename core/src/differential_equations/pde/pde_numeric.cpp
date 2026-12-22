// infinit — numerical PDE solvers: Crank–Nicolson heat, leapfrog wave,
// method of lines and the 2D five-point Poisson solver.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/pde/pde_numeric.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"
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

double evalF2(const Ex& f, double x, double y = 0.0) {
    bool ok = false;
    const double v = evalReal(f, {{"x", x}, {"y", y}, {"r", x}, {"theta", y}}, &ok);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

double simpsonFn(const std::function<double(double)>& g, double a, double b,
                 int intervals = 400) {
    if (intervals % 2) ++intervals;
    if (!(b > a)) return 0.0;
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

// Sine-series reference solver for the heat equation (no source).
struct SeriesRef {
    bool ok = false;
    double L = 1.0, alpha = 1.0, c = 1.0;
    std::vector<double> mu, A, B;
};

SeriesRef buildSeriesRef(const Ex& f, const Ex& g, double L, double speed, int N,
                         bool wave) {
    SeriesRef s;
    s.L = L;
    s.c = speed;
    s.ok = true;
    s.mu.assign(N, 0.0);
    s.A.assign(N, 0.0);
    s.B.assign(N, 0.0);
    for (int n = 1; n <= N; ++n) {
        const double mu = n * kPi / L;
        s.mu[n - 1] = mu;
        const double an = 2.0 / L *
                          simpsonFn([&](double x) {
                              return evalF2(f, x) * std::sin(mu * x);
                          }, 0.0, L, 600);
        double bn = 0.0;
        if (wave) {
            bn = 2.0 / (speed * mu * L) *
                 simpsonFn([&](double x) {
                     return evalF2(g, x) * std::sin(mu * x);
                 }, 0.0, L, 600);
        }
        if (!std::isfinite(an) || !std::isfinite(bn)) {
            s.ok = false;
            return s;
        }
        s.A[n - 1] = an;
        s.B[n - 1] = bn;
    }
    return s;
}

double seriesHeat(const SeriesRef& s, double alpha, double x, double t, int N) {
    double sum = 0.0;
    for (int n = 1; n <= N && n <= (int)s.A.size(); ++n) {
        const double mu = s.mu[n - 1];
        sum += s.A[n - 1] * std::sin(mu * x) * std::exp(-alpha * alpha * mu * mu * t);
    }
    return sum;
}

double seriesWave(const SeriesRef& s, double x, double t, int N) {
    double sum = 0.0;
    for (int n = 1; n <= N && n <= (int)s.A.size(); ++n) {
        const double w = s.c * s.mu[n - 1];
        sum += (s.A[n - 1] * std::cos(w * t) + s.B[n - 1] * std::sin(w * t)) *
               std::sin(s.mu[n - 1] * x);
    }
    return sum;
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
    out.u.assign((nx + 1) * (ny + 1), 0.0);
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
    std::vector<double> u((nx + 1) * stride, 0.0);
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
    std::vector<double> mid((nx + 1) * stride, 0.0);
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
    std::vector<double> uOld((nx + 1) * stride, 0.0);
    std::vector<double> uMid((nx + 1) * stride, 0.0);
    std::vector<double> uNew((nx + 1) * stride, 0.0);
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

namespace {

double doubleSineCoeff(const Ex& f, int m, int n, double Lx, double Ly,
                       int intervals = 36) {
    const double mu = m * kPi / Lx;
    const double nu = n * kPi / Ly;
    const int qx = intervals, qy = intervals;
    const double hx = Lx / qx, hy = Ly / qy;
    double sum = 0.0;
    for (int ix = 0; ix <= qx; ++ix) {
        const double x = Lx * ix / qx;
        const double wx = (ix == 0 || ix == qx) ? 1.0 : (ix % 2 ? 4.0 : 2.0);
        for (int iy = 0; iy <= qy; ++iy) {
            const double y = Ly * iy / qy;
            const double wy = (iy == 0 || iy == qy) ? 1.0 : (iy % 2 ? 4.0 : 2.0);
            const double fv = evalF2(f, x, y);
            if (!std::isfinite(fv)) return std::numeric_limits<double>::quiet_NaN();
            sum += wx * wy * fv * std::sin(mu * x) * std::sin(nu * y);
        }
    }
    return sum * (hx * hy / 9.0) * 4.0 / (Lx * Ly);
}

struct SeriesRef2D {
    bool ok = false;
    double Lx = 1.0, Ly = 1.0;
    int N = 0;
    std::vector<double> mu, nu;
    std::vector<double> A, B;  // index (m-1)*N + (n-1)
    double evaluate(bool wave, double speed, double alpha, double x, double y,
                    double t) const {
        double sum = 0.0;
        for (int m = 1; m <= N; ++m) {
            for (int n = 1; n <= N; ++n) {
                const int idx = (m - 1) * N + (n - 1);
                const double lambda = mu[idx] * mu[idx] + nu[idx] * nu[idx];
                const double sx = std::sin(mu[idx] * x);
                const double sy = std::sin(nu[idx] * y);
                if (wave) {
                    const double w = speed * std::sqrt(lambda);
                    sum += (A[idx] * std::cos(w * t) +
                            B[idx] / w * std::sin(w * t)) * sx * sy;
                } else {
                    sum += A[idx] * std::exp(-alpha * alpha * lambda * t) * sx * sy;
                }
            }
        }
        return sum;
    }
};

SeriesRef2D buildSeriesRef2D(const Ex& f, const Ex& g, double Lx, double Ly,
                             int N, bool wave) {
    SeriesRef2D s;
    s.Lx = Lx;
    s.Ly = Ly;
    s.N = N;
    s.mu.assign(N * N, 0.0);
    s.nu.assign(N * N, 0.0);
    s.A.assign(N * N, 0.0);
    s.B.assign(N * N, 0.0);
    s.ok = true;
    for (int m = 1; m <= N; ++m) {
        for (int n = 1; n <= N; ++n) {
            const int idx = (m - 1) * N + (n - 1);
            s.mu[idx] = m * kPi / Lx;
            s.nu[idx] = n * kPi / Ly;
            const double an = doubleSineCoeff(f, m, n, Lx, Ly);
            double bn = 0.0;
            if (wave) bn = doubleSineCoeff(g, m, n, Lx, Ly);
            if (!std::isfinite(an) || !std::isfinite(bn)) {
                s.ok = false;
                return s;
            }
            s.A[idx] = an;
            s.B[idx] = bn;
        }
    }
    return s;
}

} // namespace

Result pdeHeatNumericTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_heat_numeric", "x");
    const double alpha = req.number("alpha", 1.0);
    const double L = req.number("L", kPi);
    const double T = req.number("T", 0.1);
    const int nx = clampedInt(req.number("nx", 40.0), 4, 400);
    int nt = (int)std::llround(req.number("nt", 0.0));
    if (!(alpha > 0.0) || !(L > 0.0) || !(T >= 0.0) || !std::isfinite(alpha) ||
        !std::isfinite(L) || !std::isfinite(T)) {
        failCode(r, "bad_arguments");
        return r;
    }
    if (nt <= 0) {
        const double want = alpha * alpha * T * nx * nx / (L * L);
        nt = std::max(10, std::min(4000, (int)std::ceil(want)));
        if (nt < 1) nt = 1;
    }
    Ex f;
    try {
        f = parseExpr(req.text("f", "sin(pi*x/L)"));
    } catch (const std::exception& e) {
        failFrom(r, e, "heat numerical");
        return r;
    }
    f = substitute(f, "L", numEx(L));
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false; r.verified = false; r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    Ex Q;
    bool hasSource = false;
    const std::string qText = req.text("Q", "0");
    if (!qText.empty() && qText != "0") {
        try { Q = parseExpr(qText); } catch (const std::exception& e) {
            failFrom(r, e, "heat numerical source");
            return r;
        }
        Q = substitute(Q, "L", numEx(L));
        if (unknownFunction(Q).empty()) hasSource = true;
    }
    const double gL = req.number("gL", 0.0);
    const double gR = req.number("gR", 0.0);
    auto initial = [&](double x) { return evalF2(f, x); };
    std::function<double(double, double)> source;
    if (hasSource) {
        source = [&](double x, double t) {
            bool ok = false;
            const double v = evalReal(Q, {{"x", x}, {"t", t}, {"y", t}}, &ok);
            return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
        };
    }
    HeatGridSolution sol = crankNicolsonHeat(initial, source, alpha, L, T, nx, nt, gL, gR);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        return r;
    }
    // Refined grid for an independent convergence check.
    HeatGridSolution fine = crankNicolsonHeat(initial, source, alpha, L, T, 2 * nx, 2 * nt,
                                              gL, gR);
    double coarseDiff = 0.0;
    if (fine.ok) {
        for (int j = 0; j <= nx; ++j)
            coarseDiff = std::max(coarseDiff, std::fabs(sol.u[j] - fine.u[2 * j]));
    }
    // Reference eigenfunction expansion when the boundary data are zero and
    // there is no source; this is a separate method from Crank–Nicolson.
    double refError = std::numeric_limits<double>::quiet_NaN();
    if (!hasSource && std::fabs(gL) < 1e-15 && std::fabs(gR) < 1e-15) {
        SeriesRef ref = buildSeriesRef(f, Num(0), L, 1.0, 60, false);
        if (ref.ok) {
            refError = 0.0;
            for (int j = 0; j <= nx; ++j) {
                const double exact = seriesHeat(ref, alpha, sol.x[j], T, 60);
                refError = std::max(refError, std::fabs(sol.u[j] - exact));
            }
        }
    }
    // Discrete transient residual at an interior point (second-order finite
    // differences in x and a one-sided time difference using a tiny re-solve).
    double residual = 0.0;
    {
        const double dtWindow = std::min(1e-3, 0.1 * T + 1e-6);
        HeatGridSolution near = crankNicolsonHeat(initial, source, alpha, L,
                                                   std::max(0.0, T - dtWindow), nx, nt,
                                                   gL, gR);
        if (near.ok && T > 0.0) {
            const double dx = sol.dx;
            const int j = nx / 2;
            const double ut = (sol.u[j] - near.u[j]) / dtWindow;
            const double uxx = (sol.u[j + 1] - 2.0 * sol.u[j] + sol.u[j - 1]) / (dx * dx);
            double qT = 0.0;
            if (hasSource) qT = source(sol.x[j], T);
            residual = std::fabs(ut - alpha * alpha * uxx - qT);
        }
    }
    std::ostringstream table;
    table << "x\tu(x,0)\tu(x,T)\n";
    for (int j = 0; j <= nx; j += std::max(1, nx / 8)) {
        const double u0 = j == 0 ? gL : (j == nx ? gR : evalF2(f, sol.x[j]));
        table << numStr(sol.x[j], 6) << "\t" << numStr(u0, 8) << "\t"
              << numStr(sol.u[j], 8) << "\n";
    }
    const int mid = nx / 2;
    r.normalized = Sym("u_t = alpha^2 u_xx + Q(x,t)  (Crank-Nicolson, numerical)");
    r.solution = Sym("u(x,t) on the finite-difference grid (numerical)");
    r.functions.push_back("grid: nx = " + std::to_string(nx) + ", nt = " +
                          std::to_string(nt) + ", dx = " + numStr(sol.dx, 5) +
                          ", dt = " + numStr(sol.dt, 5));
    r.functions.push_back("Crank-Nicolson is unconditionally stable and second order "
                          "in space and time.");
    r.functions.push_back(table.str());
    if (std::isfinite(refError))
        r.functions.push_back("max error against the sine-series reference = " +
                              numStr(refError, 3));
    r.functions.push_back("coarse/refined grid difference = " +
                          numStr(coarseDiff, 3));
    r.functions.push_back("sampled PDE residual = " + numStr(residual, 3));
    r.value = numEx(sol.u[mid]);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Crank-Nicolson finite differences with a Thomas tridiagonal solve.";

    addStep(r, "step.title.write_the_model",
            Sym("u_t = alpha^2 u_xx,  0 < x < L,  u(0,t)=gL,  u(L,t)=gR"));
    addStep(r, "step.title.discretize_with_finite_differences",
            Sym("(u_j^{n+1}-u_j^n)/dt = alpha^2 (delta_x^2 u_j^{n+1} + delta_x^2 u_j^n)/2"));
    addStep(r, "step.title.solve_the_tridiagonal_system",
            Sym("Thomas algorithm for the implicit Crank-Nicolson step"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());

    addCheck(r, "check.boundary_conditions",
             std::fabs(sol.u.front() - gL) < 1e-12 &&
             std::fabs(sol.u.back() - gR) < 1e-12, "", "",
             "u(0,T) = " + numStr(sol.u.front()) + ", u(L,T) = " + numStr(sol.u.back()));
    const bool refOk = !std::isfinite(refError) ||
                       refError < 2e-2 * (1.0 + sol.maxAbs);
    const bool residualOk =
        std::isfinite(residual) && residual < 5e-2 * (1.0 + sol.maxAbs);
    addCheck(r, "check.pde_residual", refOk && residualOk, "", "",
             std::isfinite(refError)
                 ? "max series error = " + numStr(refError, 3) +
                       ", sampled residual = " + numStr(residual, 3)
                 : "sampled residual = " + numStr(residual, 3));
    addCheck(r, "check.convergence_order", coarseDiff < 2e-2 * (1.0 + sol.maxAbs), "", "",
             "|u_N - u_2N| = " + numStr(coarseDiff, 3));
    return r;
}

Result pdeWaveNumericTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_wave_numeric", "x");
    const double c = req.number("c", 1.0);
    const double L = req.number("L", kPi);
    const double T = req.number("T", 1.0);
    const int nx = clampedInt(req.number("nx", 60.0), 4, 400);
    double ntInput = req.number("nt", 0.0);
    const double cflTarget = req.number("cfl", 0.5);
    if (!(c > 0.0) || !(L > 0.0) || !(T > 0.0) || !std::isfinite(c) ||
        !std::isfinite(L) || !std::isfinite(T)) {
        failCode(r, "bad_arguments");
        return r;
    }
    int nt = 0;
    double dx = L / nx;
    if (ntInput > 0.0) {
        nt = (int)std::llround(ntInput);
    } else {
        if (!(cflTarget > 0.0) || cflTarget > 1.0) {
            failCode(r, "cfl_violation");
            return r;
        }
        nt = std::max(1, (int)std::ceil(c * T / (cflTarget * dx)));
    }
    if (nt < 1) nt = 1;
    Ex f, g;
    try {
        f = parseExpr(req.text("f", "sin(pi*x/L)"));
        g = parseExpr(req.text("g", "0"));
    } catch (const std::exception& e) {
        failFrom(r, e, "wave numerical");
        return r;
    }
    f = substitute(f, "L", numEx(L));
    g = substitute(g, "L", numEx(L));
    for (const Ex* e : {&f, &g}) {
        const std::string unknown = unknownFunction(*e);
        if (!unknown.empty()) {
            r.ok = false; r.verified = false; r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
    }
    auto fFn = [&](double x) { return evalF2(f, x); };
    auto gFn = [&](double x) { return evalF2(g, x); };
    WaveGridSolution sol = leapfrogWave(fFn, gFn, c, L, T, nx, nt);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        return r;
    }
    SeriesRef ref = buildSeriesRef(f, g, L, c, 60, true);
    double refError = std::numeric_limits<double>::quiet_NaN();
    if (ref.ok) {
        refError = 0.0;
        for (int j = 0; j <= nx; ++j) {
            const double exact = seriesWave(ref, sol.x[j], T, 60);
            refError = std::max(refError, std::fabs(sol.u[j] - exact));
        }
    }
    // Refined grid error (same CFL) for a convergence check.
    WaveGridSolution fine = leapfrogWave(fFn, gFn, c, L, T, 2 * nx, 2 * nt);
    double coarseDiff = 0.0;
    if (fine.ok) {
        for (int j = 0; j <= nx; ++j)
            coarseDiff = std::max(coarseDiff, std::fabs(sol.u[j] - fine.u[2 * j]));
    }
    std::ostringstream table;
    table << "x\tu(x,T)\n";
    for (int j = 0; j <= nx; j += std::max(1, nx / 8))
        table << numStr(sol.x[j], 6) << "\t" << numStr(sol.u[j], 8) << "\n";
    const int mid = nx / 2;
    r.normalized = Sym("u_tt = c^2 u_xx  (leapfrog, numerical)");
    r.solution = Sym("u(x,t) on the finite-difference grid (numerical)");
    r.functions.push_back("grid: nx = " + std::to_string(nx) + ", nt = " +
                          std::to_string(nt) + ", dx = " + numStr(sol.dx, 5) +
                          ", dt = " + numStr(sol.dt, 5));
    r.functions.push_back("CFL number r = c dt/dx = " + numStr(sol.cfl, 5) +
                          " (must satisfy r <= 1)");
    r.functions.push_back("first step uses the second-order Taylor start.");
    r.functions.push_back(table.str());
    if (std::isfinite(refError))
        r.functions.push_back("max error against the sine-series reference = " +
                              numStr(refError, 3));
    r.functions.push_back("coarse/refined grid difference = " +
                          numStr(coarseDiff, 3));
    r.value = numEx(sol.u[mid]);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Leapfrog finite differences with a second-order first time step.";

    addStep(r, "step.title.write_the_model", Sym("u_tt = c^2 u_xx,  0 < x < L"));
    addStep(r, "step.title.discretize_with_finite_differences",
            Sym("u_j^{n+1} = 2u_j^n - u_j^{n-1} + r^2 (u_{j+1}^n - 2u_j^n + u_{j-1}^n)"));
    addStep(r, "step.title.apply_the_initial_conditions",
            Sym("u_j^1 = u_j^0 + dt g(x_j) + (r^2/2)(u_{j+1}^0 - 2u_j^0 + u_{j-1}^0)"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());

    addCheck(r, "check.boundary_conditions",
             std::fabs(sol.u.front()) < 1e-12 && std::fabs(sol.u.back()) < 1e-12, "", "",
             "u(0,T) = " + numStr(sol.u.front()) + ", u(L,T) = " + numStr(sol.u.back()));
    const bool refOk = !std::isfinite(refError) ||
                       refError < 5e-2 * (1.0 + sol.maxAbs + 1e-9);
    addCheck(r, "check.initial_condition", refOk, "", "",
             std::isfinite(refError)
                 ? "max error against the series = " + numStr(refError, 3)
                 : "series reference unavailable");
    addCheck(r, "check.convergence_order", coarseDiff < 0.25 * (1.0 + sol.maxAbs), "", "",
             "CFL = " + numStr(sol.cfl, 4) + ", |u_N - u_2N| = " +
                 numStr(coarseDiff, 3));
    return r;
}

Result pdeHeat2DNumericTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_heat_2d", "x");
    const double alpha = req.number("alpha", 1.0);
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const double T = req.number("T", 0.1);
    const int nx = clampedInt(req.number("nx", 20.0), 4, 120);
    const int ny = clampedInt(req.number("ny", 20.0), 4, 120);
    int nt = (int)std::llround(req.number("nt", 0.0));
    if (!(alpha > 0.0) || !(a > 0.0) || !(b > 0.0) || !(T >= 0.0) ||
        !std::isfinite(alpha) || !std::isfinite(a) || !std::isfinite(b) ||
        !std::isfinite(T)) {
        failCode(r, "bad_arguments");
        return r;
    }
    if (nt <= 0) {
        const double want = alpha * alpha * T *
                            (double(nx) * nx / (a * a) +
                             double(ny) * ny / (b * b));
        nt = std::max(10, std::min(4000, (int)std::ceil(want)));
    }
    if (nt < 1) nt = 1;
    Ex f;
    try {
        f = parseExpr(req.text("f", "sin(pi*x/a)*sin(pi*y/b)"));
    } catch (const std::exception& e) {
        failFrom(r, e, "2D heat numerical");
        return r;
    }
    f = substitute(f, "a", numEx(a));
    f = substitute(f, "b", numEx(b));
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false; r.verified = false; r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    auto initial = [&](double x, double y) { return evalF2(f, x, y); };
    Heat2DGridSolution sol = adiHeat2D(initial, alpha, a, b, T, nx, ny, nt);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        return r;
    }
    Heat2DGridSolution fine = adiHeat2D(initial, alpha, a, b, T, 2 * nx, 2 * ny,
                                        2 * nt);
    double coarseDiff = 0.0;
    if (fine.ok) {
        const int fstride = 2 * ny + 1;
        const int stride = ny + 1;
        for (int i = 0; i <= nx; ++i) {
            for (int j = 0; j <= ny; ++j) {
                const double fv = fine.u[(2 * i) * fstride + 2 * j];
                coarseDiff = std::max(coarseDiff,
                                      std::fabs(sol.u[i * stride + j] - fv));
            }
        }
    }
    double refError = std::numeric_limits<double>::quiet_NaN();
    SeriesRef2D ref = buildSeriesRef2D(f, Num(0), a, b, 12, false);
    if (ref.ok) {
        refError = 0.0;
        const int stride = ny + 1;
        for (int i = 0; i <= nx; ++i) {
            for (int j = 0; j <= ny; ++j) {
                const double exact = ref.evaluate(false, 1.0, alpha,
                                                  sol.x[i], sol.y[j], T);
                refError = std::max(refError,
                                    std::fabs(sol.u[i * stride + j] - exact));
            }
        }
    }
    std::ostringstream table;
    table << "i\tj\tx\ty\tu(x,y,T)\n";
    const int stride = ny + 1;
    for (int i = 0; i <= nx; i += std::max(1, nx / 6)) {
        for (int j = 0; j <= ny; j += std::max(1, ny / 6)) {
            table << i << "\t" << j << "\t" << numStr(sol.x[i], 5) << "\t"
                  << numStr(sol.y[j], 5) << "\t"
                  << numStr(sol.u[i * stride + j], 7) << "\n";
        }
    }
    r.normalized = Sym("u_t = alpha^2 (u_xx + u_yy)  (Peaceman-Rachford ADI, numerical)");
    r.solution = Sym("u(x,y,t) on the two-dimensional finite-difference grid (numerical)");
    r.functions.push_back("grid: nx = " + std::to_string(nx) + ", ny = " +
                          std::to_string(ny) + ", nt = " + std::to_string(nt) +
                          ", dx = " + numStr(sol.dx, 5) + ", dy = " +
                          numStr(sol.dy, 5) + ", dt = " + numStr(sol.dt, 5));
    r.functions.push_back("Peaceman-Rachford ADI alternates x-implicit and "
                          "y-implicit tridiagonal solves; unconditionally stable.");
    r.functions.push_back(table.str());
    if (std::isfinite(refError))
        r.functions.push_back("max error against the double sine-series reference = " +
                              numStr(refError, 3));
    r.functions.push_back("coarse/refined grid difference = " +
                          numStr(coarseDiff, 3));
    r.value = numEx(sol.u[(nx / 2) * stride + (ny / 2)]);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Peaceman-Rachford ADI finite differences with Thomas solves.";

    addStep(r, "step.title.write_the_model",
            Sym("u_t = alpha^2 (u_xx + u_yy),  0 < x < a,  0 < y < b,  u = 0 on the boundary"));
    addStep(r, "step.title.discretize_with_finite_differences",
            Sym("(I - (dt/2) alpha^2 delta_x^2)(I - (dt/2) alpha^2 delta_y^2) u^{n+1} = (I + (dt/2) alpha^2 delta_x^2)(I + (dt/2) alpha^2 delta_y^2) u^n"));
    addStep(r, "step.title.solve_the_tridiagonal_system",
            Sym("Thomas algorithm for each x-line and each y-line"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());

    bool boundaryZero = true;
    for (int i = 0; i <= nx; ++i) {
        if (std::fabs(sol.u[i * stride]) > 1e-12 ||
            std::fabs(sol.u[i * stride + ny]) > 1e-12)
            boundaryZero = false;
    }
    for (int j = 0; j <= ny; ++j) {
        if (std::fabs(sol.u[j]) > 1e-12 ||
            std::fabs(sol.u[nx * stride + j]) > 1e-12)
            boundaryZero = false;
    }
    addCheck(r, "check.boundary_conditions", boundaryZero, "", "",
             "all boundary grid values vanish");
    const bool refOk = !std::isfinite(refError) ||
                       refError < 5e-2 * (1.0 + sol.maxAbs);
    addCheck(r, "check.solution_satisfies_the_equation", refOk, "", "",
             std::isfinite(refError)
                 ? "max series error = " + numStr(refError, 3)
                 : "series reference unavailable");
    addCheck(r, "check.convergence_order",
             coarseDiff < 5e-2 * (1.0 + sol.maxAbs), "", "",
             "|u_N - u_2N| = " + numStr(coarseDiff, 3));
    return r;
}

Result pdeWave2DNumericTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_wave_2d", "x");
    const double c = req.number("c", 1.0);
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const double T = req.number("T", 1.0);
    const int nx = clampedInt(req.number("nx", 20.0), 4, 120);
    const int ny = clampedInt(req.number("ny", 20.0), 4, 120);
    const double ntInput = req.number("nt", 0.0);
    const double cflTarget = req.number("cfl", 0.5);
    if (!(c > 0.0) || !(a > 0.0) || !(b > 0.0) || !(T > 0.0) ||
        !std::isfinite(c) || !std::isfinite(a) || !std::isfinite(b) ||
        !std::isfinite(T)) {
        failCode(r, "bad_arguments");
        return r;
    }
    const double dx = a / nx;
    const double dy = b / ny;
    int nt = 0;
    if (ntInput > 0.0) {
        nt = (int)std::llround(ntInput);
    } else {
        if (!(cflTarget > 0.0) || cflTarget > 1.0) {
            failCode(r, "cfl_violation");
            return r;
        }
        const double rate = c * std::sqrt(1.0 / (dx * dx) + 1.0 / (dy * dy));
        nt = std::max(1, (int)std::ceil(T * rate / cflTarget));
    }
    if (nt < 1) nt = 1;
    Ex f, g;
    try {
        f = parseExpr(req.text("f", "sin(pi*x/a)*sin(pi*y/b)"));
        g = parseExpr(req.text("g", "0"));
    } catch (const std::exception& e) {
        failFrom(r, e, "2D wave numerical");
        return r;
    }
    f = substitute(f, "a", numEx(a));
    f = substitute(f, "b", numEx(b));
    g = substitute(g, "a", numEx(a));
    g = substitute(g, "b", numEx(b));
    for (const Ex* e : {&f, &g}) {
        const std::string unknown = unknownFunction(*e);
        if (!unknown.empty()) {
            r.ok = false; r.verified = false; r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
    }
    auto fFn = [&](double x, double y) { return evalF2(f, x, y); };
    auto gFn = [&](double x, double y) { return evalF2(g, x, y); };
    Wave2DGridSolution sol = leapfrogWave2D(fFn, gFn, c, a, b, T, nx, ny, nt);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        return r;
    }
    Wave2DGridSolution fine = leapfrogWave2D(fFn, gFn, c, a, b, T, 2 * nx, 2 * ny,
                                             2 * nt);
    double coarseDiff = 0.0;
    if (fine.ok) {
        const int fstride = 2 * ny + 1;
        const int stride = ny + 1;
        for (int i = 0; i <= nx; ++i) {
            for (int j = 0; j <= ny; ++j) {
                const double fv = fine.u[(2 * i) * fstride + 2 * j];
                coarseDiff = std::max(coarseDiff,
                                      std::fabs(sol.u[i * stride + j] - fv));
            }
        }
    }
    double refError = std::numeric_limits<double>::quiet_NaN();
    SeriesRef2D ref = buildSeriesRef2D(f, g, a, b, 12, true);
    if (ref.ok) {
        refError = 0.0;
        const int stride = ny + 1;
        for (int i = 0; i <= nx; ++i) {
            for (int j = 0; j <= ny; ++j) {
                const double exact = ref.evaluate(true, c, 1.0,
                                                  sol.x[i], sol.y[j], T);
                refError = std::max(refError,
                                    std::fabs(sol.u[i * stride + j] - exact));
            }
        }
    }
    std::ostringstream table;
    table << "i\tj\tx\ty\tu(x,y,T)\n";
    const int stride = ny + 1;
    for (int i = 0; i <= nx; i += std::max(1, nx / 6)) {
        for (int j = 0; j <= ny; j += std::max(1, ny / 6)) {
            table << i << "\t" << j << "\t" << numStr(sol.x[i], 5) << "\t"
                  << numStr(sol.y[j], 5) << "\t"
                  << numStr(sol.u[i * stride + j], 7) << "\n";
        }
    }
    r.normalized = Sym("u_tt = c^2 (u_xx + u_yy)  (explicit leapfrog, numerical)");
    r.solution = Sym("u(x,y,t) on the two-dimensional finite-difference grid (numerical)");
    r.functions.push_back("grid: nx = " + std::to_string(nx) + ", ny = " +
                          std::to_string(ny) + ", nt = " + std::to_string(nt) +
                          ", dx = " + numStr(sol.dx, 5) + ", dy = " +
                          numStr(sol.dy, 5) + ", dt = " + numStr(sol.dt, 5));
    r.functions.push_back("2D CFL number = c dt sqrt(1/dx^2 + 1/dy^2) = " +
                          numStr(sol.cfl, 5) + " (must satisfy <= 1)");
    r.functions.push_back("first step uses the second-order Taylor start.");
    r.functions.push_back(table.str());
    if (std::isfinite(refError))
        r.functions.push_back("max error against the double sine-series reference = " +
                              numStr(refError, 3));
    r.functions.push_back("coarse/refined grid difference = " +
                          numStr(coarseDiff, 3));
    r.value = numEx(sol.u[(nx / 2) * stride + (ny / 2)]);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Explicit 2D leapfrog finite differences with a CFL check.";

    addStep(r, "step.title.write_the_model",
            Sym("u_tt = c^2 (u_xx + u_yy),  0 < x < a,  0 < y < b,  u = 0 on the boundary"));
    addStep(r, "step.title.discretize_with_finite_differences",
            Sym("u_{i,j}^{n+1} = 2u_{i,j}^n - u_{i,j}^{n-1} + rx^2 delta_x^2 u_{i,j}^n + ry^2 delta_y^2 u_{i,j}^n"));
    addStep(r, "step.title.apply_the_initial_conditions",
            Sym("u_{i,j}^1 = u_{i,j}^0 + dt g(x_i,y_j) + (1/2)(rx^2 delta_x^2 + ry^2 delta_y^2) u_{i,j}^0"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());

    bool boundaryZero = true;
    for (int i = 0; i <= nx; ++i) {
        if (std::fabs(sol.u[i * stride]) > 1e-12 ||
            std::fabs(sol.u[i * stride + ny]) > 1e-12)
            boundaryZero = false;
    }
    for (int j = 0; j <= ny; ++j) {
        if (std::fabs(sol.u[j]) > 1e-12 ||
            std::fabs(sol.u[nx * stride + j]) > 1e-12)
            boundaryZero = false;
    }
    addCheck(r, "check.boundary_conditions", boundaryZero, "", "",
             "all boundary grid values vanish");
    const bool refOk = !std::isfinite(refError) ||
                       refError < 5e-2 * (1.0 + sol.maxAbs + 1e-9);
    addCheck(r, "check.initial_condition", refOk, "", "",
             std::isfinite(refError)
                 ? "max series error = " + numStr(refError, 3)
                 : "series reference unavailable");
    addCheck(r, "check.convergence_order",
             coarseDiff < 0.25 * (1.0 + sol.maxAbs), "", "",
             "CFL = " + numStr(sol.cfl, 4) + ", |u_N - u_2N| = " +
                 numStr(coarseDiff, 3));
    return r;
}

Result pdeMolTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_mol", "x");
    const std::string kind = req.text("pde", "heat");
    const double L = req.number("L", kPi);
    const double T = req.number("T", 0.5);
    const double alpha = req.number("alpha", 1.0);
    const double c = req.number("c", 1.0);
    const int nx = clampedInt(req.number("nx", 40.0), 4, 300);
    if (!(L > 0.0) || !(T > 0.0) || !(alpha > 0.0) || !(c > 0.0)) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex f, g;
    try {
        f = parseExpr(req.text("f", "sin(pi*x/L)"));
        g = parseExpr(req.text("g", "0"));
    } catch (const std::exception& e) {
        failFrom(r, e, "method of lines");
        return r;
    }
    f = substitute(f, "L", numEx(L));
    g = substitute(g, "L", numEx(L));
    auto fFn = [&](double x) { return evalF2(f, x); };
    auto gFn = [&](double x) { return evalF2(g, x); };
    MolSolution sol = methodOfLines(kind, fFn, gFn, alpha, c, L, T, nx);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        return r;
    }
    SeriesRef ref;
    double refError = std::numeric_limits<double>::quiet_NaN();
    if (kind == "heat") {
        ref = buildSeriesRef(f, Num(0), L, 1.0, 60, false);
        if (ref.ok) {
            refError = 0.0;
            for (int j = 0; j <= nx; ++j) {
                const double exact = seriesHeat(ref, alpha, sol.x[j], T, 60);
                refError = std::max(refError, std::fabs(sol.u[j] - exact));
            }
        }
    } else {
        ref = buildSeriesRef(f, g, L, c, 60, true);
        if (ref.ok) {
            refError = 0.0;
            for (int j = 0; j <= nx; ++j) {
                const double exact = seriesWave(ref, sol.x[j], T, 60);
                refError = std::max(refError, std::fabs(sol.u[j] - exact));
            }
        }
    }
    std::ostringstream table;
    table << "i\tx\tu\n";
    for (int j = 0; j <= nx; j += std::max(1, nx / 8))
        table << j << "\t" << numStr(sol.x[j], 6) << "\t" << numStr(sol.u[j], 8) << "\n";
    const int mid = nx / 2;
    r.normalized = Sym(kind == "heat" ? "u_t = alpha^2 u_xx  (method of lines)"
                                      : "u_tt = c^2 u_xx  (method of lines)");
    r.solution = Sym("u(x,T) from the spatially discretised ODE system (numerical)");
    r.functions.push_back("spatial grid: nx = " + std::to_string(nx) +
                          ", dx = " + numStr(sol.dx, 5));
    r.functions.push_back("ODE integrator: " + sol.method +
                          (sol.stiff ? " (stiff BDF path)" : " (explicit path)") +
                          ", accepted steps = " + std::to_string(sol.steps));
    r.functions.push_back("BDF1-5 / DOPRI5 adaptive integration is used on the semidiscrete system.");
    r.functions.push_back(table.str());
    if (std::isfinite(refError))
        r.functions.push_back("max error against the sine-series reference = " +
                              numStr(refError, 3));
    r.value = numEx(sol.u[mid]);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Spatial finite differences are integrated as an ODE system by the "
                    "Phase 1 adaptive/stiff integrator.";

    addStep(r, "step.title.discretize_with_finite_differences",
            Sym("U_j' = F(U_{j-1}, U_j, U_{j+1}) on an N-point spatial grid"));
    addStep(r, "step.title.integrate_the_trajectory",
            Sym("adaptive DOPRI5 / BDF1-5 in time"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());

    addCheck(r, "check.boundary_conditions",
             std::fabs(sol.u.front()) < 1e-12 && std::fabs(sol.u.back()) < 1e-12, "", "",
             "u(0,T) = " + numStr(sol.u.front()) + ", u(L,T) = " + numStr(sol.u.back()));
    const bool refOk = !std::isfinite(refError) ||
                       refError < 5e-2 * (1.0 + 1e-9);
    addCheck(r, "check.solution_satisfies_the_equation", refOk, "", "",
             std::isfinite(refError)
                 ? "max error against the series = " + numStr(refError, 3)
                 : "series reference unavailable");
    addCheck(r, "check.solution_vanishes_edges",
             std::fabs(sol.u.front()) < 1e-12 && std::fabs(sol.u.back()) < 1e-12, "", "",
             "endpoint values = " + numStr(sol.u.front()) + ", " + numStr(sol.u.back()));
    return r;
}

Result pdePoissonNumericTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_poisson_numeric", "x");
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const int nx = clampedInt(req.number("nx", 20.0), 4, 120);
    const int ny = clampedInt(req.number("ny", 20.0), 4, 120);
    const std::string method = req.text("solver", "cg");
    Ex f;
    try {
        f = parseExpr(req.text("f", "-2*sin(x)*sin(y)"));
    } catch (const std::exception& e) {
        failFrom(r, e, "Poisson numerical");
        return r;
    }
    f = substitute(f, "a", numEx(a));
    f = substitute(f, "b", numEx(b));
    auto source = [&](double x, double y) { return evalF2(f, x, y); };
    Poisson2DSolution sol = poisson2DFD(source, a, b, nx, ny, method);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        return r;
    }
    // Cross-check with the other iterative algorithm on the same stencil.
    const std::string other = method == "cg" ? "sor" : "cg";
    Poisson2DSolution alt = poisson2DFD(source, a, b, nx, ny, other);
    double consensus = std::numeric_limits<double>::quiet_NaN();
    if (alt.ok) {
        consensus = 0.0;
        for (size_t k = 0; k < sol.u.size(); ++k)
            consensus = std::max(consensus, std::fabs(sol.u[k] - alt.u[k]));
    }
    auto at = [&](int i, int j) { return sol.u[i * (ny + 1) + j]; };
    std::ostringstream table;
    table << "i\tj\tx\ty\tu\n";
    for (int i = 0; i <= nx; i += std::max(1, nx / 6)) {
        for (int j = 0; j <= ny; j += std::max(1, ny / 6)) {
            table << i << "\t" << j << "\t" << numStr(sol.x[i], 5) << "\t"
                  << numStr(sol.y[j], 5) << "\t" << numStr(at(i, j), 7) << "\n";
        }
    }
    const bool knownExact = false;
    (void)knownExact;
    r.normalized = Sym("u_xx + u_yy = f(x,y) on [0,a]x[0,b], u = 0 on the boundary");
    r.solution = Sym("u(x,y) on the two-dimensional finite-difference grid (numerical)");
    r.functions.push_back("grid: " + std::to_string(nx) + " x " + std::to_string(ny) +
                          ", five-point stencil");
    r.functions.push_back("solver: " + method + " (" + std::to_string(sol.iterations) +
                          " iterations)");
    if (std::isfinite(consensus))
        r.functions.push_back("max difference between CG and SOR = " +
                              numStr(consensus, 3));
    r.functions.push_back("discrete residual = " + numStr(sol.residual, 3));
    r.functions.push_back(table.str());
    r.value = numEx(at(nx / 2, ny / 2));
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Five-point finite-difference Poisson solver with sparse CG/SOR iterations.";

    addStep(r, "step.title.write_the_model",
            Sym("u_xx + u_yy = f(x,y),  u = 0 on the rectangle boundary"));
    addStep(r, "step.title.discretize_with_finite_differences",
            Sym("(u_{i+1,j}-2u_{i,j}+u_{i-1,j})/hx^2 + (u_{i,j+1}-2u_{i,j}+u_{i,j-1})/hy^2 = f_{i,j}"));
    addStep(r, "step.title.solve_the_tridiagonal_system",
            Sym(method == "cg" ? "matrix-free conjugate gradients on the SPD system"
                               : "successive over-relaxation on the five-point system"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());

    addCheck(r, "check.boundary_conditions",
             std::fabs(at(0, ny / 2)) < 1e-15 && std::fabs(at(nx, ny / 2)) < 1e-15 &&
             std::fabs(at(nx / 2, 0)) < 1e-15 && std::fabs(at(nx / 2, ny)) < 1e-15,
             "", "", "boundary values are exactly zero");
    addCheck(r, "check.the_discrete_residual_is_small",
             sol.residual < 1e-8 * (1.0 + sol.maxAbs), "", "",
             "max residual = " + numStr(sol.residual, 3));
    addCheck(r, "check.solution_satisfies_the_equation",
             !std::isfinite(consensus) || consensus < 1e-6 * (1.0 + sol.maxAbs), "", "",
             std::isfinite(consensus) ? "CG vs SOR difference = " + numStr(consensus, 3)
                                      : "cross-check unavailable");
    return r;
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
