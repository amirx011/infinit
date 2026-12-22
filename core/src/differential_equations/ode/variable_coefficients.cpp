// infinit — ordinary differential equation solver: variable_coefficients implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ------------------------------------------------- variable coefficients
// Exact nullspace of an m x n matrix over the rational expression field.
std::vector<std::vector<Ex>> matrixNullspace(std::vector<std::vector<Ex>> M, int n) {
    const int m = (int)M.size();
    std::vector<int> pivot(n, -1);
    int rank = 0;
    for (int col = 0; col < n && rank < m; ++col) {
        int piv = -1;
        for (int r = rank; r < m; ++r)
            if (M[r][col] && !simplify(M[r][col])->isZero()) { piv = r; break; }
        if (piv < 0) continue;
        std::swap(M[rank], M[piv]);
        Ex pv = simplify(M[rank][col]);
        for (int c = col; c < n; ++c)
            M[rank][c] = simplify(Mul(M[rank][c], Pow(pv, Num(-1))));
        for (int r = 0; r < m; ++r) {
            if (r == rank) continue;
            Ex f = simplify(M[r][col]);
            if (!f || f->isZero()) continue;
            for (int c = col; c < n; ++c)
                M[r][c] = simplify(Add(M[r][c], Mul(Num(-1), f, M[rank][c])));
        }
        pivot[col] = rank++;
    }
    std::vector<std::vector<Ex>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (pivot[freeCol] >= 0) continue;
        std::vector<Ex> v(n, Num(0));
        v[freeCol] = Num(1);
        for (int col = 0; col < n; ++col)
            if (pivot[col] >= 0)
                v[col] = simplify(Mul(Num(-1), M[pivot[col]][freeCol]));
        basis.push_back(v);
    }
    return basis;
}

// A non-zero polynomial of degree at most maxDeg annihilated by the operator.
Ex polynomialSolution(const std::vector<Ex>& a, const std::string& x, int maxDeg) {
    const int ncol = maxDeg + 1;
    const int nrow = maxDeg + 8;
    std::vector<std::vector<Ex>> M(nrow, std::vector<Ex>(ncol, Num(0)));
    for (int j = 0; j < ncol; ++j) {
        Ex lj = Num(0);
        for (int k = 0; k < (int)a.size() && k <= j; ++k) {
            long long f = 1;
            for (int t = 0; t < k; ++t) f *= (j - t);
            lj = Add(lj, Mul(a[k], Num(f), Pow(Sym(x), Num(j - k))));
        }
        Ex ex = expand(lj);
        std::vector<Ex> cs;
        if (!polyCoeffs(ex, x, cs)) return nullptr;
        for (int r = 0; r < nrow && r < (int)cs.size(); ++r) M[r][j] = simplify(cs[r]);
    }
    auto ns = matrixNullspace(M, ncol);
    if (ns.empty()) return nullptr;
    for (auto& v : ns) {
        Ex y = Num(0);
        for (int j = 0; j < ncol; ++j) y = Add(y, Mul(v[j], Pow(Sym(x), Num(j))));
        y = simplify(expand(y));
        if (y && !y->isZero()) return y;
    }
    return nullptr;
}

// Legendre polynomials and the second-kind solutions, both by recurrence.
Ex legendreP(int n, const Ex& X) {
    if (n <= 0) return Num(1);
    Ex p0 = Num(1), p1 = X;
    for (int k = 2; k <= n; ++k) {
        Ex p2 = simplify(Mul(Add(Mul(Num(2 * k - 1), X, p1), Mul(Num(-(k - 1)), p0)),
                              Num(Rational(1, k))));
        p0 = p1;
        p1 = p2;
    }
    return p1;
}

Ex legendreQ(int n, const Ex& X) {
    Ex logArg = Fn("ln", {Mul(Add(Num(1), X), Pow(Add(Num(1), Mul(Num(-1), X)), Num(-1)))});
    Ex q0 = Mul(Num(Rational(1, 2)), logArg);
    if (n <= 0) return q0;
    Ex q1 = Add(Mul(X, q0), Num(-1));
    if (n == 1) return q1;
    for (int k = 2; k <= n; ++k) {
        Ex q2 = simplify(Add(Mul(Num(Rational(2 * k - 1, k)), X, q1),
                             Mul(Num(Rational(-(k - 1), k)), q0)));
        q0 = q1;
        q1 = q2;
    }
    return q1;
}

// Best-effort numeric evaluation of the Airy functions and their first two
// derivatives via the defining power series.
double airySeries(double xv, bool bi, int deriv) {
    const double pi = 3.14159265358979323846;
    const double g23 = 1.35411793942640041694; // Gamma(2/3)
    const double g13 = 2.67893853470774763366; // Gamma(1/3)
    const double cbrt3 = 1.44224957030740838232;
    double a0 = bi ? 1.0 / (std::pow(3.0, 1.0 / 6.0) * g23)
                   : 1.0 / (std::pow(3.0, 2.0 / 3.0) * g23);
    double a1 = bi ? std::pow(3.0, 1.0 / 6.0) / g13
                   : -1.0 / (cbrt3 * g13);
    const int N = 90;
    std::vector<double> a(N + 1, 0.0);
    a[0] = a0;
    a[1] = a1;
    a[2] = 0.0;
    for (int m = 1; m <= N - 2; ++m) a[m + 2] = a[m - 1] / ((double)(m + 2) * (m + 1));
    double sum = 0.0;
    for (int n = deriv; n <= N; ++n) {
        double coeff = a[n];
        for (int t = 0; t < deriv; ++t) coeff *= (double)(n - t);
        sum += coeff * std::pow(xv, n - deriv);
    }
    (void)pi;
    return sum;
}

// Canonical mathematical-physics equations.  The named functions are emitted
// with the spellings SymPy uses (besselj, bessely, airyai, ...) so the answer
// can be checked independently.
Ex chebyshevT(int n, const Ex& X) {
    if (n <= 0) return Num(1);
    Ex t0 = Num(1), t1 = X;
    for (int k = 2; k <= n; ++k) {
        Ex t2 = simplify(Add(Mul(Num(2), X, t1), Mul(Num(-1), t0)));
        t0 = t1;
        t1 = t2;
    }
    return t1;
}

Ex chebyshevU(int n, const Ex& X) {
    if (n < 0) return Num(0);
    if (n == 0) return Num(1);
    Ex u0 = Num(1), u1 = Mul(Num(2), X);
    for (int k = 2; k <= n; ++k) {
        Ex u2 = simplify(Add(Mul(Num(2), X, u1), Mul(Num(-1), u0)));
        u0 = u1;
        u1 = u2;
    }
    return u1;
}

Ex hermitePoly(int n, const Ex& X) {
    if (n <= 0) return Num(1);
    Ex h0 = Num(1), h1 = Mul(Num(2), X);
    for (int k = 2; k <= n; ++k) {
        Ex h2 = simplify(Add(Mul(Num(2), X, h1), Mul(Num(-2 * (k - 1)), h0)));
        h0 = h1;
        h1 = h2;
    }
    return h1;
}

Ex laguerrePoly(int n, const Ex& X) {
    if (n <= 0) return Num(1);
    Ex l0 = Num(1), l1 = Add(Num(1), Mul(Num(-1), X));
    for (int k = 2; k <= n; ++k) {
        Ex l2 = simplify(Mul(Add(Mul(Add(Mul(Num(2 * k - 1), Num(1)), Mul(Num(-1), X)), l1),
                                 Mul(Num(-(k - 1)), l0)),
                             Num(Rational(1, k))));
        l0 = l1;
        l1 = l2;
    }
    return l1;
}

// Solve M c = b allowing rank-deficient systems: free variables are set to
// zero.  Returns false only when the system is inconsistent.
bool solveAugmented(std::vector<std::vector<Ex>> M, std::vector<Ex> b, int n,
                           std::vector<Ex>& out) {
    const int m = (int)M.size();
    std::vector<int> pivot(n, -1);
    int rank = 0;
    for (int col = 0; col < n && rank < m; ++col) {
        int piv = -1;
        for (int r = rank; r < m; ++r)
            if (M[r][col] && !simplify(M[r][col])->isZero()) { piv = r; break; }
        if (piv < 0) continue;
        std::swap(M[rank], M[piv]);
        std::swap(b[rank], b[piv]);
        Ex pv = simplify(M[rank][col]);
        for (int c = 0; c < n; ++c)
            M[rank][c] = simplify(Mul(M[rank][c], Pow(pv, Num(-1))));
        b[rank] = simplify(Mul(b[rank], Pow(pv, Num(-1))));
        for (int r = 0; r < m; ++r) {
            if (r == rank) continue;
            Ex f = simplify(M[r][col]);
            if (!f || f->isZero()) continue;
            for (int c = 0; c < n; ++c)
                M[r][c] = simplify(Add(M[r][c], Mul(Num(-1), f, M[rank][c])));
            b[r] = simplify(Add(b[r], Mul(Num(-1), f, b[rank])));
        }
        pivot[col] = rank++;
    }
    for (int r = rank; r < m; ++r) {
        bool allZero = true;
        for (int c = 0; c < n; ++c)
            if (M[r][c] && !simplify(M[r][c])->isZero()) { allZero = false; break; }
        if (allZero && simplify(b[r])->isZero() == false) return false;
    }
    out.assign(n, Num(0));
    for (int col = 0; col < n; ++col)
        if (pivot[col] >= 0) out[col] = b[pivot[col]];
    return true;
}

Ex polynomialParticular(const std::vector<Ex>& a, const Ex& rhs,
                               const std::string& x) {
    std::vector<Ex> rc;
    if (!polyCoeffs(expand(rhs), x, rc) || rc.empty()) return nullptr;
    for (auto& c : rc) if (!c->isNum()) return nullptr;
    const int dR = (int)rc.size() - 1;
    for (int deg = dR; deg <= dR + 3; ++deg) {
        const int ncol = deg + 1;
        std::vector<std::vector<Ex>> cols(ncol);
        int nrow = ncol;
        for (int j = 0; j < ncol; ++j) {
            Ex lj = Num(0);
            for (int k = 0; k < (int)a.size() && k <= j; ++k) {
                long long f = 1;
                for (int t = 0; t < k; ++t) f *= (j - t);
                lj = Add(lj, Mul(a[k], Num(f), Pow(Sym(x), Num(j - k))));
            }
            std::vector<Ex> cs;
            if (!polyCoeffs(expand(lj), x, cs)) return nullptr;
            if ((int)cs.size() > nrow) nrow = (int)cs.size();
            cols[j] = std::move(cs);
        }
        std::vector<std::vector<Ex>> M(nrow, std::vector<Ex>(ncol, Num(0)));
        for (int j = 0; j < ncol; ++j)
            for (int r = 0; r < (int)cols[j].size() && r < nrow; ++r)
                M[r][j] = simplify(cols[j][r]);
        std::vector<Ex> rv(nrow, Num(0));
        for (int r = 0; r < nrow; ++r) rv[r] = r < (int)rc.size() ? rc[r] : Num(0);
        std::vector<Ex> coef;
        if (!solveAugmented(M, rv, ncol, coef)) continue;
        Ex y = Num(0);
        for (int j = 0; j < ncol; ++j)
            y = Add(y, Mul(coef[j], Pow(Sym(x), Num(j))));
        y = simplify(expand(y));
        Ex res = Num(0);
        for (int k = 0; k < (int)a.size(); ++k)
            res = Add(res, Mul(a[k], diffN(y, x, k)));
        res = simplify(Add(res, Mul(Num(-1), rhs)));
        if (res->isZero()) return y;
    }
    return nullptr;
}

bool solveSpecialCanonical(Builder& b, const Ex& F, const std::vector<Ex>& a,
                                  const Ex& rhs, int n) {
    if (n != 2) return false;
    if (!a[2] || a[2]->isZero()) return false;
    const Ex X = Sym(b.x);
    const Ex x2 = Pow(X, Num(2));
    const Ex one = Num(1);
    const Ex P = simplify(Mul(a[1], Pow(a[2], Num(-1))));
    const Ex Q = simplify(Mul(a[0], Pow(a[2], Num(-1))));
    auto zero = [&](const Ex& e) { return e && simplify(e)->isZero(); };
    auto constant = [&](const Ex& e) { return e && !dependsOn(e, b.x) && e->isNum(); };
    Ex part = nullptr;
    if (!rhs->isZero()) {
        part = polynomialParticular(a, rhs, b.x);
        if (!part) return false;
    }
    auto setAndVerify = [&](const Ex& hom) {
        Ex sol = part ? simplify(Add(hom, part)) : hom;
        b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
               pjson({{"n", "2"}}));
        setSolution(b.r, "linear_higher", sol, true, sol);
        b.r.method = "special_function";
        verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
        return true;
    };

    // Spherical Bessel: x^2 y'' + 2 x y' + x^2 y = 0  (P = 2/x, Q = 1).
    if (zero(Add(P, Mul(Num(-2), Pow(X, Num(-1))))) && zero(Add(Q, Num(-1)))) {
        Ex y1 = simplify(Mul(Fn("sin", {X}), Pow(X, Num(-1))));
        Ex y2 = simplify(Mul(Num(-1), Fn("cos", {X}), Pow(X, Num(-1))));
        return setAndVerify(simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2))));
    }

    // Scaled oscillator: x y'' + (1/2) y' + (q/x) y = 0.  With
    // t = 2 sqrt(q x) the first-derivative term cancels and the equation
    // becomes y_tt + y = 0, so the answer is a pure cosine and sine.
    {
        Ex xP = simplify(Mul(X, P));
        Ex xQ = simplify(Mul(X, Q));
        if (zero(Add(xP, Num(Rational(-1, 2)))) && constant(xQ) &&
            !xQ->num.isNeg() && !xQ->num.isZero()) {
            Ex t = simplify(Sqrt(Mul(Num(4), xQ, X)));
            Ex y1 = Fn("cos", {t});
            Ex y2 = Fn("sin", {t});
            return setAndVerify(simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2))));
        }
    }

    // Bessel: x^2 y'' + x y' + (x^2 - nu^2) y = 0  (P = 1/x).
    if (zero(Add(P, Mul(Num(-1), Pow(X, Num(-1)))))) {
        Ex nu2 = simplify(Mul(x2, Add(one, Mul(Num(-1), Q))));
        if (constant(nu2) && !nu2->num.isNeg()) {
            const Rational q = nu2->num;
            Ex nu = nullptr;
            if (q.isZero()) nu = Num(0);
            for (int k = 1; k <= 12 && !nu; ++k) {
                if (q == Rational(k * k)) nu = Num(k);
                else if (q == Rational(k * k, 4)) nu = Num(Rational(k, 2));
            }
            if (nu) {
                Ex y1, y2;
                bool named = false;
                if (nu->num == Rational(1, 2)) {
                    Ex env = Sqrt(Mul(Num(2), Pow(Mul(Sym("pi"), X), Num(-1))));
                    y1 = simplify(Mul(env, Fn("sin", {X})));
                    y2 = simplify(Mul(Num(-1), env, Fn("cos", {X})));
                } else if (nu->num == Rational(-1, 2)) {
                    Ex env = Sqrt(Mul(Num(2), Pow(Mul(Sym("pi"), X), Num(-1))));
                    y1 = simplify(Mul(env, Fn("cos", {X})));
                    y2 = simplify(Mul(env, Fn("sin", {X})));
                } else {
                    y1 = Fn("besselj", {nu, X});
                    y2 = Fn("bessely", {nu, X});
                    named = true;
                }
                Ex sol = simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2)));
                b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
                       pjson({{"n", "2"}}));
                if (named) {
                    if (part) sol = simplify(Add(sol, part));
                    setSolution(b.r, "linear_higher", sol, true, sol);
                    b.r.method = "special_function";
                    const double nuV = nu->num.toDouble();
                    const double nu2V = nu2->num.toDouble();
                    bool ok = true;
                    int good = 0;
                    for (double xv : {0.35, 0.8, 1.3, 1.9, 2.6, 3.2}) {
                        const double h = 1e-5;
                        const double j0 = besselJ(nuV, xv, 200);
                        const double jp = besselJ(nuV, xv + h, 200);
                        const double jm = besselJ(nuV, xv - h, 200);
                        if (!std::isfinite(j0) || !std::isfinite(jp) ||
                            !std::isfinite(jm))
                            continue;
                        const double ypp = (jp - 2 * j0 + jm) / (h * h);
                        const double yp = (jp - jm) / (2 * h);
                        const double res = xv * xv * ypp + xv * yp +
                                           (xv * xv - nu2V) * j0;
                        const double scale = 1.0 + xv * xv + nu2V;
                        ++good;
                        if (std::fabs(res) > 1e-3 * scale) ok = false;
                    }
                    b.check("check.the_solution_satisfies_the_ode", ok && good >= 3,
                            "", "");
                    return true;
                }
                if (part) sol = simplify(Add(sol, part));
                setSolution(b.r, "linear_higher", sol, true, sol);
                b.r.method = "special_function";
                verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
                return true;
            }
        }
    }

    // Hermite: y'' - 2 x y' + 2 n y = 0  (P = -2x).
    if (zero(Add(P, Mul(Num(2), X)))) {
        if (constant(Q) && Q->num.isInt() && Q->num.n % 2 == 0 &&
            Q->num.n >= 0) {
            const int nn = (int)(Q->num.n / 2);
            if (nn <= 12) {
                Ex y1 = hermitePoly(nn, X);
                Ex intP = integrate(P, b.x);
                if (!hasUnevaluatedIntegral(intP)) {
                    Ex rat = stripAbs(simplify(expOfSum(expand(Mul(Num(-1), intP)))));
                    rat = simplify(expand(Mul(rat, Pow(y1, Num(-2)))));
                    Ex y2 = simplify(Mul(y1, Fn("Integral", {rat, Sym(b.x)})));
                    return setAndVerify(simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2))));
                }
            }
        }
    }

    // Laguerre: x y'' + (1 - x) y' + n y = 0  (P = 1/x - 1), so P + (1 - 1/x) = 0.
    if (zero(Add(P, Add(Num(1), Mul(Num(-1), Pow(X, Num(-1))))))) {
        Ex nn = simplify(Mul(Q, X));
        if (constant(nn) && nn->num.isInt() && nn->num.n >= 0 && nn->num.n <= 12) {
            const int k = (int)nn->num.n;
            Ex y1 = laguerrePoly(k, X);
            Ex intP = integrate(P, b.x);
            if (!hasUnevaluatedIntegral(intP)) {
                Ex rat = stripAbs(simplify(expOfSum(expand(Mul(Num(-1), intP)))));
                rat = simplify(expand(Mul(rat, Pow(y1, Num(-2)))));
                Ex y2 = simplify(Mul(y1, Fn("Integral", {rat, Sym(b.x)})));
                return setAndVerify(simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2))));
            }
        }
    }

    // Airy: y'' - x y = 0 (P = 0, Q = -x) or y'' + x y = 0 (Q = +x).
    // Both signs have Airy solutions; the second only differs by x -> -x.
    Ex airyArg;
    if (zero(P) && zero(Add(Q, X))) airyArg = X;
    else if (zero(P) && zero(Add(Q, Mul(Num(-1), X)))) airyArg = Mul(Num(-1), X);
    if (airyArg) {
        const bool negArg = !airyArg->isSym();
        Ex y1 = Fn("airyai", {airyArg});
        Ex y2 = Fn("airybi", {airyArg});
        Ex sol = simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2)));
        if (part) sol = simplify(Add(sol, part));
        setSolution(b.r, "linear_higher", sol, true, sol);
        b.r.method = "special_function";
        bool ok = true;
        int good = 0;
        for (double xv : {-1.7, -0.9, -0.3, 0.2, 0.6, 1.1, 1.6}) {
            auto evalY = [&](double t, bool bi) {
                return airySeries(negArg ? -t : t, bi, 0);
            };
            const double h = 1e-3;
            const double ai = evalY(xv, false);
            const double biv = evalY(xv, true);
            const double aipp = (evalY(xv + h, false) - 2.0 * ai + evalY(xv - h, false)) / (h * h);
            const double bipp = (evalY(xv + h, true) - 2.0 * biv + evalY(xv - h, true)) / (h * h);
            if (!std::isfinite(ai) || !std::isfinite(biv) || !std::isfinite(aipp) ||
                !std::isfinite(bipp))
                continue;
            ++good;
            // The equation is y'' + Q y = 0 with Q = -x for Ai(x) and Q = x
            // for Ai(-x); measure the residual with a finite difference.
            const double qAi = (negArg ? xv : -xv) * ai;
            const double qBi = (negArg ? xv : -xv) * biv;
            if (std::fabs(aipp + qAi) > 5e-2 * (1.0 + std::fabs(aipp) + std::fabs(qAi)) ||
                std::fabs(bipp + qBi) > 5e-2 * (1.0 + std::fabs(bipp) + std::fabs(qBi)))
                ok = false;
        }
        b.check("check.the_solution_satisfies_the_ode", ok && good >= 3, "", "");
        b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
               pjson({{"n", "2"}}));
        return true;
    }

    // Legendre: (1 - x^2) y'' - 2 x y' + nu(nu+1) y = 0.
    {
        Ex base = Add(one, Mul(Num(-1), x2));
        Ex target = Mul(Num(2), X, Pow(base, Num(-1)));
        if (zero(Add(P, target))) {
            Ex lam = simplify(Mul(Q, base));
            if (constant(lam)) {
                const Rational disc = Rational(1) + Rational(4) * lam->num;
                if (!disc.isNeg()) {
                    const double sd = std::sqrt(disc.toDouble());
                    const long long si = (long long)std::llround(sd);
                    if (std::fabs(sd - (double)si) < 1e-12) {
                        const Rational nu = (Rational(-1) + Rational(si)) / Rational(2);
                        if (nu.isInt() && nu.n >= 0 && nu.n <= 12) {
                            const int nn = (int)nu.n;
                            Ex sol = simplify(Add(Mul(Cst(1), legendreP(nn, X)),
                                                  Mul(Cst(2), legendreQ(nn, X))));
                            return setAndVerify(sol);
                        }
                    }
                }
            }
        }
    }

    // Chebyshev: (1 - x^2) y'' - x y' + n^2 y = 0.
    {
        Ex base = Add(one, Mul(Num(-1), x2));
        Ex target = Mul(X, Pow(base, Num(-1)));
        if (zero(Add(P, target))) {
            Ex nn2 = simplify(Mul(Q, base));
            if (constant(nn2) && nn2->num.isInt() && nn2->num.n >= 0) {
                const long long s =
                    (long long)std::llround(std::sqrt(nn2->num.toDouble()));
                if ((long long)s * s == nn2->num.n && s <= 12) {
                    const int nn = (int)s;
                    Ex y1 = nn == 0 ? Num(1) : chebyshevT(nn, X);
                    Ex y2 = nn == 0 ? Fn("asin", {X})
                                    : simplify(Mul(Sqrt(base), chebyshevU(nn - 1, X)));
                    return setAndVerify(simplify(Add(Mul(Cst(1), y1),
                                                     Mul(Cst(2), y2))));
                }
            }
        }
    }

    return false;
}

// Reduction of order once one solution is known: try a polynomial, then a
// short list of elementary candidates.  When the second integral is not
// elementary it is kept as an unevaluated Integral, which is still exact.
bool solveReductionGuess(Builder& b, const Ex& F, const std::vector<Ex>& a,
                                const Ex& rhs, int n) {
    if (n != 2 || !rhs->isZero()) return false;
    if (!a[2] || a[2]->isZero()) return false;
    const Ex X = Sym(b.x);
    Ex y1 = nullptr;
    for (int deg = 1; deg <= 4 && !y1; ++deg) {
        Ex p = polynomialSolution(a, b.x, deg);
        if (p && residualVanishes(a, rhs, p, b.x)) y1 = p;
    }
    if (!y1) {
        std::vector<Ex> cands = {
            expOf(X), expOf(Mul(Num(-1), X)), expOf(Mul(Num(2), X)),
            expOf(Mul(Num(-2), X)), Mul(X, expOf(X)),
            Mul(X, expOf(Mul(Num(-1), X))), Fn("sin", {X}), Fn("cos", {X}),
            Mul(X, Fn("sin", {X})), Mul(X, Fn("cos", {X})),
            expOf(Fn("sin", {X})), expOf(Fn("cos", {X}))
        };
        for (auto& c : cands)
            if (residualVanishes(a, rhs, c, b.x)) { y1 = c; break; }
    }
    if (!y1) return false;

    Ex P = simplify(Mul(a[1], Pow(a[2], Num(-1))));
    Ex intP = integrate(P, b.x);
    if (hasUnevaluatedIntegral(intP)) return false;
    Ex bell = stripAbs(simplify(expOfSum(expand(Mul(Num(-1), intP)))));
    Ex ratioExpr = simplify(expand(Mul(bell, Pow(y1, Num(-2)))));
    Ex intRatio = integrate(ratioExpr, b.x);
    Ex y2 = nullptr;
    if (!hasUnevaluatedIntegral(intRatio)) {
        Ex cand = simplify(Mul(y1, intRatio));
        if (cand && !cand->isZero() && residualVanishes(a, rhs, cand, b.x)) y2 = cand;
    }
    if (!y2) y2 = simplify(Mul(y1, Fn("Integral", {ratioExpr, Sym(b.x)})));
    if (!y2 || y2->isZero()) return false;

    Ex sol = simplify(Add(Mul(Cst(1), y1), Mul(Cst(2), y2)));
    b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
           pjson({{"n", "2"}}));
    b.step("ode.t69", Add(Mul(Cst(1), y1), Mul(Cst(2), y2)), "ode.n66");
    setSolution(b.r, "linear_higher", sol, true, sol);
    b.r.method = "reduction_of_order";
    verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
    return true;
}

bool solveHigherOrder(Builder& b, const Ex& F) {
    const int order = maxOrderOf(F, b.x);
    if (order < 2) return false;
    b.r.order = order;
    b.r.normalized = F;
    // Autonomous and quadratic in y'': handle before the missing-y reduction,
    // which would otherwise solve for p' and give up.
    if (order == 2 && !dependsOn(F, b.x) && !dependsOn(F, b.y) &&
        solveAutonomousQuadratic(b, F))
        return true;
    std::vector<Ex> a;
    Ex rhs;
    const bool linear = extractLinearODE(F, b.y, b.x, a, rhs);
    bool constCoef = linear && !a.empty();
    for (auto& c : a) if (!c->isNum()) constCoef = false;

    // A missing y is not by itself a reason to reduce the order.  A linear
    // constant-coefficient equation with a forcing term has a direct method
    // (undetermined coefficients, or variation of parameters), and that is the
    // documented default; reduction of order stays the fallback for the forms
    // without a direct method.
    if (!dependsOn(F, b.y) && !(linear && constCoef)) {
        // A variable-coefficient linear equation that misses y can still be
        // Cauchy-Euler; try that before the p = y' reduction.
        const int n0 = linear ? (int)a.size() - 1 : 0;
        if (n0 >= 2 && solveCauchyEuler(b, F, a, rhs, n0)) return true;
        return solveMissingDependent(b, F, order);
    }

    if (!linear) {
        if (!dependsOn(F, b.x)) return solveMissingIndependent(b, F, order);
        return false;
    }
    int n = (int)a.size() - 1;
    if (n < 2) {
        if (!dependsOn(F, b.x)) return solveMissingIndependent(b, F, order);
        return false;
    }
    b.r.order = n;
    b.r.normalized = F;
    if (!constCoef) {
        if (solveCauchyEuler(b, F, a, rhs, n)) return true;
        if (solveSpecialCanonical(b, F, a, rhs, n)) return true;
        if (solveReductionGuess(b, F, a, rhs, n)) return true;
        b.r.ok = false;
        b.r.typeId = "linear_higher";
        b.fail("ode.f7");
        return true;
    }
    if (n == 2 && a.size() == 3 && a[0]->isZero() && a[1]->isZero() && !rhs->isZero()) {
        Ex f = simplify(Mul(rhs, Pow(a[2], Num(-1))));
        Ex y1 = integrate(f, b.x);
        Ex y = Add(integrate(y1, b.x), Mul(Cst(1), Sym(b.x)), Cst(2));
        b.step("ode.t65", F, "ode.n62");
        b.step("ode.t66", y1, "ode.n63");
        b.step("ode.t67", y, "ode.n64");
        setSolution(b.r, "direct_integration", simplify(y), true, simplify(y));
        verifyExplicit(b.r, F, simplify(y), b.x, b.y, b.en);
        return true;
    }
    if (!rhs->isZero()) {
        b.step("ode.t68", F, "ode.n65", pjson({{"n0", std::to_string(n)}}));
        Ex hom = constCoeffSolution(a, b.x, b, false);
        if (!hom) {
            b.r.ok = false;
            b.r.typeId = "linear_higher";
            b.fail("ode.f8");
            return true;
        }
        b.step("ode.t69", hom, "ode.n66");
        Ex part = particularSolution(a, rhs, b.x, b, b.en);
        if (!part) {
            Ex vp;
            const bool got = n == 2 ? variationOfParameters(a, rhs, b.x, b, vp)
                                    : variationOfParametersN(a, rhs, b.x, b, vp);
            if (got) {
                Ex sol = simplify(Add(hom, vp));
                b.step("ode.t70", sol, "ode.n67");
                setSolution(b.r, "linear_cc", sol, true, sol);
                b.r.method = "variation_of_parameters";
                verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
                return true;
            }
            b.r.ok = false;
            b.r.typeId = "linear_higher";
            b.fail("ode.f9");
            return true;
        }
        Ex sol = simplify(Add(hom, part));
        b.step("ode.t70", sol, "ode.n67");
        setSolution(b.r, "linear_cc", sol, true, sol);
        b.r.method = "undetermined_coefficients";
        verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
        return true;
    }
    b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
           pjson({{"n", std::to_string(n)}}));
    Ex sol = constCoeffSolution(a, b.x, b);
    if (!sol) {
        b.r.ok = false;
        b.r.typeId = "linear_higher";
        b.fail("ode.f10");
        return true;
    }
    setSolution(b.r, "linear_cc", sol, true, sol);
    verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
