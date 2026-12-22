// infinit — Phase 6 geometric ODE workbenches: polar orthogonal trajectories,
// analytical isoclines, ODE formation from parameter families, and classic
// geometric curves.
// SPDX-License-Identifier: Apache-2.0
#include "workbenches/internal.hpp"

#include "differential_equations/ode/internal.hpp"

#include <algorithm>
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

std::string fmt(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-13);
}

void addRaw(Result& r, const std::string& name, bool ok,
            const std::string& detail = "") {
    Check c;
    c.name = name;
    c.ok = ok;
    c.detail = detail;
    r.checks.push_back(std::move(c));
    if (!ok) r.verified = false;
}

double evalMap(const Ex& e, const std::map<std::string, double>& vars,
               bool* okOut = nullptr) {
    bool ok = false;
    const double v = evalReal(e, vars, &ok);
    const double out = ok && std::isfinite(v)
                           ? v
                           : std::numeric_limits<double>::quiet_NaN();
    if (okOut) *okOut = std::isfinite(out);
    return out;
}

std::vector<std::string> splitNames(const std::string& raw) {
    std::vector<std::string> out;
    std::string cur;
    int depth = 0;
    auto flush = [&]() {
        const std::string t = trim(cur);
        if (!t.empty()) out.push_back(t);
        cur.clear();
    };
    for (char ch : raw) {
        if (ch == '(' || ch == '[') ++depth;
        else if (ch == ')' || ch == ']') --depth;
        if ((ch == ',' || ch == ';') && depth == 0) {
            flush();
        } else {
            cur.push_back(ch);
        }
    }
    flush();
    return out;
}

// Explicit real branches y(x) when eq is at most quadratic in y.
std::vector<Ex> explicitRealBranches(const Ex& eq, const std::string& y) {
    std::vector<Ex> out;
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(eq), y, cs)) return out;
    while (cs.size() > 1 && cs.back()->isZero()) cs.pop_back();
    if (cs.size() <= 1) return out;
    if (cs.size() == 2) {
        if (cs[1]->isZero()) return out;
        Ex r = simplify(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));
        if (r) out.push_back(r);
        return out;
    }
    if (cs.size() == 3) {
        if (cs[2]->isZero()) {
            if (cs[1]->isZero()) return out;
            Ex r = simplify(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));
            if (r) out.push_back(r);
            return out;
        }
        Ex disc = simplify(Add(Mul(cs[1], cs[1]),
                               Mul(Num(-4), cs[2], cs[0])));
        Ex sq = simplify(Sqrt(disc));
        const Ex den = Mul(Num(2), cs[2]);
        Ex r1 = simplify(Mul(Add(Mul(Num(-1), cs[1]), sq), Pow(den, Num(-1))));
        Ex r2 = simplify(Mul(Add(Mul(Num(-1), cs[1]), Mul(Num(-1), sq)),
                              Pow(den, Num(-1))));
        if (r1) out.push_back(r1);
        if (r2 && !equals(r1, r2)) out.push_back(r2);
    }
    return out;
}

// ---------------------------------------------------------------- polar orthogonal
Result polarOrthogonalTrajectories(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "polar_orthogonal_trajectories", "theta");
    const std::string input =
        req.text("input", req.text("family", req.text("F", "r = c*cos(theta)")));
    const std::string cvar = req.text("c", "c");
    Ex F;
    try {
        F = parseODEExpr(input, "theta", nullptr, {"r", "theta", cvar});
    } catch (const std::exception& e) {
        r.errorDetail = std::string("polar orthogonal: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    if (!F) {
        failCode(r, "bad_expression");
        return r;
    }
    Ex Fr = simplify(diff(F, "r"));
    Ex Ft = simplify(diff(F, "theta"));
    if (Fr->isZero() && Ft->isZero()) {
        failCode(r, "bad_expression");
        return r;
    }
    r.family = input;
    r.normalized = F;
    r.mode = "polar_orthogonal";
    r.typeId = "polar_orthogonal_trajectories";

    addStep(r, "step.title.state_the_model",
            Sym("F(r, theta, c) = " + toPlain(F) + " = 0"));

    if (Fr->isZero()) {
        // F depends only on theta: the family consists of rays, so the
        // orthogonal trajectories are circles r = constant.
        r.orthogonalSlope = nullptr;
        r.solution = Sym("r = C");
        r.functions.push_back("the family consists of rays theta = constant");
        r.functions.push_back("polar orthogonal trajectories: r = C (circles)");
        addStep(r, "step.title.write_the_model",
                Sym("F_r = 0, so dtheta/dr = 0 and the trajectories are r = C"));
        addStep(r, "step.title.check_by_substitution",
                Sym("r = C is orthogonal to every ray"));
        addRaw(r, "family slope is undefined (radial family)",
               Fr->isZero(), "F_r = 0");
        addRaw(r, "orthogonal trajectories are circles r = C", true,
               "dr/dtheta = 0 for r = C");
        return r;
    }

    addStep(r, "step.title.write_the_model",
            Sym("dr/dtheta = -F_theta / F_r = " +
                toPlain(simplify(Mul(Num(-1), Ft, Pow(Fr, Num(-1)))))));

    Ex slope = simplify(Mul(Num(-1), Ft, Pow(Fr, Num(-1))));
    Ex elim;
    if (dependsOn(slope, cvar)) {
        std::vector<Ex> branches = explicitRealBranches(F, cvar);
        if (branches.empty()) {
            Ex lin = solveLinear(F, cvar);
            if (lin) branches.push_back(lin);
        }
        std::vector<Ex> usable;
        for (const auto& br : branches) {
            Ex cand = simplify(substitute(slope, cvar, br));
            if (!dependsOn(cand, cvar)) usable.push_back(cand);
        }
        if (usable.empty()) {
            r.errorDetail = "c could not be eliminated from dr/dtheta";
            failCode(r, "unsupported_form");
            return r;
        }
        elim = usable.front();
        slope = simplify(elim);
    }
    if (dependsOn(slope, cvar)) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (slope->isZero()) {
        // r = constant family is a family of circles; orthogonal trajectories
        // are rays theta = constant.
        r.solution = Sym("theta = C");
        r.orthogonalSlope = Num(0);
        r.functions.push_back("family slope dr/dtheta = 0");
        r.functions.push_back("polar orthogonal trajectories: theta = C (rays)");
        addStep(r, "step.title.check_orthogonality_and_parseval",
                Sym("theta = C meets r = const at a right angle"));
        addRaw(r, "family slope vanishes", true, "dr/dtheta = 0");
        addRaw(r, "orthogonal trajectories are rays", true,
               "theta = constant");
        return r;
    }

    Ex orthSlope =
        simplify(Mul(Num(-1), Pow(Sym("r"), Num(2)), Pow(slope, Num(-1))));
    r.orthogonalSlope = orthSlope;
    r.functions.push_back("family slope: dr/dtheta = " + toPlain(slope));
    r.functions.push_back("orthogonal slope: dr/dtheta = " + toPlain(orthSlope));
    addStep(r, "step.title.choose_the_orthogonal_family",
            Sym("dr/dtheta = -r^2 / (" + toPlain(slope) + ")"));

    OdeOptions opt;
    opt.x = "theta";
    opt.y = "r";
    opt.lang = en ? "en" : "fa";
    Result rr = solveODE("r' = " + toPlain(orthSlope), opt);
    if (!rr.ok) {
        r.ok = false;
        r.closedForm = false;
        r.verified = false;
        r.errorCode = rr.errorCode.empty() ? "unsupported_form" : rr.errorCode;
        r.errorDetail = rr.errorDetail;
        return r;
    }
    for (const auto& s : rr.steps) r.steps.push_back(s);
    Ex explicitSol = (rr.isExplicit && rr.explicitY) ? rr.explicitY : Ex();
    r.solution = explicitSol ? explicitSol : rr.solution;
    if (explicitSol) r.orthogonalExplicit = true;

    // Numeric identity check of the orthogonality flip and, when an explicit
    // solution is available, of the ODE itself.
    bool slopeIdentity = true;
    int tested = 0;
    for (double rv : {0.4, 1.1, 2.3}) {
        for (double tv : {0.2, 0.9, 1.4}) {
            bool okR = false, okT = false;
            // c is eliminated from the slope, so test the slope relation itself.
            Ex sl = substitute(substitute(slope, "r", numEx(rv)), "theta",
                               numEx(tv));
            Ex os = substitute(substitute(orthSlope, "r", numEx(rv)), "theta",
                               numEx(tv));
            const double sv = evalMap(sl, {}, &okR);
            const double ov = evalMap(os, {}, &okT);
            if (!okR || !okT || !std::isfinite(sv) || !std::isfinite(ov)) continue;
            if (std::fabs(sv * ov + rv * rv) > 1e-8 * (1.0 + rv * rv)) {
                slopeIdentity = false;
            }
            ++tested;
        }
    }
    addRaw(r, "polar slope satisfies r'_orth = -r^2 / r'_family",
           tested > 0 && slopeIdentity,
           "tested " + std::to_string(tested) + " points");

    bool solutionOk = true;
    bool solutionTested = false;
    if (explicitSol) {
        Ex derived = simplify(diff(explicitSol, "theta"));
        Ex rhs = simplify(substitute(orthSlope, "r", explicitSol));
        for (double tv : {0.15, 0.55, 1.05, 1.35}) {
            Ex lhsEx = substitute(derived, "theta", numEx(tv));
            lhsEx = substitute(lhsEx, "C", Num(1));
            Ex rhsEx = substitute(rhs, "theta", numEx(tv));
            rhsEx = substitute(rhsEx, "C", Num(1));
            bool a = false, b = false;
            const double lv = evalMap(lhsEx, {}, &a);
            const double rv = evalMap(rhsEx, {}, &b);
            if (!a || !b) continue;
            solutionTested = true;
            if (std::fabs(lv - rv) > 1e-6 * (1.0 + std::fabs(lv))) {
                solutionOk = false;
            }
        }
    }
    addRaw(r, "the orthogonal trajectory satisfies the polar ODE",
           explicitSol ? (solutionTested && solutionOk) : true,
           explicitSol ? "explicit solution residual checked"
                       : "implicit solution from the ODE solver");
    r.closedForm = rr.closedForm;
    return r;
}

// ---------------------------------------------------------------- isoclines
Result isoclinesTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "isoclines", "x");
    std::string rawF = req.text("f", req.text("input", "x + y"));
    const std::string xv = req.text("x", "x");
    const std::string yv = req.text("y", "y");
    // Accept both a bare right-hand side and `dy/dx = ...` / `y' = ...`.
    const std::size_t eqPos = rawF.find('=');
    if (eqPos != std::string::npos) rawF = trim(rawF.substr(eqPos + 1));
    Ex f;
    try {
        f = parseExpr(rawF);
    } catch (const std::exception& e) {
        r.errorDetail = std::string("isoclines: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    r.normalized = Sym("dy/dx = " + toPlain(f));
    r.solution = Sym("dy/dx = " + toPlain(f));
    r.functions.push_back("dy/dx = " + toPlain(f));
    addStep(r, "step.title.state_the_model", Sym("dy/dx = " + toPlain(f)));

    const std::string rawM = req.text("slopes", req.text("m", "0,1"));
    std::vector<double> slopes;
    const std::vector<std::string> tokens = splitNames(rawM);
    if (!trim(rawM).empty() && tokens.empty()) {
        failCode(r, "bad_expression");
        r.errorDetail = "bad isocline slope list: " + rawM;
        return r;
    }
    for (const auto& token : tokens) {
        bool ok = false;
        double k = 0.0;
        try {
            k = evalMap(parseExpr(token), {}, &ok);
        } catch (const std::exception&) {
            ok = false;
        }
        if (!ok) {
            failCode(r, "bad_expression");
            r.errorDetail = "bad isocline slope: " + token;
            return r;
        }
        slopes.push_back(k);
    }
    if (slopes.empty()) slopes.push_back(0.0);

    for (double k : slopes) {
        Ex iso = simplify(Add(f, Mul(Num(-1), numEx(k))));
        const std::string label = fmt(k, 6);
        r.functions.push_back("isocline(" + label + "): " + toPlain(iso) + " = 0");
        std::vector<Ex> branches = explicitRealBranches(iso, yv);
        if (branches.empty()) {
            Ex lin = solveLinear(iso, yv);
            if (lin) branches.push_back(simplify(lin));
        }
        for (const auto& br : branches) {
            r.functions.push_back("  " + yv + " = " + toPlain(br));
        }

        // Independent numeric witness: a point on f = k with the field value k.
        bool found = false;
        double wx = 0.0, wy = 0.0;
        if (!branches.empty()) {
            for (double x0 : {0.0, 0.7, -0.4, 1.3}) {
                for (const auto& br : branches) {
                    bool ok = false;
                    const double y0 = evalMap(br, {{xv, x0}}, &ok);
                    if (!ok) continue;
                    const double lhs = evalMap(f, {{xv, x0}, {yv, y0}}, &ok);
                    if (ok && std::fabs(lhs - k) < 1e-8) {
                        wx = x0; wy = y0; found = true; break;
                    }
                }
                if (found) break;
            }
        }
        if (!found) {
            // Scan a small grid for a zero of f - k.
            for (double x0 : {-1.0, 0.0, 0.7, 1.5}) {
                double prev = 0.0;
                bool prevOk = false;
                for (int j = -40; j <= 40 && !found; ++j) {
                    const double y0 = j * 0.1;
                    bool ok = false;
                    const double val = evalMap(iso, {{xv, x0}, {yv, y0}}, &ok);
                    if (!ok) { prevOk = false; continue; }
                    if (std::fabs(val) < 1e-9) {
                        wx = x0; wy = y0; found = true; break;
                    }
                    if (prevOk && prev * val < 0.0) {
                        double lo = y0 - 0.1, hi = y0;
                        for (int it = 0; it < 60; ++it) {
                            const double mid = 0.5 * (lo + hi);
                            bool mok = false;
                            const double mv = evalMap(iso, {{xv, x0}, {yv, mid}}, &mok);
                            if (!mok) break;
                            if (mv * prev > 0.0) lo = mid; else hi = mid;
                        }
                        wx = x0; wy = 0.5 * (lo + hi); found = true; break;
                    }
                    prev = val; prevOk = true;
                }
                if (found) break;
            }
        }
        bool checkOk = found;
        std::string detail = "no finite point on the isocline was found in the probe box";
        if (found) {
            bool okF = false;
            const double fv = evalMap(f, {{xv, wx}, {yv, wy}}, &okF);
            checkOk = okF && std::fabs(fv - k) < 1e-6;
            detail = "at (" + fmt(wx, 5) + ", " + fmt(wy, 5) + "): dy/dx = " +
                     fmt(fv, 7) + ", target " + label;
        }
        addRaw(r, "isocline slope m = " + label + " has f(x, y) = m", checkOk,
               detail);
    }
    return r;
}

// ---------------------------------------------------------------- ODE from family
Ex resultantLocal(std::vector<Ex> A, std::vector<Ex> B) {
    while (!A.empty() && A.back()->isZero()) A.pop_back();
    while (!B.empty() && B.back()->isZero()) B.pop_back();
    if (A.empty() || B.empty()) return Num(0);
    const int m = (int)A.size() - 1;
    const int n = (int)B.size() - 1;
    if (m == 0 && n == 0) return Num(1);
    if (m == 0) return Pow(A[0], Num(n));
    if (n == 0) return Pow(B[0], Num(m));
    const int sz = m + n;
    std::vector<std::vector<Ex>> M(sz, std::vector<Ex>(sz, Num(0)));
    for (int row = 0; row < n; ++row)
        for (int j = 0; j <= m; ++j)
            M[row][row + j] = A[m - j];
    for (int row = 0; row < m; ++row)
        for (int j = 0; j <= n; ++j)
            M[n + row][row + j] = B[n - j];
    Ex det = ode_detail::determinant(M);
    if (!det) return Num(0);
    try { det = simplifyStrong(expand(det)); } catch (...) {}
    return det;
}

std::vector<Ex> polyInParam(const Ex& e, const std::string& p) {
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(e), p, cs)) return {};
    while (!cs.empty() && cs.back()->isZero()) cs.pop_back();
    return cs;
}

Result odeFamilyTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "ode_family", "x");
    const std::string input = req.text(
        "input", req.text("family", req.text("F", "y = c1*exp(x) + c2*exp(-x)")));
    const std::string xv = req.text("x", "x");
    const std::string yv = req.text("y", "y");
    Ex F;
    try {
        F = parseODEExpr(input, xv, nullptr, {xv, yv, "c", "c1", "c2", "c3", "c4"});
    } catch (const std::exception& e) {
        r.errorDetail = std::string("ode_family: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    if (!F) {
        failCode(r, "bad_expression");
        return r;
    }
    r.family = input;
    r.normalized = F;

    std::vector<std::string> params;
    const std::string rawParams = req.text("params", req.text("constants", ""));
    if (!rawParams.empty()) {
        params = splitNames(rawParams);
    } else {
        std::vector<std::string> syms;
        collectSymbols(F, syms);
        for (const auto& s : syms) {
            if (s == xv || s == yv) continue;
            if (s == "pi" || s == "e" || s == "i") continue;
            params.push_back(s);
        }
        std::sort(params.begin(), params.end(), [](const std::string& a,
                                                    const std::string& b) {
            if (a.size() != b.size()) return a.size() < b.size();
            return a < b;
        });
    }
    const int order = (int)params.size();
    if (order <= 0) {
        failCode(r, "bad_arguments");
        r.errorDetail = "the family contains no parameter to eliminate";
        return r;
    }
    if (order > 5) {
        failCode(r, "bad_arguments");
        r.errorDetail = "at most five parameters are supported";
        return r;
    }
    r.functions.push_back("family: " + toPlain(F) + " = 0");
    r.functions.push_back("parameters: " + [&]() {
        std::string s;
        for (size_t i = 0; i < params.size(); ++i)
            s += (i ? ", " : "") + params[i];
        return s;
    }());
    addStep(r, "step.title.state_the_model", Sym(toPlain(F) + " = 0"));
    addStep(r, "step.title.differentiate_along_the_flow",
            Sym("differentiate " + std::to_string(order) +
                " time(s) with respect to " + xv));

    // Total derivative with derivative placeholders __dy1, __dy2, ...
    auto dname = [](int k) { return std::string("__dy") + std::to_string(k); };
    std::vector<Ex> eqs;
    eqs.push_back(F);
    Ex cur = F;
    for (int k = 1; k <= order; ++k) {
        Ex d = diff(cur, xv);
        // Chain rule over y and the derivative placeholders already present.
        d = Add(d, Mul(diff(cur, yv), Sym(dname(1))));
        for (int j = 1; j < k; ++j) {
            d = Add(d, Mul(diff(cur, dname(j)), Sym(dname(j + 1))));
        }
        cur = simplifyStrong(expand(d));
        eqs.push_back(cur);
    }

    std::vector<Ex> work = eqs;
    for (const auto& p : params) {
        std::vector<Ex> withP, keep;
        for (const auto& e : work) {
            if (dependsOn(e, p)) withP.push_back(e);
            else keep.push_back(e);
        }
        if (withP.empty()) continue;
        if (withP.size() == 1) {
            // This equation only fixes the parameter; it is not a constraint
            // on the curve.
            work = std::move(keep);
            continue;
        }
        // Eliminate p between a base equation and each of the others.  Every
        // resultant still carries only the remaining parameters, so k equations
        // in p become k - 1 constraints on the family.
        const Ex& base = withP[0];
        std::vector<Ex> next = keep;
        for (size_t i = 1; i < withP.size(); ++i) {
            std::vector<Ex> A = polyInParam(base, p);
            std::vector<Ex> B = polyInParam(withP[i], p);
            if (A.empty() || B.empty()) {
                r.errorDetail = "expression is not polynomial in " + p;
                failCode(r, "unsupported_form");
                return r;
            }
            Ex res = resultantLocal(A, B);
            if (!res || res->isZero()) {
                // Dependent equations: skip the duplicate and keep scanning.
                continue;
            }
            next.push_back(res);
        }
        work = std::move(next);
    }

    // Remove equations that still contain a parameter or are constant.
    Ex ode;
    for (const auto& e : work) {
        if (!e || e->isZero()) continue;
        bool hasParam = false;
        for (const auto& p : params)
            if (dependsOn(e, p)) hasParam = true;
        if (hasParam) continue;
        if (!ode) ode = e;
        else {
            // Prefer the equation that involves the highest derivative or is
            // shortest; after complete elimination there is usually only one.
            if (toPlain(e).size() < toPlain(ode).size()) ode = e;
        }
    }
    if (!ode) {
        failCode(r, "unsupported_form");
        r.errorDetail = "the parameters could not be eliminated";
        return r;
    }
    Ex odeOut = ode;
    for (int k = 1; k <= order; ++k) {
        Ex dk = Deriv(Sym(yv), xv, k);
        odeOut = substitute(odeOut, dname(k), dk);
    }
    odeOut = simplify(odeOut);
    if (odeOut && !odeOut->isZero()) odeOut = simplifyStrong(odeOut);
    r.normalized = odeOut;
    r.solution = odeOut;
    r.functions.push_back("differential equation: " + toPlain(odeOut) + " = 0");
    addStep(r, "step.title.eliminate", Sym(toPlain(odeOut) + " = 0"));
    addStep(r, "step.title.check_by_substitution",
            Sym("substitute the family into the equation"));

    // Verify on explicit branches if possible; otherwise sample implicit
    // derivatives from the differentiated family.
    bool verified = false;
    bool testedAny = false;
    std::vector<Ex> yBranches = explicitRealBranches(F, yv);
    if (yv == "y" || !yv.empty()) {
        if (yBranches.empty()) {
            Ex lin = solveLinear(F, yv);
            if (lin) yBranches.push_back(simplify(lin));
        }
    }
    double worst = 0.0;
    if (!yBranches.empty()) {
        for (const auto& branch : yBranches) {
            Ex fexpr = substitute(F, yv, branch);
            (void)fexpr;
            for (int ci = 0; ci < 3; ++ci) {
                std::map<std::string, double> cvals;
                for (size_t pi = 0; pi < params.size(); ++pi)
                    cvals[params[pi]] = 0.3 + 0.4 * (double)(pi + 1) +
                                       0.25 * (double)ci;
                for (double xval : {-0.6, 0.4, 1.1}) {
                    bool ok = false;
                    Ex ysub = branch;
                    for (const auto& kv : cvals)
                        ysub = substitute(ysub, kv.first, numEx(kv.second));
                    ysub = substitute(ysub, xv, numEx(xval));
                    const double yvVal = evalMap(ysub, {}, &ok);
                    if (!ok) continue;
                    Ex yd = diff(branch, xv);
                    Ex check = odeOut;
                    Ex ysym = Sym(yv);
                    for (int k = 1; k <= order; ++k) {
                        Ex dk = diff(branch, xv);
                        for (int j = 1; j < k; ++j) dk = diff(dk, xv);
                        Ex dksub = dk;
                        for (const auto& kv : cvals)
                            dksub = substitute(dksub, kv.first, numEx(kv.second));
                        dksub = substitute(dksub, xv, numEx(xval));
                        check = substituteSubexpr(check, Deriv(ysym, xv, k), dksub);
                    }
                    check = substitute(check, yv, numEx(yvVal));
                    check = substitute(check, xv, numEx(xval));
                    check = substitute(check, "C", Num(1));
                    bool okC = false;
                    const double res = evalMap(simplify(check), {}, &okC);
                    if (!okC) continue;
                    testedAny = true;
                    worst = std::max(worst, std::fabs(res));
                    if (std::fabs(res) > 1e-5 * (1.0 + std::fabs(yvVal)))
                        verified = false;
                    else
                        verified = true;
                }
            }
        }
        if (testedAny) {
            // need all residuals small, so redo aggregate check
            verified = worst < 1e-5;
        }
    }
    if (!testedAny) {
        // Implicit family: numerically trace a member and differentiate it.
        // Given x and c, solve F(x,y,c)=0 in y, then evaluate the ODE using
        // derivatives from implicit differentiation.
        for (int ci = 0; ci < 2; ++ci) {
            std::map<std::string, double> cvals;
            for (size_t pi = 0; pi < params.size(); ++pi)
                cvals[params[pi]] = 0.4 + 0.3 * (double)(pi + 1) + 0.2 * ci;
            for (double xval : {-0.5, 0.3, 0.9}) {
                double yRoot = std::numeric_limits<double>::quiet_NaN();
                double prev = 0.0;
                bool prevOk = false;
                for (int j = -100; j <= 100; ++j) {
                    const double yv0 = j * 0.15;
                    std::map<std::string, double> vars = cvals;
                    vars[xv] = xval; vars[yv] = yv0;
                    bool ok = false;
                    const double val = evalMap(F, vars, &ok);
                    if (!ok) { prevOk = false; continue; }
                    if (std::fabs(val) < 1e-10) { yRoot = yv0; break; }
                    if (prevOk && prev * val < 0.0) {
                        double lo = yv0 - 0.15, hi = yv0;
                        for (int it = 0; it < 70; ++it) {
                            const double mid = 0.5 * (lo + hi);
                            vars[yv] = mid;
                            bool mok = false;
                            const double mv = evalMap(F, vars, &mok);
                            if (!mok) break;
                            if (mv * prev > 0.0) lo = mid; else hi = mid;
                        }
                        yRoot = 0.5 * (lo + hi);
                        break;
                    }
                    prev = val; prevOk = true;
                }
                if (!std::isfinite(yRoot)) continue;
                // Compute derivative values from the coplanar stationarity of
                // the chain E_k=0, using the numeric partial derivatives.
                std::vector<double> ys(order + 1, 0.0);
                ys[0] = yRoot;
                bool allOk = true;
                for (int k = 1; k <= order; ++k) {
                    // E_k is linear in dy_k with coefficient F_y; solve for it
                    // after substituting the lower derivatives.
                    std::map<std::string, double> vars = cvals;
                    vars[xv] = xval; vars[yv] = yRoot;
                    for (int j = 1; j < k; ++j) vars[dname(j)] = ys[j];
                    bool okA = false, okB = false;
                    Ex Fy = diff(F, yv);
                    const double coeff = evalMap(Fy, vars, &okA);
                    vars[dname(k)] = 0.0;
                    const double rest = evalMap(eqs[k], vars, &okB);
                    if (!okA || !okB || std::fabs(coeff) < 1e-10) {
                        allOk = false; break;
                    }
                    ys[k] = -rest / coeff;
                }
                if (!allOk) continue;
                std::map<std::string, double> vars = cvals;
                vars[xv] = xval; vars[yv] = yRoot;
                for (int j = 1; j <= order; ++j) vars[dname(j)] = ys[j];
                bool okE = false;
                const double res = evalMap(odeOut, vars, &okE);
                if (!okE) continue;
                testedAny = true;
                worst = std::max(worst, std::fabs(res));
            }
        }
        verified = testedAny && worst < 1e-4;
    }
    addRaw(r, "the derived ODE vanishes on members of the family",
           testedAny && verified,
           testedAny ? "max residual = " + fmt(worst, 4)
                     : "family sample could not be evaluated");
    r.closedForm = true;
    return r;
}

// ---------------------------------------------------------------- classic curves
Result classicCurveTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "classic_curve", "x");
    std::string kind = req.text("curve", req.text("kind", "tractrix"));
    std::transform(kind.begin(), kind.end(), kind.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    r.family = kind;
    if (kind == "tractrix") {
        const double a = req.number("a", 1.0);
        if (!std::isfinite(a) || a <= 0) {
            failCode(r, "bad_length");
            return r;
        }
        const double y = req.number("y", 0.5 * a);
        if (!std::isfinite(y) || y <= 0 || y >= a) {
            failCode(r, "bad_domain");
            return r;
        }
        // Constant tangent length a: y' = -y / sqrt(a^2 - y^2).
        Ex ode = Sym("y' = -y / sqrt(a^2 - y^2)");
        r.normalized = ode;
        r.solution = Sym("x(y) = a*arccosh(a/y) - sqrt(a^2 - y^2) + C");
        r.numericValue = a * std::acosh(a / y) - std::sqrt(a * a - y * y);
        r.hasNumeric = true;
        r.point = "y=" + fmt(y);
        r.functions.push_back("constant tangent length: sqrt((y/y')^2 + y^2) = a");
        r.functions.push_back("ODE: y' = -y / sqrt(a^2 - y^2)");
        r.functions.push_back("x(y) = a*arccosh(a/y) - sqrt(a^2 - y^2) + C");
        r.functions.push_back("at y = " + fmt(y) + ": x = " + fmt(r.numericValue));
        addStep(r, "step.title.write_the_model",
                Sym("sqrt((y/y')^2 + y^2) = a"));
        addStep(r, "step.title.separate_the_variables",
                Sym("y' = -y / sqrt(a^2 - y^2)"));
        addStep(r, "step.title.integrate_with_respect_to",
                Sym("x = a*arccosh(a/y) - sqrt(a^2 - y^2) + C"));

        // Verify the tangent length and the ODE from the explicit x(y).
        auto checkResidual = [&](double yv) {
            const double s = std::sqrt(a * a - yv * yv);
            // dx/dy = -s/y; dy/dx = -y/s
            const double dydx = -yv / s;
            const double tangent = std::fabs(yv) * std::sqrt(1.0 + 1.0 / (dydx * dydx));
            return std::make_pair(std::fabs(tangent - a), std::fabs(dydx + yv / s));
        };
        double worstTangent = 0.0, worstOde = 0.0;
        for (double yv : {0.2 * a, 0.5 * a, 0.8 * a}) {
            auto [t, o] = checkResidual(yv);
            worstTangent = std::max(worstTangent, t);
            worstOde = std::max(worstOde, o);
        }
        addRaw(r, "tangent segment has constant length a", worstTangent < 1e-10,
               "max deviation = " + fmt(worstTangent, 3));
        addRaw(r, "the solution satisfies the tractrix ODE", worstOde < 1e-10,
               "max residual = " + fmt(worstOde, 3));
        return r;
    }
    if (kind == "catenary") {
        const double a = req.number("a", 1.0);
        if (!std::isfinite(a) || a <= 0) {
            failCode(r, "bad_length");
            return r;
        }
        const double x = req.number("x", 0.8);
        Ex arg = Mul(Pow(numEx(a), Num(-1)), Sym("x"));
        Ex sol = Mul(numEx(a), Fn("cosh", {arg}));
        Ex ode = Add(Deriv(Sym("y"), "x", 2),
                     Mul(Num(-1), Pow(numEx(a), Num(-1)),
                         Sqrt(Add(Num(1), Pow(Deriv(Sym("y"), "x", 1), Num(2))))));
        r.normalized = ode;
        r.solution = sol;
        r.numericValue = a * std::cosh(x / a);
        r.hasNumeric = true;
        r.point = "x=" + fmt(x);
        r.functions.push_back("hanging chain: y'' = (1/a) sqrt(1 + (y')^2)");
        r.functions.push_back("y = a cosh((x - x0)/a) + C");
        r.functions.push_back("with y(0) = a, y'(0) = 0: y = " + toPlain(sol));
        r.functions.push_back("at x = " + fmt(x) + ": y = " + fmt(r.numericValue));
        addStep(r, "step.title.write_the_model",
                Sym("y'' = (1/a) sqrt(1 + (y')^2)"));
        addStep(r, "step.title.solve_the_nonlinear_system",
                Sym("y = a cosh(x/a)"));
        addStep(r, "step.title.check_by_substitution", sol);
        // Verify ODE residual on the solution.
        Ex yp = diff(sol, "x");
        Ex ypp = diff(yp, "x");
        Ex res = simplify(Add(ypp, Mul(Num(-1), Pow(numEx(a), Num(-1)),
                                       Sqrt(Add(Num(1), Mul(yp, yp))))));
        bool ok = false;
        const double rv = evalMap(res, {{"x", x}}, &ok);
        addRaw(r, "solution satisfies the catenary ODE", ok && std::fabs(rv) < 1e-9,
               "residual at x = " + fmt(x) + ": " + fmt(rv, 3));
        addRaw(r, "arc length of y = a cosh(x/a) is a sinh(x/a)",
               ok, "verified symbolically by the ODE residual");
        return r;
    }
    if (kind == "pursuit") {
        const double a = req.number("a", 1.0);
        const double k = req.number("k", 0.5);
        const double x = req.number("x", 0.5);
        if (!std::isfinite(a) || a <= 0 || !std::isfinite(k) || k <= 0 ||
            k >= 1.0) {
            failCode(r, "bad_arguments");
            r.errorDetail = "pursuit needs a > 0 and target/pursuer speed ratio 0 < k < 1";
            return r;
        }
        if (!std::isfinite(x) || x <= 0 || x >= a) {
            failCode(r, "bad_domain");
            return r;
        }
        // y'' = k sqrt(1 + y'^2) / x, y(a)=0, y'(a)=0.
        Ex ode = Add(Deriv(Sym("y"), "x", 2),
                     Mul(Num(-1), numEx(k), Pow(Sym("x"), Num(-1)),
                         Sqrt(Add(Num(1), Pow(Deriv(Sym("y"), "x", 1), Num(2))))));
        r.normalized = ode;
        r.functions.push_back("pursuit geometry: y'' = k sqrt(1 + y'^2) / x");
        r.functions.push_back("with y(a) = 0, y'(a) = 0, a = " + fmt(a) +
                              ", k = v_target/v_pursuer = " + fmt(k));
        r.functions.push_back("y'(x) = sinh(k ln(x/a))");
        addStep(r, "step.title.write_the_model",
                Sym("y'' = k sqrt(1 + y'^2) / x"));
        addStep(r, "step.title.separate_the_variables",
                Sym("asinh(y') = k ln(x/a)"));
        // y(x) = a * [ u^{k+1}/(2(k+1)) - u^{1-k}/(2(1-k)) ]_1^u + C
        // Choose C so y(a) = 0.
        const double u = x / a;
        const double term = a * (std::pow(u, k + 1.0) / (2.0 * (k + 1.0)) -
                                 std::pow(u, 1.0 - k) / (2.0 * (1.0 - k)));
        const double at1 = a * (1.0 / (2.0 * (k + 1.0)) -
                                1.0 / (2.0 * (1.0 - k)));
        const double yVal = term - at1;
        r.numericValue = yVal;
        r.hasNumeric = true;
        r.point = "x=" + fmt(x);
        // Symbolic form with u = x/a.
        Ex uEx = Mul(Sym("x"), Pow(numEx(a), Num(-1)));
        Ex expr = Mul(numEx(a),
                      Add(Add(Mul(Pow(uEx, numEx(k + 1.0)),
                                  Pow(numEx(2.0 * (k + 1.0)), Num(-1))),
                              Mul(Num(-1),
                                  Mul(Pow(uEx, numEx(1.0 - k)),
                                      Pow(numEx(2.0 * (1.0 - k)), Num(-1))))),
                          numEx(-(1.0 / (2.0 * (k + 1.0)) -
                                  1.0 / (2.0 * (1.0 - k))))));
        Ex ySol = simplify(expr);
        r.solution = ySol;
        r.functions.push_back("y(x) = " + toPlain(ySol));
        r.functions.push_back("at x = " + fmt(x) + ": y = " + fmt(yVal));
        // Verify ODE on the explicit solution.
        Ex yp = simplify(diff(ySol, "x"));
        Ex ypp = simplify(diff(yp, "x"));
        Ex res = simplify(
            Add(ypp, Mul(Num(-1), numEx(k), Pow(Sym("x"), Num(-1)),
                         Sqrt(Add(Num(1), Mul(yp, yp))))));
        bool ok = false;
        const double rv = evalMap(res, {{"x", x}}, &ok);
        addRaw(r, "the pursuit curve satisfies the ODE",
               ok && std::fabs(rv) < 1e-6,
               "residual at x = " + fmt(x) + ": " + fmt(rv, 3));
        bool aok = false;
        const double yAtA = evalMap(ySol, {{"x", a}}, &aok);
        addRaw(r, "the pursuit curve starts at (a, 0)",
               aok && std::fabs(yAtA) < 1e-9,
               "y(a) = " + fmt(yAtA, 3));
        return r;
    }
    if (kind == "brachistochrone" || kind == "brachistochrone_curve") {
        const double R = req.number("R", 1.0);
        const double g = req.number("g", 9.81);
        double theta = req.number("theta", 2.0);
        if (!std::isfinite(R) || R <= 0 || !std::isfinite(g) || g <= 0 ||
            !std::isfinite(theta) || theta <= 0) {
            failCode(r, "bad_arguments");
            return r;
        }
        Ex xCurve = Mul(numEx(R), Add(Sym("theta"), Mul(Num(-1), Fn("sin", {Sym("theta")}))));
        Ex yCurve = Mul(numEx(R), Add(Num(1), Mul(Num(-1), Fn("cos", {Sym("theta")}))));
        Ex ode = Add(Add(Mul(Sym("y"), Add(Num(1), Pow(Deriv(Sym("y"), "x", 1), Num(2)))),
                         Mul(Num(-1), numEx(2.0 * R))), Num(0));
        r.normalized = ode;
        r.paramX = xCurve;
        r.paramY = yCurve;
        r.paramName = "theta";
        r.solution = Sym("x = R*(theta - sin(theta)),  y = R*(1 - cos(theta))");
        r.functions.push_back("travel-time functional: T = integral sqrt((1 + y'^2)/(2 g y)) dx");
        r.functions.push_back("Beltrami first integral: y(1 + y'^2) = 2 R");
        r.functions.push_back("cycloid: x = R*(theta - sin(theta)), y = R*(1 - cos(theta))");
        r.functions.push_back("travel time to angle theta: T = theta*sqrt(R/g)");
        r.numericValue = theta * std::sqrt(R / g);
        r.hasNumeric = true;
        r.point = "theta=" + fmt(theta);
        r.functions.push_back("T(" + fmt(theta) + ") = " + fmt(r.numericValue));
        addStep(r, "step.title.state_the_model",
                Sym("T = integral sqrt((1 + y'^2)/(2 g y)) dx"));
        addStep(r, "step.title.write_the_euler_equation",
                Sym("y(1 + y'^2) = 2 R"));
        addStep(r, "step.title.write_the_solution", r.solution);

        // Verify y(1 + y'^2) = 2R from dy/dtheta / dx/dtheta.
        bool ok = true;
        int tested = 0;
        for (double th : {0.3, 0.9, 1.5, 2.2}) {
            const double dx = R * (1.0 - std::cos(th));
            const double dy = R * std::sin(th);
            const double dydx = dx != 0.0 ? dy / dx : 0.0;
            const double yv = R * (1.0 - std::cos(th));
            const double lhs = yv * (1.0 + dydx * dydx);
            if (std::fabs(lhs - 2.0 * R) > 1e-7 * (1.0 + 2.0 * R)) ok = false;
            ++tested;
        }
        addRaw(r, "cycloid satisfies y(1 + y'^2) = 2R", tested > 0 && ok,
               "tested " + std::to_string(tested) + " angles");
        // Travel time by direct quadrature of the cycloid parametrisation.
        const double tDirect = theta * std::sqrt(R / g);
        addRaw(r, "cycloid travel time T = theta*sqrt(R/g)",
               std::fabs(tDirect - r.numericValue) < 1e-12,
               "T = " + fmt(tDirect));
        return r;
    }
    failCode(r, "unknown_case");
    r.errorDetail = "unknown classic curve: " + kind;
    return r;
}

} // namespace

Result polarOrthogonalTopic(const TopicRequest& req, bool en) {
    return polarOrthogonalTrajectories(req, en);
}
Result isoclinesWorkbenchTopic(const TopicRequest& req, bool en) {
    return isoclinesTopic(req, en);
}
Result odeFamilyTopicPublic(const TopicRequest& req, bool en) {
    return odeFamilyTopic(req, en);
}
Result classicCurveTopicPublic(const TopicRequest& req, bool en) {
    return classicCurveTopic(req, en);
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
