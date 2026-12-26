// infinit — calculus workbench topics: inverse Laplace transform and rational decomposition implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

Result inverseLaplace(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "inverse_laplace", "s");
    const std::string input = req.text("F", "1/(s^2+1)");
    Ex F;
    try { F = parseExpr(input); } catch (const std::exception& e) {
        failFrom(r, e, "inverse laplace");
        return r;
    }
    r.normalized = F;
    // Split F into numerator and denominator.  Only the table forms below are
    // accepted; anything else is reported honestly instead of guessed.
    Ex s = Sym("s");
    Ex num = Num(1);
    Ex den = Num(1);
    long long power = 1;
    bool denominatorSet = false;
    auto addDen = [&](const Ex& d) {
        den = denominatorSet ? Mul(den, d) : d;
        denominatorSet = true;
    };
    auto addNum = [&](const Ex& n) { num = Mul(num, n); };

    if (F->isPow() && F->args[1]->isNum() && F->args[1]->num.isInt() &&
        F->args[1]->num.n < 0) {
        addDen(F->args[0]);
        power = -F->args[1]->num.n;
    } else if (F->isMul()) {
        for (const auto& factor : F->args) {
            if (factor->isPow() && factor->args[1]->isNum() && factor->args[1]->num.isInt() &&
                factor->args[1]->num.n < 0) {
                addDen(factor->args[0]);
                power = std::max<long long>(power, -factor->args[1]->num.n);
            } else {
                addNum(factor);
            }
        }
    } else {
        addNum(F);
    }

    Ex f;
    std::string rule;
    // Pull a constant numerator out of the table lookup: 5/(s^2+4) is five
    // times the tabulated 1/(s^2+4), not an unsupported form.
    // A constant numerator can be pulled out of the table lookup. A numerator
    // that still depends on s must keep its coefficients: evaluating it at
    // s = 0 would silently replace 3s - 2 by -2.
    double numScale = 1.0;
    bool scaleOk = false;
    const double numValue = (num && !dependsOn(num, "s")) ? evalReal(num, {}, &scaleOk) : 0.0;
    if (scaleOk && std::isfinite(numValue) && std::fabs(numValue) > 0.0) {
        numScale = numValue;
        num = Num(1);
    }
    auto factorial = [](long long n, long long* out) {
        long long v = 1;
        for (long long i = 2; i <= n; ++i) {
            if (v > std::numeric_limits<long long>::max() / i) return false;
            v *= i;
        }
        *out = v;
        return true;
    };
    long long factorialValue = 0;
    if (!factorial(power - 1, &factorialValue)) {
        // 1/s^67 needs 66!; an overflowed denominator would print as 1/0.
        failCode(r, "integer_overflow");
        return r;
    }

    if (den->isSym("s") && equals(num, Num(1))) {
        f = Mul(Pow(Sym("t"), Num(power - 1)), Num(Rational(1, factorialValue)));
        rule = "1/s^n -> t^(n-1)/(n-1)!";
    } else if (den->isAdd()) {
        // Collect the coefficients of s^2, s and the constant term.  A term
        // like 2*s must count as the linear coefficient, not as a constant.
        Ex s2Coef, sCoef, constant;
        bool quadratic = true;
        for (const auto& term : den->args) {
            Ex sPower;
            Ex coeffPart = Num(1);
            if (term->isSym("s")) {
                sPower = term;
            } else if (term->isPow() && term->args[0]->isSym("s") &&
                       term->args[1]->isNum() && term->args[1]->num.isInt() &&
                       term->args[1]->num.n == 2) {
                sPower = term;
            } else if (term->isMul()) {
                Ex dep = Num(1), rest = Num(1);
                for (const auto& factor : term->args) {
                    if (dependsOn(factor, "s")) dep = Mul(dep, factor);
                    else rest = Mul(rest, factor);
                }
                if (dep->isSym("s") ||
                    (dep->isPow() && dep->args[0]->isSym("s") && dep->args[1]->isNum() &&
                     dep->args[1]->num.isInt() && dep->args[1]->num.n == 2)) {
                    sPower = dep;
                    coeffPart = rest;
                } else {
                    quadratic = false;
                    break;
                }
            } else if (!dependsOn(term, "s")) {
                coeffPart = term;
            } else {
                quadratic = false;
                break;
            }
            if (!sPower) {
                constant = constant ? Add(constant, coeffPart) : coeffPart;
            } else if (sPower->isSym("s")) {
                sCoef = sCoef ? Add(sCoef, coeffPart) : coeffPart;
            } else {
                s2Coef = s2Coef ? Add(s2Coef, coeffPart) : coeffPart;
            }
        }
        bool s2Ok = false, sOk = false, cOk = false;
        const double A = (quadratic && s2Coef) ? evalReal(s2Coef, {}, &s2Ok) : 0.0;
        const double B = (quadratic && sCoef) ? evalReal(sCoef, {}, &sOk) : 0.0;
        const double C = (quadratic && constant) ? evalReal(constant, {}, &cOk) : 0.0;
        const bool coefficientsKnown = (!s2Coef || (s2Ok && std::isfinite(A))) &&
                                       (!sCoef || (sOk && std::isfinite(B))) &&
                                       (!constant || (cOk && std::isfinite(C)));
        const bool numIsOne = equals(num, Num(1));
        // A numerator linear in s, Ns + M, keeps both table entries: the
        // cosine term from N s and the sine term from the constant.
        std::vector<Ex> numCoeffs;
        bool numLinear = polyCoeffs(expand(num), "s", numCoeffs) && numCoeffs.size() <= 2;
        double nS = 0.0, nC = 0.0;
        bool nSOk = true, nCOk = true;
        if (numLinear) {
            Ex nSEx = numCoeffs.size() > 1 ? numCoeffs[1] : Num(0);
            Ex nCEx = numCoeffs.size() > 0 ? numCoeffs[0] : Num(0);
            nS = dependsOn(nSEx, "s") ? 0.0 : evalReal(nSEx, {}, &nSOk);
            nC = dependsOn(nCEx, "s") ? 0.0 : evalReal(nCEx, {}, &nCOk);
        } else {
            nSOk = false;
        }
        const bool numUsable = numLinear && nSOk && nCOk &&
                               std::isfinite(nS) && std::isfinite(nC);

        if (quadratic && coefficientsKnown && std::fabs(A) > 1e-14) {
            // A general quadratic denominator: normalize to s^2+p s+q and
            // complete the square.
            if (power != 1 || !numUsable) {
                // Higher powers of a quadratic need convolution, not this table.
            } else {
                const double scale = 1.0 / A;
                const double p = B / A;
                const double q = C / A;
                const double disc = p * p - 4.0 * q;
                const double discTol = 1e-10 * (1.0 + p * p + std::fabs(q));
                if (std::fabs(disc) <= discTol) {
                    // (Ns+M)/(s-a)^2 = N/(s-a) + (M+N a)/(s-a)^2.
                    const double alpha = -p / 2.0;
                    f = Mul(Add(numEx(nS),
                                Mul(numEx(nC + nS * alpha), Sym("t"))),
                            expEx(Mul(numEx(alpha), Sym("t"))));
                    rule = "(N s+M)/(s-a)^2 -> (N+(M+N a)t) e^(at)";
                } else if (disc > 0) {
                    const double root = std::sqrt(disc);
                    const double r1 = (-p + root) / 2.0;
                    const double r2 = (-p - root) / 2.0;
                    const Ex e1 = expEx(Mul(numEx(r1), Sym("t")));
                    const Ex e2 = expEx(Mul(numEx(r2), Sym("t")));
                    // Partial fractions: (Ns+M)/((s-r1)(s-r2)).
                    const double c1 = (nS * r1 + nC) / (r1 - r2);
                    const double c2 = (nS * r2 + nC) / (r2 - r1);
                    f = Add(Mul(numEx(c1), e1), Mul(numEx(c2), e2));
                    rule = "(N s+M)/((s-r1)(s-r2)) -> c1 e^(r1 t)+c2 e^(r2 t)";
                } else {
                    const double alpha = -p / 2.0;
                    const double beta = std::sqrt(-disc) / 2.0;
                    const Ex env = expEx(Mul(numEx(alpha), Sym("t")));
                    // (Ns+M) = N(s-a) + (M+N a).
                    f = Mul(env,
                            Add(Mul(numEx(nS), cosEx(Mul(numEx(beta), Sym("t")))),
                                Mul(numEx((nC + nS * alpha) / beta),
                                    sinEx(Mul(numEx(beta), Sym("t"))))));
                    rule = "(N s+M)/((s-a)^2+b^2) -> e^(at)(N cos(bt)+(M+N a) sin(bt)/b)";
                }
                if (f) f = Mul(numEx(scale), f);
            }
        } else if (quadratic && coefficientsKnown && std::fabs(B) > 1e-14 &&
                   numIsOne && !s2Coef) {
            // Linear denominator B(s - a): shift the exponential and scale.
            const double shift = -C / B;
            const double bPow = std::pow(B, static_cast<double>(power));
            if (!std::isfinite(bPow) || std::fabs(bPow) < 1e-300) {
                failCode(r, "integer_overflow");
                return r;
            }
            f = Mul(numEx(1.0 / bPow), Pow(Sym("t"), Num(power - 1)),
                    Num(Rational(1, factorialValue)),
                    expEx(Mul(numEx(shift), Sym("t"))));
            rule = "1/(B(s-a)^n) -> t^(n-1)/(B (n-1)!) e^(at)";
        }
    }
    // A constant numerator was pulled out of the table lookup, so it still has
    // to be restored.  The generic partial-fraction path receives the original
    // F, numerator included, and must not be scaled a second time.
    const bool usedTable = f != nullptr;
    if (!f) {
        // The specialised table lookup above covers the common entries.  A
        // proper rational function with a factorable denominator is handled
        // by exact partial fractions, which adds real/complex/repeated roots.
        Ex genericNum, genericDen;
        if (splitRationalParts(F, genericNum, genericDen)) {
            f = inverseLaplaceRational(genericNum, genericDen, "s", "t");
            if (f) rule = "partial fractions in s";
        }
    }
    if (!f) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (usedTable && std::fabs(numScale - 1.0) > 1e-15)
        f = Mul(numEx(numScale), f);
    r.solution = simplify(f);
    addStep(r, "step.title.read_the_transform", F, "step.note.we_need_the_function_whose_laplace_transform_is_f_s");
    addStepRaw(r, "step.title.match_a_table_entry", nullptr, rule);
    addStep(r, "step.title.write_the_inverse", r.solution, "step.note.the_result_is_a_function_of_t");
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(r.solution, F, probeS, probeGot, probeWant)) {
        addCheck(r, "check.table_check", true, "check.table_entry_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", F(s) = " + numStr(probeWant));
    } else {
        // Some transforms have no safely samplable growth rate.  The entry is
        // still the answer, but it is not verified, so the check must say so
        // instead of passing silently.
        addCheck(r, "check.table_check", false, "check.table_entry_valid");
    }
    return r;
}

// ---------------------------------------------------------------- step functions and shifts
// Split a rational expression into numerator and denominator.  `together`
// returns a single fraction, so every negative power belongs to the
// denominator and every other factor to the numerator.
bool splitRationalParts(const Ex& e, Ex& num, Ex& den) {
    if (!e) return false;
    Ex t = together(e);
    num = Num(1);
    den = Num(1);
    std::vector<Ex> stack{t};
    while (!stack.empty()) {
        Ex x = stack.back();
        stack.pop_back();
        if (x->isMul()) {
            for (const auto& factor : x->args) stack.push_back(factor);
            continue;
        }
        if (x->isPow() && x->args.size() == 2 && x->args[1]->isNum() &&
            x->args[1]->num.isInt() && x->args[1]->num.n < 0) {
            den = Mul(den, Pow(x->args[0], Num(-x->args[1]->num.n)));
        } else {
            num = Mul(num, x);
        }
    }
    num = expand(num);
    den = expand(den);
    return true;
}

// Read an expanded polynomial in s as power -> coefficient pairs.
bool polynomialCoefficients(const Ex& e, const std::string& s,
                            std::map<long long, Ex>& out) {
    Ex expanded = e;
    try {
        expanded = expand(e);
    } catch (...) {
        return false;
    }
    if (!expanded) return false;
    const std::vector<Ex> terms =
        expanded->isAdd() ? expanded->args : std::vector<Ex>{expanded};
    for (const auto& term : terms) {
        Ex coef = Num(1);
        long long power = 0;
        const std::vector<Ex> factors =
            term->isMul() ? term->args : std::vector<Ex>{term};
        for (const auto& factor : factors) {
            if (factor->isSym(s)) { ++power; continue; }
            if (factor->isPow() && factor->args.size() == 2 &&
                factor->args[0]->isSym(s) && factor->args[1]->isNum() &&
                factor->args[1]->num.isInt() && factor->args[1]->num.n >= 0) {
                power += factor->args[1]->num.n;
                continue;
            }
            coef = Mul(coef, factor);
        }
        auto it = out.find(power);
        out[power] = it == out.end() ? coef : Add(it->second, coef);
    }
    return true;
}

// Move a common constant factor out of a polynomial denominator, e.g.
// e*s + e becomes e*(s + 1) with content e.  A shifted exponential leaves the
// constant e^(-a) on the denominator; the partial-fraction solver needs numeric
// coefficients, so the caller folds 1/content into the result instead.
Ex extractDenominatorContent(Ex& den, const std::string& s) {
    std::map<long long, Ex> coeffs;
    if (!polynomialCoefficients(den, s, coeffs) || coeffs.empty()) return Num(1);
    const Ex& lead = coeffs.rbegin()->second;
    if (lead->isNum()) return Num(1);
    for (const auto& entry : coeffs) {
        const Ex q = simplify(Mul(entry.second, Pow(lead, Num(-1))));
        if (!q || !q->isNum()) return Num(1);
    }
    den = simplify(Mul(den, Pow(lead, Num(-1))));
    return lead;
}

// Inverse Laplace when the numerator carries symbolic constants such as
// sin(a) and cos(a) from a phase-shifted sine.  The partial-fraction map is
// linear in the numerator, so split the expanded numerator into monomials
// c*s^j and invert each monomial against the same rational denominator.
Ex inverseLaplaceWithConstants(const Ex& num, const Ex& den, const std::string& s,
                               const std::string& t) {
    const Ex expanded = expand(num);
    std::vector<Ex> terms;
    if (expanded->isAdd())
        terms.assign(expanded->args.begin(), expanded->args.end());
    else
        terms.push_back(expanded);
    const Ex S = Sym(s);
    Ex total = Num(0);
    for (const auto& term : terms) {
        Ex coef = Num(1);
        int power = 0;
        if (term->isSym(s)) {
            power = 1;
        } else if (term->isPow() && term->args[0]->isSym(s) && term->args[1]->isNum() &&
                   term->args[1]->num.isInt()) {
            power = (int)term->args[1]->num.n;
            if (power < 0) return nullptr;
        } else if (term->isMul()) {
            bool found = false;
            for (const auto& factor : term->args) {
                if (factor->isSym(s)) {
                    if (found) return nullptr;
                    found = true;
                    power = 1;
                } else if (factor->isPow() && factor->args[0]->isSym(s) &&
                           factor->args[1]->isNum() && factor->args[1]->num.isInt()) {
                    if (found) return nullptr;
                    found = true;
                    power = (int)factor->args[1]->num.n;
                    if (power < 0) return nullptr;
                } else {
                    coef = Mul(coef, factor);
                }
            }
            if (!found) power = 0;
        } else if (!dependsOn(term, s)) {
            power = 0;
            coef = term;
        } else {
            return nullptr;
        }
        Ex termDen = den;
        const Ex content = extractDenominatorContent(termDen, s);
        Ex inverse = inverseLaplaceRational(Pow(S, Num(power)), termDen, s, t);
        if (!inverse) return nullptr;
        total = Add(total, Mul(Mul(coef, Pow(content, Num(-1))), inverse));
    }
    return simplify(total);
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
