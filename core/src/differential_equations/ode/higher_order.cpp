// infinit — ordinary differential equation solver: higher order implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- higher order
// True when e contains any derivative of y with respect to x.  dependsOn()
// deliberately treats y′ as an independent jet variable, so a nonlinear term
// such as (y′)² would otherwise be mistaken for a forcing term.
bool containsDerivOf(const Ex& e, const std::string& y, const std::string& x) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(y) && e->args[1]->isSym(x))
        return true;
    for (auto& c : e->args) if (containsDerivOf(c, y, x)) return true;
    return false;
}

bool extractLinearODE(const Ex& F, const std::string& y, const std::string& x,
                             std::vector<Ex>& a, Ex& rhs) {
    Ex e = expand(F);
    std::vector<Ex> terms = e->isAdd() ? e->args : std::vector<Ex>{e};
    a.clear();
    rhs = Num(0);
    for (auto& t : terms) {
        // find exactly one y-related factor
        std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
        int order = -1;
        Ex coef = Num(1);
        bool bad = false;
        for (auto& f : facs) {
            if (isDeriv(f) && f->args[0]->isSym(y) && f->args[1]->isSym(x)) {
                if (order != -1) { bad = true; break; }
                order = derivOrder(f);
                if (order < 1 || order > 8) { bad = true; break; }
                continue;
            }
            if (f->isSym(y)) {
                if (order != -1) { bad = true; break; }
                order = 0;
                continue;
            }
            if (!dependsOn(f, y) && !containsDerivOf(f, y, x)) {
                coef = Mul(coef, f);
                continue;
            }
            bad = true;
            break;
        }
        if (bad) return false;
        if (order == -1) {
            if (dependsOn(coef, y) || containsDerivOf(coef, y, x)) return false;
            rhs = Add(rhs, Mul(Num(-1), coef));
            continue;
        }
        if ((int)a.size() <= order) a.resize(order + 1, Num(0));
        a[order] = Add(a[order], coef);
    }
    if (a.empty()) return false;
    while (a.size() > 1 && a.back()->isZero()) a.pop_back();
    return true;
}

Ex constCoeffSolution(const std::vector<Ex>& a, const std::string& x, Builder& b,
                              bool emitGeneral) {
    int n = (int)a.size() - 1;
    if (n < 1) return nullptr;
    for (auto& c : a) if (!c->isNum()) return nullptr;
    Poly ch;
    for (auto& c : a) ch.c.push_back(c->num);
    // characteristic polynomial in r
    Ex charExpr = polyToExpr(ch, "r");
    std::vector<Factor> facs;
    if (!factorPolynomial(ch, facs)) {
        // fall back: rational roots only
        facs.clear();
    }
    // build roots with multiplicity
    struct Root { Ex re, im; int mult; bool cplx; };
    std::vector<Root> roots;
    for (auto& f : facs) {
        if (f.p.deg() == 1) {
            Rational r = -f.p.c[0] / f.p.c[1];
            roots.push_back({Num(r), Num(0), f.mult, false});
        } else if (f.p.deg() == 2) {
            const Rational a2 = f.p.c[2], b1 = f.p.c[1], c0 = f.p.c[0];
            const Rational disc = b1 * b1 - Rational(4) * a2 * c0;
            if (disc.isNeg()) {
                const Rational alpha = -b1 / (Rational(2) * a2);
                const Ex beta = simplify(Mul(
                    Sqrt(Num(-disc)),
                    Pow(Num(Rational(2) * a2.abs()), Num(-1))));
                roots.push_back({Num(alpha), beta, f.mult, true});
            } else if (disc.isZero()) {
                roots.push_back({Num(-b1 / (Rational(2) * a2)), Num(0),
                                 2 * f.mult, false});
            } else {
                const auto real = solveQuadraticExact(a2, b1, c0);
                for (const auto& root : real)
                    roots.push_back({root, Num(0), f.mult, false});
            }
        } else {
            return nullptr;
        }
    }
    Ex X = Sym(x);
    std::vector<Ex> terms;
    int ci = 1;
    for (auto& rr : roots) {
        for (int m = 0; m < rr.mult; ++m) {
            Ex polyFactor = Pow(X, Num(m));
            if (rr.cplx) {
                Ex alpha = rr.re, beta = rr.im;
                Ex env = expOf(Mul(alpha, X));
                Ex cs = Mul(Cst(ci++), polyFactor, env, Fn("cos", {Mul(beta, X)}));
                Ex sn = Mul(Cst(ci++), polyFactor, env, Fn("sin", {Mul(beta, X)}));
                terms.push_back(cs);
                terms.push_back(sn);
            } else {
                terms.push_back(Mul(Cst(ci++), polyFactor, expOf(Mul(rr.re, X))));
            }
        }
    }
    if (terms.empty()) return nullptr;
    Ex sol = Add(terms);

    std::string rootsMath;
    for (auto& rt : roots) {
        Ex term = rt.cplx ? Add({rt.re, Mul(rt.im, Sym("i"))}) : rt.re;
        if (!rootsMath.empty()) rootsMath += ", ";
        rootsMath += "r = " + toPretty(term);
        if (rt.mult > 1) rootsMath += " (" + std::to_string(rt.mult) + ")";
    }
    const bool singleComplex = roots.size() == 1 && roots[0].cplx;
    b.step("ode.t46", charExpr,
           singleComplex ? "ode.n.roots_complex" : "ode.n.roots_real",
           pjson({{"roots", rootsMath}}));
    if (emitGeneral) b.step("ode.t47", sol, "ode.n44");
    return sol;
}

// A basis of the homogeneous equation with constant coefficients, one entry
// per root of the characteristic polynomial (multiplicity included).
bool constCoeffBasis(const std::vector<Ex>& a, const std::string& x,
                            std::vector<Ex>& basis) {
    for (auto& c : a) if (!c->isNum()) return false;
    Poly ch;
    for (auto& c : a) ch.c.push_back(c->num);
    std::vector<Factor> facs;
    if (!factorPolynomial(ch, facs)) return false;
    struct Root { Ex re, im; int mult; bool cplx; };
    std::vector<Root> roots;
    for (auto& f : facs) {
        if (f.p.deg() == 1) {
            roots.push_back({Num(-f.p.c[0] / f.p.c[1]), Num(0), f.mult, false});
        } else if (f.p.deg() == 2) {
            const Rational a2 = f.p.c[2], b1 = f.p.c[1], c0 = f.p.c[0];
            const Rational disc = b1 * b1 - Rational(4) * a2 * c0;
            if (disc.isNeg()) {
                const Rational alpha = -b1 / (Rational(2) * a2);
                const Ex beta = simplify(Mul(
                    Sqrt(Num(-disc)),
                    Pow(Num(Rational(2) * a2.abs()), Num(-1))));
                roots.push_back({Num(alpha), beta, f.mult, true});
            } else if (disc.isZero()) {
                roots.push_back({Num(-b1 / (Rational(2) * a2)), Num(0),
                                 2 * f.mult, false});
            } else {
                for (const auto& root : solveQuadraticExact(a2, b1, c0))
                    roots.push_back({root, Num(0), f.mult, false});
            }
        } else {
            return false;
        }
    }
    Ex X = Sym(x);
    basis.clear();
    for (auto& rt : roots) {
        for (int m = 0; m < rt.mult; ++m) {
            Ex xm = m == 0 ? Num(1) : Pow(X, Num(m));
            if (rt.cplx) {
                Ex env = expOf(Mul(rt.re, X));
                Ex arg = Mul(rt.im, X);
                basis.push_back(simplify(Mul(xm, env, Fn("cos", {arg}))));
                basis.push_back(simplify(Mul(xm, env, Fn("sin", {arg}))));
            } else {
                basis.push_back(simplify(Mul(xm, expOf(Mul(rt.re, X)))));
            }
        }
    }
    return !basis.empty();
}

// ------------------------------------------------- non-homogeneous const coeff
// A small exact linear solver for the undetermined-coefficient systems. Every
// entry is a rational number, so Gaussian elimination stays exact.
bool solveRationalSystem(std::vector<std::vector<Ex>> M, std::vector<Ex> rhs,
                                std::vector<Ex>& out) {
    const int m = (int)M.size();
    if (m == 0 || M[0].empty()) return false;
    const int n = (int)M[0].size();
    for (int col = 0; col < n; ++col) {
        int piv = -1;
        for (int r = col; r < m; ++r) {
            if (M[r][col] && !simplify(M[r][col])->isZero()) { piv = r; break; }
        }
        if (piv < 0) return false; // rank deficient ansatz
        if (piv != col) {
            std::swap(M[piv], M[col]);
            std::swap(rhs[piv], rhs[col]);
        }
        Ex pv = simplify(M[col][col]);
        if (pv->isZero()) return false;
        for (int j = col; j < n; ++j) M[col][j] = simplify(Mul(M[col][j], Pow(pv, Num(-1))));
        rhs[col] = simplify(Mul(rhs[col], Pow(pv, Num(-1))));
        for (int r = 0; r < m; ++r) {
            if (r == col) continue;
            Ex f = simplify(M[r][col]);
            if (f->isZero()) continue;
            for (int j = col; j < n; ++j) M[r][j] = simplify(Add(M[r][j], Mul(Num(-1), f, M[col][j])));
            rhs[r] = simplify(Add(rhs[r], Mul(Num(-1), f, rhs[col])));
        }
    }
    for (int r = n; r < m; ++r) {
        if (!simplify(rhs[r])->isZero()) return false; // inconsistent overdetermined system
    }
    out.assign(n, Num(0));
    for (int i = 0; i < n; ++i) out[i] = simplify(rhs[i]);
    return true;
}

long long binomialSmall(int n, int k) {
    if (k < 0 || k > n) return 0;
    long long r = 1;
    for (int i = 1; i <= k; ++i) r = r * (n - k + i) / i;
    return r;
}

Ex intPow(const Ex& base, int e) {
    if (e == 0) return Num(1);
    return Pow(base, Num(e));
}

Ex diffN(const Ex& g, const std::string& x, int n) {
    Ex r = g;
    for (int i = 0; i < n; ++i) r = diff(r, x);
    return r;
}

// Honest numeric fallback for a second-order equation with no supported closed
// form. The RHS is isolated as y'' = f(x, y, y') and the UI integrates it with
// RK4; no symbolic formula is fabricated.
bool tryNumericSecondOrder(Builder& b, const Ex& F) {
    if (maxOrderOf(F, b.x) != 2) return false;
    Ex marker = Sym("__q");
    Ex G = substituteSubexpr(F, Deriv(Sym(b.y), b.x, 2), marker);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2 || cs[1]->isZero()) return false;
    Ex rhs = simplify(expand(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1)))));
    Ex velocity = Sym("__v");
    Ex rhsV = substituteSubexpr(rhs, Deriv(Sym(b.y), b.x, 1), velocity);
    // Keep the fallback for autonomous equations. Variable-coefficient forms
    // such as Euler–Cauchy stay in the honest "unsupported" bucket instead of
    // being approximated by a trajectory that hides their exact structure.
    if (dependsOn(rhsV, b.x)) return false;

    b.r.ok = true;
    b.r.order = 2;
    b.r.normalized = F;
    // The symbolic attempt may have set a failure code before the numeric
    // fallback took over; a successful answer must not carry it.
    b.r.errorCode.clear();
    b.r.errorParams.clear();
    b.r.errorDetail.clear();
    b.r.typeId = "numeric_second_order";
    b.r.method = "runge_kutta";
    b.r.closedForm = false;
    b.r.verified = false;
    b.r.numericOnly = true;
    b.r.numericRhs = toPlain(rhs);
    b.r.numericNote = "ode.n.numeric_second_order";
    b.r.numericNoteParams = pjson({{"rhs", toPlain(rhs)}});
    b.r.steps.clear();
    b.step("ode.t62", F, "ode.n59");
    b.step("ode.t63", Add({Deriv(Sym(b.y), b.x, 1), Mul(Num(-1), velocity)}), "ode.n60");
    b.step("ode.t64", Sym(b.y), "ode.n61");
    addCheckKey(b.r, "ode.c11", true, "ode.c12");
    b.r.warnings.push_back("ode.w2");
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
