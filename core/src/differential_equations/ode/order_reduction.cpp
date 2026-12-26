// infinit — ordinary differential equation solver: order reduction implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// A short symbol that does not occur in F, used for the reduction variable.
// Identifiers beginning with an underscore confuse the implicit-product
// preprocessor, so only plain letters are considered.
std::string freshSymbol(const Ex& F) {
    std::vector<std::string> syms;
    collectSymbols(F, syms);
    for (const char* cand : {"p", "q", "r", "w", "u", "v", "s", "k"}) {
        bool used = false;
        for (auto& s : syms) if (s == cand) { used = true; break; }
        if (!used) return cand;
    }
    return "p";
}

// Highest derivative of y with respect to x that occurs in F.
int maxOrderOf(const Ex& F, const std::string& x) {
    int best = 0;
    std::function<void(const Ex&)> scan = [&](const Ex& e) {
        if (!e) return;
        if (isDeriv(e) && e->args.size() == 3 && e->args[1]->isSym(x))
            best = std::max(best, derivOrder(e));
        for (auto& c : e->args) scan(c);
    };
    scan(F);
    return best;
}

// y'' = p·dp/dy, y' = p, ... for the missing-independent-variable reduction.
// Only first and second derivatives are needed by the second-order method.
Ex reduceMissingX(const Ex& e, const std::string& y, const std::string& x,
                         const std::string& p, bool& ok) {
    if (!e) return e;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(y) && e->args[1]->isSym(x)) {
        const int k = derivOrder(e);
        if (k == 1) return Sym(p);
        if (k == 2) return Mul(Sym(p), Deriv(Sym(p), y, 1));
        ok = false;
        return e;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    for (auto& a : e->args) v.push_back(reduceMissingX(a, y, x, p, ok));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

// Autonomous second-order equation F(y'', y') = 0 that is quadratic in y''.
// Writing p = y' and q = y'' gives q = q(p); separating dx = dp/q and
// dy = p dp/q yields a parametric solution (x(p), y(p)).
bool solveAutonomousQuadratic(Builder& b, const Ex& F) {
    const std::string pName = freshSymbol(F);
    const std::string qName = pName == "q" ? "r" : "q";
    std::function<Ex(const Ex&)> toPQ = [&](const Ex& e) -> Ex {
        if (!e) return e;
        if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(b.y) &&
            e->args[1]->isSym(b.x)) {
            const int k = derivOrder(e);
            if (k == 2) return Sym(qName);
            if (k == 1) return Sym(pName);
            return e;
        }
        if (e->args.empty()) return e;
        std::vector<Ex> v;
        for (auto& a : e->args) v.push_back(toPQ(a));
        switch (e->kind) {
            case Kind::Add: return Add(v);
            case Kind::Mul: return Mul(v);
            case Kind::Pow: return Pow(v[0], v[1]);
            case Kind::Func: return Fn(e->name, v);
            default: return e;
        }
    };
    Ex G = toPQ(F);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), qName, cs) || cs.size() != 3) return false;
    Ex A = cs[2], B = cs[1], C = cs[0];
    for (const Ex* e : {&A, &B, &C}) {
        if (!*e) return false;
        if (dependsOn(*e, b.x) || dependsOn(*e, b.y) || dependsOn(*e, qName))
            return false;
    }
    if (!A || A->isZero()) return false;
    // When the linear term vanishes, q² = -C/A avoids the discriminant's
    // spurious √-1 factor and keeps the result on the real branch.
    if (B->isZero()) {
        Ex r2 = simplify(Mul(Num(-1), C, Pow(A, Num(-1))));
        if (!r2 || dependsOn(r2, b.x) || dependsOn(r2, b.y)) return false;
        Ex root2 = Sqrt(r2);
        for (int branch = 0; branch < 2; ++branch) {
            Ex qsol = branch == 0 ? root2 : Mul(Num(-1), root2);
            if (!qsol || qsol->isZero() || !dependsOn(qsol, pName)) continue;
            Ex xp = simplify(Add(integrate(Pow(qsol, Num(-1)), pName), Cst(1)));
            Ex yp = simplify(
                Add(integrate(Mul(Sym(pName), Pow(qsol, Num(-1))), pName), Cst(2)));
            if (hasUnevaluatedIntegral(xp) || hasUnevaluatedIntegral(yp)) continue;
            b.r.order = 2;
            b.step("ode.t.autonomous_quadratic", F, "ode.n.autonomous_quadratic");
            b.r.paramX = xp;
            b.r.paramY = yp;
            b.r.paramName = pName;
            b.r.ok = true;
            b.r.typeId = "reduction_missing_x";
            b.r.closedForm = true;
            b.r.normalized = F;
            b.r.checks.clear();
            return true;
        }
        return false;
    }
    Ex disc = simplify(Add(Pow(B, Num(2)), Mul(Num(-4), A, C)));
    if (!disc || dependsOn(disc, b.x) || dependsOn(disc, b.y)) return false;
    Ex root = Sqrt(disc);
    for (int branch = 0; branch < 2; ++branch) {
        Ex qsol = simplify(Mul(Add(Mul(Num(-1), B),
                                   branch == 0 ? root : Mul(Num(-1), root)),
                               Pow(Mul(Num(2), A), Num(-1))));
        if (!qsol || qsol->isZero()) continue;
        if (dependsOn(qsol, b.x) || dependsOn(qsol, b.y)) continue;
        if (!dependsOn(qsol, pName)) continue;
        Ex xp = simplify(Add(integrate(Pow(qsol, Num(-1)), pName), Cst(1)));
        Ex yp = simplify(
            Add(integrate(Mul(Sym(pName), Pow(qsol, Num(-1))), pName), Cst(2)));
        if (hasUnevaluatedIntegral(xp) || hasUnevaluatedIntegral(yp)) continue;
        b.r.order = 2;
        b.step("ode.t.autonomous_quadratic", F, "ode.n.autonomous_quadratic");
        b.r.paramX = xp;
        b.r.paramY = yp;
        b.r.paramName = pName;
        b.r.ok = true;
        b.r.typeId = "reduction_missing_x";
        b.r.closedForm = true;
        b.r.normalized = F;
        b.r.checks.clear();
        return true;
    }
    return false;
}

// y^(k) = p^(k-1) for the missing-dependent-variable reduction (p = y').
Ex reduceMissingY(const Ex& e, const std::string& y, const std::string& x,
                         const std::string& p) {
    if (!e) return e;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(y) && e->args[1]->isSym(x)) {
        const int k = derivOrder(e);
        if (k <= 1) return Sym(p);
        return Deriv(Sym(p), x, k - 1);
    }
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    for (auto& a : e->args) v.push_back(reduceMissingY(a, y, x, p));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

// ∫ dy/p(y) for the final step of the missing-x reduction.  The general
// integrator needs numeric quadratic coefficients, so a symbolic constant
// (the C from the p-equation) leaves forms such as 1/(y²+2C) unevaluated.
// Complete the square and return the elementary antiderivative in that case.
Ex integrateReciprocal(const Ex& p, const std::string& y) {
    Ex q = simplify(Pow(p, Num(-1)));
    bool closed = false;
    Ex direct = integrate(q, y, &closed);
    if (direct && !hasUnevaluatedIntegral(direct)) return direct;

    Ex coeff = Num(1), den = nullptr, expo = nullptr;
    Ex t = simplify(q);
    std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
    for (auto& f : facs) {
        if (f->isPow() && f->args[1]->isNum() && f->args[1]->num.isNeg() && !den) {
            den = f->args[0];
            expo = f->args[1];
        } else if (!dependsOn(f, y)) {
            coeff = Mul(coeff, f);
        } else {
            den = nullptr;
            break;
        }
    }
    if (!den) return direct;
    // sqrt(Q)^(-1) may survive simplification as Q^(-1/2).
    if (den->isPow() && den->args[1]->isNum() && den->args[1]->num == Rational(1, 2) &&
        expo->isNum() && expo->num == Rational(-1)) {
        den = den->args[0];
        expo = Num(Rational(-1, 2));
    }
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(den), y, cs) || cs.size() != 3) return direct;
    Ex A = cs[2], B = cs[1], C = cs[0];
    if (!A->isNum() || !B->isNum()) return direct;

    // den = A u^2 + K with u = y + B/(2A).
    Ex u = Add(Sym(y), Mul(B, Pow(Mul(Num(2), A), Num(-1))));
    Ex K = simplify(Add(C, Mul(Num(-1), Pow(B, Num(2)), Pow(Mul(Num(4), A), Num(-1)))));
    if (K->isZero()) {
        if (expo->isNum() && expo->num == Rational(-1))
            return simplify(Mul(Num(-1), coeff, Pow(A, Num(-1)), Pow(u, Num(-1))));
        if (expo->isNum() && expo->num == Rational(-1, 2))
            return simplify(Mul(coeff, Pow(Sqrt(A), Num(-1)),
                                Fn("ln", {Fn("abs", {u})})));
        return direct;
    }
    const bool negA = A->isNum() && A->num.isNeg();
    const bool negK = K->isNum() && K->num.isNeg();
    // ∫ du/(K + A u²): the coefficient carries the sign of A, and the
    // antiderivative switches from atan to artanh when A and K differ in sign.
    if (expo->isNum() && expo->num == Rational(-1)) {
        if (K->isNum() && (negA != negK)) {
            Ex out = Mul(coeff, negA ? Num(1) : Num(-1), Pow(Sqrt(Mul(Num(-1), A, K)), Num(-1)),
                         Fn("atanh", {Mul(u, Sqrt(Mul(Num(-1), A, Pow(K, Num(-1)))))}));
            return simplify(out);
        }
        // K is symbolic: present the branch where K has the sign of A, which
        // keeps the square root real.  The other sign is obtained by
        // analytically continuing the arbitrary constant.
        Ex out = Mul(coeff, negA ? Num(-1) : Num(1), Pow(Sqrt(Mul(A, K)), Num(-1)),
                     Fn("atan", {Mul(u, Sqrt(Mul(A, Pow(K, Num(-1)))))}));
        return simplify(out);
    }
    if (expo->isNum() && expo->num == Rational(-1, 2)) {
        if (negA) {
            // ∫ du/√(K − |A|u²) = asin(u√(|A|/K))/√|A| (K > 0 branch).
            Ex out = Mul(coeff, Pow(Sqrt(Mul(Num(-1), A)), Num(-1)),
                         Fn("asin", {Mul(u, Sqrt(Mul(Num(-1), A, Pow(K, Num(-1)))))}));
            return simplify(out);
        }
        if (K->isNum() && negK) {
            // ∫ du/√(A u² − |K|) = arcosh(u√(A/|K|))/√A.
            Ex out = Mul(coeff, Pow(Sqrt(A), Num(-1)),
                         Fn("acosh", {Mul(u, Sqrt(Mul(A, Pow(Mul(Num(-1), K), Num(-1)))))}));
            return simplify(out);
        }
        Ex out = Mul(coeff, Pow(Sqrt(A), Num(-1)),
                     Fn("asinh", {Mul(u, Sqrt(Mul(A, Pow(K, Num(-1)))))}));
        return simplify(out);
    }
    return direct;
}

// Isolate p from an implicit relation u(y,p) = C, including the quadratic
// energy relations produced by p·dp/dy = f(y).
Ex isolatePFromRelation(const Ex& u, const std::string& indep, const std::string& p) {
    Ex lin = tryExplicit(Add(u, Mul(Num(-1), Cst(1))), indep, p);
    if (lin) return lin;
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(u), p, cs) || cs.size() != 3) return nullptr;
    Ex A = cs[2], B = cs[1], C0 = cs[0];
    if (!A || A->isZero()) return nullptr;
    Ex C1 = Add(C0, Mul(Num(-1), Cst(1)));
    Ex disc = simplify(Add(Pow(B, Num(2)), Mul(Num(-4), A, C1)));
    Ex sq = Sqrt(disc);
    return simplify(Mul(Add(Mul(Num(-1), B), sq), Num(Rational(1, 2)), Pow(A, Num(-1))));
}

bool solveMissingDependent(Builder& b, const Ex& F, int order) {
    const std::string pName = freshSymbol(F);
    Ex G = reduceMissingY(F, b.y, b.x, pName);
    // If nothing was substituted the dependent variable is not the base of any
    // derivative in F.  The recursive call would see the same equation with the
    // same shape and never terminate, so refuse instead.
    if (toPlain(G) == toPlain(F)) {
        b.fail("ode.f16");
        return true;
    }
    // If only the highest derivative occurs, this is plain repeated
    // integration y^(n) = f(x); keep the established type id for that case.
    bool onlyHighest = true;
    std::function<void(const Ex&)> scan = [&](const Ex& e) {
        if (!e) return;
        if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(b.y) &&
            e->args[1]->isSym(b.x) && derivOrder(e) < order)
            onlyHighest = false;
        for (auto& c : e->args) scan(c);
    };
    scan(F);
    const std::string typeId = onlyHighest ? "direct_integration" : "reduction_missing_y";

    // y^(n) = f(x): repeated quadrature is clearer than a p-substitution.
    if (onlyHighest) {
        std::vector<Ex> a;
        Ex rhs;
        if (extractLinearODE(F, b.y, b.x, a, rhs)) {
            const int n = (int)a.size() - 1;
            if (n == order && n >= 1 && !a[n]->isZero()) {
                Ex f = simplify(Mul(rhs, Pow(a[n], Num(-1))));
                b.step("ode.t48", F, "ode.n45", pjson({{"n0", std::to_string(n)}, {"n1", std::to_string(n)}}));
                Ex cur = f;
                for (int k = 1; k <= n; ++k) {
                    cur = integrate(cur, b.x);
                    cur = Add(cur, Cst(k));
                    cur = expand(cur);
                    const std::string cname = k == 1 ? "C" : "C" + std::to_string(k);
                    b.step("ode.t49", cur, "ode.n46", pjson({{"t0", std::to_string(k)}, {"n0", cname}}));
                }
                setSolution(b.r, typeId, cur, true, cur);
                b.r.normalized = F;
                b.r.checks.clear();
                verifyExplicit(b.r, F, cur, b.x, b.y, b.en);
                return true;
            }
        }
    }

    b.step("ode.t50", F, "ode.n47", pjson({{"n0", std::to_string(order)}}));
    b.step("ode.t51", G, "ode.n48", pjson({{"t0", pName}, {"n0", pName}, {"n1", pName}, {"n2", pName}, {"n3", pName}, {"n4", pName}}));

    OdeOptions o = b.opt;
    o.x = b.x;
    o.y = pName;
    o.particular.clear();
    o.simplifyAttempts = 0;
    Result rr;
    try {
        rr = solveODE(toPlain(G) + " = 0", o);
    } catch (...) {
        b.fail("ode.f1");
        return true;
    }
    if (rr.ok)
        b.text("ode.t52", "ode.n49", pjson({{"n0", pName}, {"n1", pName}}));
    for (auto& s : rr.steps) b.r.steps.push_back(s);
    if (!rr.ok) {
        b.fail("ode.f2", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }
    if (rr.numericOnly || (!rr.isExplicit && !rr.solution)) {
        b.fail("ode.f2", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }

    Ex pSol = rr.isExplicit ? rr.explicitY : nullptr;
    if (!pSol && rr.solution)
        pSol = tryExplicit(Add(rr.solution, Mul(Num(-1), Cst(1))), b.x, pName, true);
    if (!pSol) {
        Ex rel = substituteSubexpr(rr.solution, Sym(pName), Deriv(b.Y, b.x, 1));
        b.step("ode.t53", rel, "ode.n50", pjson({{"n0", pName}, {"n1", pName}}));
        setSolution(b.r, typeId, rel, false, nullptr);
        b.r.normalized = F;
        b.r.checks.clear();
        suggestDirectMethod(b, F, order);
        return true;
    }

    Ex y = Add(integrate(pSol, b.x), Cst(order));
    // Keep square roots over the whole radicand: simplify() may split
    // sqrt(-2(C+x)) into sqrt(-2)sqrt(C+x), which obscures the real domain.
    y = expand(y);
    b.step("ode.t54", y, "ode.n51", pjson({{"n0", pName}, {"n1", std::to_string(order)}}));
    setSolution(b.r, typeId, y, true, y);
    b.r.normalized = F;
    b.r.checks.clear();
    verifyExplicit(b.r, F, y, b.x, b.y, b.en);
    suggestDirectMethod(b, F, order);
    return true;
}


// Autonomous conservative equation y'' = f(y): multiply by y' and integrate
// once to the energy first integral E = y'^2/2 + V(y) = C1 with V' = -f.
// The general second integral is often non-elementary (y'' + y^3 = 0 has an
// elliptic integral), but the energy relation is exact and independently
// checkable: dE/dx = y' (y'' - f(y)) = 0.
bool solveConservativeSecondOrder(Builder& b, const Ex& F) {
    Ex marker = Sym("__q");
    Ex G = substituteSubexpr(F, Deriv(Sym(b.y), b.x, 2), marker);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2 ||
        cs[1]->isZero())
        return false;
    Ex rhs = simplify(expand(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1)))));
    if (!rhs) return false;
    const Ex velocity = Deriv(Sym(b.y), b.x, 1);
    Ex rhsV = substituteSubexpr(rhs, velocity, Sym("__v"));
    if (dependsOn(rhsV, b.x) || dependsOn(rhsV, "__v") ||
        dependsOn(rhsV, "__q"))
        return false;
    if (!dependsOn(rhsV, b.y)) return false;
    std::vector<std::string> rhsSyms;
    collectSymbols(rhsV, rhsSyms);
    for (const auto& name : rhsSyms)
        if (name != b.y) return false;

    // V(y) = - integral f(y) dy; reject when the quadrature is not elementary.
    Ex V = integrate(Mul(Num(-1), rhs), b.y);
    if (!V || hasUnevaluatedIntegral(V)) return false;
    V = simplify(V);
    Ex dV = simplify(diff(V, b.y));
    Ex symbolicResidual = simplify(expand(Add(rhs, dV)));
    const bool symbolicOk = symbolicResidual && symbolicResidual->isZero();
    if (!symbolicOk) return false;

    // Independent chain-rule check of the energy along the ODE.
    Ex yp = Deriv(Sym(b.y), b.x, 1);
    Ex energy = Add(Mul(Num(1), Pow(yp, Num(2)), Pow(Num(2), Num(-1))), V);
    Ex dEdx = simplify(expand(Add(Mul(yp, rhs), Mul(yp, dV))));
    const bool derivOk = dEdx && dEdx->isZero();

    // Numerical energy stability from a sample initial state (y(0)=1, y'(0)=0).
    bool numericOk = false;
    double drift = std::numeric_limits<double>::infinity();
    numeric::OdeNumOptions nopt;
    nopt.rtol = 1e-8;
    nopt.atol = 1e-10;
    nopt.denseOutput = false;
    nopt.events = false;
    numeric::OdeTrajectory traj;
    const bool integrated = numeric::integrateSymbolicRhs(
        rhs, b.x, b.y, 2, 0.0, {1.0, 0.0}, 1.0, traj, nopt);
    if (integrated && !traj.t.empty() && traj.t.size() == traj.y.size()) {
        bool evOk = false;
        const double v0 = evalReal(V, {{b.y, 1.0}}, &evOk);
        if (evOk && std::isfinite(v0)) {
            const double e0 = 0.5 * 0.0 * 0.0 + v0;
            double maxDrift = 0.0;
            bool allFinite = true;
            for (size_t i = 0; i < traj.t.size(); ++i) {
                if (traj.y[i].size() < 2) { allFinite = false; break; }
                bool ok = false;
                const double vi = evalReal(V, {{b.y, traj.y[i][0]}}, &ok);
                if (!ok || !std::isfinite(vi) ||
                    !std::isfinite(traj.y[i][1])) {
                    allFinite = false;
                    break;
                }
                const double e = 0.5 * traj.y[i][1] * traj.y[i][1] + vi;
                maxDrift = std::max(maxDrift, std::fabs(e - e0));
            }
            drift = maxDrift;
            numericOk = allFinite && std::isfinite(maxDrift) && maxDrift <= 1e-5;
        }
    }

    b.r.ok = true;
    b.r.order = 2;
    b.r.normalized = F;
    Ex relation = simplify(Add(energy, Mul(Num(-1), Cst(1))));
    setSolution(b.r, "reduction_missing_x", relation, false, nullptr);
    b.r.method = "energy_first_integral";
    b.r.steps.clear();
    b.step("ode.t.energy_first_integral", F, "ode.n.energy_first_integral",
           pjson({{"V", toPlain(V)}}));
    b.step("ode.t.energy_relation", relation, "ode.n.energy_relation");
    b.r.checks.clear();
    const bool energyOk = symbolicOk && derivOk && numericOk;
    addCheckKey(b.r, "ode.c_energy", energyOk,
                energyOk ? "ode.c_energy_ok"
                         : "ode.c_energy_numeric_fail",
                pjson({{"drift", std::to_string(drift)}}));
    if (integrated && !traj.t.empty()) {
        b.r.trajectoryX = traj.t;
        b.r.trajectoryY = traj.y;
        b.r.numericMethod = traj.method;
        b.r.numericSteps = traj.steps;
    }
    b.r.verified = energyOk;
    return true;
}

// Equations with no explicit x: substitute y′ = p(y), y″ = p·dp/dy.  Solve the
// resulting first-order equation for p(y), then separate dy/p(y) = dx.
bool solveMissingIndependentGeneric(Builder& b, const Ex& F, int order) {
    if (order != 2) {
        b.fail("ode.f3");
        return true;
    }
    const std::string pName = freshSymbol(F);
    bool reducible = true;
    Ex G = reduceMissingX(F, b.y, b.x, pName, reducible);
    if (!reducible) {
        b.fail("ode.f4");
        return true;
    }
    // Same guard as the missing-y reduction: an unchanged expression would be
    // handed back to the solver unchanged, forever.
    if (toPlain(G) == toPlain(F)) {
        b.fail("ode.f16");
        return true;
    }
    b.step("ode.t55", F, "ode.n52");
    b.step("ode.t56", G, "ode.n53", pjson({{"t0", pName}, {"n0", pName}, {"n1", pName}, {"n2", pName}, {"n3", pName}, {"n4", pName}, {"n5", pName}, {"n6", pName}}));

    OdeOptions o = b.opt;
    o.x = b.y;   // the reduced equation's independent variable is the old y
    o.y = pName;
    o.particular.clear();
    o.simplifyAttempts = 0;
    Result rr;
    try {
        rr = solveODE(toPlain(G) + " = 0", o);
    } catch (...) {
        b.fail("ode.f5", pjson({{"p0", pName}}));
        return true;
    }
    if (rr.ok)
        b.text("ode.t57", "ode.n54", pjson({{"n0", pName}, {"n1", pName}}));
    for (auto& s : rr.steps) b.r.steps.push_back(s);
    if (!rr.ok) {
        b.fail("ode.f6", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }
    if (rr.numericOnly || (!rr.isExplicit && !rr.solution)) {
        b.fail("ode.f6", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }

    Ex pSol = rr.isExplicit ? rr.explicitY : nullptr;
    if (!pSol && rr.solution) pSol = isolatePFromRelation(rr.solution, b.y, pName);
    if (!pSol) {
        Ex rel = substituteSubexpr(rr.solution, Sym(pName), Deriv(b.Y, b.x, 1));
        b.step("ode.t58", rel, "ode.n55", pjson({{"n0", pName}, {"n1", pName}}));
        setSolution(b.r, "reduction_missing_x", rel, false, nullptr);
        b.r.normalized = F;
        b.r.checks.clear();
        return true;
    }
    b.step("ode.t59", pSol, "ode.n56", pjson({{"t0", pName}, {"n0", pName}}));

    // Separate: dy/p(y) = dx, then integrate both sides.
    Ex antider = integrateReciprocal(pSol, b.y);
    Ex relation = simplify(Add(antider, Mul(Num(-1), Sym(b.x)), Mul(Num(-1), Cst(2))));
    b.step("ode.t60", relation, "ode.n57", pjson({{"n0", pName}, {"n1", pName}}));
    Ex ysol = tryExplicit(relation, b.x, b.y);
    b.r.normalized = F;
    b.r.checks.clear();
    if (ysol) {
        b.step("ode.t61", ysol, "ode.n58");
        setSolution(b.r, "reduction_missing_x", ysol, true, ysol);
        verifyExplicit(b.r, F, ysol, b.x, b.y, b.en);
    } else {
        setSolution(b.r, "reduction_missing_x", relation, false, nullptr);
        // u(x,y) = 0 solves y' = p(y) when u_x + p(y) u_y = 0.
        Ex ux = simplify(diff(relation, b.x));
        Ex uy = simplify(diff(relation, b.y));
        Ex cond = simplify(Add(ux, Mul(pSol, uy)));
        std::vector<std::string> syms;
        collectSymbols(cond, syms);
        bool good = cond->isZero() || numericallyZero(cond, syms, 8, 1e-6);
        addCheckKey(b.r, "ode.c_implicit", good,
                    good ? "ode.c_implicit_ok" : "ode.c_implicit_fail");
    }
    suggestDirectMethod(b, F, order);
    return true;
}

// Prefer the generic p = y' reduction whenever it yields a verified, finite
// relation.  Autonomous conservative equations whose second integral is
// non-elementary (for example y'' + y^3 = 0) fall back to the exact energy
// first integral, which is still independently checkable.
bool solveMissingIndependent(Builder& b, const Ex& F, int order) {
    if (order != 2) {
        b.fail("ode.f3");
        return true;
    }
    if (solveAutonomousQuadratic(b, F)) return true;
    const Result before = b.r;
    const bool genericReturned = solveMissingIndependentGeneric(b, F, order);
    const Result generic = b.r;
    bool genericUsable = genericReturned && generic.ok && generic.solution &&
                         !hasUnevaluatedIntegral(generic.solution);
    for (const auto& c : generic.checks)
        if (!c.ok) genericUsable = false;
    if (genericUsable) return true;
    b.r = before;
    if (solveConservativeSecondOrder(b, F)) return true;
    b.r = generic;
    return genericReturned;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
