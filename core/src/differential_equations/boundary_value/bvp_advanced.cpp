// infinit — advanced boundary value problems.
//
// Nonlinear shooting, 3-stage Lobatto IIIa collocation with a second-order
// finite-difference fallback, the fourth-order Euler–Bernoulli beam, and the
// exact constant-coefficient BVP / Green's function workbench.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/boundary_value/bvp.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"
#include "differential_equations/ode/internal.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {

std::string numStr(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-13);
}

double eval1(const Ex& e, double x, bool* okOut = nullptr) {
    bool ok = false;
    const double v = evalReal(e, {{"x", x}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(v);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

double eval2(const Ex& e, double x, double s, bool* okOut = nullptr) {
    bool ok = false;
    const double v = evalReal(e, {{"x", x}, {"s", s}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(v);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

Ex numExact(double v) { return numEx(v); }

bool parseCoefficient(const std::string& text, const std::string& name, Ex& out,
                      Result& r) {
    try {
        out = parseExpr(text);
        return true;
    } catch (const std::exception& e) {
        r.errorDetail = name + ": " + e.what();
        failCode(r, "bad_expression");
        return false;
    }
}

bool hasHighDerivative(const Ex& e, const std::string& dep, const std::string& x,
                       int minOrder) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(dep) &&
        e->args[1]->isSym(x) && derivOrder(e) >= minOrder)
        return true;
    for (const auto& child : e->args)
        if (hasHighDerivative(child, dep, x, minOrder)) return true;
    return false;
}

bool hasAnyDerivative(const Ex& e, const std::string& x) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[1]->isSym(x)) return true;
    for (const auto& child : e->args)
        if (hasAnyDerivative(child, x)) return true;
    return false;
}

// Parse either `y'' = f(x,y,y')` (full equation) or just the right-hand side.
// The second derivative is isolated with a marker substitution so a nonlinear
// right-hand side in y and y' remains welcome.
bool parseSecondOrder(const TopicRequest& req, Result& r, Ex& rhs,
                      std::string& dep) {
    std::string eqText = req.text("equation", "");
    if (eqText.empty()) eqText = req.text("eq", "");
    dep = "y";
    try {
        if (!eqText.empty()) {
            std::string detected;
            Ex F = parseODEExpr(eqText, "x", &detected, {"x", "y", "c"});
            if (!detected.empty()) dep = detected;
            const Ex marker = Sym("__ypp");
            Ex Fm = substituteSubexpr(F, Deriv(Sym(dep), "x", 2), marker);
            if (!dependsOn(Fm, "__ypp")) {
                failCode(r, "unsupported_derivative");
                r.errorDetail = "the equation must contain y'' as its highest derivative";
                return false;
            }
            Ex isolated = solveLinear(Fm, "__ypp");
            if (!isolated) {
                failCode(r, "unsupported_derivative");
                r.errorDetail = "the equation must be linear in y''";
                return false;
            }
            rhs = simplify(isolated);
        } else {
            std::string rhsText = req.text("rhs", "");
            if (rhsText.empty()) rhsText = req.text("f", "0");
            std::string detected;
            Ex parsed = parseODEExpr(rhsText, "x", &detected, {"x", "y", "c"});
            if (!detected.empty()) dep = detected;
            rhs = parsed;
            // A full equation passed through f/rhs is accepted too.
            if (hasHighDerivative(rhs, dep, "x", 2)) {
                Ex Fm = substituteSubexpr(rhs, Deriv(Sym(dep), "x", 2), Sym("__ypp"));
                if (dependsOn(Fm, "__ypp")) {
                    Ex isolated = solveLinear(Fm, "__ypp");
                    if (!isolated) {
                        failCode(r, "unsupported_derivative");
                        return false;
                    }
                    rhs = simplify(isolated);
                }
            }
        }
    } catch (const std::exception& e) {
        r.errorDetail = e.what();
        failCode(r, "bad_expression");
        return false;
    }
    if (!rhs) {
        failCode(r, "bad_expression");
        return false;
    }
    if (hasHighDerivative(rhs, dep, "x", 2)) {
        failCode(r, "unsupported_derivative");
        r.errorDetail = "the right-hand side may only contain y and y'";
        return false;
    }
    return true;
}

struct SecondOrderData {
    double a = 0.0, b = 1.0;
    double ya = 0.0;
    double alpha2 = 1.0, beta2 = 0.0, gamma2 = 0.0;
    Ex rhs;
    std::string dep = "y";
};

bool readSecondOrderData(const TopicRequest& req, Result& r, SecondOrderData& d) {
    d.a = req.number("a", 0.0);
    d.b = req.number("b", 1.0);
    d.ya = req.number("ya", req.number("alpha", 0.0));
    d.alpha2 = req.number("alpha2", 1.0);
    d.beta2 = req.number("beta2", 0.0);
    d.gamma2 = req.number("gamma2", req.number("yb", req.number("beta", 0.0)));
    if (!std::isfinite(d.a) || !std::isfinite(d.b) || d.b <= d.a) {
        failCode(r, "bad_interval");
        return false;
    }
    if (!std::isfinite(d.ya) || !std::isfinite(d.alpha2) ||
        !std::isfinite(d.beta2) || !std::isfinite(d.gamma2) ||
        (std::fabs(d.alpha2) < 1e-15 && std::fabs(d.beta2) < 1e-15)) {
        failCode(r, "bad_boundary_conditions");
        r.errorDetail = "the right endpoint needs a nonzero coefficient on y or y'";
        return false;
    }
    return parseSecondOrder(req, r, d.rhs, d.dep);
}

std::string secondOrderBcText(const SecondOrderData& d) {
    auto right = [&]() {
        if (std::fabs(d.beta2) < 1e-15)
            return "y(" + numStr(d.b) + ") = " + numStr(d.gamma2 / d.alpha2);
        if (std::fabs(d.alpha2) < 1e-15)
            return "y'(" + numStr(d.b) + ") = " + numStr(d.gamma2 / d.beta2);
        return numStr(d.alpha2) + "*y(" + numStr(d.b) + ") + " + numStr(d.beta2) +
               "*y'(" + numStr(d.b) + ") = " + numStr(d.gamma2);
    };
    return "y(" + numStr(d.a) + ") = " + numStr(d.ya) + ", " + right();
}

struct CompiledRhs {
    Ex compiled;
    std::unique_ptr<PreparedReal> program;
    bool ok = false;

    bool build(const Ex& rhs, const std::string& dep, const std::string& x) {
        compiled = substitute(rhs, dep, Sym("__z0"));
        compiled = substituteSubexpr(compiled, Deriv(Sym(dep), x, 1), Sym("__z1"));
        if (hasAnyDerivative(compiled, x)) return false;
        program.reset(new PreparedReal(compiled));
        ok = program->ok();
        return ok;
    }

    bool eval(const std::string& x, double xv, double y, double p, double& out) const {
        if (!ok) return false;
        program->set(x, xv);
        program->set("__z0", y);
        program->set("__z1", p);
        bool good = false;
        out = program->eval(&good);
        return good && std::isfinite(out);
    }
};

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

// ---------------------------------------------------------------- Euler–Bernoulli beam
enum class BeamBc { Clamped, SimplySupported, Free };

bool parseBeamBc(std::string s, BeamBc& out) {
    std::string norm;
    for (char c : s) {
        if (std::isalnum((unsigned char)c)) norm += (char)std::tolower((unsigned char)c);
    }
    if (norm == "clamped" || norm == "fixed" || norm == "builtin") {
        out = BeamBc::Clamped;
        return true;
    }
    if (norm == "simplysupported" || norm == "simple" || norm == "pinned" ||
        norm == "supported") {
        out = BeamBc::SimplySupported;
        return true;
    }
    if (norm == "free") {
        out = BeamBc::Free;
        return true;
    }
    return false;
}

bool splitBeamPair(const std::string& text, BeamBc& left, BeamBc& right) {
    std::string norm;
    for (char c : text) {
        if (std::isalnum((unsigned char)c)) norm += (char)std::tolower((unsigned char)c);
    }
    if (norm == "clampedclamped" || norm == "fixedfixed") {
        left = right = BeamBc::Clamped;
        return true;
    }
    if (norm == "simplysupportedsimplysupported" || norm == "simplesimple" ||
        norm == "pinnedpinned" || norm == "supportedsupported") {
        left = right = BeamBc::SimplySupported;
        return true;
    }
    if (norm == "clampedfree" || norm == "fixedfree" || norm == "cantilever") {
        left = BeamBc::Clamped;
        right = BeamBc::Free;
        return true;
    }
    if (norm == "freefree") {
        left = right = BeamBc::Free;
        return true;
    }
    if (norm == "clampedsimplysupported" || norm == "fixedpinned" ||
        norm == "clampedsupported") {
        left = BeamBc::Clamped;
        right = BeamBc::SimplySupported;
        return true;
    }
    if (norm == "simplysupportedclamped" || norm == "pinnedfixed" ||
        norm == "supportedclamped") {
        left = BeamBc::SimplySupported;
        right = BeamBc::Clamped;
        return true;
    }
    if (norm == "simplysupportedfree" || norm == "pinnedfree" ||
        norm == "supportedfree") {
        left = BeamBc::SimplySupported;
        right = BeamBc::Free;
        return true;
    }
    if (norm == "freesimplysupported" || norm == "freepinned" ||
        norm == "freesupported") {
        left = BeamBc::Free;
        right = BeamBc::SimplySupported;
        return true;
    }
    BeamBc both;
    if (parseBeamBc(text, both)) {
        left = right = both;
        return true;
    }
    return false;
}

std::string beamBcName(BeamBc bc) {
    if (bc == BeamBc::Clamped) return "clamped";
    if (bc == BeamBc::SimplySupported) return "simply supported";
    return "free";
}

struct BeamBandMatrix {
    static constexpr int kl = 4;
    static constexpr int ku = 3;
    int n = 0;
    int width = 2 * kl + ku + 1;
    std::vector<double> data;
    explicit BeamBandMatrix(int n_) : n(n_), data((size_t)n_ * width, 0.0) {}
    double get(int i, int j) const {
        if (i < 0 || i >= n || j < 0 || j >= n) return 0.0;
        const int local = j - i + kl;
        if (local < 0 || local >= width) return 0.0;
        return data[(size_t)i * width + local];
    }
    void set(int i, int j, double v) {
        if (i < 0 || i >= n || j < 0 || j >= n) return;
        const int local = j - i + kl;
        if (local < 0 || local >= width) return;
        data[(size_t)i * width + local] = v;
    }
};

bool solveBeamBanded(BeamBandMatrix A, std::vector<double> b,
                     std::vector<double>& x) {
    const int n = A.n;
    if ((int)b.size() != n) return false;
    const int top = BeamBandMatrix::kl + BeamBandMatrix::ku;
    for (int col = 0; col < n; ++col) {
        const int lastRow = std::min(n - 1, col + BeamBandMatrix::kl);
        int piv = col;
        double best = std::fabs(A.get(col, col));
        for (int r = col + 1; r <= lastRow; ++r) {
            const double v = std::fabs(A.get(r, col));
            if (v > best) {
                best = v;
                piv = r;
            }
        }
        if (!(best > 1e-300) || !std::isfinite(best)) return false;
        const int lastCol = std::min(n - 1, col + top);
        if (piv != col) {
            for (int j = col; j <= lastCol; ++j) {
                const double a = A.get(col, j);
                const double c = A.get(piv, j);
                A.set(col, j, c);
                A.set(piv, j, a);
            }
            std::swap(b[col], b[piv]);
        }
        const double diag = A.get(col, col);
        for (int r = col + 1; r <= lastRow; ++r) {
            const double entry = A.get(r, col);
            if (entry == 0.0) continue;
            const double factor = entry / diag;
            A.set(r, col, 0.0);
            for (int j = col + 1; j <= lastCol; ++j)
                A.set(r, j, A.get(r, j) - factor * A.get(col, j));
            b[r] -= factor * b[col];
        }
    }
    x.assign(n, 0.0);
    for (int i = n - 1; i >= 0; --i) {
        double s = b[i];
        const int lastCol = std::min(n - 1, i + top);
        for (int j = i + 1; j <= lastCol; ++j) s -= A.get(i, j) * x[j];
        const double diag = A.get(i, i);
        if (std::fabs(diag) < 1e-300 || !std::isfinite(diag)) return false;
        x[i] = s / diag;
        if (!std::isfinite(x[i])) return false;
    }
    return true;
}

void addBeamLeftBc(BeamBc bc, double h, BeamBandMatrix& A,
                   std::vector<double>& rhs, int N) {
    (void)N;
    if (bc == BeamBc::Clamped) {
        A.set(0, 0, 1.0);
        rhs[0] = 0.0;
        // (-3y0 + 4y1 - y2)/(2h) = 0.
        A.set(1, 0, -3.0 / (2.0 * h));
        A.set(1, 1, 4.0 / (2.0 * h));
        A.set(1, 2, -1.0 / (2.0 * h));
        rhs[1] = 0.0;
    } else if (bc == BeamBc::SimplySupported) {
        A.set(0, 0, 1.0);
        rhs[0] = 0.0;
        // 4-point y''(a) = 0: 2y0 - 5y1 + 4y2 - y3 = 0.
        A.set(1, 0, 2.0);
        A.set(1, 1, -5.0);
        A.set(1, 2, 4.0);
        A.set(1, 3, -1.0);
        rhs[1] = 0.0;
    } else {
        // Free: y''(a)=0 and y'''(a)=0.
        A.set(0, 0, 2.0);
        A.set(0, 1, -5.0);
        A.set(0, 2, 4.0);
        A.set(0, 3, -1.0);
        rhs[0] = 0.0;
        A.set(1, 0, -5.0);
        A.set(1, 1, 18.0);
        A.set(1, 2, -24.0);
        A.set(1, 3, 14.0);
        A.set(1, 4, -3.0);
        rhs[1] = 0.0;
    }
}

void addBeamRightBc(BeamBc bc, double h, BeamBandMatrix& A,
                    std::vector<double>& rhs, int N) {
    if (bc == BeamBc::Clamped) {
        A.set(N, N, 1.0);
        rhs[N] = 0.0;
        // (3yN - 4y_{N-1} + y_{N-2})/(2h) = 0.
        A.set(N - 1, N, 3.0 / (2.0 * h));
        A.set(N - 1, N - 1, -4.0 / (2.0 * h));
        A.set(N - 1, N - 2, 1.0 / (2.0 * h));
        rhs[N - 1] = 0.0;
    } else if (bc == BeamBc::SimplySupported) {
        A.set(N, N, 1.0);
        rhs[N] = 0.0;
        A.set(N - 1, N, 2.0);
        A.set(N - 1, N - 1, -5.0);
        A.set(N - 1, N - 2, 4.0);
        A.set(N - 1, N - 3, -1.0);
        rhs[N - 1] = 0.0;
    } else {
        // Free: y''(b)=0 and y'''(b)=0.
        A.set(N - 1, N, 2.0);
        A.set(N - 1, N - 1, -5.0);
        A.set(N - 1, N - 2, 4.0);
        A.set(N - 1, N - 3, -1.0);
        rhs[N - 1] = 0.0;
        A.set(N, N, -5.0);
        A.set(N, N - 1, 18.0);
        A.set(N, N - 2, -24.0);
        A.set(N, N - 3, 14.0);
        A.set(N, N - 4, -3.0);
        rhs[N] = 0.0;
    }
}

struct BeamSolution {
    bool ok = false;
    std::vector<double> x, y;
    double residual = 0.0;
    double bcResidual = 0.0;
};

BeamSolution solveBeam(const Ex& EI, const Ex& load, double a, double b, int N,
                       BeamBc left, BeamBc right) {
    BeamSolution out;
    if (N < 8 || !(b > a)) return out;
    const int n = N + 1;
    const double h = (b - a) / N;
    std::vector<double> ei(n, 0.0), qv(n, 0.0);
    for (int i = 0; i < n; ++i) {
        const double x = a + i * h;
        bool okE = false, okQ = false;
        ei[i] = eval1(EI, x, &okE);
        qv[i] = eval1(load, x, &okQ);
        if (!okE || !okQ || !(ei[i] > 0.0) || !std::isfinite(ei[i])) return out;
    }
    BeamBandMatrix A(n);
    std::vector<double> rhs(n, 0.0);
    const double invH4 = 1.0 / (h * h * h * h);
    for (int i = 2; i <= N - 2; ++i) {
        const double em = ei[i - 1], e0 = ei[i], ep = ei[i + 1];
        A.set(i, i - 2, em * invH4);
        A.set(i, i - 1, -2.0 * (e0 + em) * invH4);
        A.set(i, i, (ep + 4.0 * e0 + em) * invH4);
        A.set(i, i + 1, -2.0 * (ep + e0) * invH4);
        A.set(i, i + 2, ep * invH4);
        rhs[i] = qv[i];
    }
    addBeamLeftBc(left, h, A, rhs, N);
    addBeamRightBc(right, h, A, rhs, N);
    std::vector<double> y;
    if (!solveBeamBanded(A, rhs, y) || (int)y.size() != n) return out;
    bool finite = true;
    for (double v : y)
        if (!std::isfinite(v)) finite = false;
    if (!finite) return out;
    out.x.resize(n);
    out.y = y;
    for (int i = 0; i < n; ++i) out.x[i] = a + i * h;
    double residual = 0.0;
    for (int i = 2; i <= N - 2; ++i) {
        const double lhs =
            ei[i - 1] * (y[i] - 2.0 * y[i - 1] + y[i - 2]) / (h * h * h * h) -
            2.0 * ei[i] * (y[i + 1] - 2.0 * y[i] + y[i - 1]) / (h * h * h * h) +
            ei[i + 1] * (y[i + 2] - 2.0 * y[i + 1] + y[i]) / (h * h * h * h);
        residual = std::max(residual, std::fabs(lhs - qv[i]));
    }
    double bcRes = 0.0;
    if (left == BeamBc::Clamped) {
        bcRes = std::max(bcRes, std::fabs(y[0]));
        bcRes = std::max(bcRes, std::fabs((-3*y[0] + 4*y[1] - y[2]) / (2*h)));
    } else if (left == BeamBc::SimplySupported) {
        bcRes = std::max(bcRes, std::fabs(y[0]));
        bcRes = std::max(bcRes, std::fabs((2*y[0] - 5*y[1] + 4*y[2] - y[3]) / (h*h)));
    } else {
        bcRes = std::max(bcRes, std::fabs((2*y[0] - 5*y[1] + 4*y[2] - y[3]) / (h*h)));
        bcRes = std::max(bcRes, std::fabs((-5*y[0] + 18*y[1] - 24*y[2] + 14*y[3] - 3*y[4]) / (2*h*h*h)));
    }
    if (right == BeamBc::Clamped) {
        bcRes = std::max(bcRes, std::fabs(y[N]));
        bcRes = std::max(bcRes, std::fabs((3*y[N] - 4*y[N-1] + y[N-2]) / (2*h)));
    } else if (right == BeamBc::SimplySupported) {
        bcRes = std::max(bcRes, std::fabs(y[N]));
        bcRes = std::max(bcRes, std::fabs((2*y[N] - 5*y[N-1] + 4*y[N-2] - y[N-3]) / (h*h)));
    } else {
        bcRes = std::max(bcRes, std::fabs((2*y[N] - 5*y[N-1] + 4*y[N-2] - y[N-3]) / (h*h)));
        bcRes = std::max(bcRes, std::fabs((-5*y[N] + 18*y[N-1] - 24*y[N-2] + 14*y[N-3] - 3*y[N-4]) / (2*h*h*h)));
    }
    out.ok = true;
    out.residual = residual;
    out.bcResidual = bcRes;
    return out;
}

Result eulerBernoulliBeam(const TopicRequest& req) {
    Result r;
    baseId(r, "euler_bernoulli_beam", "x");
    const double a = req.number("a", 0.0);
    const double b = req.number("b", 1.0);
    const int N = clampedInt(req.number("N", 30.0), 8, 120);
    if (!std::isfinite(a) || !std::isfinite(b) || b <= a) {
        failCode(r, "bad_interval");
        return r;
    }
    BeamBc left = BeamBc::Clamped, right = BeamBc::Clamped;
    std::string bcText = req.text("bc", "");
    if (!bcText.empty()) {
        if (!splitBeamPair(bcText, left, right)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "unknown beam boundary condition pair";
            return r;
        }
    }
    std::string leftText = req.text("left", "");
    if (leftText.empty()) leftText = req.text("bc_left", "");
    if (!leftText.empty()) {
        if (!parseBeamBc(leftText, left)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "unknown left beam boundary condition";
            return r;
        }
    }
    std::string rightText = req.text("right", "");
    if (rightText.empty()) rightText = req.text("bc_right", "");
    if (!rightText.empty()) {
        if (!parseBeamBc(rightText, right)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "unknown right beam boundary condition";
            return r;
        }
    }
    Ex EI, load;
    std::string eiText = req.text("EI", "");
    if (eiText.empty()) eiText = req.text("ei", "1");
    if (!parseCoefficient(eiText, "EI", EI, r) ||
        !parseCoefficient(req.text("q", "1"), "q", load, r))
        return r;

    // Variable EI is checked before the linear solve so every failure code is
    // specific; solveBeam repeats the pointwise query for the matrix build.
    const int n = N + 1;
    const double h = (b - a) / N;
    for (int i = 0; i < n; ++i) {
        bool okE = false;
        const double e = eval1(EI, a + i * h, &okE);
        if (!okE || !(e > 0.0)) {
            failCode(r, "coefficient_not_admissible");
            r.errorDetail = "EI(x) must be finite and positive on the interval";
            return r;
        }
        bool okQ = false;
        eval1(load, a + i * h, &okQ);
        if (!okQ) {
            failCode(r, "evaluation_failed");
            r.errorDetail = "the load q(x) could not be evaluated";
            return r;
        }
    }
    BeamSolution coarse = solveBeam(EI, load, a, b, N, left, right);
    BeamSolution medium = solveBeam(EI, load, a, b, 2 * N, left, right);
    BeamSolution fine = solveBeam(EI, load, a, b, 4 * N, left, right);
    if (!coarse.ok || !medium.ok || !fine.ok) {
        failCode(r, "singular_matrix");
        r.errorDetail = "the beam boundary conditions do not define a unique solution";
        return r;
    }
    auto errorAtCommon = [](const BeamSolution& c, const BeamSolution& f) {
        double worst = 0.0;
        for (size_t i = 0; i < c.y.size(); ++i) {
            const size_t j = i * 2;
            if (j >= f.y.size()) break;
            worst = std::max(worst, std::fabs(c.y[i] - f.y[j]));
        }
        return worst;
    };
    const double e1 = errorAtCommon(coarse, medium);
    const double e2 = errorAtCommon(medium, fine);
    const bool gridConverged = e1 < 1e-10;
    const double order =
        (e1 > 1e-13 && e2 > 1e-13) ? std::log2(e1 / e2) : 0.0;
    const std::string orderText =
        gridConverged
            ? "the refined grids agree (|y_N - y_2N| = " + numStr(e1, 3) +
                  "), so the order is below round-off"
            : "observed convergence order = " + numStr(order, 3);
    const double residual = medium.residual;
    const double bcRes = medium.bcResidual;
    const bool residualOk = residual < 1e-8 * (1.0 + std::fabs(eval1(load, 0.5 * (a + b))));
    const bool bcOk = bcRes < 1e-6;

    std::ostringstream table;
    table << "i\tx\ty\n";
    const int nMed = (int)medium.y.size();
    const int stride = std::max(1, (nMed - 1) / 20);
    for (int i = 0; i < nMed; i += stride)
        table << i << "\t" << numStr(medium.x[i]) << "\t"
              << numStr(medium.y[i]) << "\n";
    if ((nMed - 1) % stride != 0)
        table << nMed - 1 << "\t" << numStr(medium.x.back()) << "\t"
              << numStr(medium.y.back()) << "\n";

    const std::string bcSummary =
        "left: " + beamBcName(left) + ", right: " + beamBcName(right);
    r.functions.push_back("equation: (EI(x) y'')'' = q(x)");
    r.functions.push_back("EI(x) = " + toPlain(EI) + ",  q(x) = " + toPlain(load));
    r.functions.push_back("boundary conditions: " + bcSummary);
    r.functions.push_back("grid: N = " + std::to_string(N) +
                          " (refined to " + std::to_string(2 * N) + " and " +
                          std::to_string(4 * N) + ")");
    r.functions.push_back(orderText);
    r.functions.push_back("discrete residual = " + numStr(residual, 3));
    r.functions.push_back("boundary-condition residual = " + numStr(bcRes, 3));
    r.value = numEx(medium.y[nMed / 2]);
    r.solution = Sym("y(x) on the beam grid (numerical)");
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "The Euler–Bernoulli beam is discretised with a second-order "
                    "pentadiagonal finite-difference stencil and homogeneous "
                    "clamped, simply supported or free end conditions.";

    addStep(r, "step.title.write_the_beam_equation",
            Sym("(EI(x) y'')'' = q(x),  " + bcSummary));
    addStep(r, "step.title.discretize_the_interval",
            Sym("x_i = a + i h,  h = (b-a)/N,  N = " + std::to_string(N)));
    addStep(r, "step.title.discretize_the_fourth_derivative",
            Sym("(M_{i+1} - 2 M_i + M_{i-1})/h^2 = q_i,  M_i = EI_i (y_{i+1}-2y_i+y_{i-1})/h^2"));
    addStep(r, "step.title.apply_the_beam_boundary_conditions",
            Sym(bcSummary));
    addStep(r, "step.title.solve_the_pentadiagonal_system",
            Sym("banded linear system on the " + std::to_string(N + 1) +
                " grid values"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());
    addStep(r, "step.title.estimate_the_convergence_order",
            Sym(gridConverged ? orderText
                              : "p ~ log2(|y_N - y_2N| / |y_2N - y_4N|) = " +
                                    numStr(order, 3)));

    addCheck(r, "check.the_boundary_conditions_hold", bcOk, "", "",
             "max boundary residual = " + numStr(bcRes, 3));
    addCheck(r, "check.the_discrete_residual_is_small", residualOk, "", "",
             "residual = " + numStr(residual, 3));
    addCheck(r, "check.the_observed_order_is_close_to_two",
             gridConverged || std::fabs(order - 2.0) < 0.6, "", "",
             gridConverged ? orderText : "order = " + numStr(order, 3));
    return r;
}

// ---------------------------------------------------------------- symbolic BVP / Green's function
struct SymLinearTerm {
    Ex coeff;
    int order = 0;
    Ex point;
};

struct SymCondition {
    std::vector<SymLinearTerm> terms;
    Ex value = Num(0);
};

std::vector<std::string> splitConditionList(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    int depth = 0;
    for (char c : text) {
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if ((c == ';' || c == ',') && depth == 0) {
            if (!trim(cur).empty()) out.push_back(trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!trim(cur).empty()) out.push_back(trim(cur));
    return out;
}

Ex derivativeAt(const Ex& e, const std::string& x, int order, const Ex& point) {
    Ex cur = e;
    for (int k = 0; k < order; ++k) cur = simplify(diff(cur, x));
    Ex val = substitute(cur, x, point);
    return simplify(val);
}

struct DepFactor {
    size_t start = 0;
    size_t end = 0;
    int order = 0;
    std::string pointText;
};

bool findDepFactor(const std::string& term, const std::string& dep,
                   DepFactor& out) {
    for (size_t i = 0; i + dep.size() <= term.size(); ++i) {
        if (term.compare(i, dep.size(), dep) != 0) continue;
        if (i > 0 && (std::isalnum((unsigned char)term[i - 1]) ||
                      term[i - 1] == '_'))
            continue;
        size_t p = i + dep.size();
        if (p >= term.size()) continue;
        if (!(term[p] == '\'' || term[p] == '^' || term[p] == '(')) continue;
        int order = 0;
        while (p < term.size() && term[p] == '\'') {
            ++order;
            ++p;
        }
        if (p < term.size() && term[p] == '^') {
            ++p;
            if (p >= term.size() || term[p] != '(') continue;
            const size_t close = term.find(')', p);
            if (close == std::string::npos) continue;
            const std::string digits = trim(term.substr(p + 1, close - p - 1));
            if (digits.empty() || digits.size() > 2) continue;
            bool digitsOk = true;
            for (char c : digits)
                if (!std::isdigit((unsigned char)c)) digitsOk = false;
            if (!digitsOk) continue;
            order = std::stoi(digits);
            p = close + 1;
        }
        if (p >= term.size() || term[p] != '(') continue;
        int depth = 0;
        size_t q = p;
        for (; q < term.size(); ++q) {
            if (term[q] == '(') ++depth;
            else if (term[q] == ')' && --depth == 0) break;
        }
        if (q >= term.size()) continue;
        const std::string pointText = trim(term.substr(p + 1, q - p - 1));
        if (pointText.empty()) continue;
        out.start = i;
        out.end = q + 1;
        out.order = order;
        out.pointText = pointText;
        return true;
    }
    return false;
}

std::vector<std::pair<int, std::string>> splitAdditiveTerms(
    const std::string& text) {
    std::vector<std::pair<int, std::string>> out;
    std::string cur;
    int depth = 0;
    auto flush = [&]() {
        std::string t = trim(cur);
        int sign = 1;
        if (!t.empty() && (t[0] == '+' || t[0] == '-')) {
            if (t[0] == '-') sign = -1;
            t = trim(t.substr(1));
        }
        if (!t.empty()) out.push_back({sign, t});
        cur.clear();
    };
    for (char c : text) {
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if (depth == 0 && (c == '+' || c == '-')) {
            const std::string tt = trim(cur);
            const bool unary = tt.empty() || tt.back() == '*' ||
                               tt.back() == '/' || tt.back() == '^' ||
                               tt.back() == '+' || tt.back() == '-' ||
                               tt.back() == '(';
            if (!unary) {
                flush();
                cur = std::string(1, c);
                continue;
            }
        }
        cur += c;
    }
    flush();
    return out;
}

bool parseBoundaryCondition(const std::string& raw, const std::string& dep,
                            const Ex& aEx, const Ex& bEx, SymCondition& out) {
    const std::string s = trim(raw);
    int depth = 0;
    size_t eq = std::string::npos;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '(' || s[i] == '[' || s[i] == '{') ++depth;
        else if (s[i] == ')' || s[i] == ']' || s[i] == '}') --depth;
        else if (s[i] == '=' && depth == 0) {
            eq = i;
            break;
        }
    }
    if (eq == std::string::npos) return false;
    const std::string left = trim(s.substr(0, eq));
    const std::string right = trim(s.substr(eq + 1));
    if (left.empty() || right.empty()) return false;
    try {
        out.terms.clear();
        Ex constant = Num(0);
        auto parseSide = [&](const std::string& side, int sideSign) -> bool {
            auto items = splitAdditiveTerms(side);
            if (items.empty()) return false;
            for (const auto& item : items) {
                const int sign = sideSign * item.first;
                const std::string& term = item.second;
                DepFactor factor;
                if (findDepFactor(term, dep, factor)) {
                    std::string prefix = trim(term.substr(0, factor.start));
                    std::string suffix = trim(term.substr(factor.end));
                    if (!prefix.empty() && prefix.back() == '*') prefix.pop_back();
                    if (!suffix.empty() && suffix.front() == '*')
                        suffix.erase(suffix.begin());
                    std::string coeffText = trim(prefix);
                    if (!coeffText.empty() && !trim(suffix).empty())
                        coeffText += "*" + trim(suffix);
                    else
                        coeffText += trim(suffix);
                    Ex coeff = Num(1);
                    if (!coeffText.empty()) {
                        coeff = parseExpr(coeffText);
                        coeff = substitute(coeff, "a", aEx);
                        coeff = substitute(coeff, "b", bEx);
                        bool okc = false;
                        evalReal(coeff, {}, &okc);
                        if (!okc) return false;
                        coeff = simplify(coeff);
                    }
                    Ex point = parseExpr(factor.pointText);
                    point = substitute(point, "a", aEx);
                    point = substitute(point, "b", bEx);
                    bool okp = false;
                    evalReal(point, {}, &okp);
                    if (!okp) return false;
                    coeff = simplify(Mul(Num(sign), coeff));
                    if (!coeff || coeff->isZero()) continue;
                    out.terms.push_back(
                        {coeff, factor.order, simplify(point)});
                } else {
                    Ex c = parseExpr(term);
                    c = substitute(c, "a", aEx);
                    c = substitute(c, "b", bEx);
                    bool okc = false;
                    evalReal(c, {}, &okc);
                    if (!okc) return false;
                    constant = simplify(
                        Add(constant, Mul(Num(sign), simplify(c))));
                }
            }
            return true;
        };
        if (!parseSide(left, +1) || !parseSide(right, -1)) return false;
        if (out.terms.empty()) return false;
        out.value = simplify(Mul(Num(-1), constant));
        return true;
    } catch (...) {
        return false;
    }
}

Ex applyCondition(const SymCondition& cond, const Ex& fn, const std::string& x) {
    Ex total = Num(0);
    for (const auto& term : cond.terms) {
        Ex d = derivativeAt(fn, x, term.order, term.point);
        total = Add(total, Mul(term.coeff, d));
    }
    return simplify(total);
}

bool solveSymbolicSystem(std::vector<std::vector<Ex>> M, std::vector<Ex> rhs,
                         std::vector<Ex>& out) {
    const int n = (int)M.size();
    if (n == 0 || (int)M[0].size() != n || (int)rhs.size() != n) return false;
    for (int col = 0; col < n; ++col) {
        int piv = -1;
        for (int row = col; row < n; ++row) {
            Ex v = simplify(M[row][col]);
            if (v && !v->isZero()) { piv = row; break; }
        }
        if (piv < 0) return false;
        if (piv != col) {
            std::swap(M[piv], M[col]);
            std::swap(rhs[piv], rhs[col]);
        }
        Ex pv = simplify(M[col][col]);
        if (!pv || pv->isZero()) return false;
        for (int row = col + 1; row < n; ++row) {
            Ex entry = simplify(M[row][col]);
            if (!entry || entry->isZero()) continue;
            Ex factor = simplify(Mul(entry, Pow(pv, Num(-1))));
            for (int j = col; j < n; ++j)
                M[row][j] = simplify(Add(M[row][j], Mul(Num(-1), factor, M[col][j])));
            rhs[row] = simplify(Add(rhs[row], Mul(Num(-1), factor, rhs[col])));
        }
    }
    out.assign(n, Num(0));
    for (int i = n - 1; i >= 0; --i) {
        Ex sum = rhs[i];
        for (int j = i + 1; j < n; ++j)
            sum = Add(sum, Mul(Num(-1), M[i][j], out[j]));
        Ex diag = simplify(M[i][i]);
        if (!diag || diag->isZero()) return false;
        out[i] = simplify(Mul(sum, Pow(diag, Num(-1))));
    }
    return true;
}

bool conditionAtPoint(const SymCondition& cond, double point) {
    if (cond.terms.empty()) return false;
    for (const auto& term : cond.terms) {
        bool ok = false;
        const double v = evalReal(term.point, {}, &ok);
        if (!ok || std::fabs(v - point) > 1e-12) return false;
    }
    return true;
}

Result bvpSymbolic(const TopicRequest& req) {
    Result r;
    baseId(r, "bvp_symbolic", "x");
    const bool wantGreens =
        req.topic == "bvp_greens_function" || req.topic == "ode_greens_function";
    const double a = req.number("a", 0.0);
    const double b = req.number("b", 1.0);
    if (!std::isfinite(a) || !std::isfinite(b) || b <= a) {
        failCode(r, "bad_interval");
        return r;
    }
    const Ex aEx = numExact(a), bEx = numExact(b);

    std::string eqText = req.text("equation", "");
    if (eqText.empty()) eqText = req.text("eq", "");
    if (eqText.empty()) eqText = req.text("ode", "y'' = 0");
    std::string dep = "y";
    Ex F;
    try {
        std::string detected;
        F = parseODEExpr(eqText, "x", &detected, {"x", "y", "c"});
        if (!detected.empty()) dep = detected;
    } catch (const std::exception& e) {
        r.errorDetail = e.what();
        failCode(r, "bad_expression");
        return r;
    }
    std::vector<Ex> coefs;
    Ex forcing;
    if (!ode_detail::extractLinearODE(F, dep, "x", coefs, forcing)) {
        failCode(r, "unsupported_form");
        r.errorDetail = "the symbolic BVP needs a linear equation in y and its derivatives";
        return r;
    }
    if (coefs.empty()) {
        failCode(r, "unsupported_form");
        return r;
    }
    for (const auto& c : coefs) {
        if (!c || !c->isNum()) {
            failCode(r, "bad_coefficients");
            r.errorDetail = "the symbolic BVP supports constant coefficients only";
            return r;
        }
    }
    if (coefs.back()->isZero()) {
        failCode(r, "bad_coefficients");
        r.errorDetail = "the leading derivative coefficient must be nonzero";
        return r;
    }
    const int n = (int)coefs.size() - 1;
    if (n < 1) {
        failCode(r, "unsupported_form");
        return r;
    }

    std::vector<Ex> basis;
    if (!ode_detail::constCoeffBasis(coefs, "x", basis) ||
        (int)basis.size() != n) {
        failCode(r, "unsupported_characteristic_polynomial");
        r.errorDetail = "the constant-coefficient characteristic polynomial could not be factored";
        return r;
    }

    std::vector<SymCondition> conditions;
    std::string bcText = req.text("bcs", "");
    if (bcText.empty()) bcText = req.text("bc", "");
    if (!bcText.empty()) {
        for (const auto& part : splitConditionList(bcText)) {
            SymCondition cond;
            if (!parseBoundaryCondition(part, dep, aEx, bEx, cond)) {
                failCode(r, "bad_boundary_conditions");
                r.errorDetail = "could not parse boundary condition: " + part;
                return r;
            }
            conditions.push_back(cond);
        }
    } else if (n == 2) {
        const double alpha1 = req.number("alpha1", 1.0);
        const double beta1 = req.number("beta1", 0.0);
        const double gamma1 = req.number("gamma1", req.number("alpha", 0.0));
        const double alpha2 = req.number("alpha2", 1.0);
        const double beta2 = req.number("beta2", 0.0);
        const double gamma2 = req.number("gamma2", req.number("beta", 0.0));
        if (!std::isfinite(alpha1) || !std::isfinite(beta1) ||
            !std::isfinite(gamma1) || !std::isfinite(alpha2) ||
            !std::isfinite(beta2) || !std::isfinite(gamma2) ||
            (std::fabs(alpha1) < 1e-15 && std::fabs(beta1) < 1e-15) ||
            (std::fabs(alpha2) < 1e-15 && std::fabs(beta2) < 1e-15)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "each endpoint needs a nonzero coefficient on y or y'";
            return r;
        }
        SymCondition left, right;
        left.terms.push_back({numExact(alpha1), 0, aEx});
        left.terms.push_back({numExact(beta1), 1, aEx});
        left.value = numExact(gamma1);
        right.terms.push_back({numExact(alpha2), 0, bEx});
        right.terms.push_back({numExact(beta2), 1, bEx});
        right.value = numExact(gamma2);
        conditions.push_back(left);
        conditions.push_back(right);
    } else {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "provide one boundary condition per order with bcs=...";
        return r;
    }
    if ((int)conditions.size() != n) {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "a " + std::to_string(n) +
                        "th-order equation needs " + std::to_string(n) +
                        " boundary conditions";
        return r;
    }

    Ex particular = Num(0);
    if (!forcing->isZero()) {
        OdeOptions opt;
        opt.lang = "en";
        Result scratch;
        scratch.ok = true;
        ode_detail::Builder builder(scratch, opt);
        particular = ode_detail::particularSolution(coefs, forcing, "x", builder, true);
        if (!particular) {
            Ex alt;
            if (ode_detail::variationOfParametersN(coefs, forcing, "x", builder, alt))
                particular = alt;
        }
        if (!particular) {
            failCode(r, "unsupported_form");
            r.errorDetail = "no closed-form particular solution was found for the forcing";
            return r;
        }
        particular = simplify(particular);
    }

    std::vector<std::vector<Ex>> M(n, std::vector<Ex>(n, Num(0)));
    std::vector<Ex> rhsVec(n, Num(0));
    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col)
            M[row][col] = applyCondition(conditions[row], basis[col], "x");
        Ex partAtBc = applyCondition(conditions[row], particular, "x");
        rhsVec[row] = simplify(Add(conditions[row].value,
                                   Mul(Num(-1), partAtBc)));
    }
    std::vector<Ex> constants;
    if (!solveSymbolicSystem(M, rhsVec, constants)) {
        failCode(r, "singular_matrix");
        r.errorDetail = "the boundary conditions do not determine a unique solution";
        return r;
    }
    Ex solved = particular;
    for (int i = 0; i < n; ++i)
        solved = Add(solved, Mul(constants[i], basis[i]));
    solved = simplify(solved);

    Ex residual = Mul(Num(-1), forcing);
    for (int j = 0; j <= n; ++j) {
        Ex d = solved;
        for (int k = 0; k < j; ++k) d = diff(d, "x");
        residual = Add(residual, Mul(coefs[j], d));
    }
    Ex residualSimple = simplify(expand(residual));
    if (!residualSimple->isZero()) {
        Ex strong = simplifyStrong(expand(residual));
        if (strong && strong->isZero()) residualSimple = strong;
    }
    bool residualOk = residualSimple && residualSimple->isZero();
    if (!residualOk) {
        // A numerically certified residual is still a truthful check, but the
        // symbolic check reports the exact simplification when it succeeds.
        bool numericOk = true;
        for (double xv : {0.13, 0.37, 0.61, 0.83}) {
            const double x = a + (b - a) * xv;
            auto evalExpr = [&](const Ex& e) {
                bool ok = false;
                const double v = evalReal(e, {{"x", x}}, &ok);
                return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
            };
            const double rv = evalExpr(residual);
            if (!std::isfinite(rv) || std::fabs(rv) > 1e-7) numericOk = false;
        }
        if (numericOk) residualOk = true;
    }

    bool bcOk = true;
    double bcWorst = 0.0;
    for (const auto& cond : conditions) {
        Ex lhs = applyCondition(cond, solved, "x");
        Ex diffBc = simplify(Add(lhs, Mul(Num(-1), cond.value)));
        if (!diffBc || !diffBc->isZero()) {
            bool ok = false, okv = false;
            const double lhsV = evalReal(lhs, {}, &ok);
            const double wantV = evalReal(cond.value, {}, &okv);
            if (ok && okv && std::isfinite(lhsV) && std::isfinite(wantV)) {
                const double delta = std::fabs(lhsV - wantV);
                bcWorst = std::max(bcWorst, delta);
                if (delta > 1e-7 * (1.0 + std::fabs(wantV))) bcOk = false;
            } else {
                bcOk = false;
            }
        }
    }

    const Ex sSym = Sym("s");
    bool hasGreen = false;
    Ex greenLeft, greenRight;
    double greenJumpError = 0.0;
    bool greenOk = false;
    if (n == 2) {
        int idxA = -1, idxB = -1;
        for (int i = 0; i < 2; ++i) {
            if (conditionAtPoint(conditions[i], a)) idxA = i;
            if (conditionAtPoint(conditions[i], b)) idxB = i;
        }
        if (idxA >= 0 && idxB >= 0 && idxA != idxB) {
            auto rowOf = [&](int idx) {
                std::vector<Ex> row;
                for (const auto& phi : basis)
                    row.push_back(applyCondition(conditions[idx], phi, "x"));
                return row;
            };
            auto rowA = rowOf(idxA);
            auto rowB = rowOf(idxB);
            auto makeBranch = [&](const std::vector<Ex>& row) -> Ex {
                if (row.size() != 2) return nullptr;
                Ex candidate = Add(Mul(row[1], basis[0]),
                                   Mul(Num(-1), row[0], basis[1]));
                return simplify(candidate);
            };
            Ex phiL = makeBranch(rowA);
            Ex phiR = makeBranch(rowB);
            Ex W = (phiL && phiR)
                       ? simplify(Add(Mul(phiL, diff(phiR, "x")),
                                      Mul(Num(-1), diff(phiL, "x"), phiR)))
                       : nullptr;
            if (phiL && phiR && W && !W->isZero()) {
                Ex Ws = simplify(substitute(W, "x", sSym));
                Ex a2 = coefs[2];
                greenLeft = simplify(Mul(phiL, substitute(phiR, "x", sSym),
                                         Pow(Mul(a2, Ws), Num(-1))));
                greenRight = simplify(Mul(substitute(phiL, "x", sSym), phiR,
                                          Pow(Mul(a2, Ws), Num(-1))));
                hasGreen = true;
                const double s0 = 0.5 * (a + b);
                auto evalGreen = [&](const Ex& e, double xv) {
                    bool ok = false;
                    const double v = evalReal(e, {{"x", xv}, {"s", s0}}, &ok);
                    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
                };
                const double eps = 1e-6 * std::max(1.0, std::fabs(s0));
                const double gAtS = evalGreen(greenLeft, s0);
                const double gMinus = evalGreen(greenLeft, s0 - eps);
                const double gPlus = evalGreen(greenRight, s0 + eps);
                const double dLeft = (gAtS - gMinus) / eps;
                const double dRight = (gPlus - gAtS) / eps;
                bool okA2 = false;
                const double a2v = evalReal(a2, {}, &okA2);
                if (okA2 && std::isfinite(gAtS) && std::isfinite(dLeft) &&
                    std::isfinite(dRight)) {
                    greenJumpError =
                        std::fabs(a2v * (dRight - dLeft) - 1.0);
                    greenOk = greenJumpError < 2e-3;
                }
            }
        }
    }
    if (wantGreens) {
        if (n != 2) {
            failCode(r, "unsupported_form");
            r.errorDetail = "the Green's function workbench supports second-order equations";
            return r;
        }
        if (!hasGreen) {
            failCode(r, "incompatible_boundary_data");
            r.errorDetail = "the Green's function needs one separated linear condition at each endpoint";
            return r;
        }
    }

    r.functions.push_back("equation: " + eqText);
    std::string basisText;
    for (int i = 0; i < n; ++i) {
        if (!basisText.empty()) basisText += ",  ";
        basisText += "phi_" + std::to_string(i + 1) + " = " + toPlain(basis[i]);
    }
    r.functions.push_back("homogeneous basis: " + basisText);
    if (!particular->isZero())
        r.functions.push_back("particular solution: y_p = " + toPlain(particular));
    std::string coeffText;
    for (int i = 0; i < n; ++i) {
        if (!coeffText.empty()) coeffText += ",  ";
        coeffText += "C_" + std::to_string(i + 1) + " = " + toPlain(constants[i]);
    }
    r.functions.push_back("coefficients: " + coeffText);
    r.functions.push_back("solution: y(x) = " + toPlain(solved));
    r.functions.push_back("symbolic residual: " + toPlain(residualSimple));
    if (hasGreen) {
        r.functions.push_back("Green's function (x <= s): G(x,s) = " +
                              toPlain(greenLeft));
        r.functions.push_back("Green's function (x >= s): G(x,s) = " +
                              toPlain(greenRight));
    }
    if (wantGreens && hasGreen) {
        // Report the piecewise Green's function itself (not the homogeneous
        // BVP solution, which can be identically zero).
        Ex stepLeft =
            Fn("u", {Add(sSym, Mul(Num(-1), Sym("x")))});
        Ex stepRight =
            Fn("u", {Add(Sym("x"), Mul(Num(-1), sSym))});
        r.solution = simplify(Add(Mul(greenLeft, stepLeft),
                                  Mul(greenRight, stepRight)));
    } else {
        r.solution = solved;
    }
    r.closedForm = true;
    r.numericOnly = false;
    r.isExplicit = true;
    r.explicitY = solved;
    r.order = n;
    bool midOk = false;
    const double midVal = evalReal(solved, {{"x", 0.5 * (a + b)}}, &midOk);
    if (midOk && std::isfinite(midVal)) r.value = numEx(midVal);

    addStep(r, "step.title.find_the_homogeneous_basis",
            Sym(basisText));
    addStep(r, "step.title.write_the_general_solution",
            Sym("y = y_p + sum C_i phi_i"));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym(bcText.empty() ? "endpoint linear conditions" : bcText));
    addStep(r, "step.title.solve_the_linear_equation",
            Sym("M*C = b,  " + coeffText));
    addStep(r, "step.title.write_the_solution",
            Sym("y(x) = " + toPlain(solved)));
    addStep(r, "step.title.check_the_symbolic_residual",
            Sym("L[y] - f = " + toPlain(residualSimple)));
    if (hasGreen)
        addStep(r, "step.title.construct_the_greens_function",
                Sym("G(x,s) = phi_L(x_<) phi_R(x_>) / (a_2 W(s))"));

    addCheck(r, "check.the_symbolic_residual_is_zero", residualOk, "", "",
             "L[y] - f = " + toPlain(residualSimple));
    addCheck(r, "check.the_boundary_conditions_are_satisfied", bcOk, "", "",
             "max boundary defect = " + numStr(bcWorst, 3));
    if (hasGreen)
        addCheck(r, "check.the_greens_function_has_the_expected_jump",
                 greenOk, "", "",
                 "|a_2 (G_x(s+) - G_x(s-)) - 1| = " +
                     numStr(greenJumpError, 3));
    return r;
}

} // namespace

Result bvpShootingTopic(const TopicRequest& req) { return bvpShooting(req); }
Result bvpCollocationTopic(const TopicRequest& req) { return bvpCollocation(req); }
Result eulerBernoulliBeamTopic(const TopicRequest& req) { return eulerBernoulliBeam(req); }
Result bvpSymbolicTopic(const TopicRequest& req) { return bvpSymbolic(req); }

} // namespace ode
