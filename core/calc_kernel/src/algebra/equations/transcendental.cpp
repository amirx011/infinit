// infinit — exact equation solver plugin: transcendental implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/equations/internal.hpp"

namespace calc_kernel {

using namespace solveset_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace solveset_detail {

// -------------------------------------------------- exponential/log equations
bool isConstPositive(const Ex& e) {
    if (!e || !e->isNum()) return false;
    return !(e->num.n <= 0);
}

Ex findTranscendentalAtom(const Ex& e, const std::string& var) {
    if (!e) return nullptr;
    if (e->isFunc("exp") && e->args.size() == 1 && ode::dependsOn(e->args[0], var))
        return e;
    if (e->isFunc("ln") && e->args.size() == 1 && ode::dependsOn(e->args[0], var))
        return e;
    if (e->isPow() && e->args.size() == 2 && ode::dependsOn(e->args[1], var) &&
        !ode::dependsOn(e->args[0], var) &&
        (isConstPositive(e->args[0]) || e->args[0]->isSym("e")))
        return e;
    for (const auto& a : e->args) {
        Ex r = findTranscendentalAtom(a, var);
        if (r) return r;
    }
    return nullptr;
}

// ln(value) for positive exact values; false when the value is not positive.
Ex exactLog(const Ex& value, bool* ok) {
    *ok = true;
    if (value && value->isNum() && value->num.n <= 0) {
        *ok = false;
        return ode::Num(0);
    }
    return ode::simplifyStrong(ode::Fn("ln", {value}));
}

// log_base(value) reduced to an integer when the numbers are exact powers.
Ex exactPowerLog(const Ex& base, const Ex& value, bool* ok) {
    *ok = true;
    if (base->isNum() && value->isNum()) {
        const Rational b = base->num, v = value->num;
        if (b == Rational(1) || b.n <= 0 || v.n <= 0) {
            *ok = false;
            return ode::Num(0);
        }
        Rational acc(1);
        for (int k = 0; k <= 64; ++k) {
            if (acc == v) return ode::Num(k);
            try {
                acc = acc * b;
            } catch (...) {
                break;
            }
        }
        acc = Rational(1);
        for (int k = 1; k <= 64; ++k) {
            try {
                acc = acc / b;
            } catch (...) {
                break;
            }
            if (acc == v) return ode::Num(-k);
        }
    }
    bool logOk = true;
    Ex lnValue = exactLog(value, &logOk);
    if (!logOk) {
        *ok = false;
        return ode::Num(0);
    }
    Ex lnBase = ode::simplifyStrong(ode::Fn("ln", {base}));
    return ode::simplifyStrong(ode::Mul(lnValue, ode::Pow(lnBase, ode::Num(-1))));
}

std::vector<Ex> solveThroughPoly(const Ex& f, const std::string& var) {
    std::vector<Ex> roots;
    const Ex expanded = ode::expand(f);
    // The derivative fallback evaluates at zero; x^-1 would become 0^-1.
    std::function<bool(const Ex&)> negativePower = [&](const Ex& e) -> bool {
        if (!e) return false;
        if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
            e->args[1]->num.n < 0 && ode::dependsOn(e->args[0], var))
            return true;
        for (const auto& a : e->args)
            if (negativePower(a)) return true;
        return false;
    };
    if (negativePower(expanded)) return roots;
    Poly p;
    if (ode::toPoly(expanded, var, p) && p.deg() >= 1) {
        if (p.deg() == 1) {
            roots.push_back(ode::Num(-p.c[0] / p.c[1]));
            return roots;
        }
        return ode::solvePoly(expanded, var, p.deg());
    }

    // Coefficients may contain exact constants such as ln(2), so fall back to
    // the derivative form for degree one and two.
    const Ex x = ode::Sym(var);
    Ex d1 = ode::simplifyStrong(ode::diff(expanded, var));
    Ex d2 = ode::simplifyStrong(ode::diff(d1, var));
    Ex c0 = ode::simplifyStrong(ode::substitute(expanded, var, ode::Num(0)));
    Ex b = ode::simplifyStrong(ode::substitute(d1, var, ode::Num(0)));
    Ex a = ode::simplifyStrong(ode::Mul(ode::Num(Rational(1, 2)), ode::substitute(d2, var, ode::Num(0))));
    if (!a || !b || !c0 || ode::dependsOn(a, var) || ode::dependsOn(b, var) ||
        ode::dependsOn(c0, var))
        return roots;
    Ex rebuilt = ode::Add(ode::Add(ode::Mul(a, ode::Pow(x, ode::Num(2))),
                                   ode::Mul(b, x)),
                          c0);
    if (!isZeroExact(ode::Add(expanded, ode::Mul(ode::Num(-1), rebuilt)))) return roots;
    if (isZeroExact(a)) {
        if (isZeroExact(b)) return roots;
        roots.push_back(ode::simplifyStrong(
            ode::Mul(ode::Num(-1), ode::Mul(c0, ode::Pow(b, ode::Num(-1))))));
        return roots;
    }
    Ex disc = ode::simplifyStrong(
        ode::Add(ode::Mul(b, b), ode::Mul(ode::Num(-4), ode::Mul(a, c0))));
    // A negative discriminant has no real root; taking the symbolic square root
    // would emit a complex principal branch that verifiesAt then has to reject.
    const auto discValue = tryApprox(disc);
    if (discValue && *discValue < -1e-12) return roots;
    Ex sq = ode::simplifyStrong(ode::Pow(disc, ode::Num(Rational(1, 2))));
    Ex den = ode::Mul(ode::Num(2), a);
    roots.push_back(ode::simplifyStrong(
        ode::Mul(ode::Add(ode::Mul(ode::Num(-1), b), sq), ode::Pow(den, ode::Num(-1)))));
    roots.push_back(ode::simplifyStrong(
        ode::Mul(ode::Add(ode::Mul(ode::Num(-1), b), ode::Mul(ode::Num(-1), sq)),
                 ode::Pow(den, ode::Num(-1)))));
    return roots;
}

// sqrt(A) +/- sqrt(B) = C, reached by one or two squarings.  Returns a
// polynomial whose roots are candidates; the caller verifies each one in the
// original equation to drop extraneous branches.  Returns nullptr when the
// expression does not have that shape.
Ex twoRadicalPolynomial(const Ex& diff, const std::string& var) {
    auto asRadical = [&](const Ex& term, int* sign, Ex* base) -> bool {
        Ex t = term;
        int s = 1;
        if (t->isMul() && t->args.size() == 2 && t->args[0]->isNum() &&
            t->args[0]->num == Rational(-1)) {
            s = -1;
            t = t->args[1];
        }
        if (!(t->isPow() && t->args.size() == 2 && t->args[1]->isNum() &&
              t->args[1]->num.n == 1 && t->args[1]->num.d == 2))
            return false;
        if (!ode::dependsOn(t->args[0], var)) return false;
        Poly p;
        if (!ode::toPoly(ode::expand(t->args[0]), var, p)) return false;
        *sign = s;
        *base = t->args[0];
        return true;
    };
    const std::vector<Ex> terms = diff->isAdd() ? diff->args : std::vector<Ex>{diff};
    Ex baseA, baseB, constant = ode::Num(0);
    int signA = 1, signB = 1;
    int radicals = 0;
    for (const auto& term : terms) {
        int s = 1;
        Ex base;
        if (asRadical(term, &s, &base)) {
            if (radicals == 0) { baseA = base; signA = s; }
            else if (radicals == 1) { baseB = base; signB = s; }
            ++radicals;
            if (radicals > 2) return nullptr;
            continue;
        }
        // Everything else must be radical-free to keep the shape solvable.
        std::function<bool(const Ex&)> hasRadical = [&](const Ex& e) -> bool {
            if (!e) return false;
            if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                !e->args[1]->num.isInt() && ode::dependsOn(e->args[0], var))
                return true;
            for (const auto& a : e->args)
                if (hasRadical(a)) return true;
            return false;
        };
        if (hasRadical(term)) return nullptr;
        constant = ode::Add(constant, term);
    }
    if (radicals != 2) return nullptr;
    // Normalise to sqrt(A) + eps*sqrt(B) = C with eps = +/-1.
    const Ex c = ode::Mul(ode::Num(signA), constant);
    Ex polyEq;
    if (signA == signB) {
        // sqrt(A) = C - sqrt(B)  =>  4 C^2 B = (C^2 + B - A)^2
        Ex lhs = ode::Mul(ode::Num(4), ode::Pow(c, ode::Num(2)), baseB);
        Ex rhs = ode::Pow(
            ode::Add(ode::Add(ode::Pow(c, ode::Num(2)), baseB),
                     ode::Mul(ode::Num(-1), baseA)),
            ode::Num(2));
        polyEq = ode::Add(lhs, ode::Mul(ode::Num(-1), rhs));
    } else {
        // sqrt(A) - sqrt(B) = C  =>  4 A B = (A + B - C^2)^2
        Ex lhs = ode::Mul(ode::Num(4), baseA, baseB);
        Ex rhs = ode::Pow(
            ode::Add(ode::Add(baseA, baseB),
                     ode::Mul(ode::Num(-1), ode::Pow(c, ode::Num(2)))),
            ode::Num(2));
        polyEq = ode::Add(lhs, ode::Mul(ode::Num(-1), rhs));
    }
    return ode::expand(polyEq);
}

// x^(2m) + ... = 0 with only even powers: solve for u = x^2, then take the
// real square roots of the non-negative branches.
std::vector<Ex> solveEvenPoly(const Poly& p, const std::string& var) {
    std::vector<Ex> roots;
    for (size_t i = 1; i < p.c.size(); i += 2)
        if (!p.c[i].isZero()) return roots;
    Poly u;
    for (size_t i = 0; i < p.c.size(); i += 2) u.c.push_back(p.c[i]);
    u.trim();
    if (u.deg() < 1 || u.deg() > 4) return roots;
    std::vector<Ex> uroots;
    if (u.deg() == 1) {
        uroots.push_back(ode::Num(-u.c[0] / u.c[1]));
    } else {
        uroots = ode::solvePoly(ode::polyToExpr(u, "__u"), "__u", u.deg());
    }
    for (const auto& value : uroots) {
        bool numeric = false;
        double v = 0;
        try {
            v = ode::evalReal(value, {}, &numeric);
        } catch (...) {
            numeric = false;
        }
        if (numeric && v < -1e-12) continue;
        if (isZeroExact(value)) {
            roots.push_back(ode::Num(0));
            continue;
        }
        Ex r = ode::simplifyStrong(ode::Pow(value, ode::Num(ode::Rational(1, 2))));
        roots.push_back(r);
        roots.push_back(ode::Mul(ode::Num(-1), r));
    }
    dedupeRoots(roots);
    return roots;
}

// Pull a perfect square numeric factor out of sqrt(c * rest): sqrt(4*ln(4))
// becomes 2*sqrt(ln(4)) so roots are printed in their simplest exact form.
Ex normalizeRadicals(const Ex& e) {
    if (!e) return e;
    if (e->isPow() && e->args.size() == 2) {
        Ex base = normalizeRadicals(e->args[0]);
        Ex exponent = normalizeRadicals(e->args[1]);
        if (exponent->isNum() && exponent->num == Rational(1, 2) &&
            base->isMul()) {
            Rational c(1);
            std::vector<Ex> rest;
            for (const auto& f : base->args) {
                if (f->isNum()) c = c * f->num;
                else rest.push_back(f);
            }
            if (!c.isZero() && !(c == Rational(1)) && !rest.empty()) {
                Ex sq = ode::simplifyStrong(
                    ode::Pow(ode::Num(c), ode::Num(Rational(1, 2))));
                if (sq && sq->isNum()) {
                    return ode::simplifyStrong(ode::Mul(
                        sq, ode::Pow(rest.size() == 1 ? rest[0] : ode::Mul(rest),
                                     ode::Num(Rational(1, 2)))));
                }
            }
        }
        return ode::simplifyStrong(ode::Pow(base, exponent));
    }
    if (e->isMul() || e->isAdd()) {
        std::vector<Ex> args;
        for (const auto& a : e->args) args.push_back(normalizeRadicals(a));
        return ode::simplifyStrong(e->isMul() ? ode::Mul(args) : ode::Add(args));
    }
    if (e->isFunc()) {
        std::vector<Ex> args;
        for (const auto& a : e->args) args.push_back(normalizeRadicals(a));
        return ode::simplifyStrong(ode::Fn(e->name, args));
    }
    return e;
}

// ------------------------------------------------- exponential polynomials
// exp(k*x + b) or a^(k*x + b) with constant k and b.  Used to solve equations
// such as exp(x) + exp(-x) = 3 by substituting u = exp(x), which turns them
// into polynomial equations; the substitution stays exact.
bool linearExponent(const Ex& arg, const std::string& var, Rational* k, Ex* b) {
    if (!arg || !ode::dependsOn(arg, var)) return false;
    Ex d = ode::simplifyStrong(ode::diff(arg, var));
    if (!d || !d->isNum() || ode::dependsOn(d, var)) return false;
    *k = d->num;
    if (k->isZero()) return false;
    *b = ode::simplifyStrong(
        ode::Add(arg, ode::Mul(ode::Num(-1), ode::Mul(ode::Num(*k), ode::Sym(var)))));
    return *b && !ode::dependsOn(*b, var);
}

bool collectExpAtoms(const Ex& e, const std::string& var,
                     std::vector<ExpAtomInfo>* atoms) {
    if (!e) return true;
    ExpAtomInfo info;
    bool isAtom = false;
    if (e->isFunc("exp") && e->args.size() == 1 && ode::dependsOn(e->args[0], var)) {
        info.base = ode::Sym("e");
        if (!linearExponent(e->args[0], var, &info.k, &info.b)) return false;
        isAtom = true;
    } else if (e->isPow() && e->args.size() == 2 &&
               !ode::dependsOn(e->args[0], var) && ode::dependsOn(e->args[1], var)) {
        Ex base = e->args[0];
        const bool numericBase = base->isNum() && base->num.n > 0;
        if (!numericBase && !base->isSym("e")) return false;
        info.base = base;
        if (!linearExponent(e->args[1], var, &info.k, &info.b)) return false;
        isAtom = true;
    }
    if (isAtom) {
        info.atom = e;
        atoms->push_back(info);
        return true;
    }
    for (const auto& a : e->args)
        if (!collectExpAtoms(a, var, atoms)) return false;
    return true;
}

Ex numeratorOf(const Ex& t) {
    if (!t) return nullptr;
    if (t->isMul()) {
        std::vector<Ex> num;
        for (const auto& f : t->args) {
            if (f->isPow() && f->args[1]->isNum() && f->args[1]->num.isNeg())
                continue;
            num.push_back(f);
        }
        return num.empty() ? ode::Num(1) : ode::Mul(num);
    }
    if (t->isPow() && t->args[1]->isNum() && t->args[1]->num.isNeg())
        return ode::Num(1);
    return t;
}

bool emptyRealSolutionSet(SolveOutcome* out) {
    out->handled = true;
    out->numeric_only = false;
    out->closed_form = true;
    out->result_ir = *detail::irFromExpr(ode::Num(0));
    out->solution_set = "\\varnothing";
    out->result_expr = "\\varnothing";
    out->result_latex = "\\varnothing";
    out->next_actions = {"differentiate", "integrate", "simplify"};
    detail::addStep(*out, "No real solution", "\\varnothing",
                    "solveset.no_real_solution");
    return true;
}

bool solveExponentialPolynomial(const SolveRequest& req, const Ex& eq,
                                const std::string& var, SolveOutcome* out) {
    const Ex combined = ode::together(eq);
    Ex expanded = ode::expand(combined);

    std::vector<ExpAtomInfo> atoms;
    if (!collectExpAtoms(expanded, var, &atoms)) return false;
    if (atoms.empty()) return false;

    const std::string baseText = detail::plain(atoms[0].base);
    for (const auto& a : atoms)
        if (detail::plain(a.base) != baseText) return false;

    // Common denominator of the exponents: u = base^(x/m).
    long long m = 1;
    for (const auto& a : atoms) m = std::lcm(m, a.k.d);
    if (m <= 0 || m > 24) return false;

    Ex u = ode::Sym("__u");
    Ex sub = expanded;
    for (const auto& a : atoms) {
        const long long power = a.k.n * (m / a.k.d);
        Ex replacement = ode::Pow(u, ode::Num(power));
        if (!isZeroExact(a.b)) {
            Ex basePower = a.base->isSym("e")
                               ? ode::Fn("exp", {a.b})
                               : ode::Pow(a.base, a.b);
            replacement = ode::Mul(ode::simplifyStrong(basePower), replacement);
        }
        sub = ode::substituteSubexpr(sub, a.atom, replacement);
    }
    sub = ode::together(ode::expand(sub));
    if (!sub || ode::dependsOn(sub, var)) return false;

    Ex numerator = numeratorOf(sub);
    Poly p;
    if (!ode::toPoly(ode::expand(numerator), "__u", p) || p.deg() < 1 ||
        p.deg() > 4)
        return false;

    std::vector<Ex> values;
    if (p.deg() == 1)
        values.push_back(ode::Num(-p.c[0] / p.c[1]));
    else
        values = ode::solvePoly(ode::expand(numerator), "__u", p.deg());
    if (values.empty()) return emptyRealSolutionSet(out);

    std::vector<Ex> candidates;
    for (const auto& r : values) {
        if (!r) continue;
        if (r->isNum() && r->num.n <= 0) continue;
        Ex target;
        bool ok = true;
        if (atoms[0].base->isSym("e")) {
            target = ode::simplifyStrong(ode::Fn("ln", {r}));
        } else {
            target = exactPowerLog(atoms[0].base, r, &ok);
        }
        if (!ok) continue;
        candidates.push_back(ode::simplifyStrong(ode::Mul(ode::Num(m), target)));
    }
    if (candidates.empty()) return emptyRealSolutionSet(out);
    return finalizeTranscendental(req, eq, var, candidates, out);
}

bool splitLogTerm(const Ex& term, const std::string& var, LogTermInfo* info) {
    auto isLog = [&](const Ex& e) {
        return e && e->isFunc("ln") && e->args.size() == 1 &&
               ode::dependsOn(e->args[0], var);
    };
    if (isLog(term)) {
        info->atom = term;
        info->arg = term->args[0];
        info->coefficient = ode::Num(1);
        return true;
    }
    if (!term || !term->isMul()) return false;
    Ex logAtom;
    std::vector<Ex> rest;
    for (const auto& f : term->args) {
        if (isLog(f) && !logAtom) {
            logAtom = f;
        } else {
            if (ode::dependsOn(f, var)) return false;
            rest.push_back(f);
        }
    }
    if (!logAtom) return false;
    info->atom = logAtom;
    info->arg = logAtom->args[0];
    info->coefficient = rest.empty() ? ode::Num(1) : ode::Mul(rest);
    return true;
}

// A factor that does not contain the unknown cannot change the zeros of a
// product; dropping it keeps `log_b(x) = k` readable as `ln(x) - k ln(b) = 0`
// instead of a fraction whose numerator is hidden inside a product.
Ex dropIndependentFactors(const Ex& e, const std::string& var) {
    if (!e || !e->isMul()) return e;
    std::vector<Ex> keep;
    for (const auto& f : e->args)
        if (ode::dependsOn(f, var)) keep.push_back(f);
    if (keep.empty()) return e;
    if (keep.size() == 1) return keep[0];
    return ode::Mul(keep);
}

bool solveLogEquation(const SolveRequest& req, const Ex& eq,
                      const std::string& var, SolveOutcome* out) {
    Ex combined = ode::together(eq);
    combined = dropIndependentFactors(combined, var);
    std::vector<Ex> terms;
    if (combined->isAdd())
        terms.assign(combined->args.begin(), combined->args.end());
    else
        terms.push_back(combined);

    std::vector<LogTermInfo> logs;
    Ex constant = ode::Num(0);
    for (const auto& term : terms) {
        LogTermInfo info;
        if (splitLogTerm(term, var, &info)) {
            logs.push_back(info);
        } else if (!ode::dependsOn(term, var)) {
            constant = ode::Add(constant, term);
        } else {
            return false;
        }
    }
    if (logs.empty()) return false;

    // ln(g^m) = m ln(g) for odd integer m on the real domain.  Even powers
    // must keep their absolute value, so ln(x^2) stays a quadratic in x^2.
    for (auto& info : logs) {
        if (info.arg && info.arg->isPow() && info.arg->args.size() == 2 &&
            info.arg->args[1]->isNum() && info.arg->args[1]->num.d == 1 &&
            info.arg->args[1]->num.n % 2 != 0 && info.arg->args[1]->num.n != 0) {
            const long long m = info.arg->args[1]->num.n;
            info.coefficient = ode::simplifyStrong(
                ode::Mul(info.coefficient, ode::Num(m)));
            info.arg = info.arg->args[0];
            info.atom = ode::Fn("ln", {info.arg});
        }
    }

    // ln(a) and ln(a)/ln(b) share the atom ln(a); one merged coefficient is
    // what the single-log branch needs.
    std::vector<LogTermInfo> merged;
    for (const auto& info : logs) {
        bool seen = false;
        for (auto& m : merged) {
            if (sameValue(m.atom, info.atom)) {
                m.coefficient = ode::simplifyStrong(
                    ode::Add(m.coefficient, info.coefficient));
                seen = true;
                break;
            }
        }
        if (!seen) merged.push_back(info);
    }
    logs.swap(merged);

    if (logs.size() == 1) {
        const Ex& c = logs[0].coefficient;
        const bool zeroCoefficient =
            c && c->isNum() && c->num.n == 0;
        if (!zeroCoefficient) {
            // c*ln(g) + constant = 0  =>  g = exp(-constant/c).  This covers
            // log_b(x) = k, which parses as ln(x)/ln(b) = k.
            Ex eta = ode::simplifyStrong(ode::Mul(
                ode::Mul(ode::Num(-1), constant), ode::Pow(c, ode::Num(-1))));
            Ex targetArg = ode::simplifyStrong(ode::Fn("exp", {eta}));
            Ex equation = ode::Add(logs[0].arg, ode::Mul(ode::Num(-1), targetArg));
            std::vector<Ex> candidates = solveThroughPoly(equation, var);
            if (candidates.empty()) return false;
            std::vector<Ex> valid;
            for (const auto& r : candidates) {
                Ex value = ode::substitute(logs[0].arg, var, r);
                if (value && value->isNum() && value->num.n <= 0) continue;
                bool ok = false;
                const double v = ode::evalReal(value, {}, &ok);
                if (ok && std::isfinite(v) && v > 0) valid.push_back(r);
            }
            if (valid.empty()) return emptyRealSolutionSet(out);
            return finalizeTranscendental(req, eq, var, valid, out);
        }
    }

    Ex product = ode::Num(1);
    for (const auto& info : logs) {
        if (!info.coefficient || !info.coefficient->isNum() ||
            info.coefficient->num.d != 1 || info.coefficient->num.n < -16 ||
            info.coefficient->num.n > 16)
            return false;
        const long long power = info.coefficient->num.n;
        product = ode::Mul(product, ode::Pow(info.arg, ode::Num(power)));
    }

    // sum c_i ln(g_i) + constant = 0  =>  product g_i^c_i = exp(-constant).
    Ex target = ode::simplifyStrong(ode::Fn("exp", {ode::Mul(ode::Num(-1), constant)}));
    Ex equation = ode::Add(product, ode::Mul(ode::Num(-1), target));
    std::vector<Ex> candidates = solveThroughPoly(equation, var);
    if (candidates.empty()) return false;

    // Every logarithm needs a positive argument.
    std::vector<Ex> valid;
    for (const auto& r : candidates) {
        bool good = true;
        for (const auto& info : logs) {
            Ex value = ode::substitute(info.arg, var, r);
            if (value && value->isNum()) {
                if (value->num.n <= 0) { good = false; break; }
                continue;
            }
            bool ok = false;
            const double v = ode::evalReal(value, {}, &ok);
            if (!ok || !(v > 0)) { good = false; break; }
        }
        if (good) valid.push_back(r);
    }
    if (valid.empty()) return emptyRealSolutionSet(out);
    return finalizeTranscendental(req, eq, var, valid, out);
}

// |u| = c has the two branches u = c and u = -c; the equation must first be
// brought to a single absolute value with the rest independent of the unknown.
bool solveAbsEquation(const SolveRequest& req, const Ex& eq,
                      const std::string& var, SolveOutcome* out) {
    std::vector<Ex> terms;
    if (eq->isAdd())
        terms.assign(eq->args.begin(), eq->args.end());
    else
        terms.push_back(eq);

    int absCount = 0;
    Ex absArg, coefficient = ode::Num(1);
    std::vector<Ex> restTerms;
    for (const auto& term : terms) {
        std::vector<Ex> factors = term->isMul() ? term->args : std::vector<Ex>{term};
        Ex found;
        Ex coeff = ode::Num(1);
        bool clean = true;
        for (const auto& f : factors) {
            if (f->isFunc("abs") && f->args.size() == 1 &&
                ode::dependsOn(f->args[0], var)) {
                if (found) { clean = false; break; }
                found = f;
            } else if (!ode::dependsOn(f, var)) {
                coeff = ode::Mul(coeff, f);
            } else {
                clean = false;
                break;
            }
        }
        if (found && clean) {
            ++absCount;
            absArg = found->args[0];
            coefficient = coeff;
        } else {
            if (ode::dependsOn(term, var)) return false;
            restTerms.push_back(term);
        }
    }
    if (absCount != 1) return false;

    Ex rest = restTerms.empty() ? ode::Num(0) : ode::Add(restTerms);
    Ex rhs = ode::simplifyStrong(
        ode::Mul(ode::Mul(ode::Num(-1), rest), ode::Pow(coefficient, ode::Num(-1))));
    if (rhs->isNum() && rhs->num.n < 0) return emptyRealSolutionSet(out);

    std::vector<Ex> candidates;
    for (const Ex& target : {rhs, ode::Mul(ode::Num(-1), rhs)}) {
        std::vector<Ex> r = solveThroughPoly(
            ode::Add(absArg, ode::Mul(ode::Num(-1), target)), var);
        candidates.insert(candidates.end(), r.begin(), r.end());
    }
    if (candidates.empty()) return false;
    return finalizeTranscendental(req, eq, var, candidates, out);
}

bool finalizeTranscendental(const SolveRequest& req, const Ex& eq,
                            const std::string& var, std::vector<Ex> candidates,
                            SolveOutcome* out) {
    std::vector<Ex> verified;
    for (const auto& candidate : candidates) {
        Ex r = normalizeRadicals(candidate);
        Ex value = ode::simplifyStrong(ode::substitute(eq, var, r));
        bool good = isZeroExact(value);
        if (!good) {
            const auto v = tryApprox(value);
            if (!v) continue; // complex, infinite or out of domain: not a root
            const auto scale = tryApprox(ode::substitute(
                ode::Add(ode::Num(1), ode::Pow(eq, ode::Num(2))), var, r));
            const double bound = 1.0 + (scale ? std::fabs(*scale) : 0.0);
            good = std::fabs(*v) <= 1e-9 * bound;
        }
        if (good) verified.push_back(r);
    }
    if (verified.empty()) return false;
    dedupeRoots(verified);
    std::stable_sort(verified.begin(), verified.end(), [](const Ex& a, const Ex& b) {
        return approx(a) < approx(b);
    });

    out->handled = true;
    out->numeric_only = false;
    out->closed_form = true;
    out->result_ir = *detail::irFromExpr(ode::Num(0));
    for (const auto& r : verified) {
        out->finite_solutions.push_back(detail::plain(r));
        out->finite_solutions_latex.push_back(detail::latex(r));
    }
    out->solution_set = "\\{";
    for (size_t i = 0; i < verified.size(); ++i) {
        if (i) out->solution_set += ",\\ ";
        out->solution_set += detail::plain(verified[i]);
    }
    out->solution_set += "\\}";
    out->result_expr = out->solution_set;
    out->result_latex = out->solution_set;
    out->next_actions = {"differentiate", "integrate", "simplify"};
    detail::addStep(*out, "Invert the exponential equation", out->solution_set,
                    "solveset.transcendental");
    (void)req;
    return true;
}

// Hyperbolic equations coef*sinh/cosh/tanh(u) + rest = 0 with u linear in the
// unknown.  Inverting the outer function gives asinh/acosh/atanh exact forms;
// cosh and tanh also carry domain restrictions that decide between two roots,
// a double root and the empty set.
bool solveHyperbolicEquation(const SolveRequest& req, const Ex& eq,
                             const std::string& var, SolveOutcome* out) {
    const Ex combined = ode::together(eq);
    Ex atom, harg;
    std::string hname;
    int count = 0;
    std::function<void(const Ex&)> walk = [&](const Ex& e) {
        if (!e) return;
        if (e->isFunc() && e->args.size() == 1 &&
            (e->name == "sinh" || e->name == "cosh" || e->name == "tanh") &&
            ode::dependsOn(e->args[0], var)) {
            if (!atom) {
                atom = e;
                harg = e->args[0];
                hname = e->name;
            }
            ++count;
            return;
        }
        for (const auto& a : e->args) walk(a);
    };
    walk(combined);
    if (!atom || count != 1) return false;

    // Replace the single hyperbolic atom by __u and require the remainder to
    // be linear in __u with no unknown left.
    const Ex u = ode::Sym("__u");
    Ex sub = ode::simplifyStrong(ode::substituteSubexpr(combined, atom, u));
    if (!sub || ode::dependsOn(sub, var)) return false;
    Poly p;
    if (!ode::toPoly(ode::expand(sub), "__u", p) || p.deg() != 1) return false;
    if (p.c[1].isZero()) return false;

    const Rational cRat = -(p.c[0] / p.c[1]);
    const Ex c = ode::Num(cRat);

    std::vector<Ex> targets;
    if (hname == "sinh") {
        targets.push_back(ode::simplifyStrong(ode::Fn("asinh", {c})));
    } else if (hname == "cosh") {
        if (cRat < Rational(1)) return emptyRealSolutionSet(out);
        if (cRat == Rational(1)) {
            targets.push_back(ode::Num(0));
        } else {
            Ex a = ode::simplifyStrong(ode::Fn("acosh", {c}));
            targets.push_back(a);
            targets.push_back(ode::simplifyStrong(ode::Mul(ode::Num(-1), a)));
        }
    } else { // tanh
        if (!(cRat.abs() < Rational(1))) return emptyRealSolutionSet(out);
        targets.push_back(ode::simplifyStrong(ode::Fn("atanh", {c})));
    }

    Ex slope, offset;
    if (!linearArg(harg, var, &slope, &offset)) return false;

    std::vector<Ex> candidates;
    for (const auto& target : targets) {
        if (!target) return false;
        // Solve the affine equation u = target; u has already been verified
        // to be linear in var, so a direct division is enough.
        Ex diffEx = ode::Add(target, ode::Mul(ode::Num(-1), offset));
        Ex r = ode::simplifyStrong(
            ode::Mul(diffEx, ode::Pow(slope, ode::Num(-1))));
        if (r) candidates.push_back(r);
    }
    if (candidates.empty()) return false;
    return finalizeTranscendental(req, eq, var, candidates, out);
}

bool solveTranscendentalEquation(const SolveRequest& req, const Ex& eq,
                                 const std::string& var, SolveOutcome* out) {
    const Ex combined = ode::together(eq);
    Ex atom = findTranscendentalAtom(combined, var);
    if (!atom) return false;

    // One atom only: substituting the atom must remove x from the equation.
    Ex u = ode::Sym("__u");
    Ex sub = ode::simplifyStrong(ode::substituteSubexpr(combined, atom, u));
    if (!sub || ode::dependsOn(sub, var)) return false;
    Poly p;
    if (!ode::toPoly(ode::expand(sub), "__u", p) || p.deg() < 1) return false;
    if (p.deg() > 4) return false;

    std::vector<Ex> values;
    if (p.deg() == 1) values.push_back(ode::Num(-p.c[0] / p.c[1]));
    else values = ode::solvePoly(ode::expand(sub), "__u", p.deg());
    if (values.empty()) return false;

    std::vector<Ex> candidates;
    const bool isExp =
        atom->isFunc("exp") || (atom->isPow() && atom->args[0]->isSym("e"));
    const bool isLog = atom->isFunc("ln");
    Ex base = ode::Num(1), exponent = ode::Num(0);
    if (atom->isPow()) { base = atom->args[0]; exponent = atom->args[1]; }
    if (atom->isPow() && base->isSym("e")) base = ode::Num(1);
    if (atom->isFunc("exp")) exponent = atom->args[0];
    if (!isExp && !isLog && !(atom->isPow() && base->isNum())) return false;

    const bool exponential = isExp || (atom->isPow() && base->isNum());
    for (const auto& value : values) {
        if (exponential) {
            Ex target;
            bool ok = true;
            if (isExp) {
                target = exactLog(value, &ok);
            } else {
                target = exactPowerLog(base, value, &ok);
            }
            if (!ok) continue;
            std::vector<Ex> r = solveThroughPoly(
                ode::Add(exponent, ode::Mul(ode::Num(-1), target)), var);
            candidates.insert(candidates.end(), r.begin(), r.end());
        } else if (isLog) {
            Ex target = ode::simplifyStrong(ode::Fn("exp", {value}));
            std::vector<Ex> r = solveThroughPoly(
                ode::Add(atom->args[0], ode::Mul(ode::Num(-1), target)), var);
            candidates.insert(candidates.end(), r.begin(), r.end());
        }
    }
    if (candidates.empty()) return false;

    return finalizeTranscendental(req, eq, var, candidates, out);
}

} // namespace solveset_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
