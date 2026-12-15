// Infinit Lab — exact calculus solver plugin: series implementation.
// SPDX-License-Identifier: Apache-2.0

#include "calculus/internal.hpp"

namespace calc_kernel {

using namespace calculus_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace calculus_detail {

// Binomial coefficient as an exact rational; zero outside 0..n.
Rational chooseRational(long long n, long long k) {
    if (k < 0 || k > n) return Rational(0);
    Rational out(1);
    for (long long i = 0; i < k; ++i) out = out * Rational(n - i, i + 1);
    return out;
}

// Bernoulli numbers with B1 = -1/2, as used by the (n+1) form of Faulhaber's
// identity: sum_{m=0}^{n} m^p = 1/(p+1) sum_j C(p+1,j) B_j (n+1)^(p+1-j).
std::vector<Rational> bernoulliNumbers(int upto) {
    std::vector<Rational> B(static_cast<size_t>(upto) + 1, Rational(0));
    B[0] = Rational(1);
    for (int k = 1; k <= upto; ++k) {
        Rational sum(0);
        for (int j = 0; j < k; ++j) sum = sum + B[size_t(j)] * chooseRational(k + 1, j);
        B[size_t(k)] = -sum * Rational(1, k + 1);
    }
    return B;
}

Ex powerSumSymbolic(int degree, const Ex& nSym, const std::vector<Rational>& B) {
    const Ex np1 = ode::Add(nSym, ode::Num(1));
    Ex total = ode::Num(0);
    for (int j = 0; j <= degree; ++j) {
        const Rational c = B[size_t(j)] * chooseRational(degree + 1, j) /
                           Rational(degree + 1);
        if (c.isZero()) continue;
        total = ode::Add(total,
                         ode::Mul(ode::Num(c),
                                  ode::Pow(np1, ode::Num(degree + 1 - j))));
    }
    return ode::simplify(total);
}

// For a rational term whose partial fractions pair up as a(k) - a(k+1),
// sum_{k=lower}^{upper} term = a(lower) - a(upper + 1).  Returns nullptr when
// the term does not telescope.
Ex telescopingSum(const Ex& term, const std::string& index, const Ex& lower,
                  const Ex& upper) {
    if (!term) return nullptr;
    Ex pf = detail::decomposePartialFractions(term, index);
    if (!pf) return nullptr;
    std::vector<Ex> parts = pf->isAdd() ? pf->args : std::vector<Ex>{pf};
    if (parts.size() < 2) return nullptr;
    std::vector<bool> used(parts.size(), false);
    Ex total = ode::Num(0);
    const Ex next = ode::Add(ode::Sym(index), ode::Num(1));
    const Ex prev = ode::Add(ode::Sym(index), ode::Num(-1));
    for (size_t i = 0; i < parts.size(); ++i) {
        if (used[i]) continue;
        const Ex shiftedFwd = ode::simplify(ode::substitute(parts[i], index, next));
        const Ex shiftedBwd = ode::simplify(ode::substitute(parts[i], index, prev));
        bool paired = false;
        for (size_t j = 0; j < parts.size(); ++j) {
            if (i == j || used[j]) continue;
            const Ex fwd = ode::simplify(ode::Add(shiftedFwd, parts[j]));
            if (fwd && fwd->isNum() && fwd->num.isZero()) {
                const Ex startVal = ode::simplify(ode::substitute(parts[i], index, lower));
                const Ex endVal = ode::simplify(
                    ode::substitute(parts[i], index, ode::Add(upper, ode::Num(1))));
                total = ode::Add(total, ode::Add(startVal, ode::Mul(ode::Num(-1), endVal)));
                used[i] = used[j] = true;
                paired = true;
                break;
            }
            const Ex bwd = ode::simplify(ode::Add(shiftedBwd, parts[j]));
            if (bwd && bwd->isNum() && bwd->num.isZero()) {
                const Ex startVal = ode::simplify(ode::substitute(parts[j], index, lower));
                const Ex endVal = ode::simplify(
                    ode::substitute(parts[j], index, ode::Add(upper, ode::Num(1))));
                total = ode::Add(total, ode::Add(startVal, ode::Mul(ode::Num(-1), endVal)));
                used[i] = used[j] = true;
                paired = true;
                break;
            }
        }
        if (!paired) return nullptr;
    }
    return ode::simplify(total);
}

// A term c * b^(s*k + t) sums geometrically.  Returns nullptr when the shape
// or the convergence condition does not apply.
Ex geometricSum(const Ex& core, const Ex& coeff, const std::string& index,
                const Rational& start, const Ex& upper, bool toInfinity) {
    if (!core || !core->isPow() || core->args.size() != 2) return nullptr;
    if (!core->args[0]->isNum()) return nullptr;
    const Rational b = core->args[0]->num;
    if (b.isZero()) return nullptr;
    ode::Poly exponent;
    if (!ode::toPoly(core->args[1], index, exponent) || exponent.deg() != 1 ||
        exponent.c[1].isZero())
        return nullptr;
    const Rational slope = exponent.c[1];
    const Rational shift = exponent.c[0];
    // ratio = b^slope; its magnitude must be below one for a convergent
    // infinite sum.  It stays symbolic when slope is not an integer.
    const Ex ratio = ode::Pow(ode::Num(b), ode::Num(slope));
    if (toInfinity) {
        bool ok = false;
        double value = 0.0;
        try { value = ode::evalReal(ratio, {}, &ok); } catch (...) { ok = false; }
        if (!ok || std::fabs(value) >= 1.0) return nullptr;
    }
    Ex value = ode::Mul(
        coeff, ode::Pow(ode::Num(b), ode::Num(shift)),
        ode::Pow(ratio, ode::Num(start)));
    if (toInfinity) {
        value = ode::Mul(value,
                         ode::Pow(ode::Add(ode::Num(1),
                                           ode::Mul(ode::Num(-1), ratio)),
                                  ode::Num(-1)));
    } else {
        value = ode::Mul(
            value,
            ode::Add(ode::Num(1),
                     ode::Mul(ode::Num(-1),
                              ode::Pow(ratio, ode::Add(upper,
                                                       ode::Num(Rational(1) - start))))),
            ode::Pow(ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ratio)),
                     ode::Num(-1)));
    }
    return ode::simplify(value);
}

// Taylor/Maclaurin expansion around `center` to `order`, exact coefficients.
Ex computeTaylor(const Ex& f, const std::string& var, const Ex& center, int order) {
    Ex cur = f;
    Ex sum = ode::Num(0);
    long long fact = 1;
    const Ex dx = ode::simplify(ode::Add(ode::Sym(var), ode::Mul(ode::Num(-1), center)));
    for (int k = 0; k <= order; ++k) {
        if (k > 1) fact *= k;
        const Ex val = ode::simplify(ode::substitute(cur, var, center));
        // A derivative that does not evaluate to a finite number (ln at 0,
        // an unevaluated limit, ...) has no exact Taylor coefficient here.
        // A free parameter such as `a` is fine: the coefficients stay exact
        // in that parameter, so only an all-constant coefficient is checked
        // numerically.
        std::vector<std::string> syms;
        ode::collectSymbols(val, syms);
        bool hasFreeParam = false;
        for (const auto& s : syms) {
            if (s != "pi" && s != "e") {
                hasFreeParam = true;
                break;
            }
        }
        if (!hasFreeParam) {
            bool ok = false;
            try { ode::evalReal(val, {}, &ok); } catch (...) { ok = false; }
            if (!ok) return nullptr;
        }
        if (!(val->isNum() && val->num.isZero())) {
            Ex term = ode::Mul(val, ode::Num(Rational(1, fact)));
            if (k > 0) term = ode::Mul(term, ode::Pow(dx, ode::Num(k)));
            sum = ode::Add(sum, term);
        }
        if (k < order) cur = ode::simplify(ode::diff(cur, var));
    }
    return ode::simplify(sum);
}

// `subs(diff(f, x), x=a)` arrives from a notebook where the prime expanded to
// a `diff` node.  Differentiate those nodes before substituting, otherwise
// `diff(...)` would be treated as an unknown function of a.
Ex evalNestedDiff(const Ex& e, const std::string& fallbackVar) {
    if (!e) return e;
    if (e->kind == ode::Kind::Func &&
        (e->name == "diff" || e->name == "derivative" ||
         e->name == "differentiate") &&
        !e->args.empty()) {
        std::string v = fallbackVar;
        if (e->args.size() >= 2 && e->args[1]->isSym()) v = e->args[1]->name;
        int order = 1;
        if (e->args.size() >= 3 && e->args[2]->isNum())
            order = std::max(1, int(e->args[2]->num.n));
        Ex body = evalNestedDiff(e->args[0], v);
        for (int i = 0; i < order; ++i)
            body = ode::simplifyStrong(ode::diff(body, v));
        return body;
    }
    if (e->kind == ode::Kind::Func && e->name == "Deriv" &&
        e->args.size() == 3) {
        const std::string v = e->args[1]->isSym() ? e->args[1]->name : fallbackVar;
        const int order = e->args[2]->isNum() ? int(e->args[2]->num.n) : 1;
        Ex body = evalNestedDiff(e->args[0], v);
        for (int i = 0; i < (order < 1 ? 1 : order); ++i)
            body = ode::simplifyStrong(ode::diff(body, v));
        return body;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) args.push_back(evalNestedDiff(a, fallbackVar));
    if (e->isAdd()) return ode::Add(args);
    if (e->isMul()) return ode::Mul(args);
    if (e->isPow() && args.size() == 2) return ode::Pow(args[0], args[1]);
    if (e->isFunc()) return ode::Fn(e->name, args);
    return e;
}

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
