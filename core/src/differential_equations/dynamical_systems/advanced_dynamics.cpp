// infinit — bifurcation analysis, Hamiltonian/gradient structure and
// Bendixson–Dulac closed-orbit tests (Phase 5).
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/dynamical_systems/dynamical_systems.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {

std::string numStr(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-13);
}

void addRawCheck(Result& r, const std::string& name, bool ok,
                 const std::string& detail) {
    Check c;
    c.name = name;
    c.ok = ok;
    c.detail = detail;
    r.checks.push_back(std::move(c));
    if (!ok) r.verified = false;
}

double evalVars(const Ex& e, const std::map<std::string, double>& vars) {
    bool ok = false;
    const double v = evalReal(e, vars, &ok);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

bool solveLinear(std::vector<std::vector<double>> A, std::vector<double> b,
                 std::vector<double>& x) {
    const int n = (int)A.size();
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        for (int row = col + 1; row < n; ++row)
            if (std::fabs(A[row][col]) > std::fabs(A[pivot][col])) pivot = row;
        if (std::fabs(A[pivot][col]) < 1e-14) return false;
        std::swap(A[pivot], A[col]);
        std::swap(b[pivot], b[col]);
        const double p = A[col][col];
        for (int j = col; j < n; ++j) A[col][j] /= p;
        b[col] /= p;
        for (int row = 0; row < n; ++row) {
            if (row == col || std::fabs(A[row][col]) < 1e-300) continue;
            const double f = A[row][col];
            for (int j = col; j < n; ++j) A[row][j] -= f * A[col][j];
            b[row] -= f * b[col];
        }
    }
    x = std::move(b);
    for (double v : x)
        if (!std::isfinite(v)) return false;
    return true;
}

// Damped Levenberg–Marquardt in m variables.  The critical-point systems of
// transcritical and pitchfork bifurcations are rank-deficient at the solution
// (the Jacobian of (f, f_x) vanishes in the parameter direction), so plain
// Newton stalls before reaching the answer.  LM still decreases |r| to zero
// along the rank-deficient valley.
bool solveLM(const std::function<bool(const std::vector<double>&,
                                      std::vector<double>&)>& residual,
             const std::vector<double>& start, std::vector<double>& out,
             int maxIter = 160, double tol = 1e-11) {
    const int m = (int)start.size();
    if (m == 0) return false;
    std::vector<double> x = start;
    std::vector<double> r;
    if (!residual(x, r) || (int)r.size() != m) return false;
    auto norm2 = [](const std::vector<double>& v) {
        double s = 0.0;
        for (double a : v) s += a * a;
        return s;
    };
    double lambda = 1e-6;
    for (int iter = 0; iter < maxIter; ++iter) {
        if (norm2(r) < tol * tol) {
            out = x;
            return true;
        }
        std::vector<std::vector<double>> J(m, std::vector<double>(m, 0.0));
        bool jacOk = true;
        for (int j = 0; j < m; ++j) {
            const double h = 1e-7 * std::max(1.0, std::fabs(x[j]));
            std::vector<double> xp = x, xm = x;
            xp[j] += h;
            xm[j] -= h;
            std::vector<double> rp, rm;
            if (!residual(xp, rp) || !residual(xm, rm) ||
                (int)rp.size() != m || (int)rm.size() != m) {
                jacOk = false;
                break;
            }
            for (int i = 0; i < m; ++i)
                J[i][j] = (rp[i] - rm[i]) / (2.0 * h);
        }
        if (!jacOk) return false;
        std::vector<std::vector<double>> JtJ(m, std::vector<double>(m, 0.0));
        std::vector<double> g(m, 0.0);
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < m; ++j) {
                double s = 0.0;
                for (int k = 0; k < m; ++k) s += J[k][i] * J[k][j];
                JtJ[i][j] = s;
            }
        for (int i = 0; i < m; ++i)
            for (int k = 0; k < m; ++k) g[i] += J[k][i] * r[k];
        bool improved = false;
        std::vector<double> xNew, rNew;
        for (int attempt = 0; attempt < 18; ++attempt) {
            auto A = JtJ;
            for (int i = 0; i < m; ++i)
                A[i][i] += lambda * (1.0 + JtJ[i][i]);
            std::vector<double> rhs(m);
            for (int i = 0; i < m; ++i) rhs[i] = -g[i];
            std::vector<double> delta;
            if (!solveLinear(A, rhs, delta)) {
                lambda *= 10.0;
                continue;
            }
            xNew = x;
            for (int i = 0; i < m; ++i) xNew[i] += delta[i];
            if (residual(xNew, rNew) && (int)rNew.size() == m &&
                norm2(rNew) < norm2(r)) {
                improved = true;
                break;
            }
            lambda *= 10.0;
        }
        if (!improved) break;
        x = std::move(xNew);
        r = std::move(rNew);
        lambda = std::max(1e-12, lambda * 0.25);
    }
    if (norm2(r) < 1e-9 * 1e-9) {
        out = x;
        return true;
    }
    return false;
}

double reqRange(const TopicRequest& req, const std::string& name,
                const std::string& fallback, double def) {
    if (req.nums.count(name)) return req.number(name, def);
    if (req.nums.count(fallback)) return req.number(fallback, def);
    return def;
}

// ---------------------------------------------------------------- bifurcation
struct Bifurcation {
    std::string kind;
    double x = 0.0, y = 0.0, param = 0.0;
    double omega = 0.0;
    double residual = 0.0;
};

bool solveEquilibrium2(const std::function<bool(const std::vector<double>&,
                                               std::vector<double>&)>& f2,
                       const std::vector<double>& start,
                       std::vector<double>& out) {
    // Plain 2D Newton with LM fallback.
    std::vector<double> x = start;
    for (int it = 0; it < 30; ++it) {
        std::vector<double> r;
        if (!f2(x, r) || r.size() != 2) return false;
        if (std::hypot(r[0], r[1]) < 1e-11) {
            out = x;
            return true;
        }
        double J[2][2];
        for (int j = 0; j < 2; ++j) {
            const double h = 1e-7 * std::max(1.0, std::fabs(x[j]));
            auto xp = x, xm = x;
            xp[j] += h;
            xm[j] -= h;
            std::vector<double> rp, rm;
            if (!f2(xp, rp) || !f2(xm, rm)) return false;
            J[0][j] = (rp[0] - rm[0]) / (2.0 * h);
            J[1][j] = (rp[1] - rm[1]) / (2.0 * h);
        }
        const double det = J[0][0] * J[1][1] - J[0][1] * J[1][0];
        if (std::fabs(det) < 1e-14) break;
        const double dx = (-r[0] * J[1][1] + r[1] * J[0][1]) / det;
        const double dy = (-J[0][0] * r[1] + J[1][0] * r[0]) / det;
        x[0] += dx;
        x[1] += dy;
        if (std::hypot(dx, dy) < 1e-12) break;
    }
    return solveLM(f2, x, out, 80, 1e-11);
}

Result bifurcationAnalysis(const TopicRequest& req) {
    Result r;
    baseId(r, "bifurcation_analysis", "x");
    Ex f, g;
    const std::string fText = req.text("f", "");
    const std::string gText = req.text("g", "");
    const std::string pvar = req.text("param", "mu");
    if (pvar.empty() || !std::isalpha((unsigned char)pvar[0])) {
        failCode(r, "bad_arguments");
        return r;
    }
    try {
        f = parseExpr(fText.empty() ? (gText.empty() ? pvar + " - x^2" : "x") : fText);
        if (!gText.empty()) g = parseExpr(gText);
    } catch (const std::exception& e) {
        r.errorDetail = std::string("bifurcation: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    const bool twoD = (bool)g;
    const double pmin = reqRange(req, pvar + "_min", "pmin",
                                 reqRange(req, "param_min", "", -2.0));
    const double pmax = reqRange(req, pvar + "_max", "pmax",
                                 reqRange(req, "param_max", "", 2.0));
    if (!std::isfinite(pmin) || !std::isfinite(pmax) || pmax <= pmin) {
        failCode(r, "bad_bounds");
        return r;
    }
    const int samples = clampedInt(req.number("samples", 21.0), 2, 400);
    const double xmin = req.number("xmin", -4.0);
    const double xmax = req.number("xmax", 4.0);
    const double ymin = req.number("ymin", -4.0);
    const double ymax = req.number("ymax", 4.0);
    if (!std::isfinite(xmin) || !std::isfinite(xmax) || xmax <= xmin ||
        !std::isfinite(ymin) || !std::isfinite(ymax) || ymax <= ymin) {
        failCode(r, "bad_bounds");
        return r;
    }

    std::vector<Bifurcation> found;
    auto priority = [](const std::string& kind) {
        if (kind.rfind("pitchfork", 0) == 0) return 5;
        if (kind == "Hopf") return 4;
        if (kind == "transcritical") return 3;
        if (kind == "saddle-node") return 2;
        return 1;
    };
    auto addUnique = [&](const Bifurcation& b) {
        for (auto& old : found) {
            // Several normal forms degenerate at one point (a pitchfork has
            // f = f_x = 0 and also looks transcritical to a solver stopped a
            // few ulps away).  Keep the most specific classification.
            if (std::fabs(old.param - b.param) < 1e-3 * (1.0 + std::fabs(b.param)) &&
                std::fabs(old.x - b.x) < 1e-3 * (1.0 + std::fabs(b.x)) &&
                std::fabs(old.y - b.y) < 1e-3 * (1.0 + std::fabs(b.y))) {
                if (priority(b.kind) > priority(old.kind)) old = b;
                return;
            }
        }
        found.push_back(b);
    };

    std::ostringstream report;
    bool hadContinuation = false;
    size_t branchCount = 0;
    if (!twoD) {
        const std::string xvar = "x";
        Ex fx = diff(f, xvar);
        Ex fxx = diff(fx, xvar);
        Ex fxxx = diff(fxx, xvar);
        Ex fp = diff(f, pvar);
        Ex fxp = diff(fx, pvar);
        PreparedReal pf(f), pfx(fx), pfxx(fxx), pfxxx(fxxx), pfp(fp), pfxp(fxp);
        if (!pf.ok() || !pfx.ok() || !pfxx.ok() || !pfp.ok() || !pfxp.ok()) {
            failCode(r, "bad_expression");
            return r;
        }
        auto set = [&](const std::vector<double>& v) {
            for (PreparedReal* p : {&pf, &pfx, &pfxx, &pfxxx, &pfp, &pfxp}) {
                p->set(xvar, v[0]);
                p->set(pvar, v[1]);
            }
        };
        auto residual = [&](const std::vector<double>& v, std::vector<double>& out) {
            set(v);
            bool a = false, b = false;
            const double fv = pf.eval(&a);
            const double fxv = pfx.eval(&b);
            if (!a || !b || !std::isfinite(fv) || !std::isfinite(fxv)) return false;
            out = {fv, fxv};
            return true;
        };
        // Critical-point grid seeds in (x, p).
        const int gridDiv = std::clamp(samples, 2, 40);
        for (int i = 0; i <= gridDiv; ++i) {
            for (int j = 0; j <= gridDiv; ++j) {
                std::vector<double> seed{
                    xmin + (xmax - xmin) * i / gridDiv,
                    pmin + (pmax - pmin) * j / gridDiv};
                std::vector<double> sol;
                if (!solveLM(residual, seed, sol)) continue;
                set(sol);
                bool ok = false;
                const double fv = pf.eval(&ok);
                const double fxv = pfx.eval(&ok);
                if (!ok || std::fabs(fv) > 1e-8 || std::fabs(fxv) > 1e-8) continue;
                if (sol[0] < xmin - 1e-4 || sol[0] > xmax + 1e-4 ||
                    sol[1] < pmin - 1e-4 || sol[1] > pmax + 1e-4)
                    continue;
                const double fxxv = pfxx.eval(&ok);
                const double fxxxv = pfxxx.eval(&ok);
                const double fpv = pfp.eval(&ok);
                const double fxpv = pfxp.eval(&ok);
                if (!ok) continue;
                Bifurcation b;
                b.x = sol[0];
                b.param = sol[1];
                b.residual = std::hypot(fv, fxv);
                const double t1 = 1e-4;
                if (std::fabs(fxxv) > t1) {
                    if (std::fabs(fpv) > t1) b.kind = "saddle-node";
                    else if (std::fabs(fxpv) > t1) b.kind = "transcritical";
                    else b.kind = "degenerate";
                } else if (std::fabs(fxxxv) > t1 && std::fabs(fxpv) > t1 &&
                           std::fabs(fpv) <= t1) {
                    // Normal form x' = f_xp (p-p*) x + f_xxx/6 x^3 with f_p = 0.
                    const double a = fxxxv / 6.0;
                    const double bb = fxpv;
                    b.kind = (a * bb < 0.0) ? "pitchfork (supercritical)"
                                            : "pitchfork (subcritical)";
                } else {
                    b.kind = "degenerate";
                }
                addUnique(b);
            }
        }
        // Equilibrium continuation summary over a coarse parameter grid.
        report << "equilibrium continuation over " << pvar << " in ["
               << numStr(pmin) << ", " << numStr(pmax) << "]:\n";
        const int rootSamples = 80;
        for (int s = 0; s <= samples; ++s) {
            const double pv = pmin + (pmax - pmin) * s / (double)samples;
            std::vector<double> roots;
            auto evalAt = [&](double xv, bool& ok) {
                pf.set(xvar, xv);
                pf.set(pvar, pv);
                const double v = pf.eval(&ok);
                return v;
            };
            auto addRoot = [&](double root) {
                bool dup = false;
                for (double q : roots)
                    if (std::fabs(q - root) < 1e-5) dup = true;
                if (!dup) roots.push_back(root);
            };
            double prevX = xmin;
            bool prevOk = false;
            double prevV = evalAt(prevX, prevOk);
            if (prevOk && std::fabs(prevV) < 1e-12) addRoot(prevX);
            for (int k = 1; k <= rootSamples; ++k) {
                const double xv = xmin + (xmax - xmin) * k / rootSamples;
                bool curOk = false;
                const double curV = evalAt(xv, curOk);
                if (curOk && std::fabs(curV) < 1e-12) addRoot(xv);
                if (curOk && prevOk && std::isfinite(prevV) &&
                    std::isfinite(curV) && prevV * curV < 0.0) {
                    double lo = prevX, hi = xv;
                    double vlo = prevV;
                    for (int it = 0; it < 60; ++it) {
                        const double mid = 0.5 * (lo + hi);
                        bool mok = false;
                        const double vm = evalAt(mid, mok);
                        if (!mok) break;
                        if ((vlo <= 0 && vm <= 0) || (vlo >= 0 && vm >= 0)) {
                            lo = mid;
                            vlo = vm;
                        } else {
                            hi = mid;
                        }
                    }
                    addRoot(0.5 * (lo + hi));
                }
                prevX = xv;
                prevV = curV;
                prevOk = curOk;
            }
            report << "  " << pvar << " = " << numStr(pv, 5) << ":";
            if (roots.empty()) report << " no equilibrium";
            for (size_t k = 0; k < roots.size(); ++k)
                report << (k ? ", " : " ") << "x = " << numStr(roots[k], 6);
            report << "\n";
        }
    } else {
        PreparedReal pf(f), pg(g);
        if (!pf.ok() || !pg.ok()) {
            failCode(r, "bad_expression");
            return r;
        }
        Ex fx = diff(f, "x"), fy = diff(f, "y");
        Ex gx = diff(g, "x"), gy = diff(g, "y");
        Ex trace = simplify(Add(fx, gy));
        Ex det = simplify(Add(Mul(fx, gy), Mul(Num(-1), Mul(fy, gx))));
        PreparedReal pfx(fx), pfy(fy), pgx(gx), pgy(gy), pdet(det);
        if (!pfx.ok() || !pfy.ok() || !pgx.ok() || !pgy.ok() || !pdet.ok()) {
            failCode(r, "bad_expression");
            return r;
        }
        auto set3 = [&](const std::vector<double>& v) {
            for (PreparedReal* p : {&pf, &pg, &pfx, &pfy, &pgx, &pgy, &pdet}) {
                p->set("x", v[0]);
                p->set("y", v[1]);
                p->set(pvar, v[2]);
            }
        };
        auto traceAt = [&](const std::vector<double>& v, bool& ok) {
            set3(v);
            bool ok1 = false, ok2 = false;
            const double a = pfx.eval(&ok1), b = pgy.eval(&ok2);
            ok = ok1 && ok2;
            return a + b;
        };
        auto detAt = [&](const std::vector<double>& v, bool& ok) {
            set3(v);
            pdet.set("x", v[0]);
            pdet.set("y", v[1]);
            pdet.set(pvar, v[2]);
            return pdet.eval(&ok);
        };
        // Continuation of equilibria at a fixed parameter: v = (x, y, p).
        auto eqAtParam = [&](double pv) {
            return [&, pv](const std::vector<double>& v,
                           std::vector<double>& out) {
                std::vector<double> w{v[0], v[1], pv};
                set3(w);
                bool a = false, b = false;
                const double fv = pf.eval(&a);
                const double gv = pg.eval(&b);
                if (!a || !b || !std::isfinite(fv) || !std::isfinite(gv)) return false;
                out = {fv, gv};
                return true;
            };
        };
        auto evalEq = [&](const std::vector<double>& v, double& fv, double& gv) {
            set3(v);
            bool a = false, b = false;
            fv = pf.eval(&a);
            gv = pg.eval(&b);
            return a && b && std::isfinite(fv) && std::isfinite(gv);
        };
        // Find equilibria on grids at several parameter values, then continue
        // each new branch both ways across the parameter window.
        std::vector<std::vector<double>> continuation;
        struct BranchSummary { double x0, y0, p0, x1, y1, p1; int count; };
        std::vector<BranchSummary> summaries;
        report << "equilibrium continuation over " << pvar << " in ["
               << numStr(pmin) << ", " << numStr(pmax) << "]:\n";
        auto pOfSample = [&](int s) {
            return pmin + (pmax - pmin) * s / samples;
        };
        auto isCovered = [&](double xv, double yv, int s) {
            const double pv = pOfSample(s);
            for (const auto& w : continuation)
                if (std::fabs(w[2] - pv) < 1e-8 &&
                    std::hypot(w[0] - xv, w[1] - yv) < 1e-4)
                    return true;
            return false;
        };
        const int pStride = std::max(1, samples / 5);
        for (int s0 = samples; s0 >= 0; s0 -= pStride) {
            const double pv0 = pOfSample(s0);
            std::vector<std::vector<double>> starts;
            for (int i = 0; i < 6; ++i) {
                for (int j = 0; j < 6; ++j) {
                    const std::vector<double> seed{
                        xmin + (xmax - xmin) * (i + 0.5) / 6.0,
                        ymin + (ymax - ymin) * (j + 0.5) / 6.0};
                    std::vector<double> sol;
                    if (!solveEquilibrium2(eqAtParam(pv0), seed, sol)) continue;
                    std::vector<double> w{sol[0], sol[1], pv0};
                    double fv, gv;
                    if (!evalEq(w, fv, gv) || std::hypot(fv, gv) > 1e-6) continue;
                    bool dup = false;
                    for (const auto& b : starts)
                        if (std::hypot(b[0] - sol[0], b[1] - sol[1]) < 1e-4)
                            dup = true;
                    if (dup || isCovered(sol[0], sol[1], s0)) continue;
                    starts.push_back(sol);
                }
            }
            for (auto start : starts) {
                std::vector<double> cur = start;
                BranchSummary sum{start[0], start[1], pv0,
                                  start[0], start[1], pv0, 1};
                continuation.push_back({start[0], start[1], pv0});
                hadContinuation = true;
                auto extend = [&](int from, int to, int step) {
                    std::vector<double> c = cur;
                    for (int s = from; s != to && s >= 0 && s <= samples; s += step) {
                        const double pv = pOfSample(s);
                        std::vector<double> sol;
                        if (!solveEquilibrium2(eqAtParam(pv), c, sol)) break;
                        std::vector<double> w{sol[0], sol[1], pv};
                        double fv, gv;
                        if (!evalEq(w, fv, gv) || std::hypot(fv, gv) > 1e-5) break;
                        c = sol;
                        continuation.push_back(w);
                        ++sum.count;
                        sum.x1 = sol[0]; sum.y1 = sol[1]; sum.p1 = pv;
                    }
                };
                extend(s0 - 1, -1, -1);
                extend(s0 + 1, samples + 1, 1);
                summaries.push_back(sum);
            }
        }
        for (size_t bi = 0; bi < summaries.size(); ++bi) {
            const auto& b = summaries[bi];
            report << "  branch " << bi + 1 << ": (" << numStr(b.x0, 5) << ", "
                   << numStr(b.y0, 5) << ") at " << pvar << " = "
                   << numStr(b.p0, 5) << " -> (" << numStr(b.x1, 5) << ", "
                   << numStr(b.y1, 5) << ") at " << pvar << " = "
                   << numStr(b.p1, 5) << "  (" << b.count << " points)\n";
        }
        branchCount = summaries.size();
        report << "bifurcations:\n";
        // Hopf: solve F=G=trace=0 in (x, y, p).
        auto hopfResidual = [&](const std::vector<double>& v, std::vector<double>& out) {
            set3(v);
            bool ok1 = false, ok2 = false;
            const double fv = pf.eval(&ok1), gv = pg.eval(&ok2);
            if (!ok1 || !ok2 || !std::isfinite(fv) || !std::isfinite(gv)) return false;
            bool ok3 = false;
            const double tr = traceAt(v, ok3);
            if (!ok3 || !std::isfinite(tr)) return false;
            out = {fv, gv, tr};
            return true;
        };
        auto foldResidual = [&](const std::vector<double>& v, std::vector<double>& out) {
            set3(v);
            bool ok1 = false, ok2 = false;
            const double fv = pf.eval(&ok1), gv = pg.eval(&ok2);
            if (!ok1 || !ok2 || !std::isfinite(fv) || !std::isfinite(gv)) return false;
            bool ok3 = false;
            const double dv = detAt(v, ok3);
            if (!ok3 || !std::isfinite(dv)) return false;
            out = {fv, gv, dv};
            return true;
        };
        std::vector<std::vector<double>> seeds = continuation;
        // A few coarse grid seeds in case a branch was missed.
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 5; ++k)
                    seeds.push_back({xmin + (xmax - xmin) * (i + 0.5) / 3.0,
                                     ymin + (ymax - ymin) * (j + 0.5) / 3.0,
                                     pmin + (pmax - pmin) * k / 4.0});
        auto inWindow = [&](const std::vector<double>& v) {
            return v[0] >= xmin - 1e-4 && v[0] <= xmax + 1e-4 &&
                   v[1] >= ymin - 1e-4 && v[1] <= ymax + 1e-4 &&
                   v[2] >= pmin - 1e-4 && v[2] <= pmax + 1e-4;
        };
        for (const auto& seed : seeds) {
            std::vector<double> sol;
            if (solveLM(hopfResidual, seed, sol)) {
                set3(sol);
                bool okF = false, okG = false;
                const double fv = pf.eval(&okF), gv = pg.eval(&okG);
                if (okF && okG) {
                    bool okT = false, okD = false;
                    const double tr = traceAt(sol, okT);
                    const double detv = detAt(sol, okD);
                    if (okT && okD && std::hypot(fv, gv) <= 1e-6 &&
                        std::fabs(tr) <= 1e-5 && detv > 1e-6 &&
                        inWindow(sol)) {
                        Bifurcation b;
                        b.kind = "Hopf";
                        b.x = sol[0]; b.y = sol[1]; b.param = sol[2];
                        b.omega = std::sqrt(detv);
                        b.residual = std::hypot(fv, gv);
                        addUnique(b);
                    }
                }
            }
            if (solveLM(foldResidual, seed, sol)) {
                set3(sol);
                bool okF = false, okG = false;
                const double fv = pf.eval(&okF), gv = pg.eval(&okG);
                if (okF && okG) {
                    bool okT = false, okD = false;
                    const double tr = traceAt(sol, okT);
                    const double detv = detAt(sol, okD);
                    if (okT && okD && std::hypot(fv, gv) <= 1e-6 &&
                        std::fabs(detv) <= 1e-5 && inWindow(sol)) {
                        Bifurcation b;
                        b.kind = std::fabs(tr) < 1e-5
                                     ? "degenerate (zero trace and det)"
                                     : "saddle-node";
                        b.x = sol[0]; b.y = sol[1]; b.param = sol[2];
                        b.residual = std::hypot(fv, gv);
                        addUnique(b);
                    }
                }
            }
        }
    }

    std::sort(found.begin(), found.end(), [](const Bifurcation& a,
                                             const Bifurcation& b) {
        if (std::fabs(a.param - b.param) > 1e-9) return a.param < b.param;
        return a.kind < b.kind;
    });
    if (found.empty()) {
        report << "  none detected in the parameter window\n";
    } else {
        for (const auto& b : found) {
            report << "  " << b.kind << " at " << pvar << " = "
                   << numStr(b.param, 8);
            if (twoD)
                report << ", equilibrium (x, y) = (" << numStr(b.x, 6) << ", "
                       << numStr(b.y, 6) << ")";
            else
                report << ", x = " << numStr(b.x, 6);
            if (b.kind == "Hopf" && b.omega > 0)
                report << ", omega = " << numStr(b.omega, 6);
            report << "\n";
        }
    }

    r.functions.push_back(report.str());
    if (found.empty()) {
        r.solution = Sym("no bifurcation detected in the parameter window");
    } else {
        const auto& first = found.front();
        std::string line = first.kind + " at " + pvar + " = " +
                           numStr(first.param, 8);
        if (twoD)
            line += ", equilibrium (" + numStr(first.x, 6) + ", " +
                    numStr(first.y, 6) + ")";
        else
            line += ", x = " + numStr(first.x, 6);
        r.solution = Sym(line);
        r.value = Num(Rational::fromDouble(first.param));
    }
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Bifurcation points are located numerically by damped "
                    "Newton/Levenberg–Marquardt continuation; the classification "
                    "uses symbolic derivatives of the vector field.";

    addStep(r, "step.title.write_the_system",
            Sym(twoD ? "x' = " + toPlain(f) + ", y' = " + toPlain(g) + ", parameter " + pvar
                     : "x' = " + toPlain(f) + ", parameter " + pvar));
    addStepRaw(r, "step.title.find_the_equilibria", nullptr, report.str());
    addStep(r, "step.title.classify_each_equilibrium",
            Sym(found.empty() ? "no bifurcation in the parameter window"
                              : "bifurcation classification from the normal form"));

    bool residualsOk = true;
    for (const auto& b : found)
        if (!std::isfinite(b.residual) || b.residual > 1e-4) residualsOk = false;
    addRawCheck(r, "each bifurcation point satisfies the equilibrium equations",
                residualsOk,
                std::to_string(found.size()) + " points, max residual = " +
                    numStr([&]() {
                        double m = 0.0;
                        for (const auto& b : found) m = std::max(m, b.residual);
                        return m;
                    }(), 3));
    if (twoD) {
        addRawCheck(r, "equilibria were continued across the parameter window",
                    hadContinuation,
                    std::to_string(branchCount) + " starting branch(es)");
    }
    return r;
}

// ---------------------------------------------------------------- Hamiltonian / gradient
bool pdeIntegrate(const Ex& e, const std::string& var, Ex& out) {
    if (!e || e->isZero()) {
        out = Num(0);
        return true;
    }
    bool closed = false;
    try {
        out = integrate(e, var, &closed);
    } catch (...) {
        return false;
    }
    if (!out || hasUnevaluatedIntegral(out)) return false;
    return true;
}

Result hamiltonianGradient(const TopicRequest& req) {
    Result r;
    baseId(r, "hamiltonian_system", "x");
    Ex f, g;
    try {
        f = parseExpr(req.text("f", "y"));
        g = parseExpr(req.text("g", "-x"));
    } catch (const std::exception& e) {
        r.errorDetail = std::string("hamiltonian/gradient: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    std::string mode = req.text("mode", req.text("system", "auto"));
    if (!(mode == "auto" || mode == "hamiltonian" || mode == "gradient")) {
        failCode(r, "bad_arguments");
        return r;
    }
    const std::vector<std::string> syms{"x", "y"};
    Ex divExpr = simplify(Add(diff(f, "x"), diff(g, "y")));
    Ex curlExpr = simplify(Add(diff(g, "x"), Mul(Num(-1), diff(f, "y"))));
    bool divZero = false, curlZero = false;
    try {
        divZero = numericallyZero(divExpr, syms, 12, 1e-7);
        curlZero = numericallyZero(curlExpr, syms, 12, 1e-7);
    } catch (...) {
        // fall through with both false
    }

    struct Constructed {
        bool ok = false;
        Ex field;
        double residual = 0.0;
        double trajectoryError = 0.0;
        bool trajectoryOk = false;
        bool monotone = true;
        std::string label;
    };

    auto integrateTrajectory = [&](PreparedReal& pf, PreparedReal& pg,
                                   std::vector<std::pair<double, double>>& pts) {
        pts.clear();
        numeric::OdeNumOptions opt;
        opt.rtol = 1e-7;
        opt.atol = 1e-9;
        opt.denseSamples = 0;
        const double x0 = req.number("x0", 1.0);
        const double y0 = req.number("y0", 0.5);
        const double tEnd = req.number("tmax", 4.0);
        numeric::RhsFn rhs = [&](double t, const std::vector<double>& y,
                                 std::vector<double>& dy) {
            (void)t;
            pf.set("x", y[0]);
            pf.set("y", y[1]);
            pg.set("x", y[0]);
            pg.set("y", y[1]);
            bool a = false, b = false;
            const double fx = pf.eval(&a), gy = pg.eval(&b);
            if (!a || !b) return false;
            dy = {fx, gy};
            return true;
        };
        auto tr = numeric::integrateOde(rhs, 0.0, {x0, y0}, tEnd, opt);
        if (!tr.ok) return false;
        for (size_t i = 0; i < tr.y.size(); ++i)
            pts.emplace_back(tr.y[i][0], tr.y[i][1]);
        return pts.size() >= 2;
    };

    auto constructHamiltonian = [&](Constructed& c) {
        c.label = "Hamiltonian";
        Ex A;
        if (!pdeIntegrate(f, "y", A)) return;
        Ex hx = simplify(Add(Mul(Num(-1), g), Mul(Num(-1), diff(A, "x"))));
        Ex h;
        if (!pdeIntegrate(hx, "x", h)) return;
        Ex H = simplify(Add(A, h));
        Ex rx = simplify(Add(diff(H, "x"), g));
        Ex ry = simplify(Add(diff(H, "y"), Mul(Num(-1), f)));
        bool ok = false;
        try {
            ok = numericallyZero(rx, syms, 12, 1e-7) &&
                 numericallyZero(ry, syms, 12, 1e-7);
        } catch (...) {
            ok = false;
        }
        if (!ok) return;
        c.ok = true;
        c.field = H;
        double maxRes = 0.0;
        std::map<std::string, double> vars;
        for (double xv : {-1.3, -0.2, 0.7, 1.4})
            for (double yv : {-1.1, 0.3, 1.2}) {
                vars = {{"x", xv}, {"y", yv}};
                maxRes = std::max(maxRes, std::fabs(evalVars(rx, vars)));
                maxRes = std::max(maxRes, std::fabs(evalVars(ry, vars)));
            }
        c.residual = maxRes;
        // Orthogonality of the flow to level curves: dH/dt = H_x f + H_y g = 0.
        Ex orth = simplify(Add(Mul(diff(H, "x"), f), Mul(diff(H, "y"), g)));
        bool orthOk = false;
        try {
            orthOk = numericallyZero(orth, syms, 12, 1e-7);
        } catch (...) {
            orthOk = false;
        }
        if (!orthOk) {
            c.ok = false;
            return;
        }
    };

    auto constructGradient = [&](Constructed& c) {
        c.label = "gradient";
        Ex A;
        if (!pdeIntegrate(Mul(Num(-1), f), "x", A)) return;
        Ex hy = simplify(Add(Mul(Num(-1), g), Mul(Num(-1), diff(A, "y"))));
        Ex h;
        if (!pdeIntegrate(hy, "y", h)) return;
        Ex V = simplify(Add(A, h));
        Ex rx = simplify(Add(diff(V, "x"), f));
        Ex ry = simplify(Add(diff(V, "y"), g));
        bool ok = false;
        try {
            ok = numericallyZero(rx, syms, 12, 1e-7) &&
                 numericallyZero(ry, syms, 12, 1e-7);
        } catch (...) {
            ok = false;
        }
        if (!ok) return;
        c.ok = true;
        c.field = V;
        double maxRes = 0.0;
        for (double xv : {-1.3, -0.2, 0.7, 1.4})
            for (double yv : {-1.1, 0.3, 1.2}) {
                std::map<std::string, double> vars{{"x", xv}, {"y", yv}};
                maxRes = std::max(maxRes, std::fabs(evalVars(rx, vars)));
                maxRes = std::max(maxRes, std::fabs(evalVars(ry, vars)));
            }
        c.residual = maxRes;
        // dV/dt = -|F|^2.
        Ex ld = simplify(Add(Add(Mul(diff(V, "x"), f), Mul(diff(V, "y"), g)),
                             Add(Mul(f, f), Mul(g, g))));
        bool ldOk = false;
        try {
            ldOk = numericallyZero(ld, syms, 12, 1e-7);
        } catch (...) {
            ldOk = false;
        }
        if (!ldOk) {
            c.ok = false;
            return;
        }
    };

    Constructed ham, grad;
    const bool tryHam = (mode == "hamiltonian") || (mode == "auto" && divZero);
    const bool tryGrad = (mode == "gradient") || (mode == "auto" && curlZero);
    if (tryHam) constructHamiltonian(ham);
    if (tryGrad) constructGradient(grad);
    if (mode == "hamiltonian" && !divZero && !ham.ok) {
        failCode(r, "unsupported");
        r.errorDetail = "the field is not divergence-free";
        return r;
    }
    if (mode == "gradient" && !curlZero && !grad.ok) {
        failCode(r, "unsupported");
        r.errorDetail = "the field is not curl-free";
        return r;
    }
    if (!ham.ok && !grad.ok) {
        failCode(r, "unsupported");
        r.errorDetail = "the field is neither divergence-free nor curl-free";
        return r;
    }

    // Trajectory verification for every constructed structure.
    PreparedReal pf(f), pg(g);
    if (!pf.ok() || !pg.ok()) {
        failCode(r, "bad_expression");
        return r;
    }
    std::vector<std::pair<double, double>> pts;
    const bool haveTraj = integrateTrajectory(pf, pg, pts);
    if (ham.ok) {
        PreparedReal pH(ham.field);
        if (!pH.ok()) ham.ok = false;
        else if (haveTraj) {
            double maxDev = 0.0;
            bool finite = true;
            bool first = true;
            double h0 = 0.0;
            for (const auto& pt : pts) {
                pH.set("x", pt.first);
                pH.set("y", pt.second);
                bool ok = false;
                const double hv = pH.eval(&ok);
                if (!ok || !std::isfinite(hv)) { finite = false; break; }
                if (first) { h0 = hv; first = false; }
                maxDev = std::max(maxDev, std::fabs(hv - h0));
            }
            ham.trajectoryOk = finite;
            ham.trajectoryError = maxDev / (1.0 + std::fabs(h0));
        }
    }
    if (grad.ok) {
        PreparedReal pV(grad.field);
        if (!pV.ok()) grad.ok = false;
        else if (haveTraj) {
            bool finite = true, monotone = true;
            bool first = true;
            double prev = 0.0;
            double maxUp = 0.0;
            for (const auto& pt : pts) {
                pV.set("x", pt.first);
                pV.set("y", pt.second);
                bool ok = false;
                const double vv = pV.eval(&ok);
                if (!ok || !std::isfinite(vv)) { finite = false; break; }
                if (!first && vv > prev + 1e-7 * (1.0 + std::fabs(prev))) {
                    monotone = false;
                    maxUp = std::max(maxUp, vv - prev);
                }
                prev = vv;
                first = false;
            }
            grad.trajectoryOk = finite;
            grad.monotone = monotone;
            grad.trajectoryError = maxUp;
        }
    }

    std::ostringstream lines;
    lines << "divergence: " << toPlain(divExpr) << "\n";
    lines << "curl (g_x - f_y): " << toPlain(curlExpr) << "\n";
    if (ham.ok) {
        lines << "Hamiltonian: H(x,y) = " << toPlain(ham.field) << "\n";
        lines << "  F = (H_y, -H_x); level curves H(x,y) = C are invariant.\n";
        lines << "  conservation residual = " << numStr(ham.residual, 3) << "\n";
        if (ham.trajectoryOk)
            lines << "  max relative energy drift along trajectory = "
                  << numStr(ham.trajectoryError, 3) << "\n";
    }
    if (grad.ok) {
        lines << "gradient potential: V(x,y) = " << toPlain(grad.field) << "\n";
        lines << "  F = -grad V; level curves of V are orthogonal to trajectories.\n";
        lines << "  potential residual = " << numStr(grad.residual, 3) << "\n";
        if (grad.trajectoryOk)
            lines << "  V is non-increasing along the trajectory: "
                  << (grad.monotone ? "yes" : "no") << "\n";
    }
    r.functions.push_back(lines.str());
    if (ham.ok && grad.ok) {
        r.solution = Sym("H(x,y) = " + toPlain(ham.field) + " and V(x,y) = " +
                         toPlain(grad.field));
    } else if (ham.ok) {
        r.solution = Sym("H(x,y) = " + toPlain(ham.field));
    } else {
        r.solution = Sym("V(x,y) = " + toPlain(grad.field));
    }
    r.closedForm = true;
    r.numericOnly = false;
    r.numericNote = "The structure is symbolic; conservation/monotonicity along "
                    "the sampled trajectory is numerical evidence.";

    addStep(r, "step.title.write_the_system",
            Sym("x' = " + toPlain(f) + ", y' = " + toPlain(g)));
    addStep(r, "step.title.compute_the_determinant",
            Sym("div F = " + toPlain(divExpr) + ",  g_x - f_y = " +
                toPlain(curlExpr)));
    if (ham.ok) {
        addStep(r, "step.title.check_the_conserved_quantity",
                Sym("H(x,y) = " + toPlain(ham.field)));
        addStep(r, "step.title.differentiate_along_the_flow",
                Sym("dH/dt = H_x f + H_y g = 0"));
    }
    if (grad.ok) {
        addStep(r, "step.title.differentiate_along_the_flow",
                Sym("dV/dt = -(|F|^2) <= 0 for V(x,y) = " + toPlain(grad.field)));
    }

    if (ham.ok) {
        addRawCheck(r, "H satisfies H_y = f and H_x = -g", ham.residual < 1e-6,
                    "max residual = " + numStr(ham.residual, 3));
        addRawCheck(r, "H is conserved along the trajectory",
                    ham.trajectoryOk && ham.trajectoryError < 1e-3,
                    "relative drift = " + numStr(ham.trajectoryError, 3));
    }
    if (grad.ok) {
        addRawCheck(r, "V satisfies V_x = -f and V_y = -g", grad.residual < 1e-6,
                    "max residual = " + numStr(grad.residual, 3));
        addRawCheck(r, "V is non-increasing along the trajectory",
                    grad.trajectoryOk && grad.monotone,
                    grad.monotone ? "monotone" : "increase detected");
    }
    return r;
}

// ---------------------------------------------------------------- Bendixson–Dulac
Result bendixsonDulac(const TopicRequest& req) {
    Result r;
    baseId(r, "bendixson_dulac", "x");
    Ex f, g, B;
    try {
        f = parseExpr(req.text("f", "x"));
        g = parseExpr(req.text("g", "y"));
        B = parseExpr(req.text("B", "1"));
    } catch (const std::exception& e) {
        r.errorDetail = std::string("bendixson-dulac: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    const double xmin = req.number("xmin", -3.0);
    const double xmax = req.number("xmax", 3.0);
    const double ymin = req.number("ymin", -3.0);
    const double ymax = req.number("ymax", 3.0);
    if (!std::isfinite(xmin) || !std::isfinite(xmax) || xmax <= xmin ||
        !std::isfinite(ymin) || !std::isfinite(ymax) || ymax <= ymin) {
        failCode(r, "bad_bounds");
        return r;
    }
    Ex div = simplify(Add(diff(Mul(B, f), "x"), diff(Mul(B, g), "y")));
    PreparedReal pdiv(div);
    if (!pdiv.ok()) {
        failCode(r, "bad_expression");
        return r;
    }
    double minV = std::numeric_limits<double>::infinity();
    double maxV = -std::numeric_limits<double>::infinity();
    bool finite = true;
    const int grid = 49;
    const double dx = (xmax - xmin) / grid;
    const double dy = (ymax - ymin) / grid;
    for (int i = 0; i < grid && finite; ++i) {
        const double xv = xmin + (i + 0.5) * dx;
        for (int j = 0; j < grid; ++j) {
            const double yv = ymin + (j + 0.5) * dy;
            pdiv.set("x", xv);
            pdiv.set("y", yv);
            bool ok = false;
            const double v = pdiv.eval(&ok);
            if (!ok || !std::isfinite(v)) { finite = false; break; }
            minV = std::min(minV, v);
            maxV = std::max(maxV, v);
        }
    }
    std::string conclusion;
    bool uniformSign = false;
    int sign = 0;  // -1 negative, +1 positive
    if (finite) {
        if (maxV < -1e-12) { uniformSign = true; sign = -1; }
        else if (minV > 1e-12) { uniformSign = true; sign = +1; }
    }
    const bool symbolicDepends = dependsOnAny(div, {"x", "y"});
    if (!finite) {
        conclusion = "inconclusive: divergence could not be evaluated on the region";
    } else if (uniformSign) {
        conclusion = std::string("no closed orbit inside the region: div(B*F) is ") +
                     (sign < 0 ? "strictly negative" : "strictly positive") +
                     " (Bendixson–Dulac criterion)";
        r.closedForm = !symbolicDepends;
    } else {
        conclusion = "inconclusive: div(B*F) changes sign on the sampled region";
        r.closedForm = false;
    }
    std::ostringstream lines;
    lines << "div(B*F) = " << toPlain(div) << "\n";
    lines << "range on [" << numStr(xmin) << ", " << numStr(xmax) << "] x ["
          << numStr(ymin) << ", " << numStr(ymax) << "]: [" << numStr(minV, 6)
          << ", " << numStr(maxV, 6) << "]\n";
    lines << "conclusion: " << conclusion << "\n";
    r.functions.push_back(lines.str());
    r.solution = Sym(conclusion);
    r.numericOnly = symbolicDepends;
    if (symbolicDepends)
        r.numericNote = "The sign of div(B*F) was verified on a 49x49 sample "
                        "grid of the region; a sign change elsewhere is not "
                        "excluded.";
    r.value = Num(Rational::fromDouble(uniformSign ? (double)sign : 0.0));

    addStep(r, "step.title.write_the_system",
            Sym("x' = " + toPlain(f) + ", y' = " + toPlain(g)));
    addStep(r, "step.title.check_the_dimension_theorem",
            Sym("div(B*F) = " + toPlain(div)));
    addStep(r, "step.title.classify_the_equilibrium",
            Sym(conclusion));

    addRawCheck(r, "div(B*F) is finite on the sampled region", finite,
                "grid = " + std::to_string(grid) + "x" + std::to_string(grid));
    addRawCheck(r, "div(B*F) has a constant nonzero sign on the region",
                uniformSign,
                "range = [" + numStr(minV, 4) + ", " + numStr(maxV, 4) + "]");
    // For the negative-result case the criterion is not supposed to rule out
    // cycles; a genuine sign change is an inconclusive result, not a failed
    // computation.  Keep `verified` true when the computation itself checked
    // out, and expose the sign verdict in the checks above.
    if (!uniformSign && finite) r.verified = true;
    return r;
}

} // namespace

Result bifurcationAnalysisTopic(const TopicRequest& req) {
    return bifurcationAnalysis(req);
}
Result hamiltonianGradientTopic(const TopicRequest& req) {
    return hamiltonianGradient(req);
}
Result bendixsonDulacTopic(const TopicRequest& req) {
    return bendixsonDulac(req);
}

} // namespace ode
