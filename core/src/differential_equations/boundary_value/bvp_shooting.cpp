// infinit — advanced boundary value problems: nonlinear shooting workbench.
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

// ---------------------------------------------------------------- shooting
Result bvpShooting(const TopicRequest& req) {
    Result r;
    baseId(r, "bvp_shooting", "x");
    SecondOrderData d;
    if (!readSecondOrderData(req, r, d)) return r;

    numeric::OdeNumOptions baseOpt;
    baseOpt.method = "dopri5";
    baseOpt.events = false;
    baseOpt.maxSteps = 100000;

    struct ShootValue {
        bool ok = false;
        double y = 0.0, p = 0.0, f = 0.0;
    };
    auto integrateAt = [&](double s, double rtol, double atol, int samples,
                           numeric::OdeTrajectory* save,
                           double lambda = 1.0) -> ShootValue {
        numeric::OdeNumOptions opt = baseOpt;
        opt.rtol = rtol;
        opt.atol = atol;
        opt.denseSamples = samples;
        numeric::OdeTrajectory tr;
        ShootValue out;
        Ex rhsUsed = (lambda == 1.0) ? d.rhs : Mul(numEx(lambda), d.rhs);
        if (!numeric::integrateSymbolicRhs(rhsUsed, "x", d.dep, 2, d.a,
                                           {d.ya, s}, d.b, tr, opt) ||
            !tr.ok || tr.y.empty() || tr.y.back().size() < 2)
            return out;
        const double yb = tr.y.back()[0], pb = tr.y.back()[1];
        if (!std::isfinite(yb) || !std::isfinite(pb)) return out;
        out.ok = true;
        out.y = yb;
        out.p = pb;
        out.f = d.alpha2 * yb + d.beta2 * pb - d.gamma2;
        if (save) *save = std::move(tr);
        return out;
    };

    const double span = d.b - d.a;
    double guess = 0.0;
    if (std::fabs(d.beta2) < 1e-15) {
        guess = (d.gamma2 / d.alpha2 - d.ya) / span;
    } else if (std::fabs(d.alpha2) < 1e-15) {
        guess = d.gamma2 / d.beta2;
    }
    if (!std::isfinite(guess)) guess = 0.0;

    int iterations = 0;
    std::string method = "Newton shooting";

    // Damped Newton root solve of the boundary residual for one homotopy
    // parameter lambda (rhs is scaled by lambda).
    auto newtonAt = [&](double startS, double lambda, double& sOut,
                        double& fOut) -> bool {
        double cur = startS;
        ShootValue v = integrateAt(cur, 1e-9, 1e-11, 0, nullptr, lambda);
        if (!v.ok) return false;
        double fv = v.f;
        const double tol =
            1e-7 * (1.0 + std::fabs(d.gamma2) +
                    std::fabs(d.alpha2 * v.y) + std::fabs(d.beta2 * v.p));
        if (std::fabs(fv) <= tol) {
            sOut = cur;
            fOut = fv;
            return true;
        }
        double prevS = cur, prevF = fv;
        bool havePrev = false;
        for (int it = 0; it < 25; ++it) {
            ++iterations;
            double ds = 1e-6 * std::max(1.0, std::fabs(cur));
            double dsUsed = ds;
            ShootValue pert =
                integrateAt(cur + ds, 1e-9, 1e-11, 0, nullptr, lambda);
            if (!pert.ok) {
                dsUsed = -ds;
                pert = integrateAt(cur - ds, 1e-9, 1e-11, 0, nullptr, lambda);
            }
            if (!pert.ok) return false;
            double slope = (pert.f - fv) / dsUsed;
            if (!std::isfinite(slope) || std::fabs(slope) < 1e-13) {
                if (havePrev && std::fabs(fv - prevF) > 1e-14) {
                    slope = (fv - prevF) / (cur - prevS);
                } else {
                    return false;
                }
            }
            double step = fv / slope;
            if (!std::isfinite(step)) return false;
            const double maxStep = 10.0 * std::max(1.0, std::fabs(cur));
            if (std::fabs(step) > maxStep)
                step = step > 0 ? maxStep : -maxStep;
            bool accepted = false;
            ShootValue cand;
            double candS = cur;
            for (int ls = 0; ls < 12; ++ls) {
                candS = cur - step;
                cand = integrateAt(candS, 1e-9, 1e-11, 0, nullptr, lambda);
                if (!cand.ok) {
                    step *= 0.5;
                    continue;
                }
                if (std::fabs(cand.f) < std::fabs(fv) ||
                    std::fabs(cand.f) <= tol) {
                    accepted = true;
                    break;
                }
                step *= 0.5;
            }
            if (!accepted) return false;
            prevS = cur;
            prevF = fv;
            havePrev = true;
            cur = candS;
            fv = cand.f;
            if (std::fabs(fv) <= tol) {
                sOut = cur;
                fOut = fv;
                return true;
            }
        }
        return false;
    };

    // Homotopy continuation from y'' = 0 to the full RHS, warm-starting each
    // Newton solve with the previous slope and adapting the lambda step.
    auto runContinuation = [&](double& sOut, double& fOut) -> bool {
        const double denom = d.alpha2 * span + d.beta2;
        double p0 = guess;
        if (std::fabs(denom) > 1e-15)
            p0 = (d.gamma2 - d.alpha2 * d.ya) / denom;
        if (!std::isfinite(p0)) p0 = guess;
        double curS = p0, curF = 0.0;
        ShootValue base = integrateAt(curS, 1e-9, 1e-11, 0, nullptr, 0.0);
        if (!base.ok) return false;
        double lam = 0.0;
        double dlam = 0.25;
        while (lam < 1.0 - 1e-12) {
            const double next = std::min(1.0, lam + dlam);
            double ns = curS, nf = 0.0;
            if (newtonAt(curS, next, ns, nf)) {
                lam = next;
                curS = ns;
                curF = nf;
                if (dlam < 0.5) dlam = std::min(0.5, dlam * 1.5);
            } else {
                dlam *= 0.5;
                if (dlam < 1e-4) return false;
            }
        }
        sOut = curS;
        fOut = curF;
        return true;
    };

    ShootValue best = integrateAt(guess, 1e-9, 1e-11, 0, nullptr);
    if (!best.ok) {
        // Try a couple of neutral fallbacks before giving up.
        for (double alt : {0.0, 1.0, -1.0}) {
            best = integrateAt(alt, 1e-9, 1e-11, 0, nullptr);
            if (best.ok) {
                guess = alt;
                break;
            }
        }
    }

    double s = guess;
    double fval = 0.0;
    double rootTol = 0.0;
    bool converged = false;
    if (best.ok) {
        fval = best.f;
        rootTol =
            1e-7 * (1.0 + std::fabs(d.gamma2) +
                    std::fabs(d.alpha2 * best.y) + std::fabs(d.beta2 * best.p));
        converged = std::fabs(fval) <= rootTol;
    } else {
        double cs = 0.0, cf = 0.0;
        if (runContinuation(cs, cf)) {
            s = cs;
            fval = cf;
            converged = true;
            method = "Continuation shooting (homotopy + damped Newton)";
        } else {
            failCode(r, "evaluation_failed");
            r.errorDetail =
                "the shooting ODE could not be integrated from the left endpoint";
            return r;
        }
    }
    double sPrev = s, fPrev = fval;
    bool havePrev = false;
    bool haveBracket = false;
    double lo = 0.0, hi = 0.0, flo = 0.0, fhi = 0.0;
    auto rememberBracket = [&](double x1, double f1, double x2, double f2) {
        if (!std::isfinite(f1) || !std::isfinite(f2)) return;
        if ((f1 < 0.0) != (f2 < 0.0)) {
            lo = std::min(x1, x2);
            hi = std::max(x1, x2);
            flo = (x1 < x2) ? f1 : f2;
            fhi = (x1 < x2) ? f2 : f1;
            haveBracket = true;
        }
    };
    for (int it = 0; it < 25 && !converged; ++it) {
        ++iterations;
        double ds = 1e-6 * std::max(1.0, std::fabs(s));
        double dsUsed = ds;
        ShootValue pert = integrateAt(s + ds, 1e-9, 1e-11, 0, nullptr);
        if (!pert.ok) {
            dsUsed = -ds;
            pert = integrateAt(s - ds, 1e-9, 1e-11, 0, nullptr);
        }
        if (!pert.ok) break;
        double slope = (pert.f - fval) / dsUsed;
        if (!std::isfinite(slope) || std::fabs(slope) < 1e-13) {
            if (havePrev && std::fabs(fval - fPrev) > 1e-14) {
                slope = (fval - fPrev) / (s - sPrev);
            } else {
                break;
            }
        }
        double step = fval / slope;
        if (!std::isfinite(step)) break;
        const double maxStep = 10.0 * std::max(1.0, std::fabs(s));
        if (std::fabs(step) > maxStep) step = step > 0 ? maxStep : -maxStep;
        rememberBracket(s, fval, s + dsUsed, pert.f);
        bool accepted = false;
        ShootValue cand;
        double candS = s;
        for (int ls = 0; ls < 12; ++ls) {
            candS = s - step;
            cand = integrateAt(candS, 1e-9, 1e-11, 0, nullptr);
            if (!cand.ok) { step *= 0.5; continue; }
            rememberBracket(s, fval, candS, cand.f);
            if (std::fabs(cand.f) < std::fabs(fval) || std::fabs(cand.f) <= rootTol) {
                accepted = true;
                break;
            }
            step *= 0.5;
        }
        if (!accepted) break;
        sPrev = s;
        fPrev = fval;
        havePrev = true;
        s = candS;
        fval = cand.f;
        if (std::fabs(fval) <= rootTol) converged = true;
    }

    auto evalResidual = [&](double x, double& out) -> bool {
        ShootValue v = integrateAt(x, 1e-9, 1e-11, 0, nullptr);
        if (!v.ok) return false;
        out = v.f;
        return true;
    };

    if (!converged) {
        method = "Brent bracket shooting";
        if (!haveBracket) {
            // Expand around the best point until the residual changes sign.
            ShootValue base = integrateAt(s, 1e-9, 1e-11, 0, nullptr);
            if (!base.ok) {
                failCode(r, "evaluation_failed");
                return r;
            }
            fval = base.f;
            double step = std::max(1.0, std::fabs(s) * 0.1);
            for (int k = 0; k < 24 && !haveBracket; ++k) {
                for (int sign : {1, -1}) {
                    const double cand = s + (sign > 0 ? 1.0 : -1.0) * step;
                    double fc = 0.0;
                    if (evalResidual(cand, fc)) {
                        rememberBracket(s, fval, cand, fc);
                        if (haveBracket) break;
                    }
                }
                step *= 2.0;
                if (step > 1e12) break;
            }
        }
        if (haveBracket) {
            const double xtol = 1e-9 * std::max(1.0, std::fabs(lo) + std::fabs(hi));
            double a = lo, b = hi, fa = flo, fb = fhi;
            double c = a, fc = fa, dstep = b - a, e = dstep;
            bool brentOk = false;
            double root = b;
            for (int it = 0; it < 80; ++it) {
                ++iterations;
                if ((fb > 0.0 && fc > 0.0) || (fb < 0.0 && fc < 0.0)) {
                    c = a;
                    fc = fa;
                    dstep = e = b - a;
                }
                if (std::fabs(fc) < std::fabs(fb)) {
                    a = b; b = c; c = a;
                    fa = fb; fb = fc; fc = fa;
                }
                const double tol = 2.0 * 2.220446049250313e-16 * std::fabs(b) + 0.5 * xtol;
                const double mid = 0.5 * (c - b);
                if (std::fabs(mid) <= tol || std::fabs(fb) <= rootTol) {
                    root = b;
                    brentOk = true;
                    break;
                }
                if (std::fabs(e) >= tol && std::fabs(fa) > std::fabs(fb)) {
                    const double srat = fb / fa;
                    double p = 0.0, q = 0.0;
                    if (a == c) {
                        p = 2.0 * mid * srat;
                        q = 1.0 - srat;
                    } else {
                        q = fa / fc;
                        const double rrat = fb / fc;
                        p = srat * (2.0 * mid * q * (q - rrat) -
                                    (b - a) * (rrat - 1.0));
                        q = (q - 1.0) * (rrat - 1.0) * (srat - 1.0);
                    }
                    if (p > 0.0) q = -q;
                    p = std::fabs(p);
                    const double min1 = 3.0 * mid * q - std::fabs(tol * q);
                    const double min2 = std::fabs(e * q);
                    if (2.0 * p < (min1 < min2 ? min1 : min2)) {
                        e = dstep;
                        dstep = p / q;
                    } else {
                        dstep = mid;
                        e = mid;
                    }
                } else {
                    dstep = mid;
                    e = mid;
                }
                a = b;
                fa = fb;
                if (std::fabs(dstep) > tol)
                    b += dstep;
                else
                    b += (mid > 0.0 ? tol : -tol);
                double nf = 0.0;
                if (!evalResidual(b, nf)) break;
                fb = nf;
                if (std::fabs(fb) <= rootTol) {
                    root = b;
                    brentOk = true;
                    break;
                }
            }
            if (brentOk) {
                s = root;
                fval = 0.0;
                ShootValue rootVal = integrateAt(s, 1e-9, 1e-11, 0, nullptr);
                if (rootVal.ok) fval = rootVal.f;
                converged = true;
            }
        }
    }
    if (!converged) {
        double cs = 0.0, cf = 0.0;
        if (runContinuation(cs, cf)) {
            s = cs;
            fval = cf;
            converged = true;
            method = "Continuation shooting (homotopy + damped Newton)";
        }
    }
    if (!converged) {
        failCode(r, "newton_not_converged");
        r.errorDetail = "the shooting slope iteration did not reach the right boundary condition";
        return r;
    }

    numeric::OdeTrajectory tr;
    ShootValue finalVal = integrateAt(s, 1e-10, 1e-12, 200, &tr);
    if (!finalVal.ok || tr.sampleY.empty()) {
        failCode(r, "evaluation_failed");
        return r;
    }
    numeric::OdeTrajectory loose;
    ShootValue looseVal = integrateAt(s, 1e-6, 1e-8, 200, &loose);
    if (!looseVal.ok || loose.sampleY.size() != tr.sampleY.size()) {
        loose = tr;
    }

    const int ns = (int)tr.sampleY.size();
    const double hs = (d.b - d.a) / std::max(1, ns - 1);
    double residual = 0.0;
    double rhsScale = 1.0;
    for (int i = 2; i + 2 < ns; ++i) {
        const double ypp =
            (-tr.sampleY[i + 2][0] + 16.0 * tr.sampleY[i + 1][0] -
             30.0 * tr.sampleY[i][0] + 16.0 * tr.sampleY[i - 1][0] -
             tr.sampleY[i - 2][0]) /
            (12.0 * hs * hs);
        double rhsVal = 0.0;
        if (!numeric::symbolicRhsResidual(d.rhs, "x", d.dep, 2, tr.sampleT[i],
                                          {tr.sampleY[i][0], tr.sampleY[i][1]},
                                          rhsVal)) {
            failCode(r, "evaluation_failed");
            return r;
        }
        rhsScale = std::max(rhsScale, std::fabs(rhsVal));
        residual = std::max(residual, std::fabs(ypp - rhsVal));
    }
    double convDiff = 0.0;
    double maxY = 1.0;
    for (int i = 0; i < ns; ++i) {
        maxY = std::max(maxY, std::fabs(tr.sampleY[i][0]));
        convDiff = std::max(convDiff,
                            std::fabs(tr.sampleY[i][0] - loose.sampleY[i][0]));
    }
    const double bcResidual = std::fabs(finalVal.f);
    const double bcTol =
        (1e-6 + 2e-4 * hs * hs) *
        (1.0 + std::fabs(d.gamma2) + std::fabs(d.alpha2 * finalVal.y) +
         std::fabs(d.beta2 * finalVal.p));
    const bool bcOk = bcResidual <= bcTol;
    const bool residualOk = std::isfinite(residual) &&
                            residual < 1e-4 * rhsScale;
    const bool convergedOk = convDiff < 1e-4 * maxY;

    std::ostringstream table;
    table << "i\tx\ty\n";
    const int stride = std::max(1, (ns - 1) / 20);
    for (int i = 0; i < ns; i += stride)
        table << i << "\t" << numStr(tr.sampleT[i]) << "\t"
              << numStr(tr.sampleY[i][0]) << "\n";
    if ((ns - 1) % stride != 0)
        table << ns - 1 << "\t" << numStr(tr.sampleT.back()) << "\t"
              << numStr(tr.sampleY.back()[0]) << "\n";

    r.functions.push_back("equation: y'' = " + toPlain(d.rhs));
    r.functions.push_back("boundary conditions: " + secondOrderBcText(d));
    r.functions.push_back("method: " + method);
    r.functions.push_back("shooting slope: y'(" + numStr(d.a) + ") = " +
                          numStr(s, 10));
    r.functions.push_back("iterations = " + std::to_string(iterations));
    r.functions.push_back("boundary-condition residual = " +
                          numStr(bcResidual, 3));
    r.functions.push_back("max ODE residual = " + numStr(residual, 3));
    const int midIdx = ns / 2;
    r.value = numEx(tr.sampleY[midIdx][0]);
    r.solution = Sym("y(x) on the shooting grid (numerical)");
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "The boundary value problem is solved by shooting with an "
                    "adaptive DOPRI5 initial-value solver; the reported checks "
                    "sample the equation and boundary residual.";

    addStep(r, "step.title.set_up_the_shooting_problem",
            Sym("y'' = " + toPlain(d.rhs) + ",  " + secondOrderBcText(d)));
    addStep(r, "step.title.integrate_the_initial_value_problem",
            Sym("y' = z,  z' = " + toPlain(d.rhs) +
                ",  y(" + numStr(d.a) + ") = " + numStr(d.ya) +
                ",  z(" + numStr(d.a) + ") = s"));
    addStep(r, "step.title.find_the_shooting_slope",
            Sym("alpha2*y(b;s) + beta2*y'(b;s) - gamma2 = 0  =>  s = " +
                numStr(s, 10)));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());
    addStep(r, "step.title.verify_the_shooting_solution",
            Sym("max |y'' - f| = " + numStr(residual, 3) +
                ",  boundary residual = " + numStr(bcResidual, 3)));

    addCheck(r, "check.the_boundary_conditions_hold", bcOk, "", "",
             "max boundary residual = " + numStr(bcResidual, 3));
    addCheck(r, "check.the_discrete_residual_is_small", residualOk, "", "",
             "max ODE residual = " + numStr(residual, 3));
    addCheck(r, "check.the_solution_converges", convergedOk, "", "",
             "difference between rtol 1e-6 and 1e-10 = " +
                 numStr(convDiff, 3));
    return r;
}

}  // namespace

Result bvpShootingTopic(const TopicRequest& req) { return bvpShooting(req); }

}  // namespace ode
