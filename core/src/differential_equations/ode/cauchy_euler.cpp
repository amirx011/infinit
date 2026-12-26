// infinit — ordinary differential equation solver: Cauchy-Euler implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- Cauchy–Euler
// A linear equation is Cauchy–Euler when, relative to the leading
// coefficient, every coefficient is a rational constant times a power of one
// affine base theta = x + tau.  The substitution theta = e^u turns it into a
// constant-coefficient equation; roots r of the characteristic polynomial map
// back to theta^r (and theta^r ln(theta) for repeated roots).
bool cauchyEulerBase(const std::vector<Ex>& a, int n, const std::string& x,
                            Ex& theta, Rational& tau, std::vector<Rational>& d) {
    if ((int)a.size() != n + 1 || n < 2) return false;
    if (!a[n] || a[n]->isZero()) return false;
    int j = -1;
    for (int k = 0; k <= n; ++k)
        if (a[k] && !a[k]->isZero()) { j = k; break; }
    if (j < 0 || j == n) return false;
    const int m = n - j;
    Ex ratio = simplify(Mul(a[n], Pow(a[j], Num(-1))));
    std::vector<Ex> cs;
    if (!ratio || !polyCoeffs(expand(ratio), x, cs)) return false;
    if ((int)cs.size() != m + 1) return false;
    for (auto& c : cs)
        if (!c->isNum()) return false;
    const Rational lead = cs[m]->num;
    if (lead.isZero()) return false;
    tau = Rational(0);
    if (m >= 1) tau = cs[m - 1]->num / (lead * Rational(m));
    Ex th = Add(Sym(x), Num(tau));
    // ratio must equal lead * (x + tau)^m exactly.
    if (!simplify(Add(expand(ratio), Mul(Num(-1), expand(Mul(Num(lead), Pow(th, Num(m)))))))->isZero())
        return false;

    // Read the reduced coefficients at theta = 1, where a_k(x0)/a_n(x0) is
    // exactly d_k/d_n.  Evaluating there avoids symbolic cancellation between
    // an expanded a_k and the factored power of theta.
    auto numericAt = [&](const Ex& e, const Rational& xv, Rational& out) -> bool {
        Ex v = simplify(substitute(e, x, Num(xv)));
        if (!v || !v->isNum()) return false;
        out = v->num;
        return true;
    };
    const Rational x0 = Rational(1) - tau;
    Rational an0;
    if (!numericAt(a[n], x0, an0) || an0.isZero()) return false;
    d.assign(n + 1, Rational(0));
    for (int k = 0; k <= n; ++k) {
        if (!a[k] || a[k]->isZero()) continue;
        Rational ak0;
        if (!numericAt(a[k], x0, ak0)) return false;
        d[k] = ak0 / an0;
    }
    if (d[n].isZero() || d[n] != Rational(1)) return false;

    // Confirm a_k = d_k theta^(k-n) a_n at a few nonzero theta values.  Every
    // quantity is an exact rational there, so this is a real check, not a
    // floating-point probe.
    for (const Rational& tv : {Rational(2), Rational(3), Rational(-1)}) {
        const Rational xv = tv - tau;
        Rational anv;
        if (!numericAt(a[n], xv, anv)) return false;
        for (int k = 0; k <= n; ++k) {
            Rational akv;
            if (!numericAt(a[k], xv, akv)) return false;
            Rational rhs = d[k] * anv;
            rhs = rhs * Rational(1);
            // multiply by tv^(k-n)
            if (k >= n) {
                for (int t = 0; t < k - n; ++t) rhs = rhs * tv;
            } else {
                for (int t = 0; t < n - k; ++t) rhs = rhs / tv;
            }
            if (akv != rhs) return false;
        }
    }
    theta = th;
    return true;
}

bool cauchyEulerCharPoly(const std::vector<Rational>& d, Poly& ch) {
    ch.c.assign(d.size(), Rational(0));
    for (int k = 0; k < (int)d.size(); ++k) {
        if (d[k].isZero()) continue;
        // falling factorial r(r-1)...(r-k+1)
        Poly ff;
        ff.c = {Rational(1)};
        for (int t = 0; t < k; ++t) {
            Poly nx;
            nx.c.assign(ff.c.size() + 1, Rational(0));
            for (size_t i = 0; i < ff.c.size(); ++i) {
                nx.c[i] = nx.c[i] + ff.c[i] * Rational(-t);
                nx.c[i + 1] = nx.c[i + 1] + ff.c[i];
            }
            ff = nx;
        }
        for (size_t i = 0; i < ff.c.size() && i < ch.c.size(); ++i)
            ch.c[i] = ch.c[i] + d[k] * ff.c[i];
    }
    ch.trim();
    return !ch.isZero();
}

bool cauchyEulerRoots(const Poly& ch, std::vector<CharRoot>& roots) {
    std::vector<Factor> facs;
    if (!factorPolynomial(ch, facs)) return false;
    for (auto& f : facs) {
        if (f.p.deg() == 1) {
            if (f.p.c[1].isZero()) return false;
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
    return !roots.empty();
}

// Fundamental solutions in theta.  Real root r: theta^r; multiplicity adds
// ln(theta) factors.  Complex pair a +/- ib: theta^a cos(b ln theta) and
// theta^a sin(b ln theta).
void cauchyEulerBasis(const std::vector<CharRoot>& roots, const Ex& theta,
                             std::vector<Ex>& basis) {
    const Ex logTheta = Fn("ln", {theta});
    for (auto& rt : roots) {
        for (int m = 0; m < rt.mult; ++m) {
            Ex logPow = m == 0 ? Num(1) : Pow(logTheta, Num(m));
            if (rt.cplx) {
                Ex env = Pow(theta, rt.re);
                Ex arg = Mul(rt.im, logTheta);
                basis.push_back(simplify(Mul(logPow, env, Fn("cos", {arg}))));
                basis.push_back(simplify(Mul(logPow, env, Fn("sin", {arg}))));
            } else {
                basis.push_back(simplify(Mul(logPow, Pow(theta, rt.re))));
            }
        }
    }
}

// Residual of a2 y'' + a1 y' + a0 y = rhs at sampled points, used to accept a
// variation-of-parameters particular only when it really solves the equation.
bool residualVanishes(const std::vector<Ex>& a, const Ex& rhs, const Ex& y,
                             const std::string& x) {
    Ex res = Num(0);
    for (int k = 0; k < (int)a.size(); ++k)
        res = Add(res, Mul(a[k], diffN(y, x, k)));
    res = simplify(Add(res, Mul(Num(-1), rhs)));
    if (res->isZero()) return true;
    int good = 0;
    for (double xv : {0.23, 0.47, 0.71, 1.07, 1.43, 1.91, 2.39, 2.87}) {
        bool ok = false;
        const double v = evalReal(res, {{x, xv}}, &ok);
        if (!ok || !std::isfinite(v)) continue;
        double scale = 1.0;
        for (const Ex& t : {rhs, y}) {
            bool o = false;
            const double d = evalReal(t, {{x, xv}}, &o);
            if (o && std::isfinite(d)) scale += std::fabs(d);
        }
        if (scale > 1e6) continue;
        ++good;
        if (std::fabs(v) > 1e-6 * scale) return false;
    }
    return good >= 3;
}

bool solveCauchyEuler(Builder& b, const Ex& F, const std::vector<Ex>& a,
                             const Ex& rhs, int n) {
    Ex theta;
    Rational tau(0);
    std::vector<Rational> d;
    if (!cauchyEulerBase(a, n, b.x, theta, tau, d)) return false;
    Poly ch;
    if (!cauchyEulerCharPoly(d, ch)) return false;
    std::vector<CharRoot> roots;
    if (!cauchyEulerRoots(ch, roots)) return false;
    std::vector<Ex> basis;
    cauchyEulerBasis(roots, theta, basis);
    if ((int)basis.size() != n) return false;

    Ex hom = Num(0);
    for (int i = 0; i < (int)basis.size(); ++i)
        hom = Add(hom, Mul(Cst(i + 1), basis[i]));
    hom = simplify(hom);

    Ex sol = hom;
    if (!rhs->isZero()) {
        // Work in u with theta = e^u, where the equation has constant
        // coefficients d_k.  The forcing becomes G(u) = rhs(theta - tau)
        // * theta^n / a_n; this handles sec(ln x), x^3 and x^2 ln x at once.
        const std::string uName = freshSymbol(F);
        Ex U = Sym(uName);
        Ex xOfU = Add(expOf(U), Num(-tau));
        Ex G = simplify(Mul(substitute(rhs, b.x, xOfU),
                            Pow(substitute(a[n], b.x, xOfU), Num(-1)),
                            Pow(expOf(U), Num(n))));
        std::vector<Ex> A;
        A.reserve(n + 1);
        for (int k = 0; k <= n; ++k)
            A.push_back(Num(k < (int)ch.c.size() ? ch.c[k] : Rational(0)));
        const size_t stepMark = b.r.steps.size();
        Ex part;
        bool got = false;
        if (!hasUnevaluatedIntegral(G)) {
            Ex partU;
            const bool transformedOk =
                n == 2 ? variationOfParameters(A, G, uName, b, partU)
                       : variationOfParametersN(A, G, uName, b, partU);
            if (transformedOk) {
                part = simplify(substitute(partU, uName, Fn("ln", {theta})));
                got = part != nullptr && residualVanishes(a, rhs, part, b.x);
            }
        }
        if (!got && n == 2) {
            b.r.steps.resize(stepMark);
            // Fall back to variation of parameters directly in x.  Some
            // forcings (x^m e^x) integrate more easily before the
            // logarithm is taken.
            const Ex y1 = basis[0], y2 = basis[1];
            const Ex W = simplify(Add(Mul(y1, diff(y2, b.x)),
                                      Mul(Num(-1), Mul(diff(y1, b.x), y2))));
            if (W && !W->isZero()) {
                const Ex den = simplify(Mul(a[n], W));
                if (den && !den->isZero()) {
                    Ex u1 = integrate(simplify(Mul(y2, rhs, Pow(den, Num(-1)))), b.x);
                    Ex u2 = integrate(simplify(Mul(y1, rhs, Pow(den, Num(-1)))), b.x);
                    if (!hasUnevaluatedIntegral(u1) && !hasUnevaluatedIntegral(u2)) {
                        Ex cand = simplify(Add(Mul(Num(-1), y1, u1), Mul(y2, u2)));
                        if (cand && residualVanishes(a, rhs, cand, b.x)) part = cand;
                    }
                }
            }
        } else if (!got) {
            b.r.steps.resize(stepMark);
        }
        if (!part) return false;
        sol = simplify(Add(hom, part));
        b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
               pjson({{"n", std::to_string(n)}}));
        b.step("ode.t69", hom, "ode.n66");
        b.step("ode.t70", sol, "ode.n67");
    } else {
        b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
               pjson({{"n", std::to_string(n)}}));
    }
    setSolution(b.r, "linear_higher", sol, true, sol);
    b.r.method = "cauchy_euler";
    verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
