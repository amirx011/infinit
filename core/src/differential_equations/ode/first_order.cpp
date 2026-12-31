// infinit — ordinary differential equation solver: first_order implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- particular solution (Riccati)
// Does c satisfy y' − Pc·y² − Q·y − R = 0?  A cheap numeric screen rejects
// almost every candidate before the symbolic check pays for itself.
bool satisfiesRiccati(const Ex& c, const Ex& Pc, const Ex& Q, const Ex& R,
                             const std::string& x, const std::string& y) {
    if (!c || dependsOn(c, y)) return false;
    try {
        Ex res = Add(diff(c, x), Mul(Num(-1), Add({Mul(Pc, Pow(c, Num(2))), Mul(Q, c), R})));
        static const double pts[] = {0.37, 1.71, 2.53, 3.17};
        for (double p : pts) {
            bool ok = false;
            const auto v = evalComplex(res, {{x, {p, 0.0}}}, &ok);
            if (ok && std::abs(v) > 1e-6) return false;
        }
        Ex s = simplify(res);
        if (dependsOn(s, y)) return false;
        return s->isZero() || numericallyZero(s, {x}, 6, 1e-7);
    } catch (...) {
        return false;
    }
}

// Candidate particular solutions for a Riccati equation.  Textbook examples
// rarely stop at x or 1/x, so besides the monomials we try small shifts,
// simple fractions and quotients of two such atoms; the list is walked in
// order of increasing size, so the simplest solution wins.
std::vector<Ex> particularCandidates(const std::string& x) {
    Ex X = Sym(x);
    // Small atoms: constants, powers and shifted linear factors, which cover
    // the shapes textbook Riccati examples actually use.  Keeping the pool
    // small matters: growing it quadratically only costs time, not answers.
    std::vector<Ex> simple = {Num(1), X, Pow(X, Num(2)), Pow(X, Num(-1)), Pow(X, Num(-2))};
    for (long long k = -3; k <= 3; ++k) {
        if (k == 0) continue;
        simple.push_back(Add(X, Num(k)));
        simple.push_back(Pow(Add(X, Num(k)), Num(-1)));
    }
    std::vector<Ex> special = {expOf(X), expOf(Mul(Num(-1), X)), Fn("sin", {X}),
                               Fn("cos", {X}), Fn("tan", {X}), Fn("ln", {X}),
                               Fn("cot", {X}), Fn("sec", {X}), Sqrt(X)};

    std::vector<Ex> out;
    std::set<std::string> seen;
    auto push = [&](const Ex& e) {
        std::string key = toPlain(e);
        if (!seen.insert(key).second) return;
        out.push_back(e);
    };
    for (auto& a : simple) {
        push(a);
        push(Mul(Num(-1), a));
    }
    for (auto& a : special) {
        push(a);
        push(Mul(Num(-1), a));
    }
    // y = ±c ± a, where c is a constant, x or 1/x: shifted lines, shifted
    // reciprocals, and mixtures such as 1 + 1/(x+1).
    std::vector<Ex> seeds = {Num(1), Num(-1), X, Mul(Num(-1), X), Pow(X, Num(-1))};
    for (auto& c : seeds) {
        for (auto& a : simple) {
            push(Add(c, a));
            push(Add(c, Mul(Num(-1), a)));
        }
    }
    // y = a/b fills in rational shapes such as (x+1)/x and 1/(x−1) + x.
    for (auto& a : simple) {
        for (auto& b : simple) {
            if (b->isOne()) continue;
            push(Mul(a, Pow(b, Num(-1))));
        }
    }
    auto size = [](const Ex& e, auto&& self) -> int {
        int n = 1;
        for (auto& c : e->args) n += self(c, self);
        return n;
    };
    std::stable_sort(out.begin(), out.end(),
                     [&](const Ex& a, const Ex& b) { return size(a, size) < size(b, size); });
    return out;
}

Ex findParticular(const Ex& Pc, const Ex& Q, const Ex& R, const std::string& x,
                         const std::string& y, const Ex& yp) {
    (void)yp;
    Ex X = Sym(x);
    if (R->isZero()) return Num(0);
    // constant coefficients -> real equilibrium roots
    if (Pc->isNum() && Q->isNum() && R->isNum()) {
        auto roots = solvePoly(Add({Mul(Pc, Pow(Sym(y), Num(2))), Mul(Q, Sym(y)), R}), y);
        for (auto& rr : roots) if (rr && rr->isNum()) return rr;
    }
    std::vector<Ex> cands = {
        Num(0), Num(1), Num(-1), Num(2), Num(-2),
        X, Add(X, Num(1)), Add(X, Num(-1)),
        Add(X, Num(2)), Add(X, Num(-2)),
        Pow(X, Num(2)),
        Mul(Num(2), X), Add(Mul(Num(2), X), Num(1)), Add(Mul(Num(2), X), Num(-1))
    };
    for (auto& c : cands) {
        if (satisfiesRiccati(c, Pc, Q, R, x, y)) return c;
    }
    // Only reach for the wide search when the obvious answers miss.
    for (auto& c : particularCandidates(x)) {
        if (satisfiesRiccati(c, Pc, Q, R, x, y)) return c;
    }
    return nullptr;
}

// ---------------------------------------------------------------- first order
void setSolution(Result& r, const std::string& id, const Ex& sol,
                        bool explicitForm, const Ex& yExpr) {
    r.ok = true;
    r.typeId = id;
    r.solution = sol;
    r.isExplicit = explicitForm;
    r.explicitY = explicitForm ? (yExpr ? yExpr : sol) : nullptr;
    r.closedForm = !hasUnevaluatedIntegral(sol) && (!r.explicitY || !hasUnevaluatedIntegral(r.explicitY));
    // A stable method name for the UI badge.  The type id is a classification
    // ("linear_cc", "reduction_missing_y"), which is not the same thing as the
    // method the reader used; the branches that pick between two methods
    // overwrite this after the call.
    if (r.method.empty()) {
        if (id == "linear_cc" || id == "linear_higher")
            r.method = "characteristic_equation";
        else if (id == "reduction_missing_y" || id == "reduction_missing_x")
            r.method = "reduction_of_order";
        else if (id == "linear")
            r.method = "integrating_factor";
        else if (id == "homogeneous")
            r.method = "homogeneous_substitution";
        else if (id == "linear_sub")
            r.method = "linear_substitution";
        else
            r.method = id;
    }
}

bool tryClairautLagrange(Builder& b, const Ex& F, const Ex& p) {
    // Clairaut/Lagrange equations are nonlinear in y′ (degree ≥ 2, or
    // transcendental). A degree-1 equation such as (2x+y)+(x+2y)y′=0 is a
    // linear/exact equation and must be handled by those solvers.
    {
        Ex t = Sym("__p");
        Ex G = substituteSubexpr(F, p, t);
        std::vector<Ex> pc;
        if (polyCoeffs(expand(G), "__p", pc) && pc.size() <= 2) return false;
    }
    // x = g(y') is the mirror image: x depends only on p, so y follows from
    // dy/dp = p dx/dp.  This covers equations such as x = p + sin(p).
    {
        Ex xsol = solveLinear(F, b.x);
        if (xsol) {
            Ex xe = expand(xsol);
            std::vector<Ex> xc;
            if (polyCoeffs(xe, b.y, xc) && xc.size() == 1) {
                Ex tp0 = Sym("p");
                Ex gx = substituteSubexpr(xe, p, tp0);
                if (!gx->isZero() && dependsOn(gx, "p")) {
                    Ex dxdp = simplify(diff(gx, "p"));
                    Ex yp = simplify(Add(integrate(Mul(tp0, dxdp), "p"), Cst(1)));
                    if (!hasUnevaluatedIntegral(yp)) {
                        b.r.order = 1;
                        b.step("ode.t.type_identification", F,
                               "ode.n.lagrange_x_form", pjson({{"f", toPretty(gx)}}));
                        b.step("ode.t8", Add({Deriv(Sym("x"), "p", 1),
                                             Mul(Num(-1), dxdp)}), "ode.n7");
                        b.step("ode.t9", gx, "ode.n8");
                        b.step("ode.t10", yp, "ode.n9");
                        b.r.paramX = gx;
                        b.r.paramY = yp;
                        b.r.paramName = "p";
                        b.r.ok = true;
                        b.r.typeId = "lagrange";
                        b.r.closedForm = true;
                        b.r.normalized = F;
                        return true;
                    }
                }
            }
        }
    }

    Ex ysol = solveLinear(F, b.y);
    if (!ysol) return false;
    Ex ye = expand(ysol);
    std::vector<Ex> cs;
    if (!polyCoeffs(ye, b.x, cs) || cs.empty() || cs.size() > 2) return false;
    Ex g = cs.size() == 2 ? simplify(cs[1]) : Num(0);
    Ex f = simplify(cs[0]);
    if (dependsOn(g, b.x) || dependsOn(f, b.x)) return false;
    if (g->isZero()) {
        // y = f(p) is a degenerate Lagrange equation; only the parametric
        // route applies, and it is handled below with g = 0.
        if (cs.size() != 1) return false;
    } else {
        bool gHasP = false;
        std::function<void(const Ex&)> scanP = [&](const Ex& e) {
            if (!e) return;
            if (isDeriv(e) && e->args[0]->isSym(b.y)) gHasP = true;
            for (auto& c : e->args) scanP(c);
        };
        scanP(g);
        if (!gHasP) return false;
    }
    bool clairaut = equals(g, p);
    if (!clairaut) {
        // y = x·g(p) + f(p). If both g and f are at most linear in p the
        // equation is really a linear first-order ODE (e.g. 2y + x y′ = 0),
        // so let the linear/separable solvers handle it.
        std::vector<Ex> gc, fc;
        Ex gg0 = substituteSubexpr(g, p, Sym("p"));
        Ex ff0 = substituteSubexpr(f, p, Sym("p"));
        bool gLin = polyCoeffs(expand(gg0), "p", gc) && gc.size() <= 2;
        bool fLin = polyCoeffs(expand(ff0), "p", fc) && fc.size() <= 2;
        if (gLin && fLin) return false;
    }
    const size_t stepMark = b.r.steps.size();
    const size_t warnMark = b.r.warnings.size();
    b.r.order = 1;
    Ex tp = Sym("p");
    Ex gg = substituteSubexpr(g, p, tp);
    Ex ff = substituteSubexpr(f, p, tp);
    Ex gp0 = simplify(diff(gg, "p"));
    Ex fp0 = simplify(diff(ff, "p"));

    if (clairaut) {
        b.step("ode.t.type_identification", Add({Mul(Sym(b.x), gg), ff}),
               "ode.n.clairaut_form", pjson({{"f", toPretty(ff)}}));
    } else {
        b.step("ode.t.type_identification", Add({Mul(Sym(b.x), gg), ff}),
               "ode.n.lagrange_form",
               pjson({{"g", toPretty(gg)}, {"f", toPretty(ff)}}));
    }
    b.step("ode.t2", Add({Sym(b.y), Mul(Num(-1), Mul(Sym(b.x), gg)), Mul(Num(-1), ff)}), "ode.n1", pjson({{"n0", std::string(clairaut ? "p" : "g(p)")}}));

    if (clairaut) {
        b.step("ode.t3", Mul(Add({Sym(b.x), fp0}), Deriv(tp, b.x, 1)), "ode.n2");

        Ex gen = Add(Mul(Cst(1), Sym(b.x)), substituteSubexpr(f, p, Cst(1)));
        b.step("ode.t4", gen, "ode.n3");

        b.r.singular.clear();
        try {
            Ex fp = simplify(diff(ff, "p"));
            if (fp->isZero()) {
                b.step("ode.t5", nullptr, "ode.n4");
            } else {
                Ex px = Mul(Num(-1), fp);
                Ex py = simplify(Add(ff, Mul(Num(-1), Mul(tp, fp))));
                Ex elim = solveLinear(Add(px, Mul(Num(-1), Sym(b.x))), "p");
                if (elim) {
                    Ex sing = simplify(substituteSubexpr(py, tp, elim));
                    b.r.singular.push_back(sing);
                    b.step("ode.t6", sing, "ode.n5", pjson({{"n0", toPretty(px)}, {"n1", toPretty(py)}, {"n2", toPretty(elim)}}));
                } else {
                    b.r.paramX = px;
                    b.r.paramY = py;
                    b.r.paramName = "p";
                    b.r.paramSingular = true;
                    b.step("ode.t7", nullptr, "ode.n6", pjson({{"n0", toPretty(px)}, {"n1", toPretty(py)}}));
                }
            }
        } catch (...) {}
        setSolution(b.r, "clairaut", gen, true, gen);
        b.r.normalized = F;
        verifyExplicit(b.r, F, gen, b.x, b.y, b.en);
        return true;
    }

    // Lagrange: dx/dp - g'/(p-g) x = f'/(p-g)
    try {
        Ex gp = simplify(diff(gg, "p"));
        Ex fp = simplify(diff(ff, "p"));
        Ex den = simplify(Add(tp, Mul(Num(-1), gg)));
        if (den->isZero()) {
            b.r.steps.resize(stepMark);
            b.r.warnings.resize(warnMark);
            return false;
        }
        Ex Pc = simplify(Mul(Num(-1), gp, Pow(den, Num(-1))));
        Ex Qc = simplify(Mul(fp, Pow(den, Num(-1))));
        Ex mu, intRhs;
        Ex xp = solveLinearODE("p", Pc, Qc, &mu, &intRhs);
        (void)intRhs;
        Ex yp = simplify(Add(Mul(xp, gg), ff));
        b.step("ode.t8", Add({Deriv(Sym("x"), "p", 1), Mul(Pc, Sym("x")), Mul(Num(-1), Qc)}), "ode.n7", pjson({{"n0", toPretty(Pc)}, {"n1", toPretty(Qc)}}));
        b.step("ode.t9", xp, "ode.n8", pjson({{"n0", toPretty(mu)}}));
        b.step("ode.t10", yp, "ode.n9");
        b.r.paramX = xp;
        b.r.paramY = yp;
        b.r.paramName = "p";
        b.r.ok = true;
        b.r.typeId = "lagrange";
        b.r.closedForm = !hasUnevaluatedIntegral(xp) && !hasUnevaluatedIntegral(yp);
        b.r.normalized = F;
        // singular: p0 with g(p0)=p0
        auto roots = solvePoly(den, "p");
        for (auto& rr : roots) {
            Ex yy = simplify(Add(Mul(rr, Sym(b.x)), substituteSubexpr(ff, tp, rr)));
            b.r.singular.push_back(yy);
        }
        return true;
    } catch (...) {
        b.r.steps.resize(stepMark);
        b.r.warnings.resize(warnMark);
        return false;
    }
}

// y = -u'/(P u) is unchanged when u is scaled, so the two constants of the
// second-order auxiliary equation describe one free parameter.  Fold them into
// one instead of showing a redundant C and C2 in a first-order answer.
Ex oneConstant(const Ex& y) {
    if (!y || !dependsOn(y, "C2")) return y;
    try {
        return simplify(substitute(y, "C2", Num(1)));
    } catch (...) {
        return y;
    }
}

bool tryRiccati(Builder& b, const Ex& yp, const std::vector<TermPow>& ts) {
    size_t stepMark = b.r.steps.size();
    size_t warnMark = b.r.warnings.size();
    Ex Pc = coeffOf(ts, 2);
    if (Pc->isZero()) return false;
    Ex Q = coeffOf(ts, 1);
    Ex R = coeffOf(ts, 0);
    for (auto& t : ts) {
        if (!t.exp->isNum() || t.exp->num.isInt() == false) return false;
        long long n = t.exp->num.n;
        if (n < 0 || n > 2) return false;
    }
    b.r.order = 1;
    b.step("ode.t11", Add({Mul(Pc, Pow(b.Y, Num(2))), Mul(Q, b.Y), R}), "ode.n10", pjson({{"n0", toPretty(Pc)}, {"n1", toPretty(Q)}, {"n2", toPretty(R)}}));
    Ex y1;
    if (!b.opt.particular.empty()) {
        std::string dep;
        y1 = parseODEExpr(b.opt.particular, b.x, &dep, {b.x, b.y, "c"});
        if (y1 && !satisfiesRiccati(y1, Pc, Q, R, b.x, b.y)) y1 = nullptr;
    } else {
        y1 = findParticular(Pc, Q, R, b.x, b.y, yp);
    }
    if (y1) {
        b.step("ode.t12", y1, "ode.n11");
        Ex A = simplify(Add(Mul(Num(2), Pc, y1), Q));
        Ex B = simplify(Mul(Num(-1), Pc));
        Ex z = solveLinearODE(b.x, A, B);
        Ex ysol = simplify(Add(y1, Pow(z, Num(-1))));
        b.step("ode.t13", Add({Deriv(Sym("z"), b.x, 1), Mul(A, Sym("z")), Mul(Num(-1), B)}), "ode.n12");
        b.step("ode.t14", z);
        b.step("ode.t15", ysol);
        b.r.normalized = yp;
        setSolution(b.r, "riccati", ysol, true, ysol);
        if (b.r.closedForm) {
            verifyExplicit(b.r, Add(b.P, Mul(Num(-1), Add(Mul(Pc, Pow(Sym(b.y), Num(2))), Mul(Q, Sym(b.y)), R))),
                           ysol, b.x, b.y, b.en);
        } else {
            b.warn("ode.w1");
        }
        return true;
    }
    // transform to second order linear: y = -u'/(P u)
    try {
        Ex Pp = simplify(diff(Pc, b.x));
        Ex a1 = simplify(Mul(Num(-1), Add(Q, Mul(Pp, Pow(Pc, Num(-1))))));
        Ex a0 = simplify(Mul(Pc, R));
        b.step("ode.t16", nullptr, "ode.n13");
        b.step("ode.t.second_order_linear", nullptr, "", "",
               "u'' + (" + toPretty(a1) + ")u' + (" + toPretty(a0) + ")u = 0");
        if (a1->isNum() && a0->isNum()) {
            Rational A1 = a1->num, A0 = a0->num;
            Rational disc = A1 * A1 - A0 * Rational(4);
            Ex X = Sym(b.x);
            Ex u = nullptr;
            if (disc.isZero()) {
                Rational r = -A1 * Rational(1, 2);
                u = Add(Mul(Cst(1), expOf(Mul(Num(r), X))),
                        Mul(Cst(2), X, expOf(Mul(Num(r), X))));
            } else if (disc.isNeg()) {
                Rational alpha = -A1 * Rational(1, 2);
                Ex beta = simplify(Mul(Sqrt(Num(-disc)), Num(Rational(1, 2))));
                Ex env = expOf(Mul(Num(alpha), X));
                u = Add(Mul(Cst(1), env, Fn("cos", {Mul(beta, X)})),
                        Mul(Cst(2), env, Fn("sin", {Mul(beta, X)})));
            } else {
                Ex sq = Sqrt(Num(disc));
                Ex r1 = simplify(Mul(Add(Num(-A1), sq), Num(Rational(1, 2))));
                Ex r2 = simplify(Mul(Add(Num(-A1), Mul(Num(-1), sq)), Num(Rational(1, 2))));
                u = Add(Mul(Cst(1), expOf(Mul(r1, X))),
                        Mul(Cst(2), expOf(Mul(r2, X))));
            }
            if (u) {
                Ex up = simplify(diff(u, b.x));
                Ex ysol = simplify(Mul(Num(-1), up, Pow(Mul(Pc, u), Num(-1))));
                ysol = oneConstant(ysol);
                b.step("ode.t17", ysol, "ode.n14");
                setSolution(b.r, "riccati", ysol, true, ysol);
                b.r.normalized = yp;
                if (b.r.closedForm)
                    verifyExplicit(b.r,
                                   Add(b.P, Mul(Num(-1), Add(Mul(Pc, Pow(Sym(b.y), Num(2))),
                                                             Mul(Q, Sym(b.y)), R))),
                                   ysol, b.x, b.y, b.en);
                return true;
            }
        }
        // Variable coefficients: u'' + a1 u' + a0 u = 0 may still be a
        // Cauchy–Euler, canonical, or reducible equation.  Reuse the
        // higher-order solver with the dependent variable renamed to u.
        {
            OdeOptions o2 = b.opt;
            o2.y = "u";
            o2.steps = false;
            const std::string eq = "u'' + (" + toPlain(a1) + ")*u' + (" +
                                   toPlain(a0) + ")*u = 0";
            Result ur = solveODE(eq, o2);
            if (ur.ok && !ur.numericOnly && ur.isExplicit && ur.explicitY) {
                Ex u = ur.explicitY;
                Ex up = simplify(diff(u, b.x));
                Ex ysol = simplify(Mul(Num(-1), up, Pow(Mul(Pc, u), Num(-1))));
                ysol = oneConstant(ysol);
                if (ysol && !ysol->isZero()) {
                    b.step("ode.t17", ysol, "ode.n14");
                    setSolution(b.r, "riccati", ysol, true, ysol);
                    b.r.normalized = yp;
                    verifyExplicit(b.r,
                                   Add(b.P, Mul(Num(-1), Add(Mul(Pc, Pow(Sym(b.y), Num(2))),
                                                             Mul(Q, Sym(b.y)), R))),
                                   ysol, b.x, b.y, b.en);
                    return true;
                }
            }
        }
        b.warn("ode.w2");
        b.r.steps.resize(stepMark);
        b.r.warnings.resize(warnMark);
        return false;
    } catch (...) {
        b.r.steps.resize(stepMark);
        b.r.warnings.resize(warnMark);
        return false;
    }
}

bool tryBernoulli(Builder& b, const Ex& yp, const std::vector<TermPow>& ts) {
    if (!coeffOf(ts, 0)->isZero()) return false;
    Ex pcoef = coeffOf(ts, 1);
    Ex nEx = nullptr, qcoef = nullptr;
    int count = 0;
    for (auto& t : ts) {
        if (!t.exp->isNum()) return false;
        if (t.exp->num == Rational(0)) continue;
        if (t.exp->num == Rational(1)) continue;
        nEx = t.exp; qcoef = t.coeff;
        ++count;
    }
    if (!nEx || count != 1) return false;
    Rational n = nEx->num;
    // y' = -pcoef*y + qcoef*y^n  => y' + P y = Q y^n with P = pcoef, Q = qcoef
    Ex Pc = pcoef;
    Ex Q = qcoef;
    b.r.order = 1;
    b.step("ode.t18", Add({Mul(Pc, b.Y), Mul(Q, Pow(b.Y, nEx))}), "ode.n15", pjson({{"n0", rationalToString(n)}, {"n1", toPretty(Pc)}, {"n2", toPretty(Q)}}));
    // v = y^(1-n)
    Ex oneMinusN = Num(Rational(1) - n);
    Ex A = simplify(Mul(Num(n - Rational(1)), Pc));   // (1-n)*(-P)
    Ex B = simplify(Mul(oneMinusN, Q));
    Ex mu, intRhs;
    Ex vz = solveLinearODE(b.x, A, B, &mu, &intRhs);
    Ex ysol = simplify(Pow(vz, Pow(oneMinusN, Num(-1))));
    b.step("ode.t19", Add({Deriv(Sym("v"), b.x, 1), Mul(A, Sym("v")), Mul(Num(-1), B)}), "ode.n16", pjson({{"n0", toPretty(A)}, {"n1", toPretty(B)}}));
    b.step("ode.t20", vz, "ode.n17");
    // For odd integer n the power 1−n is even, so y ↦ y^(1−n) is not
    // one-to-one: solving for y explicitly would silently discard the
    // negative branch.  Keep the complete family implicitly instead.
    const Rational om = Rational(1) - n;
    const bool losesBranch = (om.n % 2 == 0);
    if (losesBranch) {
        // The linear solution is v = (C + intRhs)/mu, so the constant-free
        // family relation is mu·v - intRhs = C.  The UI appends `= C`.
        Ex implicit = simplify(Add(Mul(mu, Pow(b.Y, oneMinusN)),
                                   Mul(Num(-1), intRhs)));
        b.step("ode.t21", implicit, "ode.n18");
        if (!n.isNeg() && !n.isZero()) b.r.singular.push_back(Num(0));
        setSolution(b.r, "bernoulli", implicit, false, nullptr);
        verifyImplicit(b.r, implicit,
                       Mul(Num(-1), Add(Mul(Pc, Sym(b.y)), Mul(Q, Pow(Sym(b.y), nEx)))),
                       Num(1), b.x, b.y, b.en);
        return true;
    }
    b.step("ode.t22", ysol, "ode.n19");
    if (!n.isNeg() && !n.isZero()) b.r.singular.push_back(Num(0));
    setSolution(b.r, "bernoulli", ysol, true, ysol);
    if (b.r.closedForm)
        verifyExplicit(b.r, Add(b.P, Mul(Num(-1), Add(Mul(Pc, Sym(b.y)), Mul(Q, Pow(Sym(b.y), nEx))))),
                       ysol, b.x, b.y, b.en);
    else
        b.warn("ode.w3");
    return true;
}

bool tryLinear(Builder& b, const Ex& yp, const std::vector<TermPow>& ts) {
    for (auto& t : ts) {
        if (!t.exp->isNum() || !t.exp->num.isInt()) return false;
        long long n = t.exp->num.n;
        if (n < 0 || n > 1) return false;
    }
    Ex pcoef = coeffOf(ts, 1);
    Ex q = coeffOf(ts, 0);
    Ex P = simplify(Mul(Num(-1), pcoef));
    b.r.order = 1;
    b.step("ode.t23", Add({b.P, Mul(P, b.Y), Mul(Num(-1), q)}), "ode.n20", pjson({{"n0", toPretty(P)}, {"n1", toPretty(q)}}));
    Ex mu, intRhs;
    Ex ysol = solveLinearODE(b.x, P, q, &mu, &intRhs);
    b.step("ode.t24", mu, "ode.n21");
    b.step("ode.t25", ysol, "ode.n22", pjson({{"n0", toPretty(intRhs)}}));
    setSolution(b.r, "linear", ysol, true, ysol);
    if (b.r.closedForm)
        verifyExplicit(b.r, Add(b.P, Mul(Num(-1), Add(Mul(pcoef, Sym(b.y)), q))), ysol, b.x, b.y, b.en);
    else
        b.warn("ode.w4");
    return true;
}

std::vector<Ex> subCandidates(const Ex& a, const Ex& whole) {
    std::vector<Ex> out;
    std::function<void(const Ex&)> rec = [&](const Ex& e) {
        if (!e || e->args.empty()) return;
        if (!equals(e, whole)) {
            bool dup = false;
            for (auto& c : out) if (equals(c, e)) { dup = true; break; }
            if (!dup) out.push_back(e);
        }
        for (auto& x : e->args) rec(x);
    };
    rec(a);
    return out;
}

// Denominator of a rational expression, used by the affine-shift detector.
Ex denominatorOf(const Ex& e) {
    if (!e) return Num(1);
    if (e->isPow() && e->args[1]->isNum() && e->args[1]->num.isInt() &&
        e->args[1]->num.n < 0)
        return Pow(e->args[0], Num(-e->args[1]->num.n));
    if (e->isMul()) {
        std::vector<Ex> v;
        for (auto& f : e->args) {
            Ex d = denominatorOf(f);
            if (!d->isOne()) v.push_back(d);
        }
        return v.empty() ? Num(1) : Mul(v);
    }
    return Num(1);
}

// Read e = a x + b y + c with constant a, b, c.
bool affineCoeffs(const Ex& e, const std::string& x, const std::string& y,
                         Ex& a, Ex& b, Ex& c) {
    std::vector<Ex> cy;
    if (!polyCoeffs(expand(e), y, cy) || cy.size() > 2) return false;
    if (cy.size() == 2 && dependsOn(cy[1], x)) return false;
    b = cy.size() == 2 ? cy[1] : Num(0);
    std::vector<Ex> cx;
    if (!polyCoeffs(expand(cy[0]), x, cx) || cx.size() > 2) return false;
    a = cx.size() == 2 ? cx[1] : Num(0);
    c = cx[0];
    if (dependsOn(a, x) || dependsOn(a, y) || dependsOn(b, x) || dependsOn(b, y) ||
        dependsOn(c, x) || dependsOn(c, y))
        return false;
    return true;
}

// y' = (a x + b y + c)/(d x + e y + f) with non-parallel lines is reduced to
// a homogeneous equation by moving the origin to the intersection point.
bool tryAffineHomogeneous(Builder& b, const Ex& yp) {
    Ex frac = together(yp);
    Ex num = numeratorOf(frac);
    Ex den = denominatorOf(frac);
    if (!num || !den || den->isOne()) return false;
    Ex a, bb, c, d, e, f;
    if (!affineCoeffs(num, b.x, b.y, a, bb, c)) return false;
    if (!affineCoeffs(den, b.x, b.y, d, e, f)) return false;
    if (c->isZero() && f->isZero()) return false;  // already homogeneous
    Ex det = simplify(Add(Mul(a, e), Mul(Num(-1), Mul(bb, d))));
    if (det->isZero()) return false;               // parallel lines
    Ex x0 = simplify(Mul(Add(Mul(bb, f), Mul(Num(-1), Mul(c, e))), Pow(det, Num(-1))));
    Ex y0 = simplify(Mul(Add(Mul(c, d), Mul(Num(-1), Mul(a, f))), Pow(det, Num(-1))));
    Ex X = Add(Sym(b.x), Mul(Num(-1), x0));
    Ex Y = Add(Sym(b.y), Mul(Num(-1), y0));
    // The recursive solve is in fresh variables; use the homogeneous form
    // (a x + b y)/(d x + e y) and shift its answer back afterwards.
    Ex rhs = simplify(Mul(Add(Mul(a, Sym(b.x)), Mul(bb, Sym(b.y))),
                          Pow(Add(Mul(d, Sym(b.x)), Mul(e, Sym(b.y))), Num(-1))));
    Result rr = solveODE(b.y + "' = " + toPlain(rhs), b.opt);
    if (!rr.ok) return false;
    auto back = [&](const Ex& ex) {
        if (!ex) return ex;
        return substitute(substitute(ex, b.x, X), b.y, Y);
    };
    if (rr.isExplicit) {
        // Y(X) is the solution in shifted coordinates; the original answer is
        // y = y0 + Y(x - x0), not Y(x - x0) itself.
        Ex shifted = substitute(rr.explicitY ? rr.explicitY : rr.solution, b.x, X);
        shifted = simplify(Add(y0, shifted));
        rr.solution = shifted;
        rr.explicitY = shifted;
    } else {
        rr.solution = back(rr.solution);
    }
    rr.paramX = rr.paramX ? simplify(Add(x0, rr.paramX)) : nullptr;
    rr.paramY = rr.paramY ? simplify(Add(y0, rr.paramY)) : nullptr;
    for (auto& s : rr.singular) s = back(s);
    for (auto& st : rr.steps) st.math = back(st.math);
    rr.normalized = yp;
    rr.typeId = "homogeneous";
    Step shift;
    shift.titleKey = "ode.t.shift_origin";
    shift.noteKey = "ode.n.shift_origin";
    shift.params = pjson({{"x0", toPlain(x0)}, {"y0", toPlain(y0)}});
    rr.steps.insert(rr.steps.begin(), shift);
    b.r = rr;
    return true;
}

// ln(y) = ln(y/x) + ln(x), so a difference ln(y) - ln(x) folds into the
// single scale-invariant logarithm ln(y/x).  Homogeneous equations are often
// written with the two logarithms separately.
Ex foldLogQuotients(const Ex& e, const std::string& y, const std::string& x) {
    if (!e) return e;
    if (e->isFunc("ln") && e->args.size() == 1 && e->args[0]->isSym(y))
        return Add(Fn("ln", {Mul(Sym(y), Pow(Sym(x), Num(-1)))}), Fn("ln", {Sym(x)}));
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    for (auto& c : e->args) v.push_back(foldLogQuotients(c, y, x));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

// True when y' = f(y/x).  subOut receives f(v) after the y = v·x substitution,
// with a stray constant x factor cancelled.  The numeric probe covers the case
// where simplify leaves an uncancelled common factor.
bool homogeneousForm(const Ex& yp, const std::string& x, const std::string& y,
                            Ex* subOut) {
    if (!dependsOn(yp, y)) return false;
    Ex v = Sym("v");
    Ex sub = substitute(foldLogQuotients(yp, y, x), y, Mul(v, Sym(x)));
    sub = expand(simplify(sub));
    if (dependsOn(sub, x)) {
        // simplify sometimes leaves a common x factor uncancelled, e.g.
        // v·x/(x−v·x) + x/(x−v·x).  Homogeneity means the value cannot change
        // with x at fixed v, so probe two scales before giving up.
        bool homogeneous = true;
        for (double vv : {0.37, 1.23, -0.71, 2.1}) {
            bool ok1 = false, ok2 = false;
            std::map<std::string, double> at1{{"v", vv}, {x, 1.0}};
            std::map<std::string, double> at2{{"v", vv}, {x, 2.5}};
            const double f1 = evalReal(sub, at1, &ok1);
            const double f2 = evalReal(sub, at2, &ok2);
            if (!ok1 || !ok2 || !std::isfinite(f1) || !std::isfinite(f2) ||
                std::fabs(f1 - f2) > 1e-8 * (1.0 + std::fabs(f1))) {
                homogeneous = false;
                break;
            }
        }
        if (!homogeneous) return false;
        sub = substitute(sub, x, Num(1));
    }
    if (subOut) *subOut = sub;
    return true;
}

bool tryHomogeneous(Builder& b, const Ex& yp) {
    Ex sub;
    if (!homogeneousForm(yp, b.x, b.y, &sub)) return false;
    Ex v = Sym("v");
    b.r.order = 1;
    b.step("ode.t26", sub, "ode.n23");
    b.step("ode.t27", Add({v, Mul(Sym(b.x), Deriv(v, b.x, 1))}), "ode.n24");
    Ex Fv = sub;
    Ex num = simplify(Add(Fv, Mul(Num(-1), v)));
    if (num->isZero()) {
        Ex sol = Mul(Cst(1), Sym(b.x));
        b.step("ode.t28", sol, "ode.n25");
        setSolution(b.r, "homogeneous", sol, true, sol);
        return true;
    }
    // F(v) - v can be a sum of fractions.  Integrating 1/(sum) directly hides
    // the rational structure from the integrator, so combine it first.
    Ex combined = together(num);
    if (combined && !combined->isZero()) num = combined;
    Ex integral = integrate(Pow(num, Num(-1)), "v");
    // Back-substituting v = y/x inside an unevaluated Integral would leave an
    // invalid integral whose variable is y/x; let another method try instead.
    if (hasUnevaluatedIntegral(integral)) return false;
    Ex sol = Add(integral, Mul(Num(-1), lnAbs(Sym(b.x))));
    b.step("ode.t29", num, "ode.n26");
    b.step("ode.t30", sol, "ode.n27");
    b.step("ode.t31", substituteSubexpr(sol, v, Mul(Sym(b.y), Pow(Sym(b.x), Num(-1)))), "ode.n28");
    // constant/singular solutions from F(v)-v=0
    auto roots = solvePoly(num, "v");
    for (auto& rr : roots) {
        if (!dependsOn(rr, "v")) {
            b.r.singular.push_back(simplify(Mul(Sym(b.x), rr)));
        }
    }
    // try explicit y
    Ex implicit = substituteSubexpr(sol, v, Mul(Sym(b.y), Pow(Sym(b.x), Num(-1))));
    Ex ex = tryExplicit(Add(implicit, Mul(Num(-1), Cst(1))), b.x, b.y);
    setSolution(b.r, "homogeneous", implicit, ex != nullptr, ex);
    b.r.normalized = yp;
    // verify via exact relation u_x N - u_y M, M=-F, N=1
    verifyImplicit(b.r, implicit, Mul(Num(-1), yp), Num(1), b.x, b.y, b.en);
    return true;
}

// Multiply an implicit solution by the least common denominator of its
// rational coefficients.  The family is unchanged because the constant on the
// right absorbs any nonzero scale, but the displayed form loses fractions:
// (1/2)x² + (1/2)y² = C becomes x² + y² = C.
Ex clearRationalScale(const Ex& e) {
    if (!e) return e;
    Ex expanded = expand(e);
    std::vector<Ex> terms = expanded->isAdd() ? expanded->args
                                              : std::vector<Ex>{expanded};
    long long lcm = 1;
    for (auto& term : terms) {
        Rational coeff(1);
        if (term->isNum()) {
            coeff = term->num;
        } else if (term->isMul()) {
            for (auto& f : term->args) {
                if (f->isNum()) coeff = coeff * f->num;
            }
        }
        if (!coeff.isZero()) {
            lcm = std::lcm(lcm, coeff.d);
            if (lcm > 1000000) return e;
        }
    }
    if (lcm <= 1) return e;
    return simplify(Mul(Num(Rational(lcm)), e));
}

// y' = f(x)·g(y) is equivalent to y'·(∂²y'/∂x∂y) − (∂y'/∂x)(∂y'/∂y) = 0.
bool separableForm(const Ex& yp, const std::string& x, const std::string& y) {
    if (!dependsOn(yp, y)) return false;
    Ex yp_x = simplify(diff(yp, x));
    Ex yp_y = simplify(diff(yp, y));
    Ex yp_xy = simplify(diff(yp_x, y));
    Ex test = simplify(Add(Mul(yp, yp_xy), Mul(Num(-1), Mul(yp_x, yp_y))));
    // A quotient such as (y²+1)ln(x)/x leaves the cross terms uncancelled
    // until the products are distributed.
    if (!test->isZero()) test = simplify(expand(test));
    return test->isZero();
}

bool trySeparable(Builder& b, const Ex& yp) {
    if (!separableForm(yp, b.x, b.y)) return false;
    // g(y) = yp at x=1, f(x) = yp/g
    Ex ype = expand(yp);
    // Normalise at x = 0 when possible: it keeps g(y) free of stray constants.
    Ex g = nullptr;
    for (int pt : {0, 1, 2, 3, 5, -1, 7, 11}) {
        try {
            Ex cand = expand(simplify(substitute(ype, b.x, Num(pt))));
            if (!cand || cand->isZero() || dependsOn(cand, b.x)) continue;
            bool ok = false;
            const double probe = evalReal(cand, {{b.y, 1.37}}, &ok);
            if (!ok || !std::isfinite(probe)) continue;
            g = cand;
            break;
        } catch (...) {}
    }
    if (!g) return false;
    // The substitution often leaves g as a sum of fractions.
    g = simplify(cancelCommon(together(g)));
    // The quotient carries an expanded numerator, so the shared y factor only
    // disappears after the fraction is combined and cancelled.
    Ex f = simplify(cancelCommon(together(Mul(ype, Pow(g, Num(-1))))));
    if (dependsOn(f, b.y)) return false;
    // Strip a constant scale from g(y): the solution family is unchanged, but
    // the displayed split becomes sin(x)·cos(y) instead of sin(x)/sin(1).
    if (g->isMul()) {
        std::vector<Ex> cst, rest;
        for (auto& fac : g->args) {
            if (dependsOn(fac, b.y)) rest.push_back(fac);
            else cst.push_back(fac);
        }
        if (!cst.empty() && !rest.empty()) {
            Ex c = cst.size() == 1 ? cst[0] : Mul(cst);
            if (!c->isZero()) {
                g = rest.size() == 1 ? rest[0] : Mul(rest);
                f = simplify(cancelCommon(together(Mul(f, c))));
            }
        }
    }
    // An additive g can still carry a constant scale from the evaluation
    // point: x0 = 2 gives g = ln(2)(y²+1)/2.  Dividing by g(y0) moves the
    // whole constant into f, where it cancels, so ln 2 never reaches the
    // answer.
    if (g->isAdd()) {
        for (int y0 : {0, 1, 2}) {
            try {
                Ex k = simplify(substitute(g, b.y, Num(y0)));
                if (!k || k->isZero() || dependsOn(k, b.y) || equals(k, Num(1))) continue;
                Ex g2 = simplify(cancelCommon(together(Mul(g, Pow(k, Num(-1))))));
                if (!g2 || !dependsOn(g2, b.y) || dependsOn(g2, b.x)) continue;
                if (toPlain(g2).size() > toPlain(g).size()) continue;
                Ex f2 = simplify(cancelCommon(together(Mul(f, k))));
                if (!f2 || dependsOn(f2, b.y)) continue;
                g = g2;
                f = f2;
                break;
            } catch (...) {
                // g may be singular at this y0; try the next point.
            }
        }
    }
    b.r.order = 1;
    b.step("ode.t32", Mul(f, g), "ode.n29", pjson({{"n0", toPretty(f)}, {"n1", toPretty(g)}}));
    Ex Ig = integrate(Pow(g, Num(-1)), b.y);
    Ex If = integrate(f, b.x);
    Ex sol = clearRationalScale(Add(Ig, Mul(Num(-1), If)));
    b.step("ode.t33", Add({Mul(Pow(g, Num(-1)), b.P), Mul(Num(-1), f)}), "ode.n30");
    b.step("ode.t34", sol, "ode.n31");
    // singular constant solutions
    auto roots = solvePoly(g, b.y);
    for (auto& rr : roots) {
        if (dependsOn(rr, b.y)) continue;
        bool dup = false;
        for (auto& s : b.r.singular) if (equals(s, rr)) { dup = true; break; }
        if (!dup) b.r.singular.push_back(rr);
    }
    Ex ex = tryExplicit(Add(sol, Mul(Num(-1), Cst(1))), b.x, b.y);
    setSolution(b.r, "separable", sol, ex != nullptr, ex);
    b.r.normalized = yp;
    verifyImplicit(b.r, sol, Mul(Num(-1), yp), Num(1), b.x, b.y, b.en);
    return true;
}

bool tryLinearSub(Builder& b, const Ex& yp0) {
    // y' = f(a x + y)
    Ex yp = expand(yp0);
    Ex yx = simplify(diff(yp, b.x));
    Ex yy = simplify(diff(yp, b.y));
    if (yy->isZero() || yx->isZero()) return false;
    Ex a = simplify(Mul(yx, Pow(yy, Num(-1))));
    if (dependsOn(a, b.x) || dependsOn(a, b.y)) return false;
    Ex u = Add(Mul(a, Sym(b.x)), Sym(b.y));
    // Expanded f contains no literal (a·x+y) subexpression, so substitute
    // y = u − a·x and simplify before checking dependence.
    Ex fu = simplify(substitute(yp, b.y, Add(Sym("u"), Mul(Num(-1), Mul(a, Sym(b.x))))));
    fu = simplify(expand(fu));
    if (dependsOn(fu, b.x) || dependsOn(fu, b.y)) return false;
    // u' = a + f(u).  A zero right-hand side makes 1/u' a division by zero;
    // u is constant, which this substitution cannot express as x + C.
    Ex rhs = simplify(Add(a, fu));
    if (rhs->isZero()) return false;
    Ex Ig = integrate(Pow(rhs, Num(-1)), "u");
    if (hasUnevaluatedIntegral(Ig)) return false;
    Ex solU = Add(Ig, Mul(Num(-1), Sym(b.x)));
    Ex sol = substituteSubexpr(solU, Sym("u"), u);
    b.r.order = 1;
    b.step("ode.t35", rhs, "ode.n32");
    b.step("ode.t36", u, "ode.n33");
    b.step("ode.t37", solU, "ode.n34");
    b.step("ode.t38", sol, "ode.n35");
    Ex ex = tryExplicit(Add(sol, Mul(Num(-1), Cst(1))), b.x, b.y);
    setSolution(b.r, "linear_sub", sol, ex != nullptr, ex);
    b.r.normalized = yp;
    verifyImplicit(b.r, sol, Mul(Num(-1), yp), Num(1), b.x, b.y, b.en);
    return true;
}

// ---------------------------------------------------------------- catalogue
// Solve-free membership tests for the first-order families.  Each mirrors the
// precondition of the solver with the same type id, so `alsoForms` can report
// every family an equation belongs to without running another solver.
bool exactForm(const Ex& M, const Ex& N, const std::string& x, const std::string& y) {
    Ex d = simplify(Add(simplify(diff(M, y)), Mul(Num(-1), simplify(diff(N, x)))));
    return d->isZero();
}

bool linearForm(const std::vector<TermPow>& ts) {
    if (ts.empty()) return false;
    for (auto& t : ts) {
        if (!t.exp->isNum() || !t.exp->num.isInt()) return false;
        long long n = t.exp->num.n;
        if (n < 0 || n > 1) return false;
    }
    return true;
}

bool bernoulliForm(const std::vector<TermPow>& ts) {
    if (ts.empty() || !coeffOf(ts, 0)->isZero()) return false;
    int others = 0;
    for (auto& t : ts) {
        if (!t.exp->isNum()) return false;
        if (t.exp->num == Rational(0) || t.exp->num == Rational(1)) continue;
        ++others;
    }
    return others == 1;
}

bool riccatiForm(const std::vector<TermPow>& ts) {
    if (ts.empty() || coeffOf(ts, 2)->isZero()) return false;
    for (auto& t : ts) {
        if (!t.exp->isNum() || !t.exp->num.isInt()) return false;
        long long n = t.exp->num.n;
        if (n < 0 || n > 2) return false;
    }
    return true;
}

bool linearSubForm(const Ex& yp0, const std::string& x, const std::string& y) {
    Ex yp = expand(yp0);
    Ex yx = simplify(diff(yp, x));
    Ex yy = simplify(diff(yp, y));
    if (yy->isZero() || yx->isZero()) return false;
    Ex a = simplify(Mul(yx, Pow(yy, Num(-1))));
    if (dependsOn(a, x) || dependsOn(a, y)) return false;
    Ex fu = simplify(substitute(yp, y, Add(Sym("u"), Mul(Num(-1), Mul(a, Sym(x))))));
    fu = simplify(expand(fu));
    return !dependsOn(fu, x) && !dependsOn(fu, y);
}

// Every first-order family that matches, in catalogue order.  The primary
// answer is whichever entry the solver reaches first; the rest are reported as
// alternatives.
std::vector<std::string> firstOrderForms(const Ex& yp, const Ex* M, const Ex* N,
                                                const std::string& x, const std::string& y) {
    std::vector<std::string> forms;
    std::vector<TermPow> ts;
    if (!powerTerms(yp, y, ts)) ts.clear();
    if (separableForm(yp, x, y)) forms.push_back("separable");
    // A pure quadrature y' = f(x) is trivially exact; it keeps that label at
    // the end of the pipeline instead of being listed as an exact form.
    if (M && N && (dependsOn(*M, y) || dependsOn(*N, y)) && exactForm(*M, *N, x, y))
        forms.push_back("exact");
    if (linearForm(ts)) forms.push_back("linear");
    if (bernoulliForm(ts)) forms.push_back("bernoulli");
    if (homogeneousForm(yp, x, y)) forms.push_back("homogeneous");
    if (riccatiForm(ts)) forms.push_back("riccati");
    if (linearSubForm(yp, x, y)) forms.push_back("linear_sub");
    return forms;
}

// μ is only defined up to sign; removing |·| keeps the derivatives clean.
Ex stripAbs(const Ex& e) {
    if (!e) return e;
    if (e->isFunc("abs") && e->args.size() == 1) return stripAbs(e->args[0]);
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    for (auto& a : e->args) v.push_back(stripAbs(a));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

// Exact equation from M dx + N dy = 0.  When allowIntegratingFactor is false
// only the exactness test runs, so the caller can place the integrating-factor
// search later in the catalogue (see docs/engine/classification_order.md).
bool tryExact(Builder& b, const Ex& F, const Ex& M, const Ex& N, bool fromForm,
                     bool allowIntegratingFactor) {
    Ex My = simplify(diff(M, b.y));
    Ex Nx = simplify(diff(N, b.x));
    Ex d = simplify(Add(My, Mul(Num(-1), Nx)));
    b.r.order = 1;
    if (d->isZero()) {
        Ex u0 = integrate(M, b.x);
        Ex phiP = simplify(Add(N, Mul(Num(-1), diff(u0, b.y))));
        Ex phi = integrate(phiP, b.y);
        Ex u = simplify(Add(u0, phi));
        if (hasUnevaluatedIntegral(u)) return false;

        b.step("ode.t39", My, "ode.n36", pjson({{"n0", toPretty(My)}, {"n1", toPretty(Nx)}}));
        b.step("ode.t40", u, "ode.n37", pjson({{"n0", toPretty(phiP)}, {"n1", toPretty(phi)}}));
        b.step("ode.t41", u, "ode.n38");
        Ex ex = tryExplicit(Add(u, Mul(Num(-1), Cst(1))), b.x, b.y);
        setSolution(b.r, "exact", u, ex != nullptr, ex);
        b.r.normalized = F;
        verifyImplicit(b.r, u, M, N, b.x, b.y, b.en);
        return true;
    }
    if (!allowIntegratingFactor) return false;
    // integrating factors
    struct Try { Ex mu; std::string kind; };
    std::vector<Try> tries;
    try {
        Ex f1 = simplify(Mul(d, Pow(N, Num(-1))));
        if (!dependsOn(f1, b.y)) {
            Ex mu = stripAbs(simplify(expOf(integrate(f1, b.x))));
            tries.push_back({mu, "μ(x) = e^(∫ (M_y − N_x)/N dx)"});
        }
    } catch (...) {}
    try {
        Ex f2 = simplify(Mul(Num(-1), d, Pow(M, Num(-1))));
        if (!dependsOn(f2, b.x)) {
            Ex mu = stripAbs(simplify(expOf(integrate(f2, b.y))));
            tries.push_back({mu, "μ(y) = e^(∫ (N_x − M_y)/M dy)"});
        }
    } catch (...) {}
    try {
        Ex den = simplify(Add(Mul(Sym(b.x), M), Mul(Num(-1), Mul(Sym(b.y), N))));
        // u = xy: μ'/μ = -(M_y - N_x)/(xM - yN), so the sign is negated here.
        Ex f3 = simplify(Mul(Num(-1), d, Pow(den, Num(-1))));
        Ex sub = simplify(substitute(f3, b.y, Mul(Sym("u"), Pow(Sym(b.x), Num(-1)))));
        if (!dependsOn(sub, b.x) && !dependsOn(sub, b.y)) {
            Ex mu = stripAbs(simplify(expOf(integrate(sub, "u"))));
            mu = substitute(mu, "u", Mul(Sym(b.x), Sym(b.y)));
            tries.push_back({mu, "μ(xy) = e^(∫ f(u) du), u = xy"});
        }
    } catch (...) {}
    try {
        Ex den = simplify(Add(Mul(Num(-1), M), N)); // N-M
        Ex f4 = simplify(Mul(d, Pow(den, Num(-1))));
        Ex u = Add(Sym(b.x), Sym(b.y));
        Ex sub = simplify(substitute(f4, b.y, Add(Sym("u"), Mul(Num(-1), Sym(b.x)))));
        if (!dependsOn(sub, b.x) && !dependsOn(sub, b.y)) {
            Ex mu = stripAbs(simplify(expOf(integrate(sub, "u"))));
            mu = substitute(mu, "u", u);
            tries.push_back({mu, "μ(x+y) = e^(∫ f(u) du), u = x+y"});
        }
    } catch (...) {}
    try {
        // μ = x^a y^b.  Exactness of μM dx + μN dy requires
        //   M_y + b M/y = N_x + a N/x,
        // a linear system in (a, b).  Generic rational sample points recover
        // the exponents without symbolic case splitting.
        auto ratAt = [&](const Ex& e, const Rational& xv, const Rational& yv,
                         Rational& out) -> bool {
            Ex v = simplify(substitute(substitute(e, b.x, Num(xv)), b.y, Num(yv)));
            if (!v || !v->isNum()) return false;
            out = v->num;
            return true;
        };
        Ex Mx = Mul(Num(-1), N, Pow(Sym(b.x), Num(-1)));
        Ex My = Mul(M, Pow(Sym(b.y), Num(-1)));
        Ex Nx = diff(N, b.x);
        Ex MyRaw = diff(M, b.y);
        const Rational pts[4][2] = {{Rational(2), Rational(3)},
                                    {Rational(3), Rational(5)},
                                    {Rational(5), Rational(2)},
                                    {Rational(7), Rational(4)}};
        std::vector<std::vector<Ex>> rows;
        std::vector<Ex> rhs;
        for (auto& pt : pts) {
            Rational vx, vy, vn, vm;
            if (!ratAt(Mx, pt[0], pt[1], vx) || !ratAt(My, pt[0], pt[1], vy)) continue;
            if (!ratAt(Nx, pt[0], pt[1], vn) || !ratAt(MyRaw, pt[0], pt[1], vm)) continue;
            rows.push_back({Num(vx), Num(vy)});
            rhs.push_back(Num(vn - vm));
        }
        std::vector<Ex> ab;
        if (rows.size() >= 2 && solveRationalSystem(rows, rhs, ab) && ab.size() == 2 &&
            ab[0]->isNum() && ab[1]->isNum()) {
            Ex mu = simplify(Mul(Pow(Sym(b.x), ab[0]), Pow(Sym(b.y), ab[1])));
            if (mu && !mu->isZero()) {
                const std::string kind =
                    "μ = x^" + rationalToString(ab[0]->num) +
                    " y^" + rationalToString(ab[1]->num);
                tries.push_back({mu, kind});
            }
        }
    } catch (...) {}
    for (auto& tr : tries) {
        if (!tr.mu) continue;
        Ex M2 = simplify(Mul(tr.mu, M));
        Ex N2 = simplify(Mul(tr.mu, N));
        if (!isZero(Add(simplify(diff(M2, b.y)), Mul(Num(-1), simplify(diff(N2, b.x)))))) continue;
        Ex u0 = integrate(M2, b.x);
        Ex phiP = simplify(Add(N2, Mul(Num(-1), diff(u0, b.y))));
        Ex phi = integrate(phiP, b.y);
        Ex u = simplify(Add(u0, phi));
        if (hasUnevaluatedIntegral(u)) continue;
        // An antiderivative that does not differentiate back to N2 means the
        // integrator lost a term (for example, an extra x from a hidden
        // x + y / sqrt(x + y) cancellation).  Reject the candidate instead of
        // reporting a potential that misses the equation.
        bool consistent = true;
        for (int axis = 0; axis < 2 && consistent; ++axis) {
            const std::string& var = axis == 0 ? b.x : b.y;
            Ex want = axis == 0 ? M2 : N2;
            Ex resid = simplify(Add(diff(u, var), Mul(Num(-1), want)));
            std::vector<std::string> ns;
            collectSymbols(resid, ns);
            consistent = resid->isZero() || numericallyZero(resid, ns, 8, 1e-6);
        }
        if (!consistent) continue;
        b.step("ode.t42", d, "ode.n39", pjson({{"n0", toPretty(My)}, {"n1", toPretty(Nx)}}));
        b.step("ode.t43", tr.mu, "ode.n40", pjson({{"n0", tr.kind}}));
        b.step("ode.t44", u, "ode.n41", pjson({{"n0", toPretty(phiP)}, {"n1", toPretty(phi)}}));
        b.step("ode.t45", u, "ode.n42");
        Ex ex = tryExplicit(Add(u, Mul(Num(-1), Cst(1))), b.x, b.y);
        setSolution(b.r, "integrating_factor", u, ex != nullptr, ex);
        b.r.normalized = F;
        verifyImplicit(b.r, u, M2, N2, b.x, b.y, b.en);
        return true;
    }
    return false;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
