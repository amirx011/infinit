// infinit — exact calculus solver plugin: series implementation.
// SPDX-License-Identifier: Apache-2.0

#include "calculus/internal.hpp"

#include <complex>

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
    const Ex base = core->args[0];
    bool realBase = base && base->isNum();
    bool complexBase = false;
    if (!realBase) {
        Ex re, im;
        if (!base || !ode::splitRealImag(base, re, im)) return nullptr;
        if (!im || im->isZero()) return nullptr;
        complexBase = true;
    }
    if (realBase && base->num.isZero()) return nullptr;
    ode::Poly exponent;
    if (!ode::toPoly(core->args[1], index, exponent) || exponent.deg() != 1 ||
        exponent.c[1].isZero())
        return nullptr;
    const Rational slope = exponent.c[1];
    const Rational shift = exponent.c[0];
    // ratio = b^slope; its magnitude must be below one for a convergent
    // infinite sum.  It stays symbolic when slope is not an integer.
    Ex baseEx = realBase ? ode::Num(base->num) : base;
    Ex ratio = ode::simplifyStrong(ode::Pow(baseEx, ode::Num(slope)));
    if (toInfinity) {
        bool ok = false;
        double magnitude = 0.0;
        if (complexBase) {
            bool cok = false;
            try {
                const std::complex<double> z = ode::evalComplex(ratio, {}, &cok);
                if (cok) { magnitude = std::abs(z); ok = true; }
            } catch (...) { cok = false; }
        } else {
            double value = 0.0;
            try { value = ode::evalReal(ratio, {}, &ok); } catch (...) { ok = false; }
            magnitude = std::fabs(value);
        }
        if (!ok || magnitude >= 1.0) return nullptr;
    }
    Ex value = ode::Mul(
        coeff, ode::Pow(baseEx, ode::Num(shift)),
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
    return ode::simplifyStrong(value);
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


// Decompose a term into an alternating sign factor (-1)^(k + parity) and a
// positive magnitude.  Returns false when no (-1)^k-type factor is present.
bool splitAlternatingSign(const Ex& term, const std::string& index, Ex* positive,
                          bool* hasAlternating, int* constantSign) {
    if (positive) *positive = term;
    if (hasAlternating) *hasAlternating = false;
    if (constantSign) *constantSign = 1;
    if (!term) return false;
    std::vector<Ex> factors = term->isMul() ? term->args : std::vector<Ex>{term};
    std::vector<Ex> kept;
    bool alt = false;
    int sign = 1;
    for (const auto& f : factors) {
        if (f->isNum()) {
            if (f->num.isNeg()) sign = -sign;
            Rational a = f->num.abs();
            if (!(a == Rational(1))) kept.push_back(ode::Num(a));
            continue;
        }
        if (f->isPow() && f->args.size() == 2 && f->args[0]->isNum() &&
            f->args[0]->num == Rational(-1) &&
            ode::dependsOn(f->args[1], index)) {
            Ex de = ode::simplifyStrong(ode::diff(f->args[1], index));
            if (de && de->isNum() && de->num.isInt()) {
                const long long m = de->num.n;
                Ex b = ode::simplifyStrong(
                    ode::Add(f->args[1], ode::Mul(ode::Num(-m), ode::Sym(index))));
                if (b && b->isNum() && b->num.isInt()) {
                    long long par = ((b->num.n % 2) + 2) % 2;
                    if (par) sign = -sign;
                    if (m % 2 != 0) alt = true;
                    continue;
                }
            }
        }
        kept.push_back(f);
    }
    if (kept.empty()) kept.push_back(ode::Num(1));
    *positive = kept.size() == 1 ? kept[0] : ode::Mul(kept);
    *hasAlternating = alt;
    *constantSign = sign;
    return true;
}

// Sum of an alternating harmonic series c * (-1)^(k+b) / k from k = 1.
// Returns nullptr when the term has a different shape.
Ex alternatingHarmonicSum(const Ex& core, const Ex& coeff, const std::string& index,
                          const Rational& start) {
    if (start != Rational(1)) return nullptr;
    Ex positive;
    bool alt = false;
    int csign = 1;
    if (!splitAlternatingSign(core, index, &positive, &alt, &csign) || !alt)
        return nullptr;
    const Ex invK = ode::Pow(ode::Sym(index), ode::Num(-1));
    Ex diff = ode::simplifyStrong(ode::Add(positive, ode::Mul(ode::Num(-1), invK)));
    if (!diff || !diff->isZero()) return nullptr;
    // sum_{k=1}^oo (-1)^k/k = -ln(2).
    Ex ln2 = ode::simplifyStrong(ode::Fn("ln", {ode::Num(2)}));
    Ex value = ode::Mul(ode::Mul(ode::Num(-csign), coeff), ln2);
    return ode::simplifyStrong(value);
}

// Classify the convergence of sum_{k=start}^oo term.  Sets *converges and
// *rule (a stable identifier such as "alternating_series_test").
bool classifySeries(const Ex& term, const std::string& index, const Rational& start,
                    bool* converges, std::string* rule) {
    if (!term || !converges || !rule) return false;
    auto finiteLimit = [&](const Ex& e, Ex* value) {
        detail::ExactLimit lim =
            detail::exactLimit(e, index, ode::Sym("inf"), 0);
        if (lim.kind == detail::ExactLimit::Kind::Finite && lim.value) {
            if (value) *value = lim.value;
            return 0;
        }
        if (lim.kind == detail::ExactLimit::Kind::PosInf) return 1;
        if (lim.kind == detail::ExactLimit::Kind::NegInf) return -1;
        return 2;
    };
    auto isZeroValue = [&](const Ex& e) {
        Ex s = ode::simplifyStrong(e);
        if (s && s->isZero()) return true;
        bool ok = false;
        try {
            const double v = ode::evalReal(s, {}, &ok);
            return ok && std::isfinite(v) && std::fabs(v) < 1e-12;
        } catch (...) { return false; }
    };

    // A term that is undefined at the first index is not classifiable.
    {
        bool ok = false;
        try {
            const double v = ode::evalReal(
                term, {{index, start.toDouble()}}, &ok);
            if (!ok || !std::isfinite(v)) return false;
        } catch (...) { return false; }
    }

    // Alternating factor detection comes first: Gruntz cannot take the limit
    // of (-1)^k itself, so the nth-term test uses the positive magnitude for
    // an alternating term.  The signed nth-term limit is used otherwise.
    Ex positive;
    bool alt = false;
    int csign = 1;
    splitAlternatingSign(term, index, &positive, &alt, &csign);
    if (alt) {
        Ex magLim;
        const int magStatus = finiteLimit(positive, &magLim);
        if (magStatus == 1) {
            *converges = false;
            *rule = "nth_term_test";
            return true;
        }
        if (magStatus == 0 && !isZeroValue(magLim)) {
            *converges = false;
            *rule = "nth_term_test";
            return true;
        }
        if (magStatus == 0 && isZeroValue(magLim)) {
            bool decreasing = true;
            double prev = std::numeric_limits<double>::infinity();
            const long long kStart = std::max<long long>(start.n, 1);
            for (long long k = kStart; k < kStart + 60; ++k) {
                bool ok = false;
                double v = 0.0;
                try {
                    v = ode::evalReal(term, {{index, static_cast<double>(k)}}, &ok);
                } catch (...) { ok = false; }
                if (!ok || !std::isfinite(v)) { decreasing = false; break; }
                const double mag = std::fabs(v);
                if (mag > prev + 1e-12) { decreasing = false; break; }
                prev = mag;
            }
            if (decreasing) {
                *converges = true;
                *rule = "alternating_series_test";
                return true;
            }
        }
    } else {
        // Step 1: nth-term test.
        Ex nth;
        const int nthStatus = finiteLimit(term, &nth);
        if (nthStatus == 1 || nthStatus == -1) {
            *converges = false;
            *rule = "nth_term_test";
            return true;
        }
        if (nthStatus == 0 && !isZeroValue(nth)) {
            *converges = false;
            *rule = "nth_term_test";
            return true;
        }
    }

    Ex baseTerm = alt ? positive : term;

    // Step 3: ratio test, then root test.
    Ex ratio = ode::simplifyStrong(ode::Mul(
        ode::substitute(baseTerm, index, ode::Add(ode::Sym(index), ode::Num(1))),
        ode::Pow(baseTerm, ode::Num(-1))));
    Ex absRatio = ode::Fn("abs", {ratio});
    Ex ratioLimit;
    const int ratioStatus = finiteLimit(absRatio, &ratioLimit);
    if (ratioStatus == 1) {
        *converges = false;
        *rule = "ratio_test";
        return true;
    }
    if (ratioStatus == 0) {
        bool ok = false;
        double L = 0.0;
        try { L = ode::evalReal(ratioLimit, {}, &ok); } catch (...) { ok = false; }
        if (ok && std::isfinite(L)) {
            if (L < 1.0 - 1e-9) {
                *converges = true;
                *rule = "ratio_test";
                return true;
            }
            if (L > 1.0 + 1e-9) {
                *converges = false;
                *rule = "ratio_test";
                return true;
            }
        }
    }
    Ex rootExpr = ode::Pow(ode::Fn("abs", {baseTerm}),
                           ode::Pow(ode::Sym(index), ode::Num(-1)));
    Ex rootLimit;
    const int rootStatus = finiteLimit(rootExpr, &rootLimit);
    if (rootStatus == 1) {
        *converges = false;
        *rule = "root_test";
        return true;
    }
    if (rootStatus == 0) {
        bool ok = false;
        double L = 0.0;
        try { L = ode::evalReal(rootLimit, {}, &ok); } catch (...) { ok = false; }
        if (ok && std::isfinite(L)) {
            if (L < 1.0 - 1e-9) {
                *converges = true;
                *rule = "root_test";
                return true;
            }
            if (L > 1.0 + 1e-9) {
                *converges = false;
                *rule = "root_test";
                return true;
            }
        }
    }

    // Step 4: leading-exponent comparison with a p-series.  For a term with
    // asymptotic growth k^(-p), the logarithmic slope p = log(a(k)/a(2k))/log 2
    // converges to the same exponent as the Gruntz leading term.
    {
        auto evalMag = [&](double k, bool* ok) {
            try {
                return std::fabs(ode::evalReal(baseTerm, {{index, k}}, ok));
            } catch (...) { *ok = false; return 0.0; }
        };
        bool ok1 = false, ok2 = false;
        const double a1 = evalMag(500.0, &ok1);
        const double a2 = evalMag(1000.0, &ok2);
        if (ok1 && ok2 && a1 > 0.0 && a2 > 0.0 &&
            std::isfinite(a1) && std::isfinite(a2)) {
            const double p = std::log(a1 / a2) / std::log(2.0);
            if (std::isfinite(p) && p > -1e-9) {
                *converges = p > 1.0 + 1e-9;
                *rule = "p_series_comparison";
                return true;
            }
        }
    }
    return false;
}

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
