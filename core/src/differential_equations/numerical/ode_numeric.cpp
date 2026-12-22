// infinit — numerical ODE/DAE integration core.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/numerical/ode_numeric.hpp"

#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <sstream>

namespace ode {
namespace numeric {
namespace {

constexpr double kEps = std::numeric_limits<double>::epsilon();

double scaledNorm(const std::vector<double>& err, const std::vector<double>& a,
                  const std::vector<double>& b, double atol, double rtol) {
    if (err.empty()) return 0.0;
    double sum = 0.0;
    for (size_t i = 0; i < err.size(); ++i) {
        const double scale = atol + rtol * std::max(std::fabs(a[i]), std::fabs(b[i]));
        const double r = err[i] / std::max(scale, 1e-300);
        sum += r * r;
    }
    return std::sqrt(sum / static_cast<double>(err.size()));
}

bool allFinite(const std::vector<double>& v) {
    for (double x : v)
        if (!std::isfinite(x)) return false;
    return true;
}

std::string formatNumber(double v) {
    std::ostringstream o;
    o.precision(12);
    o << v;
    return o.str();
}

struct DenseStep {
    bool hermite = false;
    bool lagrange = false;
    double t0 = 0.0;
    double h = 0.0;
    std::vector<double> y0, y1, f0, f1;
    std::vector<double> lt;
    std::vector<std::vector<double>> ly;
    std::vector<std::vector<double>> k; // DOPRI stages (7)

    std::vector<double> eval(double theta) const {
        const size_t n = y0.size();
        std::vector<double> out(n, 0.0);
        if (theta <= 0.0) return y0;
        if (theta >= 1.0) return y1;
        if (lagrange && lt.size() >= 2 && lt.size() == ly.size()) {
            const double target = t0 + theta * h;
            const int m = static_cast<int>(lt.size());
            out.assign(n, 0.0);
            bool ok = true;
            for (int i = 0; i < m; ++i) {
                double basis = 1.0;
                for (int j = 0; j < m; ++j) {
                    if (j == i) continue;
                    const double den = lt[i] - lt[j];
                    if (std::fabs(den) < 1e-300) { ok = false; break; }
                    basis *= (target - lt[j]) / den;
                }
                if (!ok) break;
                for (size_t c = 0; c < n; ++c) out[c] += basis * ly[i][c];
            }
            if (ok && allFinite(out)) return out;
        }
        if (hermite) {
            const double t2 = theta * theta;
            const double t3 = t2 * theta;
            const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
            const double h10 = t3 - 2.0 * t2 + theta;
            const double h01 = -2.0 * t3 + 3.0 * t2;
            const double h11 = t3 - t2;
            for (size_t i = 0; i < n; ++i) {
                out[i] = h00 * y0[i] + h10 * h * f0[i] +
                         h01 * y1[i] + h11 * h * f1[i];
            }
            return out;
        }
        // DOPRI5 continuous extension (Hairer, Norsett & Wanner).
        static const double P[7][4] = {
            {1.0, -8048581381.0 / 2820520608.0,
             8663915743.0 / 2820520608.0, -12715105075.0 / 11282082432.0},
            {0.0, 0.0, 0.0, 0.0},
            {0.0, 131558114200.0 / 32700410799.0,
             -68118460800.0 / 10900136933.0, 87487479700.0 / 32700410799.0},
            {0.0, -1754552775.0 / 470086768.0,
             14199869525.0 / 1410260304.0, -10690763975.0 / 1880347072.0},
            {0.0, 127303824393.0 / 49829197408.0,
             -318862633887.0 / 49829197408.0, 701980252875.0 / 199316789632.0},
            {0.0, -282668133.0 / 205662961.0,
             2019193451.0 / 616988883.0, -1453857185.0 / 822651844.0},
            {0.0, 40617522.0 / 29380423.0,
             -110615467.0 / 29380423.0, 69997945.0 / 29380423.0}};
        const double th[4] = {theta, theta * theta, theta * theta * theta,
                              theta * theta * theta * theta};
        for (size_t i = 0; i < n; ++i) {
            double sum = 0.0;
            for (int s = 0; s < 7; ++s) {
                double p = 0.0;
                for (int j = 0; j < 4; ++j) p += P[s][j] * th[j];
                if (s < (int)k.size()) sum += k[s][i] * p;
            }
            out[i] = y0[i] + h * sum;
        }
        return out;
    }
};

struct EventState {
    std::vector<double> prevG;
    bool hasPrev = false;
};

void recordEvent(OdeTrajectory& tr, const std::vector<EventSpec>& events,
                 const DenseStep& seg, double theta, int idx) {
    const std::vector<double> y = seg.eval(theta);
    tr.eventT.push_back(seg.t0 + theta * seg.h);
    tr.eventY.push_back(y);
    tr.eventIndex.push_back(idx);
    tr.eventName.push_back(idx >= 0 && idx < (int)events.size() ? events[idx].name
                                                               : std::string());
}

// Detect event roots on one accepted step.  Returns true when a terminal event
// stopped the integration; eventT/eventY then hold the stop point.
bool scanEvents(const DenseStep& seg, double tNew, const std::vector<double>& yNew,
                const std::vector<EventSpec>& events, EventState& state,
                OdeTrajectory& tr, bool& terminal, double& stopT,
                std::vector<double>& stopY, int& stopIdx) {
    terminal = false;
    if (events.empty()) return false;
    if (!state.hasPrev) {
        state.prevG.resize(events.size());
        for (size_t j = 0; j < events.size(); ++j) {
            state.prevG[j] = events[j].g ? events[j].g(seg.t0, seg.y0)
                                         : std::numeric_limits<double>::quiet_NaN();
        }
        state.hasPrev = true;
    }
    struct Hit {
        double theta = 0.0;
        int index = 0;
    };
    std::vector<Hit> hits;
    for (size_t j = 0; j < events.size(); ++j) {
        if (!events[j].g) continue;
        const double g0 = state.prevG[j];
        const double g1 = events[j].g(tNew, yNew);
        if (!std::isfinite(g0) || !std::isfinite(g1)) continue;
        bool cross = false;
        const int dir = events[j].direction;
        if (dir > 0) cross = g0 < 0.0 && g1 >= 0.0;
        else if (dir < 0) cross = g0 > 0.0 && g1 <= 0.0;
        else cross = (g0 < 0.0 && g1 > 0.0) || (g0 > 0.0 && g1 < 0.0);
        state.prevG[j] = g1;
        if (!cross) continue;
        double lo = 0.0, hi = 1.0;
        double glo = g0;
        if (std::fabs(g1) < 1e-15) {
            lo = hi = 1.0;
        } else {
            // Bisection on the dense output; the bracket is exact at both
            // ends, so the sign test cannot lose the root.
            for (int it = 0; it < 70; ++it) {
                const double mid = 0.5 * (lo + hi);
                const double gm = events[j].g(seg.t0 + mid * seg.h, seg.eval(mid));
                if (!std::isfinite(gm)) break;
                if ((glo <= 0.0 && gm <= 0.0) || (glo >= 0.0 && gm >= 0.0)) {
                    lo = mid;
                    glo = gm;
                } else {
                    hi = mid;
                }
            }
        }
        hits.push_back({0.5 * (lo + hi), static_cast<int>(j)});
    }
    std::stable_sort(hits.begin(), hits.end(),
                     [](const Hit& a, const Hit& b) { return a.theta < b.theta; });
    for (const Hit& hit : hits) {
        recordEvent(tr, events, seg, hit.theta, hit.index);
        if (events[hit.index].terminal) {
            terminal = true;
            stopT = seg.t0 + hit.theta * seg.h;
            stopY = seg.eval(hit.theta);
            stopIdx = hit.index;
            return true;
        }
    }
    return false;
}

bool fdJacobian(const RhsFn& f, double t, const std::vector<double>& y,
                const std::vector<double>& f0, std::vector<std::vector<double>>& J,
                int& rhsEvals) {
    const size_t n = y.size();
    J.assign(n, std::vector<double>(n, 0.0));
    for (size_t j = 0; j < n; ++j) {
        const double delta = std::sqrt(kEps) * std::max(std::fabs(y[j]), 1.0);
        std::vector<double> yp = y;
        yp[j] += delta;
        std::vector<double> fp;
        ++rhsEvals;
        if (!f(t, yp, fp) || fp.size() != n || !allFinite(fp)) return false;
        for (size_t i = 0; i < n; ++i) J[i][j] = (fp[i] - f0[i]) / delta;
    }
    return true;
}

bool matVec(const std::vector<std::vector<double>>& M, const std::vector<double>& v,
            std::vector<double>& out) {
    const size_t n = M.size();
    out.assign(n, 0.0);
    if (M.empty()) {
        out = v;
        return true;
    }
    for (size_t i = 0; i < n; ++i) {
        if (M[i].size() != n) return false;
        double s = 0.0;
        for (size_t j = 0; j < n; ++j) s += M[i][j] * v[j];
        out[i] = s;
    }
    return true;
}

struct ImplicitResult {
    bool ok = false;
    std::vector<double> y;
    int iterations = 0;
    int rhsEvals = 0;
    int jacEvals = 0;
};

// Solve M * (c0*y + sum_j cHist[j]*histY[j]) = stepH * f(tNew, y) by
// Newton's method.  The BDF weights are already multiplied by stepH.
ImplicitResult implicitNewton(const std::vector<std::vector<double>>& M,
                              const RhsFn& f, double tNew,
                              const std::vector<double>& yInit, double stepH,
                              double c0, const std::vector<double>& cHist,
                              const std::vector<std::vector<double>>& histY) {
    ImplicitResult out;
    const size_t n = yInit.size();
    std::vector<double> y = yInit;
    std::vector<double> fv, fy, combo(n), comboHist;
    std::vector<std::vector<double>> Jf;
    bool haveJac = false;
    double prevNorm = 0.0;
    for (int it = 0; it < 10; ++it) {
        out.rhsEvals++;
        if (!f(tNew, y, fv) || fv.size() != n || !allFinite(fv)) return out;
        if (!haveJac) {
            if (!fdJacobian(f, tNew, y, fv, Jf, out.rhsEvals)) return out;
            ++out.jacEvals;
            haveJac = true;
        }
        for (size_t i = 0; i < n; ++i) combo[i] = c0 * y[i];
        for (size_t j = 0; j < cHist.size(); ++j) {
            const std::vector<double>& hy = histY[j];
            if (hy.size() != n) return out;
            for (size_t i = 0; i < n; ++i) combo[i] += cHist[j] * hy[i];
        }
        std::vector<double> Mcombo;
        if (!matVec(M, combo, Mcombo)) return out;
        // Residual R = M*combo - stepH*f; Newton solves A*delta = -R.
        std::vector<double> rhs(n, 0.0);
        for (size_t i = 0; i < n; ++i) rhs[i] = -Mcombo[i] + stepH * fv[i];
        std::vector<std::vector<double>> A(n, std::vector<double>(n, 0.0));
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                const double mij = M.empty() ? (i == j ? 1.0 : 0.0) : M[i][j];
                A[i][j] = c0 * mij - stepH * Jf[i][j];
            }
        }
        std::vector<double> delta;
        if (!denseSolve(A, rhs, delta) || delta.size() != n) {
            if (!haveJac) return out;
            haveJac = false;
            continue;
        }
        double norm = 0.0;
        for (size_t i = 0; i < n; ++i) {
            y[i] += delta[i];
            const double sc = 1.0 + std::fabs(y[i]);
            norm += (delta[i] / sc) * (delta[i] / sc);
        }
        norm = std::sqrt(norm / static_cast<double>(n));
        out.iterations = it + 1;
        if (!allFinite(y)) return out;
        if (norm < 1e-10) {
            out.ok = true;
            out.y = y;
            return out;
        }
        if (it > 0 && prevNorm > 0.0 && norm / prevNorm > 0.5) {
            // Convergence slowed: refresh the Jacobian at the current iterate.
            std::vector<double> fresh;
            if (f(tNew, y, fresh) && fresh.size() == n && allFinite(fresh)) {
                int extra = 0;
                if (fdJacobian(f, tNew, y, fresh, Jf, extra)) {
                    out.rhsEvals += extra;
                    ++out.jacEvals;
                } else {
                    return out;
                }
            } else {
                return out;
            }
        }
        prevNorm = norm;
    }
    return out;
}

double nextDopriFactor(double err, double prevErr, bool rejected) {
    constexpr double safety = 0.9;
    constexpr double facMin = 0.2;
    constexpr double facMax = 5.0;
    if (err <= 0.0) return facMax;
    double fac = safety * std::pow(err, -0.14) *
                 std::pow(std::max(prevErr, 1e-10), 0.06);
    if (rejected) fac = std::min(fac, 1.0);
    return std::clamp(fac, facMin, facMax);
}

struct HistPoint {
    double t = 0.0;
    std::vector<double> y;
};

bool bdfWeights(double tNew, const std::vector<double>& histTimes,
                std::vector<double>& w) {
    const int k = static_cast<int>(histTimes.size());
    if (k < 1) return false;
    std::vector<double> nodes(k + 1);
    nodes[0] = tNew;
    for (int j = 0; j < k; ++j) nodes[j + 1] = histTimes[j];
    w.assign(k + 1, 0.0);
    for (int m = 1; m <= k; ++m) {
        const double d = nodes[0] - nodes[m];
        if (std::fabs(d) < 1e-300 || !std::isfinite(d)) return false;
        w[0] += 1.0 / d;
    }
    for (int i = 1; i <= k; ++i) {
        double num = 1.0;
        double den = nodes[i] - nodes[0];
        if (std::fabs(den) < 1e-300) return false;
        for (int j = 1; j <= k; ++j) {
            if (j == i) continue;
            const double a = nodes[0] - nodes[j];
            const double b = nodes[i] - nodes[j];
            if (std::fabs(b) < 1e-300) return false;
            num *= a;
            den *= b;
        }
        w[i] = num / den;
    }
    for (double v : w)
        if (!std::isfinite(v)) return false;
    return true;
}

bool polynomialPredict(const std::vector<double>& times,
                       const std::vector<std::vector<double>>& ys, double tNew,
                       std::vector<double>& out) {
    const int k = static_cast<int>(times.size());
    if (k < 1 || ys.size() != times.size()) return false;
    if (k == 1) {
        out = ys[0];
        return allFinite(out);
    }
    out.assign(ys[0].size(), 0.0);
    for (int i = 0; i < k; ++i) {
        double basis = 1.0;
        for (int j = 0; j < k; ++j) {
            if (j == i) continue;
            const double den = times[i] - times[j];
            if (std::fabs(den) < 1e-300) return false;
            basis *= (tNew - times[j]) / den;
        }
        if (!std::isfinite(basis)) return false;
        for (size_t c = 0; c < out.size(); ++c) out[c] += basis * ys[i][c];
    }
    return allFinite(out);
}

bool solveBdfStep(const std::vector<std::vector<double>>& M, const RhsFn& f,
                  double tNew, double stepH, int order,
                  const std::vector<HistPoint>& hist, std::vector<double>& yOut,
                  std::vector<double>& fOut, int& rhsEvals, int& jacEvals,
                  bool& newtonFailed) {
    if ((int)hist.size() < order || order < 1) return false;
    std::vector<double> times(order);
    std::vector<std::vector<double>> ys(order);
    for (int j = 0; j < order; ++j) {
        times[j] = hist[j].t;
        ys[j] = hist[j].y;
    }
    std::vector<double> w;
    if (!bdfWeights(tNew, times, w)) return false;
    std::vector<double> cHist(order);
    for (int j = 0; j < order; ++j) cHist[j] = stepH * w[j + 1];
    const double c0 = stepH * w[0];
    std::vector<double> init;
    if (!polynomialPredict(times, ys, tNew, init) || init.size() != hist[0].y.size())
        init = hist[0].y;
    ImplicitResult res =
        implicitNewton(M, f, tNew, init, stepH, c0, cHist, ys);
    rhsEvals += res.rhsEvals;
    jacEvals += res.jacEvals;
    if (!res.ok) {
        newtonFailed = true;
        return false;
    }
    yOut = res.y;
    if (!f(tNew, yOut, fOut) || fOut.size() != yOut.size() || !allFinite(fOut)) {
        ++rhsEvals;
        return false;
    }
    ++rhsEvals;
    return true;
}

bool bdfAttempt(const std::vector<std::vector<double>>& M, const RhsFn& f,
                double t, double dir, const std::vector<HistPoint>& hist,
                int order, double hMag, double tEnd, std::vector<double>& yHalf,
                std::vector<double>& fHalf, std::vector<double>& diff,
                double& tNewOut, int& rhsEvals, int& jacEvals,
                bool& newtonFailed) {
    const double remaining = std::fabs(tEnd - t);
    const double stepMag = std::min(hMag, remaining);
    if (!(stepMag > 0.0)) return false;
    const double tNew = t + dir * stepMag;
    const double stepH = tNew - t;
    tNewOut = tNew;
    std::vector<double> yFull, fFull, yMid, fMid;
    if (!solveBdfStep(M, f, tNew, stepH, order, hist, yFull, fFull, rhsEvals,
                      jacEvals, newtonFailed))
        return false;
    const double tMid = t + 0.5 * stepH;
    const double halfH = tMid - t;
    if (!solveBdfStep(M, f, tMid, halfH, order, hist, yMid, fMid, rhsEvals,
                      jacEvals, newtonFailed))
        return false;
    std::vector<HistPoint> hist2;
    hist2.reserve(order);
    hist2.push_back({tMid, yMid});
    for (int j = 0; j + 1 < order; ++j) hist2.push_back(hist[j]);
    std::vector<double> fHalfTmp;
    if (!solveBdfStep(M, f, tNew, halfH, order, hist2, yHalf, fHalfTmp,
                      rhsEvals, jacEvals, newtonFailed))
        return false;
    fHalf = fHalfTmp;
    diff.assign(yHalf.size(), 0.0);
    for (size_t i = 0; i < yHalf.size(); ++i) diff[i] = yHalf[i] - yFull[i];
    return true;
}

// Run the variable-order BDF (orders 1..5) loop from the given state.  `ts`
// and `ys` must already end with (tStart, yStart).
bool runBdf(const std::vector<std::vector<double>>& M, const RhsFn& f,
            double tStart, const std::vector<double>& yStart, double tEnd,
            const OdeNumOptions& opt, const std::vector<EventSpec>& events,
            OdeTrajectory& tr, std::vector<double>& ts,
            std::vector<std::vector<double>>& ys,
            std::vector<DenseStep>& segments, EventState& evState,
            double& t, std::vector<double>& y) {
    const double dir = (tEnd > tStart) ? 1.0 : -1.0;
    const double span = std::fabs(tEnd - tStart);
    const double atol = std::max(opt.atol, 1e-300);
    const double rtol = std::max(opt.rtol, 1e-300);
    const double hMin = opt.hMin > 0.0
                            ? opt.hMin
                            : 10.0 * kEps *
                                  std::max({std::fabs(tStart), std::fabs(tEnd), 1.0});
    const double hMax = opt.hMax > 0.0 ? opt.hMax : 1e300;

    std::vector<double> fCur;
    if (!f(t, y, fCur) || fCur.size() != y.size() || !allFinite(fCur)) {
        tr.errorCode = "evaluation_failed";
        tr.errorDetail = "right-hand side is undefined at the initial state";
        return false;
    }
    ++tr.rhsEvals;

    double hMag = opt.hInit;
    if (!(hMag > 0.0)) {
        const size_t n = y.size();
        double d0 = 0.0, d1 = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double sc = atol + rtol * std::fabs(y[i]);
            d0 += (y[i] / sc) * (y[i] / sc);
            d1 += (fCur[i] / sc) * (fCur[i] / sc);
        }
        d0 = std::sqrt(d0 / static_cast<double>(n));
        d1 = std::sqrt(d1 / static_cast<double>(n));
        hMag = (d0 < 1e-5 || d1 < 1e-5) ? 1e-6 : 0.01 * d0 / d1;
        if (!std::isfinite(hMag) || hMag <= 0.0) hMag = span * 0.01;
    }
    hMag = std::min(hMag, std::min(hMax, span));
    if (hMag < hMin) hMag = std::min(hMin, span);
    if (!(hMag > 0.0)) hMag = span * 1e-4;

    std::vector<HistPoint> hist{{t, y}};
    int order = 1;
    int attempts = 0;
    int rejections = 0;

    while (tr.errorCode.empty() && tr.steps < opt.maxSteps) {
        if (++attempts > opt.maxSteps * 30 + 1000) {
            tr.errorCode = "max_steps_exceeded";
            tr.errorDetail = "step limit reached";
            break;
        }
        const double remaining = std::fabs(tEnd - t);
        if (remaining <= 1e-14 * std::max(1.0, span)) break;
        if (order > 5) order = 5;
        if (order > (int)hist.size()) order = (int)hist.size();
        if (order < 1) order = 1;

        std::vector<double> yNew, fNew, diff;
        double tNew = t;
        int rhsEvals = 0;
        bool newtonFailed = false;
        const double stepMag = std::min(hMag, remaining);
        const bool lastStep = stepMag >= remaining * (1.0 - 1e-14);
        if (!bdfAttempt(M, f, t, dir, hist, order, stepMag, tEnd, yNew, fNew,
                        diff, tNew, rhsEvals, tr.jacEvals, newtonFailed)) {
            tr.rhsEvals += rhsEvals;
            tr.rejected++;
            rejections++;
            hMag *= 0.25;
            if (order > 1) order--;
            if (hMag < hMin) {
                tr.errorCode = newtonFailed ? "newton_not_converged"
                                            : "step_size_underflow";
                tr.errorDetail = "step size fell below hMin at t = " +
                                 formatNumber(t);
                break;
            }
            continue;
        }
        tr.rhsEvals += rhsEvals;
        const double factor = std::pow(2.0, order) - 1.0;
        const double err = scaledNorm(diff, yNew, y, atol, rtol) / factor;
        if (err <= 1.0) {
            const double stepH = tNew - t;
            const double hUsed = std::fabs(stepH);
            std::vector<double> yOld = y;
            double tOld = t;
            t = lastStep || stepMag >= remaining * (1.0 - 1e-14) ? tEnd : tNew;
            y = yNew;
            ++tr.steps;
            ts.push_back(t);
            ys.push_back(y);
            DenseStep seg;
            seg.lagrange = true;
            seg.t0 = tOld;
            seg.h = t - tOld;
            seg.y0 = yOld;
            seg.y1 = y;
            seg.lt.push_back(t);
            seg.ly.push_back(y);
            for (size_t j = 0; j < hist.size() && seg.lt.size() < 5; ++j) {
                seg.lt.push_back(hist[j].t);
                seg.ly.push_back(hist[j].y);
            }
            if (opt.denseOutput || opt.denseSamples > 0) segments.push_back(seg);
            tr.errorEstimate = std::max(tr.errorEstimate, err);
            tr.method = "bdf";
            tr.stiff = true;
            fCur = fNew;
            if (opt.events && !events.empty()) {
                bool terminal = false;
                double stopT = 0.0;
                std::vector<double> stopY;
                int stopIdx = -1;
                if (scanEvents(seg, t, y, events, evState, tr, terminal, stopT,
                               stopY, stopIdx)) {
                    t = stopT;
                    y = stopY;
                    if (!ts.empty()) ts.pop_back();
                    if (!ys.empty()) ys.pop_back();
                    ts.push_back(t);
                    ys.push_back(y);
                    break;
                }
            }
            rejections = 0;
            hist.insert(hist.begin(), {t, y});
            if ((int)hist.size() > 5) hist.pop_back();
            int nextOrder = order;
            if (nextOrder < 5 && nextOrder < (int)hist.size() + 1)
                nextOrder++;
            order = std::min(nextOrder, 5);
            double fac = 0.9;
            if (err > 0.0) fac *= std::pow(err, -1.0 / (order + 1.0));
            fac = std::clamp(fac, 0.2, 5.0);
            hMag = std::min(std::max(hUsed * fac, hMin), hMax);
            if (lastStep) break;
        } else {
            tr.rejected++;
            rejections++;
            double fac = 0.9 * std::pow(std::max(err, 1e-10), -1.0 / (order + 1.0));
            fac = std::clamp(fac, 0.1, 0.5);
            hMag *= fac;
            if (order > 1) order--;
            if (hMag < hMin) {
                tr.errorCode = "step_size_underflow";
                tr.errorDetail = "step size fell below hMin at t = " +
                                 formatNumber(t);
                break;
            }
        }
        (void)rejections;
    }
    if (tr.errorCode.empty() &&
        std::fabs(tEnd - t) > 1e-12 * std::max(1.0, span) &&
        tr.steps >= opt.maxSteps)
        tr.errorCode = "max_steps_exceeded";
    if (!tr.errorCode.empty()) {
        tr.ok = false;
        return false;
    }
    return std::fabs(tEnd - t) <= 1e-12 * std::max(1.0, span) ||
           !tr.eventT.empty();
}

void fillDenseSamples(OdeTrajectory& tr, const std::vector<DenseStep>& segments,
                      int denseSamples) {
    if (denseSamples <= 0 || segments.empty()) return;
    const int count = denseSamples;
    const double tStart = tr.t.front();
    const double tStop = tr.t.back();
    for (int i = 0; i <= count; ++i) {
        const double target =
            tStart + (tStop - tStart) * static_cast<double>(i) /
                         static_cast<double>(count);
        const DenseStep* seg = &segments.back();
        for (const auto& s : segments) {
            const double lo = std::min(s.t0, s.t0 + s.h);
            const double hi = std::max(s.t0, s.t0 + s.h);
            if (target >= lo - 1e-14 && target <= hi + 1e-14) {
                seg = &s;
                break;
            }
        }
        const double theta = seg->h != 0.0 ? (target - seg->t0) / seg->h : 0.0;
        tr.sampleT.push_back(target);
        tr.sampleY.push_back(seg->eval(theta));
    }
}

// ------------------------------------------------------------------ Radau IIA
// 3-stage order-5 Radau IIA collocation method.  The residual is written for
// M y' = f(t, y) so the same solver serves stiff ODEs (M empty) and index-1
// DAEs.  Step-doubling supplies the local error estimate.
struct RadauStepOut {
    std::vector<std::vector<double>> Y; // three stage states
    int rhsEvals = 0;
    int jacEvals = 0;
    bool newtonFailed = false;
};

bool radauStep(const std::vector<std::vector<double>>& M, const RhsFn& f,
               double t0, const std::vector<double>& y0, double h,
               RadauStepOut& out) {
    const size_t n = y0.size();
    if (n == 0 || std::fabs(h) < 1e-300) {
        out.newtonFailed = true;
        return false;
    }
    const double sq6 = std::sqrt(6.0);
    const double c[3] = {(4.0 - sq6) / 10.0, (4.0 + sq6) / 10.0, 1.0};
    const double a[3][3] = {
        {(88.0 - 7.0 * sq6) / 360.0, (296.0 - 169.0 * sq6) / 1800.0,
         (-2.0 + 3.0 * sq6) / 225.0},
        {(296.0 + 169.0 * sq6) / 1800.0, (88.0 + 7.0 * sq6) / 360.0,
         (-2.0 - 3.0 * sq6) / 225.0},
        {(16.0 - sq6) / 36.0, (16.0 + sq6) / 36.0, 1.0 / 9.0}};
    const size_t N = 3 * n;
    out.Y.assign(3, y0);
    std::vector<std::vector<double>> F(3, std::vector<double>(n, 0.0));
    std::vector<std::vector<std::vector<double>>> J(3);
    bool haveJac = false;
    double prevNorm = 0.0;
    for (int it = 0; it < 16; ++it) {
        for (int s = 0; s < 3; ++s) {
            ++out.rhsEvals;
            if (!f(t0 + c[s] * h, out.Y[s], F[s]) || F[s].size() != n ||
                !allFinite(F[s])) {
                out.newtonFailed = true;
                return false;
            }
        }
        if (!haveJac) {
            for (int s = 0; s < 3; ++s) {
                J[s].assign(n, std::vector<double>(n, 0.0));
                for (size_t col = 0; col < n; ++col) {
                    const double delta =
                        std::sqrt(kEps) * std::max(std::fabs(out.Y[s][col]), 1.0);
                    std::vector<double> yp = out.Y[s];
                    yp[col] += delta;
                    std::vector<double> fp;
                    ++out.rhsEvals;
                    if (!f(t0 + c[s] * h, yp, fp) || fp.size() != n ||
                        !allFinite(fp)) {
                        out.newtonFailed = true;
                        return false;
                    }
                    for (size_t row = 0; row < n; ++row)
                        J[s][row][col] = (fp[row] - F[s][row]) / delta;
                }
            }
            ++out.jacEvals;
            haveJac = true;
        }
        // Residual R_s = M (Y_s - y0)/h - sum_j a_sj F_j.
        std::vector<double> R(N, 0.0);
        for (int s = 0; s < 3; ++s) {
            std::vector<double> dy(n, 0.0);
            for (size_t i = 0; i < n; ++i) dy[i] = (out.Y[s][i] - y0[i]) / h;
            std::vector<double> Mdy;
            if (!matVec(M, dy, Mdy)) {
                out.newtonFailed = true;
                return false;
            }
            for (size_t i = 0; i < n; ++i) {
                double sum = 0.0;
                for (int j = 0; j < 3; ++j) sum += a[s][j] * F[j][i];
                R[s * n + i] = Mdy[i] - sum;
            }
        }
        // Newton matrix blocks: delta_sj M/h - a_sj J_j.
        std::vector<std::vector<double>> A(N, std::vector<double>(N, 0.0));
        for (int s = 0; s < 3; ++s) {
            for (int j = 0; j < 3; ++j) {
                for (size_t r = 0; r < n; ++r) {
                    for (size_t col = 0; col < n; ++col) {
                        double m = 0.0;
                        if (s == j) {
                            if (M.empty())
                                m = (r == col ? 1.0 : 0.0);
                            else
                                m = M[r][col];
                            m /= h;
                        }
                        A[s * n + r][j * n + col] =
                            m - a[s][j] * J[j][r][col];
                    }
                }
            }
        }
        std::vector<double> rhs(N, 0.0), delta;
        for (size_t k = 0; k < N; ++k) rhs[k] = -R[k];
        if (!denseSolve(A, rhs, delta) || delta.size() != N) {
            if (!haveJac) {
                out.newtonFailed = true;
                return false;
            }
            haveJac = false;
            continue;
        }
        double norm = 0.0;
        for (int s = 0; s < 3; ++s) {
            for (size_t i = 0; i < n; ++i) {
                out.Y[s][i] += delta[s * n + i];
                const double sc = 1.0 + std::fabs(out.Y[s][i]);
                norm += (delta[s * n + i] / sc) * (delta[s * n + i] / sc);
            }
        }
        if (!allFinite(out.Y[0]) || !allFinite(out.Y[1]) ||
            !allFinite(out.Y[2])) {
            out.newtonFailed = true;
            return false;
        }
        norm = std::sqrt(norm / static_cast<double>(N));
        if (norm < 1e-12) return true;
        if (it > 0 && prevNorm > 0.0 && norm / prevNorm > 0.5) {
            haveJac = false;
        }
        prevNorm = norm;
    }
    out.newtonFailed = true;
    return false;
}

bool runRadau(const std::vector<std::vector<double>>& M, const RhsFn& f,
              double tStart, const std::vector<double>& yStart, double tEnd,
              const OdeNumOptions& opt, const std::vector<EventSpec>& events,
              OdeTrajectory& tr, std::vector<double>& ts,
              std::vector<std::vector<double>>& ys,
              std::vector<DenseStep>& segments, EventState& evState,
              double& t, std::vector<double>& y) {
    const double dir = (tEnd > tStart) ? 1.0 : -1.0;
    const double span = std::fabs(tEnd - tStart);
    const double atol = std::max(opt.atol, 1e-300);
    const double rtol = std::max(opt.rtol, 1e-300);
    const double hMin = opt.hMin > 0.0
                            ? opt.hMin
                            : 10.0 * kEps *
                                  std::max({std::fabs(tStart), std::fabs(tEnd), 1.0});
    const double hMax = opt.hMax > 0.0 ? opt.hMax : 1e300;
    const double sq6 = std::sqrt(6.0);
    const double c[3] = {(4.0 - sq6) / 10.0, (4.0 + sq6) / 10.0, 1.0};

    std::vector<double> fCur;
    if (!f(t, y, fCur) || fCur.size() != y.size() || !allFinite(fCur)) {
        tr.errorCode = "evaluation_failed";
        tr.errorDetail = "right-hand side is undefined at the initial state";
        return false;
    }
    ++tr.rhsEvals;

    double hMag = opt.hInit;
    if (!(hMag > 0.0)) {
        const size_t n = y.size();
        double d0 = 0.0, d1 = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double sc = atol + rtol * std::fabs(y[i]);
            d0 += (y[i] / sc) * (y[i] / sc);
            d1 += (fCur[i] / sc) * (fCur[i] / sc);
        }
        d0 = std::sqrt(d0 / static_cast<double>(n));
        d1 = std::sqrt(d1 / static_cast<double>(n));
        hMag = (d0 < 1e-5 || d1 < 1e-5) ? 1e-4 : 0.01 * d0 / d1;
        if (!std::isfinite(hMag) || hMag <= 0.0) hMag = span * 0.01;
    }
    hMag = std::min(hMag, std::min(hMax, span));
    if (hMag < hMin) hMag = std::min(hMin, span);
    if (!(hMag > 0.0)) hMag = span * 1e-4;

    int attempts = 0;
    while (tr.errorCode.empty() && tr.steps < opt.maxSteps) {
        if (++attempts > opt.maxSteps * 30 + 1000) {
            tr.errorCode = "max_steps_exceeded";
            tr.errorDetail = "step limit reached";
            break;
        }
        const double remaining = std::fabs(tEnd - t);
        if (remaining <= 1e-14 * std::max(1.0, span)) break;
        const double stepMag = std::min(hMag, remaining);
        const bool lastStep = stepMag >= remaining * (1.0 - 1e-14);
        const double tNew = lastStep ? tEnd : t + dir * stepMag;
        const double hFull = tNew - t;
        if (!(std::fabs(hFull) > 0.0)) break;
        const double tMid = t + 0.5 * hFull;
        const double hHalf = tMid - t;

        RadauStepOut coarse, half1, half2;
        bool ok = radauStep(M, f, t, y, hFull, coarse) &&
                  radauStep(M, f, t, y, hHalf, half1) &&
                  radauStep(M, f, tMid, half1.Y[2], hHalf, half2);
        tr.rhsEvals += coarse.rhsEvals + half1.rhsEvals + half2.rhsEvals;
        tr.jacEvals += coarse.jacEvals + half1.jacEvals + half2.jacEvals;
        if (!ok) {
            tr.rejected++;
            hMag *= 0.25;
            if (hMag < hMin) {
                tr.errorCode =
                    (coarse.newtonFailed || half1.newtonFailed ||
                     half2.newtonFailed)
                        ? "newton_not_converged"
                        : "step_size_underflow";
                tr.errorDetail = "Radau iteration failed at t = " +
                                 formatNumber(t);
                break;
            }
            continue;
        }
        const std::vector<double>& yFine = half2.Y[2];
        if (!allFinite(yFine)) {
            tr.rejected++;
            hMag *= 0.25;
            if (hMag < hMin) {
                tr.errorCode = "evaluation_failed";
                tr.errorDetail = "state became non-finite";
                break;
            }
            continue;
        }
        std::vector<double> diff(yFine.size(), 0.0);
        for (size_t i = 0; i < yFine.size(); ++i)
            diff[i] = yFine[i] - coarse.Y[2][i];
        // Order 5: two half steps carry 1/31 of the step-doubling difference.
        const double err = scaledNorm(diff, y, yFine, atol, rtol) / 31.0;
        if (err <= 1.0) {
            const double hUsedMag = std::fabs(hFull);
            DenseStep seg1;
            seg1.lagrange = true;
            seg1.t0 = t;
            seg1.h = hHalf;
            seg1.y0 = y;
            seg1.y1 = half1.Y[2];
            seg1.lt = {t, t + c[0] * hHalf, t + c[1] * hHalf,
                       t + c[2] * hHalf};
            seg1.ly = {y, half1.Y[0], half1.Y[1], half1.Y[2]};
            DenseStep seg2;
            seg2.lagrange = true;
            seg2.t0 = tMid;
            seg2.h = hHalf;
            seg2.y0 = half1.Y[2];
            seg2.y1 = half2.Y[2];
            seg2.lt = {tMid, tMid + c[0] * hHalf, tMid + c[1] * hHalf,
                       tMid + c[2] * hHalf};
            seg2.ly = {half1.Y[2], half2.Y[0], half2.Y[1], half2.Y[2]};
            if (opt.denseOutput || opt.denseSamples > 0) {
                segments.push_back(seg1);
                segments.push_back(seg2);
            }
            bool stopped = false;
            if (opt.events && !events.empty()) {
                bool terminal = false;
                double stopT = 0.0;
                std::vector<double> stopY;
                int stopIdx = -1;
                if (scanEvents(seg1, tMid, half1.Y[2], events, evState, tr,
                               terminal, stopT, stopY, stopIdx)) {
                    t = stopT;
                    y = stopY;
                    stopped = true;
                } else if (scanEvents(seg2, tNew, yFine, events, evState, tr,
                                      terminal, stopT, stopY, stopIdx)) {
                    t = stopT;
                    y = stopY;
                    stopped = true;
                }
            }
            if (!stopped) {
                t = lastStep ? tEnd : tNew;
                y = yFine;
            }
            ++tr.steps;
            ts.push_back(t);
            ys.push_back(y);
            tr.errorEstimate = std::max(tr.errorEstimate, err);
            tr.method = "radau";
            tr.stiff = true;
            if (stopped) break;
            double fac = 5.0;
            if (err > 0.0)
                fac = 0.9 * std::pow(std::max(err, 1e-12), -1.0 / 6.0);
            fac = std::clamp(fac, 0.2, 5.0);
            hMag = std::min(std::max(hUsedMag * fac, hMin), hMax);
            if (lastStep) break;
        } else {
            tr.rejected++;
            double fac = 0.9 * std::pow(std::max(err, 1e-10), -1.0 / 6.0);
            fac = std::clamp(fac, 0.1, 0.5);
            hMag *= fac;
            if (hMag < hMin) {
                tr.errorCode = "step_size_underflow";
                tr.errorDetail = "step size fell below hMin at t = " +
                                 formatNumber(t);
                break;
            }
        }
    }
    if (tr.errorCode.empty() &&
        std::fabs(tEnd - t) > 1e-12 * std::max(1.0, span) &&
        tr.steps >= opt.maxSteps)
        tr.errorCode = "max_steps_exceeded";
    if (!tr.errorCode.empty()) {
        tr.ok = false;
        return false;
    }
    return std::fabs(tEnd - t) <= 1e-12 * std::max(1.0, span) ||
           !tr.eventT.empty();
}

// ------------------------------------------------------------------ DOP853
// Dormand-Prince 8(5,3) pair (12 stages, order 8) with the Hairer error norm.
constexpr double kDop853A[12][12] = {
    {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.05260015195876773, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.0197250569845379, 0.0591751709536137, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.02958758547680685, 0.0, 0.08876275643042054, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.2413651341592667, 0.0, -0.8845494793282861, 0.924834003261792, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.037037037037037035, 0.0, 0.0, 0.17082860872947386, 0.12546768756682242, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.037109375, 0.0, 0.0, 0.17025221101954405, 0.06021653898045596, -0.017578125, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.03709200011850479, 0.0, 0.0, 0.17038392571223998, 0.10726203044637328, -0.015319437748624402, 0.008273789163814023, 0.0, 0.0, 0.0, 0.0, 0.0},
    {0.6241109587160757, 0.0, 0.0, -3.3608926294469414, -0.868219346841726, 27.59209969944671, 20.154067550477894, -43.48988418106996, 0.0, 0.0, 0.0, 0.0},
    {0.47766253643826434, 0.0, 0.0, -2.4881146199716677, -0.590290826836843, 21.230051448181193, 15.279233632882423, -33.28821096898486, -0.020331201708508627, 0.0, 0.0, 0.0},
    {-0.9371424300859873, 0.0, 0.0, 5.186372428844064, 1.0914373489967295, -8.149787010746927, -18.52006565999696, 22.739487099350505, 2.4936055526796523, -3.0467644718982196, 0.0, 0.0},
    {2.273310147516538, 0.0, 0.0, -10.53449546673725, -2.0008720582248625, -17.9589318631188, 27.94888452941996, -2.8589982771350235, -8.87285693353063, 12.360567175794303, 0.6433927460157636, 0.0}};
constexpr double kDop853B[12] = {
    0.054293734116568765, 0.0, 0.0, 0.0, 0.0,
    4.450312892752409, 1.8915178993145003, -5.801203960010585,
    0.3111643669578199, -0.1521609496625161, 0.20136540080403034,
    0.04471061572777259};
constexpr double kDop853C[12] = {
    0.0, 0.05260015195876773, 0.0789002279381516, 0.1183503419072274,
    0.2816496580927726, 0.3333333333333333, 0.25, 0.3076923076923077,
    0.6512820512820513, 0.6, 0.8571428571428571, 1.0};
constexpr double kDop853E3[12] = {
    -0.18980075407240762, 0.0, 0.0, 0.0, 0.0, 4.450312892752409,
    1.8915178993145003, -5.801203960010585, -0.4226823213237919,
    -0.1521609496625161, 0.20136540080403034, 0.02265179219836082};
constexpr double kDop853E5[12] = {
    0.01312004499419488, 0.0, 0.0, 0.0, 0.0, -1.2251564463762044,
    -0.4957589496572502, 1.6643771824549864, -0.35032884874997366,
    0.3341791187130175, 0.08192320648511571, -0.022355307863886294};

bool runDop853(const RhsFn& f, double tStart, const std::vector<double>& yStart,
               double tEnd, const OdeNumOptions& opt,
               const std::vector<EventSpec>& events, OdeTrajectory& tr,
               std::vector<double>& ts, std::vector<std::vector<double>>& ys,
               std::vector<DenseStep>& segments, EventState& evState,
               double& t, std::vector<double>& y) {
    const double dir = (tEnd > tStart) ? 1.0 : -1.0;
    const double span = std::fabs(tEnd - tStart);
    const double atol = std::max(opt.atol, 1e-300);
    const double rtol = std::max(opt.rtol, 1e-300);
    const double hMin = opt.hMin > 0.0
                            ? opt.hMin
                            : 10.0 * kEps *
                                  std::max({std::fabs(tStart), std::fabs(tEnd), 1.0});
    const double hMax = opt.hMax > 0.0 ? opt.hMax : 1e300;
    const size_t n = y.size();

    std::vector<double> k0;
    if (!f(t, y, k0) || k0.size() != n || !allFinite(k0)) {
        tr.errorCode = "evaluation_failed";
        tr.errorDetail = "right-hand side is undefined at the initial state";
        return false;
    }
    ++tr.rhsEvals;

    double hMag = opt.hInit;
    if (!(hMag > 0.0)) {
        double d0 = 0.0, d1 = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double sc = atol + rtol * std::fabs(y[i]);
            d0 += (y[i] / sc) * (y[i] / sc);
            d1 += (k0[i] / sc) * (k0[i] / sc);
        }
        d0 = std::sqrt(d0 / static_cast<double>(n));
        d1 = std::sqrt(d1 / static_cast<double>(n));
        hMag = (d0 < 1e-5 || d1 < 1e-5) ? 1e-6 : 0.01 * d0 / d1;
        if (!std::isfinite(hMag) || hMag <= 0.0) hMag = span * 0.01;
    }
    hMag = std::min(hMag, std::min(hMax, span * 0.1));
    if (hMag < hMin) hMag = std::min(hMin, span);
    if (!(hMag > 0.0)) hMag = span * 0.01;
    double h = hMag * dir;
    auto clampH = [&](double step) {
        double mag = std::fabs(step);
        mag = std::min(mag, hMax);
        if (mag < hMin) mag = hMin;
        return mag * dir;
    };

    int attempts = 0;
    double prevErr = 1e-4;
    while (tr.steps < opt.maxSteps) {
        if (++attempts > opt.maxSteps * 25 + 1000) {
            tr.errorCode = "max_steps_exceeded";
            tr.errorDetail = "step limit reached";
            break;
        }
        const double remaining = tEnd - t;
        if (std::fabs(remaining) <= 1e-14 * std::max(1.0, span)) break;
        if (std::fabs(h) > std::fabs(remaining)) h = remaining;
        const bool lastStep =
            std::fabs(h) >= std::fabs(remaining) * (1.0 - 1e-14);
        std::vector<std::vector<double>> k(12);
        k[0] = k0;
        bool stageOk = true;
        for (int s = 1; s < 12 && stageOk; ++s) {
            std::vector<double> yy = y;
            for (int j = 0; j < s; ++j) {
                const double a = kDop853A[s][j];
                if (a == 0.0) continue;
                for (size_t i = 0; i < n; ++i) yy[i] += h * a * k[j][i];
            }
            ++tr.rhsEvals;
            std::vector<double> ks;
            if (!f(t + kDop853C[s] * h, yy, ks) || ks.size() != n ||
                !allFinite(ks)) {
                stageOk = false;
                break;
            }
            k[s] = std::move(ks);
        }
        if (!stageOk) {
            h *= 0.25;
            ++tr.rejected;
            if (std::fabs(h) < hMin) {
                tr.errorCode = "evaluation_failed";
                tr.errorDetail = "right-hand side became undefined";
                break;
            }
            continue;
        }
        std::vector<double> yNew = y;
        for (int j = 0; j < 12; ++j) {
            const double b = kDop853B[j];
            if (b == 0.0) continue;
            for (size_t i = 0; i < n; ++i) yNew[i] += h * b * k[j][i];
        }
        if (!allFinite(yNew)) {
            h *= 0.25;
            ++tr.rejected;
            if (std::fabs(h) < hMin) {
                tr.errorCode = "evaluation_failed";
                tr.errorDetail = "state became non-finite";
                break;
            }
            continue;
        }
        ++tr.rhsEvals;
        std::vector<double> k12;
        if (!f(t + h, yNew, k12) || k12.size() != n || !allFinite(k12)) {
            h *= 0.25;
            ++tr.rejected;
            if (std::fabs(h) < hMin) {
                tr.errorCode = "evaluation_failed";
                tr.errorDetail = "right-hand side became undefined";
                break;
            }
            continue;
        }
        // Hairer error norm combining the 8th/5th and 3rd-order weights.
        double err5sq = 0.0, err3sq = 0.0;
        for (size_t i = 0; i < n; ++i) {
            double e5 = 0.0, e3 = 0.0;
            for (int j = 0; j < 12; ++j) {
                e5 += kDop853E5[j] * k[j][i];
                e3 += kDop853E3[j] * k[j][i];
            }
            const double scale =
                atol + rtol * std::max(std::fabs(y[i]), std::fabs(yNew[i]));
            const double sc = std::max(scale, 1e-300);
            err5sq += (e5 / sc) * (e5 / sc);
            err3sq += (e3 / sc) * (e3 / sc);
        }
        double err = 0.0;
        if (err5sq > 0.0 || err3sq > 0.0) {
            const double denom = err5sq + 0.01 * err3sq;
            err = std::fabs(h) * err5sq /
                  std::sqrt(std::max(denom, 1e-300) *
                            static_cast<double>(n));
        }
        if (err <= 1.0) {
            const double hUsed = h;
            std::vector<double> yOld = y;
            double tOld = t;
            t = lastStep ? tEnd : t + h;
            y = yNew;
            ++tr.steps;
            ts.push_back(t);
            ys.push_back(y);
            DenseStep seg;
            seg.hermite = true;
            seg.t0 = tOld;
            seg.h = hUsed;
            seg.y0 = yOld;
            seg.y1 = y;
            seg.f0 = k[0];
            seg.f1 = k12;
            if (opt.denseOutput || opt.denseSamples > 0) segments.push_back(seg);
            if (opt.events && !events.empty()) {
                bool terminal = false;
                double stopT = 0.0;
                std::vector<double> stopY;
                int stopIdx = -1;
                if (scanEvents(seg, t, y, events, evState, tr, terminal, stopT,
                               stopY, stopIdx)) {
                    t = stopT;
                    y = stopY;
                    if (!ts.empty()) ts.pop_back();
                    if (!ys.empty()) ys.pop_back();
                    ts.push_back(t);
                    ys.push_back(y);
                    break;
                }
            }
            tr.errorEstimate = std::max(tr.errorEstimate, err);
            tr.method = "dop853";
            double fac = 5.0;
            if (err > 0.0)
                fac = 0.9 * std::pow(err, -1.0 / 8.0) *
                      std::pow(std::max(prevErr, 1e-10), 0.0);
            fac = std::clamp(fac, 0.2, 5.0);
            prevErr = std::max(err, 1e-10);
            h = clampH(hUsed * fac);
            k0 = k12; // FSAL
            if (lastStep) break;
        } else {
            ++tr.rejected;
            double fac = 0.9 * std::pow(std::max(err, 1e-10), -1.0 / 8.0);
            fac = std::clamp(fac, 0.1, 0.5);
            prevErr = std::max(err, 1e-10);
            h = clampH(h * fac);
            if (std::fabs(h) <= hMin * 1.01) {
                tr.errorCode = "step_size_underflow";
                tr.errorDetail = "step size fell below hMin at t = " +
                                 formatNumber(t);
                break;
            }
        }
    }
    if (tr.errorCode.empty() && tr.steps >= opt.maxSteps &&
        std::fabs(tEnd - t) > 1e-12 * std::max(1.0, span)) {
        tr.errorCode = "max_steps_exceeded";
        tr.errorDetail = "step limit reached";
    }
    if (!tr.errorCode.empty()) {
        tr.ok = false;
        return false;
    }
    return std::fabs(tEnd - t) <= 1e-12 * std::max(1.0, span) ||
           !tr.eventT.empty();
}

} // namespace

bool denseSolve(std::vector<std::vector<double>> A, std::vector<double> b,
                std::vector<double>& x) {
    const int n = static_cast<int>(A.size());
    if (n == 0 || (int)b.size() != n) return false;
    for (int i = 0; i < n; ++i)
        if ((int)A[i].size() != n) return false;
    for (int col = 0; col < n; ++col) {
        int piv = col;
        double best = std::fabs(A[col][col]);
        for (int r = col + 1; r < n; ++r) {
            const double v = std::fabs(A[r][col]);
            if (v > best) {
                best = v;
                piv = r;
            }
        }
        if (best < 1e-300 || !std::isfinite(best)) return false;
        if (piv != col) {
            std::swap(A[piv], A[col]);
            std::swap(b[piv], b[col]);
        }
        for (int r = col + 1; r < n; ++r) {
            const double factor = A[r][col] / A[col][col];
            if (factor == 0.0) continue;
            for (int c = col; c < n; ++c) A[r][c] -= factor * A[col][c];
            b[r] -= factor * b[col];
        }
    }
    x.assign(n, 0.0);
    for (int i = n - 1; i >= 0; --i) {
        double s = b[i];
        for (int j = i + 1; j < n; ++j) s -= A[i][j] * x[j];
        x[i] = s / A[i][i];
        if (!std::isfinite(x[i])) return false;
    }
    return true;
}

OdeTrajectory integrateOde(const RhsFn& f, double t0, const std::vector<double>& y0,
                           double tEnd, const OdeNumOptions& opt,
                           const std::vector<EventSpec>& events) {
    OdeTrajectory tr;
    if (!f || y0.empty()) {
        tr.errorCode = "invalid_problem";
        tr.errorDetail = "empty state or missing right-hand side";
        return tr;
    }
    if (!std::isfinite(t0) || !std::isfinite(tEnd) || t0 == tEnd) {
        if (t0 == tEnd && allFinite(y0)) {
            tr.ok = true;
            tr.t = {t0};
            tr.y = {y0};
            return tr;
        }
        tr.errorCode = "bad_interval";
        tr.errorDetail = "the integration interval is not finite";
        return tr;
    }
    const double direction = (tEnd > t0) ? 1.0 : -1.0;
    const double span = std::fabs(tEnd - t0);
    const double atol = std::max(opt.atol, 1e-300);
    const double rtol = std::max(opt.rtol, 1e-300);
    const double hMin = opt.hMin > 0.0 ? opt.hMin
                                       : 10.0 * kEps * std::max({std::fabs(t0),
                                                                 std::fabs(tEnd), 1.0});
    const double hMax = opt.hMax > 0.0 ? opt.hMax : 1e300;
    const bool autoMode = opt.method.empty() || opt.method == "auto";
    const bool explicitOnly = opt.method == "dopri5";
    const bool highOrderExplicit = opt.method == "dop853";
    const bool radauOnly = opt.method == "radau";
    const bool implicitOnly =
        opt.method == "bdf" || opt.method == "bdf2" || opt.method == "stiff";
    if (!autoMode && !explicitOnly && !highOrderExplicit && !radauOnly &&
        !implicitOnly) {
        tr.errorCode = "bad_arguments";
        tr.errorDetail = "unknown ODE method: " + opt.method;
        return tr;
    }

    std::vector<double> y = y0;
    double t = t0;
    std::vector<double> f0;
    if (!f(t, y, f0) || f0.size() != y.size() || !allFinite(f0)) {
        tr.errorCode = "evaluation_failed";
        tr.errorDetail = "right-hand side is undefined at the initial point";
        return tr;
    }
    ++tr.rhsEvals;

    // Radau IIA: dedicated stiff ODE path (M = identity).
    if (radauOnly) {
        std::vector<double> ts{t};
        std::vector<std::vector<double>> ys{y};
        std::vector<DenseStep> segments;
        EventState evState;
        runRadau(std::vector<std::vector<double>>{}, f, t0, y0, tEnd, opt,
                 events, tr, ts, ys, segments, evState, t, y);
        if (tr.errorCode.empty()) tr.ok = true;
        tr.t = ts;
        tr.y = ys;
        if (!tr.ok) return tr;
        fillDenseSamples(tr, segments, opt.denseSamples);
        return tr;
    }
    // DOP853 handles ultra-tight tolerances; "auto" picks it below 1e-10.
    if (highOrderExplicit || (autoMode && rtol < 1e-10)) {
        std::vector<double> ts{t};
        std::vector<std::vector<double>> ys{y};
        std::vector<DenseStep> segments;
        EventState evState;
        const int rejectedBefore = tr.rejected;
        const bool dopOk =
            runDop853(f, t0, y0, tEnd, opt, events, tr, ts, ys, segments,
                      evState, t, y);
        if (!dopOk && autoMode &&
            (tr.errorCode == "step_size_underflow" ||
             tr.rejected - rejectedBefore >= 6)) {
            // A stiff problem can defeat the explicit 8th-order method even
            // at tight tolerances; resume from the last accepted state with
            // the implicit Radau solver.
            tr.errorCode.clear();
            tr.errorDetail.clear();
            tr.ok = false;
            tr.stiff = true;
            tr.method = "radau";
            // The explicit attempt already spent the shared step budget on
            // rejected/undersized steps; the implicit restart gets its own.
            tr.steps = 0;
            runRadau(std::vector<std::vector<double>>{}, f, t, y, tEnd, opt,
                     events, tr, ts, ys, segments, evState, t, y);
        }
        if (tr.errorCode.empty()) tr.ok = true;
        tr.t = ts;
        tr.y = ys;
        if (!tr.ok) return tr;
        fillDenseSamples(tr, segments, opt.denseSamples);
        return tr;
    }

    double hMag = opt.hInit;
    if (!(hMag > 0.0)) {
        const size_t n = y.size();
        double d0 = 0.0, d1 = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double sc = atol + rtol * std::fabs(y[i]);
            d0 += (y[i] / sc) * (y[i] / sc);
            d1 += (f0[i] / sc) * (f0[i] / sc);
        }
        d0 = std::sqrt(d0 / static_cast<double>(n));
        d1 = std::sqrt(d1 / static_cast<double>(n));
        hMag = (d0 < 1e-5 || d1 < 1e-5) ? 1e-6 : 0.01 * d0 / d1;
        if (!std::isfinite(hMag) || hMag <= 0.0) hMag = span * 0.01;
    }
    hMag = std::min(hMag, std::min(hMax, span * 0.1));
    if (hMag < hMin) hMag = std::min(hMin, span);
    if (!(hMag > 0.0)) hMag = span * 0.01;
    double h = hMag * direction;
    auto clampH = [&](double step) {
        double mag = std::fabs(step);
        mag = std::min(mag, hMax);
        if (mag < hMin) mag = hMin;
        return mag * direction;
    };

    tr.method = (autoMode || explicitOnly) ? "dopri5" : "bdf";
    tr.stiff = implicitOnly;
    std::vector<double> ts{t};
    std::vector<std::vector<double>> ys{y};
    std::vector<DenseStep> segments;
    EventState evState;
    bool needBdf = implicitOnly;
    bool switchedToBdf = implicitOnly;

    if (!implicitOnly) {
        double prevErr = 1e-4;
        std::vector<double> k1 = f0;
        int attempts = 0;
        int consecutiveRejects = 0;
        int stiffSteps = 0;
        while (tr.steps < opt.maxSteps) {
            if (++attempts > opt.maxSteps * 20 + 1000) {
                tr.errorCode = "max_steps_exceeded";
                tr.errorDetail = "step limit reached";
                break;
            }
            const double remaining = tEnd - t;
            if (std::fabs(remaining) <= 1e-14 * std::max(1.0, span)) break;
            if (std::fabs(h) > std::fabs(remaining)) h = remaining;
            const bool lastStep =
                std::fabs(h) >= std::fabs(remaining) * (1.0 - 1e-14);

            const size_t n = y.size();
            std::vector<double> k2, k3, k4, k5, k6, k7;
            auto stage = [&](double c, const std::vector<double>& base,
                             const std::vector<std::pair<double, int>>& terms,
                             std::vector<double>& out) -> bool {
                std::vector<double> yy = base;
                const std::vector<double>* ks[7] = {&k1, &k2, &k3, &k4,
                                                    &k5, &k6, nullptr};
                for (const auto& term : terms) {
                    const std::vector<double>& kk = *ks[term.second];
                    for (size_t i = 0; i < n; ++i)
                        yy[i] += h * term.first * kk[i];
                }
                ++tr.rhsEvals;
                return f(t + c * h, yy, out) && out.size() == n && allFinite(out);
            };
            bool stageOk =
                stage(1.0 / 5.0, y, {{1.0 / 5.0, 0}}, k2) &&
                stage(3.0 / 10.0, y,
                      {{3.0 / 40.0, 0}, {9.0 / 40.0, 1}}, k3) &&
                stage(4.0 / 5.0, y,
                      {{44.0 / 45.0, 0}, {-56.0 / 15.0, 1}, {32.0 / 9.0, 2}},
                      k4) &&
                stage(8.0 / 9.0, y,
                      {{19372.0 / 6561.0, 0}, {-25360.0 / 2187.0, 1},
                       {64448.0 / 6561.0, 2}, {-212.0 / 729.0, 3}},
                      k5) &&
                stage(1.0, y,
                      {{9017.0 / 3168.0, 0}, {-355.0 / 33.0, 1},
                       {46732.0 / 5247.0, 2}, {49.0 / 176.0, 3},
                       {-5103.0 / 18656.0, 4}},
                      k6);
            if (!stageOk) {
                h *= 0.25;
                ++tr.rejected;
                ++consecutiveRejects;
                if (std::fabs(h) < hMin) {
                    tr.errorCode = "evaluation_failed";
                    tr.errorDetail = "right-hand side became undefined";
                    break;
                }
                continue;
            }
            std::vector<double> yNew(n, 0.0);
            const double b1 = 35.0 / 384.0, b3 = 500.0 / 1113.0,
                         b4 = 125.0 / 192.0, b5 = -2187.0 / 6784.0,
                         b6 = 11.0 / 84.0;
            for (size_t i = 0; i < n; ++i) {
                yNew[i] = y[i] + h * (b1 * k1[i] + b3 * k3[i] + b4 * k4[i] +
                                      b5 * k5[i] + b6 * k6[i]);
            }
            if (!allFinite(yNew)) {
                h *= 0.25;
                ++tr.rejected;
                if (std::fabs(h) < hMin) {
                    tr.errorCode = "evaluation_failed";
                    tr.errorDetail = "state became non-finite";
                    break;
                }
                continue;
            }
            ++tr.rhsEvals;
            if (!f(t + h, yNew, k7) || k7.size() != n || !allFinite(k7)) {
                h *= 0.25;
                ++tr.rejected;
                ++consecutiveRejects;
                if (std::fabs(h) < hMin) {
                    tr.errorCode = "evaluation_failed";
                    tr.errorDetail = "right-hand side became undefined";
                    break;
                }
                continue;
            }
            const double e1 = 71.0 / 57600.0, e3 = -71.0 / 16695.0,
                         e4 = 71.0 / 1920.0, e5 = -17253.0 / 339200.0,
                         e6 = 22.0 / 525.0, e7 = -1.0 / 40.0;
            std::vector<double> errVec(n, 0.0);
            for (size_t i = 0; i < n; ++i) {
                errVec[i] = h * (e1 * k1[i] + e3 * k3[i] + e4 * k4[i] +
                                 e5 * k5[i] + e6 * k6[i] + e7 * k7[i]);
            }
            const double err = scaledNorm(errVec, y, yNew, atol, rtol);
            if (err <= 1.0) {
                const double hUsed = h;
                std::vector<double> yOld = y;
                double tOld = t;
                t = lastStep ? tEnd : t + h;
                y = yNew;
                ++tr.steps;
                ts.push_back(t);
                ys.push_back(y);
                DenseStep seg;
                seg.hermite = false;
                seg.t0 = tOld;
                seg.h = hUsed;
                seg.y0 = yOld;
                seg.y1 = y;
                seg.k = {k1, k2, k3, k4, k5, k6, k7};
                if (opt.denseOutput || opt.denseSamples > 0) segments.push_back(seg);
                if (opt.events && !events.empty()) {
                    bool terminal = false;
                    double stopT = 0.0;
                    std::vector<double> stopY;
                    int stopIdx = -1;
                    if (scanEvents(seg, t, y, events, evState, tr, terminal,
                                   stopT, stopY, stopIdx)) {
                        t = stopT;
                        y = stopY;
                        if (!ts.empty()) ts.pop_back();
                        if (!ys.empty()) ys.pop_back();
                        ts.push_back(t);
                        ys.push_back(y);
                        break;
                    }
                }
                tr.errorEstimate = std::max(tr.errorEstimate, err);
                tr.method = "dopri5";
                if (autoMode) {
                    std::vector<double> yStage6 = yOld;
                    const double a61 = 9017.0 / 3168.0, a62 = -355.0 / 33.0,
                                 a63 = 46732.0 / 5247.0, a64 = 49.0 / 176.0,
                                 a65 = -5103.0 / 18656.0;
                    for (size_t i = 0; i < n; ++i) {
                        yStage6[i] += hUsed * (a61 * k1[i] + a62 * k2[i] +
                                               a63 * k3[i] + a64 * k4[i] +
                                               a65 * k5[i]);
                    }
                    double dfNorm = 0.0, dyNorm = 0.0;
                    for (size_t i = 0; i < n; ++i) {
                        const double df = k7[i] - k6[i];
                        const double dy = y[i] - yStage6[i];
                        dfNorm += df * df;
                        dyNorm += dy * dy;
                    }
                    const double lambda =
                        dyNorm > 1e-300 ? std::sqrt(dfNorm / dyNorm) : 0.0;
                    const bool stiffStep =
                        std::isfinite(lambda) &&
                        std::fabs(hUsed) * lambda > 1.5;
                    if (stiffStep) {
                        ++stiffSteps;
                    } else {
                        stiffSteps = 0;
                    }
                    if (stiffSteps >= 15) {
                        switchedToBdf = true;
                        tr.stiff = true;
                        needBdf = true;
                        break;
                    }
                }
                consecutiveRejects = 0;
                const double fac = nextDopriFactor(err, prevErr, false);
                prevErr = std::max(err, 1e-10);
                h = clampH(hUsed * fac);
                if (lastStep) break;
                k1 = k7; // FSAL
            } else {
                ++tr.rejected;
                ++consecutiveRejects;
                const double fac = nextDopriFactor(err, prevErr, true);
                prevErr = std::max(err, 1e-10);
                h = clampH(h * fac);
                if (std::fabs(h) <= hMin * 1.01) {
                    if (autoMode && consecutiveRejects >= 3) {
                        switchedToBdf = true;
                        tr.stiff = true;
                        needBdf = true;
                        break;
                    }
                    tr.errorCode = "step_size_underflow";
                    tr.errorDetail = "step size fell below hMin at t = " +
                                     formatNumber(t);
                    break;
                }
                if (autoMode && consecutiveRejects >= 6) {
                    switchedToBdf = true;
                    tr.stiff = true;
                    needBdf = true;
                    break;
                }
            }
        }
        if (tr.errorCode.empty() && !needBdf &&
            tr.steps >= opt.maxSteps &&
            std::fabs(tEnd - t) > 1e-12 * std::max(1.0, span)) {
            tr.errorCode = "max_steps_exceeded";
            tr.errorDetail = "step limit reached";
        }
    }

    if (needBdf && tr.errorCode.empty() && switchedToBdf) {
        // Continue from the current accepted state; the BDF history starts
        // afresh so a large step-ratio jump from explicit RK cannot hurt the
        // variable-step BDF formulas.
        runBdf(std::vector<std::vector<double>>{}, f, t, y, tEnd, opt, events,
               tr, ts, ys, segments, evState, t, y);
    }

    if (tr.errorCode.empty()) tr.ok = true;
    tr.t = ts;
    tr.y = ys;
    if (!tr.ok) return tr;
    fillDenseSamples(tr, segments, opt.denseSamples);
    return tr;
}

OdeTrajectory integrateDae(const std::vector<std::vector<double>>& M, const RhsFn& f,
                           double t0, const std::vector<double>& y0, double tEnd,
                           const OdeNumOptions& opt,
                           const std::vector<EventSpec>& events) {
    OdeTrajectory tr;
    if (!f || y0.empty() || M.empty()) {
        tr.errorCode = "invalid_problem";
        tr.errorDetail = "a DAE needs a non-empty mass matrix and state";
        return tr;
    }
    const size_t n = y0.size();
    if (M.size() != n) {
        tr.errorCode = "bad_mass_matrix";
        tr.errorDetail = "mass matrix dimension does not match the state";
        return tr;
    }
    for (const auto& row : M)
        if (row.size() != n) {
            tr.errorCode = "bad_mass_matrix";
            tr.errorDetail = "mass matrix is not square";
            return tr;
        }
    const bool daeRadau = opt.method == "radau";
    if (!opt.method.empty() && opt.method != "auto" && opt.method != "bdf" &&
        opt.method != "bdf2" && opt.method != "stiff" && !daeRadau) {
        tr.errorCode = "bad_arguments";
        tr.errorDetail = "unknown DAE method: " + opt.method;
        return tr;
    }
    if (!std::isfinite(t0) || !std::isfinite(tEnd)) {
        tr.errorCode = "bad_interval";
        tr.errorDetail = "the integration interval is not finite";
        return tr;
    }
    if (t0 == tEnd) {
        tr.ok = true;
        tr.t = {t0};
        tr.y = {y0};
        tr.method = "bdf";
        tr.stiff = true;
        return tr;
    }

    // Project inconsistent initial values with a coupled Newton solve on all
    // algebraic rows (zero rows of M) of M y' = f(t, y).
    std::vector<double> y = y0;
    std::vector<size_t> algRows;
    for (size_t i = 0; i < n; ++i) {
        bool zeroRow = true;
        for (size_t j = 0; j < n; ++j) {
            if (std::fabs(M[i][j]) > 1e-14) zeroRow = false;
        }
        if (zeroRow) algRows.push_back(i);
    }
    if (!algRows.empty()) {
        std::vector<size_t> unknownCols;
        for (size_t j = 0; j < n; ++j) {
            bool zeroCol = true;
            for (size_t i = 0; i < n; ++i) {
                if (std::fabs(M[i][j]) > 1e-14) zeroCol = false;
            }
            if (zeroCol) unknownCols.push_back(j);
        }
        if (unknownCols.size() != algRows.size()) {
            unknownCols = algRows;
        }
        const size_t r = algRows.size();
        bool ok = false;
        for (int it = 0; it < 30; ++it) {
            std::vector<double> fv;
            if (!f(t0, y, fv) || fv.size() != n) break;
            std::vector<double> F(r, 0.0);
            double worst = 0.0;
            for (size_t a = 0; a < r; ++a) {
                if (!std::isfinite(fv[algRows[a]])) { worst = std::numeric_limits<double>::quiet_NaN(); break; }
                F[a] = fv[algRows[a]];
                worst = std::max(worst, std::fabs(F[a]));
            }
            if (!std::isfinite(worst)) break;
            if (worst < 1e-11) {
                ok = true;
                break;
            }
            std::vector<std::vector<double>> J(r, std::vector<double>(r, 0.0));
            bool jacOk = true;
            for (size_t k = 0; k < r; ++k) {
                const size_t col = unknownCols[k];
                const double delta =
                    std::sqrt(kEps) * std::max(std::fabs(y[col]), 1.0);
                std::vector<double> yp = y;
                yp[col] += delta;
                std::vector<double> fp;
                if (!f(t0, yp, fp) || fp.size() != n) { jacOk = false; break; }
                for (size_t a = 0; a < r; ++a) {
                    if (!std::isfinite(fp[algRows[a]])) { jacOk = false; break; }
                    J[a][k] = (fp[algRows[a]] - F[a]) / delta;
                }
                if (!jacOk) break;
            }
            if (!jacOk) break;
            std::vector<double> rhs(r, 0.0), step;
            for (size_t a = 0; a < r; ++a) rhs[a] = -F[a];
            if (!denseSolve(J, rhs, step) || step.size() != r) break;
            for (size_t k = 0; k < r; ++k) y[unknownCols[k]] += step[k];
            bool finite = true;
            for (double v : y)
                if (!std::isfinite(v)) finite = false;
            if (!finite) break;
        }
        if (!ok) {
            tr.errorCode = "inconsistent_initial_condition";
            tr.errorDetail = "algebraic constraint is not satisfied at t0";
            return tr;
        }
    }

    double t = t0;
    tr.method = daeRadau ? "radau" : "bdf";
    tr.stiff = true;
    std::vector<double> ts{t};
    std::vector<std::vector<double>> ys{y};
    std::vector<DenseStep> segments;
    EventState evState;
    if (daeRadau)
        runRadau(M, f, t0, y, tEnd, opt, events, tr, ts, ys, segments,
                 evState, t, y);
    else
        runBdf(M, f, t0, y, tEnd, opt, events, tr, ts, ys, segments, evState, t,
               y);
    if (tr.errorCode.empty()) tr.ok = true;
    tr.t = ts;
    tr.y = ys;
    if (!tr.ok) return tr;
    fillDenseSamples(tr, segments, opt.denseSamples);
    return tr;
}

bool integrateSymbolicRhs(const Ex& rhs, const std::string& x, const std::string& y,
                          int order, double x0, const std::vector<double>& y0,
                          double xEnd, OdeTrajectory& out, const OdeNumOptions& opt) {
    if (!rhs || order < 1 || (int)y0.size() != order) {
        out = OdeTrajectory{};
        out.errorCode = "invalid_problem";
        return false;
    }
    Ex compiled = substitute(rhs, y, Sym("__z0"));
    for (int k = 1; k < order; ++k) {
        compiled = substituteSubexpr(compiled, Deriv(Sym(y), x, k),
                                     Sym("__z" + std::to_string(k)));
    }
    std::vector<std::string> syms;
    collectSymbols(compiled, syms);
    for (const auto& s : syms)
        if (s.rfind("__z", 0) == 0) {
            const int idx = std::atoi(s.c_str() + 3);
            if (idx < 0 || idx >= order) {
                out = OdeTrajectory{};
                out.errorCode = "unsupported_derivative";
                return false;
            }
        }
    PreparedReal program(compiled);
    if (!program.ok()) {
        out = OdeTrajectory{};
        out.errorCode = "evaluation_failed";
        out.errorDetail = "could not compile the right-hand side";
        return false;
    }
    RhsFn f = [&](double t, const std::vector<double>& z, std::vector<double>& dz) {
        dz.assign(order, 0.0);
        for (int k = 0; k + 1 < order; ++k) dz[k] = z[k + 1];
        program.set(x, t);
        for (int k = 0; k < order; ++k) program.set("__z" + std::to_string(k), z[k]);
        bool ok = false;
        const double v = program.eval(&ok);
        if (!ok || !std::isfinite(v)) return false;
        dz[order - 1] = v;
        return true;
    };
    out = integrateOde(f, x0, y0, xEnd, opt);
    return out.ok;
}

bool symbolicRhsResidual(const Ex& rhs, const std::string& var, const std::string& y,
                         int order, double xv, const std::vector<double>& state,
                         double& residual) {
    if (!rhs || order < 1 || (int)state.size() < order) return false;
    Ex compiled = substitute(rhs, y, Sym("__z0"));
    for (int k = 1; k < order; ++k)
        compiled = substituteSubexpr(compiled, Deriv(Sym(y), var, k),
                                     Sym("__z" + std::to_string(k)));
    PreparedReal program(compiled);
    if (!program.ok()) return false;
    program.set(var, xv);
    for (int k = 0; k < order; ++k) program.set("__z" + std::to_string(k), state[k]);
    bool ok = false;
    const double v = program.eval(&ok);
    if (!ok || !std::isfinite(v)) return false;
    residual = v;
    return true;
}

} // namespace numeric
} // namespace ode
