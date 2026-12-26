// infinit — ordinary differential equation solver: variation of parameters implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// Variation of parameters for a second-order constant-coefficient equation
// a2 y'' + a1 y' + a0 y = rhs.  The undetermined-coefficient ansatz above only
// covers exponentials, polynomials and sin/cos; this handles forcing such as
// sec(x) or tan(x) whose particular solution is not in that family.
bool variationOfParameters(const std::vector<Ex>& a, const Ex& rhs,
                                  const std::string& x, Builder& b, Ex& out) {
    if (a.size() != 3 || !a[0]->isNum() || !a[1]->isNum() || !a[2]->isNum()) return false;
    if (a[2]->num.isZero()) return false;
    const Rational A2 = a[2]->num, A1 = a[1]->num, A0 = a[0]->num;
    const Rational disc = A1 * A1 - Rational(4) * A2 * A0;
    const Ex X = Sym(x);
    Ex y1, y2, W;
    if (disc.isNeg()) {
        const Rational alpha = -A1 / (Rational(2) * A2);
        const Ex beta = Sqrt(Num(-disc / (Rational(4) * A2 * A2)));
        const Ex envelope = expOf(Mul(Num(alpha), X));
        y1 = simplify(Mul(envelope, Fn("cos", {Mul(beta, X)})));
        y2 = simplify(Mul(envelope, Fn("sin", {Mul(beta, X)})));
        // W = beta e^(2 alpha x).  Building it from the roots keeps the
        // trigonometric identity out of simplify(), which cannot always see
        // that cos^2 + sin^2 = 1 inside a product.
        W = Mul(beta, expOf(Mul(Num(Rational(2) * alpha), X)));
    } else {
        const Ex root = Sqrt(Num(disc));
        const Ex den = Num(Rational(2) * A2);
        const Ex r1 = simplify(Mul(Add(Num(-A1), root), Pow(den, Num(-1))));
        const Ex r2 = simplify(Mul(Add(Num(-A1), Mul(Num(-1), root)), Pow(den, Num(-1))));
        y1 = expOf(Mul(r1, X));
        if (disc.isZero()) {
            // repeated root: y1 = e^(r x), y2 = x e^(r x)
            y2 = Mul(X, y1);
            W = expOf(Mul(Num(Rational(2)), Mul(r1, X)));
        } else {
            y2 = expOf(Mul(r2, X));
            W = Mul(Add(r2, Mul(Num(-1), r1)), expOf(Mul(Add(r1, r2), X)));
        }
    }
    if (!W || W->isZero()) return false;
    const Ex g = simplify(Mul(rhs, Pow(a[2], Num(-1))));
    // Cramer's rule on
    //   u1' y1 + u2' y2 = 0
    //   u1' y1' + u2' y2' = g
    // gives u1' = -y2 g / W and u2' = y1 g / W.
    const Ex W1 = simplify(Mul(Num(-1), y2, g));
    const Ex W2 = simplify(Mul(y1, g));
    const Ex u1p = simplify(expand(Mul(W1, Pow(W, Num(-1)))));
    const Ex u2p = simplify(expand(Mul(W2, Pow(W, Num(-1)))));
    b.step("step.title.variation_of_parameters_system",
           Sym("u_1' y_1 + u_2' y_2 = 0,   u_1' y_1' + u_2' y_2' = g"));
    b.step("step.title.wronskian", W,
           "step.note.cramers_rule_replaces_one_column_at_a_time");
    b.step("step.title.solve_by_cramers_rule",
           Sym("u_1' = " + toPlain(u1p) + ",   u_2' = " + toPlain(u2p)));
    const Ex u1 = integrate(u1p, x);
    const Ex u2 = integrate(u2p, x);
    // A non-elementary integral is kept as an exact Integral node; the plan
    // forbids approximating it.  The candidate is still verifiable without
    // evaluating those integrals: the two equations that define u1' and u2'
    // are algebraic, and when they hold the particular solution is exact by
    // the variation-of-parameters theorem.
    const bool openIntegrals =
        hasUnevaluatedIntegral(u1) || hasUnevaluatedIntegral(u2);
    if (openIntegrals) {
        const Ex row1 = simplify(Add(Mul(u1p, y1), Mul(u2p, y2)));
        const Ex row2 = simplify(Add(Mul(u1p, diff(y1, x)),
                                     Mul(u2p, diff(y2, x)),
                                     Mul(Num(-1), g)));
        // `simplify` does not always see sin^2 + cos^2 = 1 inside a quotient
        // (for example y'' + y = 1/x).  Keep the symbolic check first and fall
        // back to an eight-point residual, which catches the identity while a
        // genuinely wrong Cramer row stays visibly nonzero.
        const auto zero = [&](const Ex& row) {
            return row && (row->isZero() || numericallyZero(row, {x}, 8, 1e-6));
        };
        if (!zero(row1) || !zero(row2)) return false;
    }
    b.step("step.title.integrate_to_find_u",
           Sym("u_1 = " + toPlain(u1) + ",   u_2 = " + toPlain(u2)));
    Ex part = simplify(Add({Mul(y1, u1), Mul(y2, u2)}));
    if (!part) return false;
    if (openIntegrals) {
        b.text("ode.t.variation_of_parameters", "ode.n.variation_of_parameters",
               pjson({{"y1", toPretty(y1)}, {"y2", toPretty(y2)}, {"W", toPretty(W)}}));
        out = part;
        return true;
    }
    // Verify the candidate before presenting it.  A symbolic zero is ideal; a
    // residual that vanishes numerically is also accepted so the answer is
    // never reported without evidence.
    const Ex residual = simplify(Add({Mul(a[2], diffN(part, x, 2)), Mul(a[1], diff(part, x)),
                                      Mul(a[0], part), Mul(Num(-1), rhs)}));
    bool verified = residual->isZero();
    if (!verified) {
        // The residual routinely contains terms that cancel only numerically
        // (for example cos(x)ln|sec x + tan x| against its own derivative).
        // Probe away from the poles of the forcing and compare against the
        // size of the terms in the equation.
        int finite = 0;
        for (double xv : {0.21, 0.37, 0.53, 0.79, 1.03, -0.27, -0.61, 1.31, 2.03, 2.71}) {
            auto valueAt = [&](const Ex& e, bool* ok) {
                return evalReal(e, {{x, xv}}, ok);
            };
            bool resOk = false;
            const double v = valueAt(residual, &resOk);
            if (!resOk || !std::isfinite(v)) continue;
            bool o = false;
            double scale = 1.0;
            for (const Ex& term : {rhs, part, diff(part, x), diffN(part, x, 2)}) {
                const double d = valueAt(term, &o);
                if (o && std::isfinite(d)) scale += std::fabs(d);
            }
            if (scale > 1e6) continue;
            ++finite;
            if (std::fabs(v) > 1e-6 * scale) { verified = false; finite = -1000; break; }
        }
        verified = finite >= 3;
    }
    if (!verified) return false;
    b.text("ode.t.variation_of_parameters", "ode.n.variation_of_parameters",
           pjson({{"y1", toPretty(y1)}, {"y2", toPretty(y2)}, {"W", toPretty(W)}}));
    out = part;
    return true;
}

// Variation of parameters for a constant-coefficient equation of arbitrary
// order.  Cramer's rule gives u_k' = W_k/W · rhs/a_n, where W_k is the
// Wronskian with the k-th column replaced by (0, ..., 0, 1).
bool variationOfParametersN(const std::vector<Ex>& a, const Ex& rhs,
                                   const std::string& x, Builder& b, Ex& out) {
    const int n = (int)a.size() - 1;
    if (n < 2) return false;
    for (auto& c : a) if (!c->isNum()) return false;
    if (a[n]->num.isZero()) return false;
    std::vector<Ex> y;
    if (!constCoeffBasis(a, x, y) || (int)y.size() != n) return false;

    std::vector<std::vector<Ex>> M(n, std::vector<Ex>(n));
    for (int j = 0; j < n; ++j) {
        Ex cur = y[j];
        for (int i = 0; i < n; ++i) {
            M[i][j] = i == 0 ? cur : simplify(diff(cur, x));
            cur = M[i][j];
        }
    }
    Ex W = simplify(expand(determinant(M)));
    if (!W || W->isZero()) return false;
    b.step("step.title.variation_of_parameters_system",
           Sym("sum_i u_i' y_i^(k) = 0 for k < n-1,  sum_i u_i' y_i^(n-1) = g"));
    b.step("step.title.wronskian", W,
           "step.note.cramers_rule_replaces_one_column_at_a_time");

    const Ex g = simplify(Mul(rhs, Pow(a[n], Num(-1))));
    Ex part = Num(0);
    std::string cramer;
    for (int k = 0; k < n; ++k) {
        auto Mk = M;
        for (int i = 0; i < n; ++i) Mk[i][k] = (i == n - 1) ? Num(1) : Num(0);
        Ex Wk = simplify(expand(determinant(Mk)));
        if (!Wk || Wk->isZero()) continue;
        Ex integrand = simplify(expand(Mul(Wk, g, Pow(W, Num(-1)))));
        if (!cramer.empty()) cramer += ",   ";
        cramer += "u_" + std::to_string(k + 1) + "' = " + toPlain(integrand);
        Ex uk = integrate(integrand, x);
        if (hasUnevaluatedIntegral(uk)) return false;
        part = Add(part, Mul(y[k], uk));
    }
    b.step("step.title.solve_by_cramers_rule", Sym(cramer));
    part = simplify(expand(part));
    if (!part) return false;
    // Numerical residual check, as in the second-order routine.
    Ex res = Num(0);
    for (int j = 0; j <= n; ++j) res = Add(res, Mul(a[j], diffN(part, x, j)));
    res = simplify(Add(res, Mul(Num(-1), rhs)));
    bool verified = res->isZero();
    if (!verified) {
        int finite = 0;
        for (double xv : {0.17, 0.31, 0.47, 0.63, 0.89, 1.13, 1.57, 2.03, 2.71}) {
            bool ok = false;
            const double v = evalReal(res, {{x, xv}}, &ok);
            if (!ok || !std::isfinite(v)) continue;
            bool o = false;
            double scale = 1.0;
            for (const Ex& term : {rhs, part}) {
                const double d = evalReal(term, {{x, xv}}, &o);
                if (o && std::isfinite(d)) scale += std::fabs(d);
            }
            if (scale > 1e6) continue;
            ++finite;
            if (std::fabs(v) > 1e-6 * scale) { verified = false; finite = -1000; break; }
        }
        verified = finite >= 3;
    }
    if (!verified) return false;
    b.text("ode.t.variation_of_parameters", "ode.n.variation_of_parameters",
           pjson({{"y1", toPretty(y[0])},
                  {"y2", toPretty(n > 1 ? y[1] : y[0])},
                  {"W", toPretty(W)}}));
    out = part;
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
