// Infinit Lab — exact equation and inequality solving.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "internal.hpp"
#include "plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <vector>

namespace calc_kernel {
namespace {

using detail::Ex;
using ode::Poly;
using ode::Rational;

double approx(const Ex& e) {
    bool ok = false;
    try {
        const double v = ode::evalReal(e, {}, &ok);
        if (ok && std::isfinite(v)) return v;
    } catch (...) {}
    return 0.0;
}

bool isZeroExact(const Ex& e) {
    if (!e) return false;
    try {
        Ex s = ode::simplifyStrong(ode::expand(e));
        return s && s->isZero();
    } catch (...) {
        return false;
    }
}

std::string rationalText(const Rational& r) {
    return r.d == 1 ? std::to_string(r.n) : std::to_string(r.n) + "/" + std::to_string(r.d);
}

// ------------------------------------------------------------- cubic / quartic
Ex cubeRoot(const Ex& e) {
    // Real cube root written as a power; the printer keeps it exact.
    return ode::Pow(e, ode::Num(Rational(1, 3)));
}

std::vector<Ex> solveCubic(const Rational& a, const Rational& b,
                           const Rational& c, const Rational& d) {
    std::vector<Ex> roots;
    if (a.isZero()) return roots;
    const Rational A = b / a, B = c / a, C = d / a;
    const Rational p = B - A * A / Rational(3);
    const Rational q = A * A * A * Rational(2, 27) - A * B / Rational(3) + C;
    const Rational shift = -A / Rational(3);
    const Rational halfQ = q / Rational(2);
    const Rational thirdP = p / Rational(3);
    const Rational disc = halfQ * halfQ + thirdP * thirdP * thirdP;
    if (disc.isZero()) {
        const Ex u = cubeRoot(ode::Num(-halfQ));
        roots.push_back(ode::simplify(ode::Add(ode::Mul(ode::Num(2), u), ode::Num(shift))));
        roots.push_back(ode::simplify(ode::Add(ode::Mul(ode::Num(-1), u), ode::Num(shift))));
    } else if (disc.n > 0) {
        // One real root.
        const Ex sq = ode::Sqrt(ode::Num(disc));
        const Ex u = cubeRoot(ode::Add(ode::Num(-halfQ), sq));
        const Ex v = cubeRoot(ode::Add(ode::Num(-halfQ), ode::Mul(ode::Num(-1), sq)));
        roots.push_back(ode::simplify(ode::Add(ode::Add(u, v), ode::Num(shift))));
    } else {
        // Casus irreducibilis: three real roots, exact trigonometric form.
        const Ex m = ode::Sqrt(ode::Num(-thirdP));
        const Rational arg = (Rational(3) * q / (Rational(2) * p)) *
                             ode::Sqrt(ode::Num(-Rational(3) / p))->num;
        (void)arg;
        // arccos argument is 3q/(2p) * sqrt(-3/p); keep it symbolic.
        Ex inside = ode::Mul({ode::Num(Rational(3) * q / (Rational(2) * p)),
                              ode::Sqrt(ode::Num(-Rational(3) / p))});
        Ex theta = ode::Fn("acos", {inside});
        for (int k = 0; k < 3; ++k) {
            Ex angle = ode::Mul({ode::Num(Rational(1, 3)),
                                 ode::Add(theta, ode::Num(Rational(-2 * k, 1) * Rational(22, 7)))});
            // Use the exact pi symbol rather than the rational placeholder.
            angle = ode::Mul({ode::Num(Rational(1, 3)),
                              ode::Add(theta, ode::Mul(ode::Num(Rational(-2 * k, 1)),
                                                       ode::Sym("pi")))});
            Ex root = ode::Add(ode::Mul({ode::Num(2), m, ode::Fn("cos", {angle})}),
                               ode::Num(shift));
            roots.push_back(ode::simplify(root));
        }
    }
    std::sort(roots.begin(), roots.end(), [](const Ex& x, const Ex& y) {
        return approx(x) < approx(y);
    });
    roots.erase(std::unique(roots.begin(), roots.end(), [](const Ex& x, const Ex& y) {
                    return std::fabs(approx(x) - approx(y)) < 1e-12;
                }),
                roots.end());
    return roots;
}

// x^n = a, n <= 4: the real branches only.
std::vector<Ex> solvePurePower(const Ex& eq, const std::string& var, int n) {
    std::vector<Ex> out;
    std::vector<Ex> coeffs;
    if (!ode::polyCoeffs(ode::expand(eq), var, coeffs)) return out;
    if (int(coeffs.size()) != n + 1) return out;
    for (int i = 1; i < n; ++i)
        if (!coeffs[i]->isZero()) return out;
    if (!coeffs[n]->isNum() || !coeffs[0]->isNum()) return out;
    const Rational a = coeffs[0]->num, lead = coeffs[n]->num;
    if (a.isZero()) {
        out.push_back(ode::Num(0));
        return out;
    }
    const Rational value = -a / lead;
    if (n % 2 == 0) {
        if (value.n < 0) return out;
        const Ex r = ode::Pow(ode::Num(value), ode::Num(Rational(1, n)));
        out.push_back(r);
        out.push_back(ode::Mul(ode::Num(-1), r));
    } else {
        out.push_back(ode::Pow(ode::Num(value), ode::Num(Rational(1, n))));
    }
    return out;
}

// ----------------------------------------------------------------- trig sets
struct TrigSolution {
    bool ok{false};
    std::string variable;
    Ex arg;       // u(x) = arg
    Ex slope;     // coefficient of x in arg
    Ex offset;    // constant part
    std::string family;
};

bool linearArg(const Ex& arg, const std::string& var, Ex* slope, Ex* offset) {
    Ex a = ode::diff(arg, var);
    if (!a || ode::dependsOn(a, var)) return false;
    a = ode::simplifyStrong(a);
    if (!a->isNum()) return false;
    Ex b = ode::simplifyStrong(ode::Add(arg, ode::Mul(ode::Num(-1), ode::Mul(a, ode::Sym(var)))));
    if (!b || ode::dependsOn(b, var)) return false;
    *slope = a;
    *offset = b;
    return true;
}

SolveOutcome solveTrig(const SolveRequest& req, const Ex& lhs, const Ex& rhs,
                       const std::string& var) {
    SolveOutcome out;
    const Ex diff = ode::expand(ode::Add(lhs, ode::Mul(ode::Num(-1), rhs)));
    // Collect a single trig term and the remaining constant part:
    //   coefficient * trig(u) + constant = 0.
    Ex fn, arg, constant = ode::Num(0), coefficient = ode::Num(1);
    auto consider = [&](const Ex& term) {
        if (term->isFunc("sin") || term->isFunc("cos") || term->isFunc("tan")) {
            if (fn) return false;
            fn = term;
            arg = term->args[0];
            return true;
        }
        if (term->isMul()) {
            Ex trig, coeff = ode::Num(1);
            for (const auto& f : term->args) {
                if (f->isFunc("sin") || f->isFunc("cos") || f->isFunc("tan")) {
                    if (trig) return false;
                    trig = f;
                } else {
                    coeff = ode::Mul(coeff, f);
                }
            }
            if (trig && !fn) {
                fn = trig;
                arg = trig->args[0];
                coefficient = coeff;
                return true;
            }
        }
        return false;
    };
    for (const auto& term : (diff->isAdd() ? diff->args : std::vector<Ex>{diff})) {
        if (!consider(term)) constant = ode::Add(constant, term);
    }
    if (!fn) return out;
    Ex slope, offset;
    if (!linearArg(arg, var, &slope, &offset)) return out;
    // trig(u) = c
    Ex c = ode::simplifyStrong(
        ode::Mul(ode::Num(-1), ode::Mul(constant, ode::Pow(coefficient, ode::Num(-1)))));
    if (ode::dependsOn(c, var)) return out;

    const std::string fname = fn->name;
    std::vector<Ex> base;
    bool periodicTwo = true;
    if (fname == "sin") {
        if (isZeroExact(c)) base = {ode::Num(0)};
        else if (c->isNum() && c->num.n == 1 && c->num.d == 1) base = {ode::Mul(ode::Num(Rational(1, 2)), ode::Sym("pi"))};
        else if (c->isNum() && c->num.n == -1 && c->num.d == 1) base = {ode::Mul(ode::Num(Rational(-1, 2)), ode::Sym("pi"))};
        else base = {ode::Fn("asin", {c})};
    } else if (fname == "cos") {
        if (isZeroExact(c)) {
            base = {ode::Mul(ode::Num(Rational(1, 2)), ode::Sym("pi"))};
            periodicTwo = false;
        } else if (c->isNum() && c->num.n == 1 && c->num.d == 1) {
            base = {ode::Num(0)};
        } else if (c->isNum() && c->num.n == -1 && c->num.d == 1) {
            base = {ode::Sym("pi")};
        } else {
            base = {ode::Fn("acos", {c})};
        }
    } else if (fname == "tan") {
        base = {ode::Fn("atan", {c})};
        periodicTwo = false;
    } else {
        return out;
    }

    Ex shift = ode::simplifyStrong(ode::Mul(ode::Num(-1), ode::Mul(offset, ode::Pow(slope, ode::Num(-1)))));
    Ex invSlope = ode::Pow(slope, ode::Num(-1));
    std::vector<Ex> families;
    for (const auto& b : base) {
        families.push_back(ode::simplify(ode::Mul(invSlope, ode::Add(b, ode::Mul(ode::Num(-1), offset)))));
        if (fname == "sin")
            families.push_back(ode::simplify(ode::Mul(invSlope,
                ode::Add(ode::Add(ode::Sym("pi"), ode::Mul(ode::Num(-1), b)),
                         ode::Mul(ode::Num(-1), offset)))));
        else if (fname == "cos" && !isZeroExact(c))
            families.push_back(ode::simplify(ode::Mul(invSlope,
                ode::Add(ode::Mul(ode::Num(-1), b), ode::Mul(ode::Num(-1), offset)))));
    }
    std::sort(families.begin(), families.end(), [](const Ex& x, const Ex& y) {
        return approx(x) < approx(y);
    });
    families.erase(std::unique(families.begin(), families.end(), [](const Ex& x, const Ex& y) {
                       return std::fabs(approx(x) - approx(y)) < 1e-12;
                   }),
                   families.end());

    std::string set, plainSet;
    for (size_t i = 0; i < families.size(); ++i) {
        if (i) {
            set += " \\cup ";
            plainSet += " or ";
        }
        set += detail::latex(families[i]);
        plainSet += detail::plain(families[i]);
        set += periodicTwo ? " + 2k\\pi" : " + k\\pi";
        plainSet += periodicTwo ? " + 2*k*pi" : " + k*pi";
    }
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    out.solution_set = set;
    out.result_expr = plainSet;
    out.result_latex = set;
    out.result_ir = *detail::irFromExpr(families.empty() ? ode::Num(0) : families[0]);
    out.next_actions = {"differentiate", "integrate"};
    detail::addStep(out, "Solve the trigonometric equation", set, "solveset.trig_imageset");
    (void)shift;
    return out;
}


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
    Ex sq = ode::simplifyStrong(ode::Pow(disc, ode::Num(Rational(1, 2))));
    Ex den = ode::Mul(ode::Num(2), a);
    roots.push_back(ode::simplifyStrong(
        ode::Mul(ode::Add(ode::Mul(ode::Num(-1), b), sq), ode::Pow(den, ode::Num(-1)))));
    roots.push_back(ode::simplifyStrong(
        ode::Mul(ode::Add(ode::Mul(ode::Num(-1), b), ode::Mul(ode::Num(-1), sq)),
                 ode::Pow(den, ode::Num(-1)))));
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

struct ExpAtomInfo {
    Ex atom;
    Ex base; // Sym("e") for exp(...)
    Rational k;
    Ex b;
};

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

bool finalizeTranscendental(const SolveRequest& req, const Ex& eq,
                            const std::string& var, std::vector<Ex> candidates,
                            SolveOutcome* out);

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

// ------------------------------------------------------------ log equations
struct LogTermInfo {
    Ex atom;
    Ex arg;
    Ex coefficient;
};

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

bool solveLogEquation(const SolveRequest& req, const Ex& eq,
                      const std::string& var, SolveOutcome* out) {
    const Ex combined = ode::together(eq);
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

bool finalizeTranscendental(const SolveRequest& req, const Ex& eq,
                            const std::string& var, std::vector<Ex> candidates,
                            SolveOutcome* out) {
    std::vector<Ex> verified;
    for (const auto& candidate : candidates) {
        Ex r = normalizeRadicals(candidate);
        Ex value = ode::simplifyStrong(ode::substitute(eq, var, r));
        bool good = isZeroExact(value);
        if (!good) {
            const double v = approx(value);
            const double scale = approx(ode::substitute(
                ode::Add(ode::Num(1), ode::Pow(eq, ode::Num(2))), var, r));
            good = std::fabs(v) <= 1e-9 * (1.0 + std::fabs(scale));
        }
        if (good) verified.push_back(r);
    }
    if (verified.empty()) return false;
    std::sort(verified.begin(), verified.end(), [](const Ex& a, const Ex& b) {
        return approx(a) < approx(b);
    });
    verified.erase(std::unique(verified.begin(), verified.end(),
                               [](const Ex& a, const Ex& b) {
                                   return std::fabs(approx(a) - approx(b)) < 1e-12;
                               }),
                   verified.end());

    out->handled = true;
    out->numeric_only = false;
    out->closed_form = true;
    out->result_ir = *detail::irFromExpr(ode::Num(0));
    for (const auto& r : verified) out->finite_solutions.push_back(detail::plain(r));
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

// --------------------------------------------------------------- inequality
std::vector<Ex> exactRealRoots(const Poly& p) {
    std::vector<Ex> roots;
    Poly q = p;
    while (!q.isZero() && q.deg() >= 1) {
        if (q.c[0].isZero()) {
            roots.push_back(ode::Num(0));
            q.c.erase(q.c.begin());
            continue;
        }
        std::vector<Ex> r = ode::solvePoly(ode::polyToExpr(q, "x"), "x", 4);
        if (r.empty() && q.deg() == 3)
            r = solveCubic(q.c[3], q.c[2], q.c[1], q.c[0]);
        if (r.empty()) break;
        for (const auto& x : r) roots.push_back(x);
        break;
    }
    std::sort(roots.begin(), roots.end(), [](const Ex& a, const Ex& b) {
        return approx(a) < approx(b);
    });
    roots.erase(std::unique(roots.begin(), roots.end(), [](const Ex& a, const Ex& b) {
                    return std::fabs(approx(a) - approx(b)) < 1e-10;
                }),
                roots.end());
    return roots;
}

Rational polyEval(const Poly& p, const Rational& x) { return p.eval(x); }

std::vector<Ex> rationalRootsOfPoly(const Poly& p) {
    std::vector<Ex> out;
    Poly q = p;
    while (q.deg() >= 1 && q.c[0].isZero()) {
        out.push_back(ode::Num(0));
        q.c.erase(q.c.begin());
    }
    if (q.deg() < 1) return out;
    std::vector<Ex> r = ode::solvePoly(ode::polyToExpr(q, "x"), "x", 4);
    if (r.empty() && q.deg() == 3) r = solveCubic(q.c[3], q.c[2], q.c[1], q.c[0]);
    out.insert(out.end(), r.begin(), r.end());
    std::sort(out.begin(), out.end(), [](const Ex& a, const Ex& b) { return approx(a) < approx(b); });
    out.erase(std::unique(out.begin(), out.end(), [](const Ex& a, const Ex& b) {
                  return std::fabs(approx(a) - approx(b)) < 1e-10;
              }),
              out.end());
    return out;
}

std::string solvePolynomialInequality(const Ex& diff, const std::string& var,
                                      const std::string& relation) {
    Poly p;
    if (!ode::toPoly(ode::expand(diff), var, p) || p.deg() < 1) return {};
    std::vector<Ex> roots = rationalRootsOfPoly(p);
    std::vector<Rational> cuts;
    for (const auto& r : roots) {
        if (r->isNum()) cuts.push_back(r->num);
        else return {};
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());

    std::vector<Rational> probes;
    if (cuts.empty()) probes.push_back(Rational(0));
    else {
        probes.push_back(cuts.front() - Rational(1));
        for (size_t i = 0; i + 1 < cuts.size(); ++i)
            probes.push_back((cuts[i] + cuts[i + 1]) / Rational(2));
        probes.push_back(cuts.back() + Rational(1));
    }

    const bool wantPositive = relation == ">" || relation == ">=";
    const bool strict = relation == ">" || relation == "<";
    std::string out;
    auto append = [&](const std::string& piece) {
        if (!out.empty()) out += " \\cup ";
        out += piece;
    };
    // (-inf, c0)
    if (!cuts.empty()) {
        const Rational v = polyEval(p, probes.front());
        const bool good = v.isZero() ? false : (v.n > 0) == wantPositive;
        if (good) append(strict ? "(-\\infty," + detail::latex(ode::Num(cuts.front())) + ")"
                                : "(-\\infty," + detail::latex(ode::Num(cuts.front())) + "]");
    } else {
        const Rational v = polyEval(p, Rational(0));
        const bool good = v.isZero() ? !strict : (v.n > 0) == wantPositive;
        if (good) return "\\mathbb{R}";
        return "\\varnothing";
    }
    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const Rational v = polyEval(p, probes[i + 1]);
        const bool good = v.isZero() ? false : (v.n > 0) == wantPositive;
        if (!good) continue;
        const std::string left = strict ? "(" : "[";
        const std::string right = strict ? ")" : "]";
        append(left + detail::latex(ode::Num(cuts[i])) + "," +
               detail::latex(ode::Num(cuts[i + 1])) + right);
    }
    {
        const Rational v = polyEval(p, probes.back());
        const bool good = v.isZero() ? false : (v.n > 0) == wantPositive;
        if (good) append(strict ? "(" + detail::latex(ode::Num(cuts.back())) + ",\\infty)"
                                : "[" + detail::latex(ode::Num(cuts.back())) + ",\\infty)");
    }
    if (out.empty()) return "\\varnothing";
    return out;
}

// ------------------------------------------------------------------ solver
class SolvesetPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "ExactSolvesetPlugin"; }
    int priority() const override { return 45; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        return a == "solve" || a == "inequality" || a == "roots";
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};

        std::string var = req.variable;
        if (p.is_call && (p.call == "solve" || p.call == "roots")) {
            if (p.call_args.empty()) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], var);
            if (!sub.ok) return {};
            if (p.call_args.size() >= 2) {
                std::string candidate = detail::trim(p.call_args[1]);
                if (!candidate.empty()) var = candidate;
            }
            p = sub;
        }
        if (!p.is_relation) {
            // A bare expression: solve expr = 0.
            p.is_relation = true;
            p.relation = "=";
            p.lhs = p.expr;
            p.rhs = ode::Num(0);
            p.expr = p.lhs;
        }

        if (p.relation != "=") {
            std::string set = solvePolynomialInequality(p.expr, var, p.relation);
            if (set.empty()) {
                SolveOutcome out;
                out.handled = true;
                out.closed_form = false;
                out.diagnostic_code = "exact.unsupported_inequality";
                out.result_ir = req.input_ir;
                return out;
            }
            SolveOutcome out;
            out.handled = true;
            out.closed_form = true;
            out.solution_set = set;
            out.result_expr = set;
            out.result_latex = set;
            out.result_ir = *detail::irFromExpr(ode::Num(0));
            detail::addStep(out, "Sturm sign chart", set, "solveset.inequality_sturm");
            return out;
        }

        // Trig equations first: they produce an ImageSet, not a finite list.
        SolveOutcome trig = solveTrig(req, p.lhs, p.rhs, var);
        if (trig.handled) return trig;

        const Ex diff = ode::expand(p.expr);
        SolveOutcome trans;
        if (solveTranscendentalEquation(req, p.expr, var, &trans)) return trans;
        if (solveExponentialPolynomial(req, p.expr, var, &trans)) return trans;
        if (solveLogEquation(req, p.expr, var, &trans)) return trans;
        std::vector<Ex> roots;
        bool polynomial = false;
        bool rationalAttempted = false;
        Poly poly;
        if (ode::toPoly(diff, var, poly)) {
            polynomial = true;
            if (poly.deg() == 1)
                roots.push_back(ode::Num(-poly.c[0] / poly.c[1]));
            else if (poly.deg() == 2)
                roots = ode::solveQuadraticExact(poly.c[2], poly.c[1], poly.c[0]);
            else if (poly.deg() == 3)
                roots = solveCubic(poly.c[3], poly.c[2], poly.c[1], poly.c[0]);
            else if (poly.deg() > 3) {
                roots = ode::solvePoly(diff, var, poly.deg());
                if (roots.empty()) roots = solvePurePower(diff, var, poly.deg());
            }
        }

        if (!polynomial) {
            // Rational equation: solve the numerator, reject denominator zeros.
            std::vector<Ex> nums, dens;
            std::function<void(const Ex&, bool)> walk = [&](const Ex& e, bool inDen) {
                if (!e) return;
                if (e->isMul()) {
                    for (const auto& a : e->args) walk(a, inDen);
                } else if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                           e->args[1]->num.n < 0) {
                    walk(e->args[0], !inDen);
                } else {
                    (inDen ? dens : nums).push_back(e);
                }
            };
            walk(ode::together(diff), false);
            if (!dens.empty()) {
                rationalAttempted = true;
                Ex N = nums.empty() ? ode::Num(1) : ode::Mul(nums);
                Ex D = dens.size() == 1 ? dens[0] : ode::Mul(dens);
                std::vector<Ex> nr = ode::solvePoly(N, var, 4);
                for (const auto& r : nr) {
                    Ex d = ode::substitute(D, var, r);
                    if (!isZeroExact(d)) roots.push_back(r);
                }
            }
            // Radical equations: isolate one radical, square, verify.
            if (roots.empty()) {
                std::function<Ex(const Ex&)> findRadical = [&](const Ex& e) -> Ex {
                    if (!e) return nullptr;
                    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                        e->args[1]->num.n == 1 && e->args[1]->num.d == 2)
                        return e;
                    for (const auto& a : e->args) {
                        Ex r = findRadical(a);
                        if (r) return r;
                    }
                    return nullptr;
                };
                Ex rad = findRadical(diff);
                if (rad) {
                    rationalAttempted = true;
                    // Move everything else to the right and square both sides.
                    Ex rest = ode::simplifyStrong(ode::Add(diff, ode::Mul(ode::Num(-1), rad)));
                    Ex squared = ode::expand(ode::Add(ode::Pow(rad, ode::Num(2)),
                                                      ode::Mul(ode::Num(-1), ode::Pow(rest, ode::Num(2)))));
                    roots = ode::solvePoly(squared, var, 4);
                }
            }
        }

        // Verify every candidate in the original equation and drop extraneous
        // roots.  This is mandatory for radical and rational equations.
        std::vector<Ex> verified;
        for (const auto& r : roots) {
            Ex value = ode::simplifyStrong(ode::substitute(p.expr, var, r));
            if (isZeroExact(value)) verified.push_back(r);
        }
        std::sort(verified.begin(), verified.end(), [](const Ex& a, const Ex& b) {
            return approx(a) < approx(b);
        });
        verified.erase(std::unique(verified.begin(), verified.end(), [](const Ex& a, const Ex& b) {
                           return std::fabs(approx(a) - approx(b)) < 1e-12;
                       }),
                       verified.end());

        // A transcendental equation the exact solver cannot reduce is not an
        // empty solution set: report "no closed form" instead of inventing one.
        if (!polynomial && verified.empty() && !rationalAttempted) {
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = false;
            out.diagnostic_code = "exact.unsupported_equation";
            out.result_expr = detail::plain(p.expr);
            out.result_latex = detail::latex(p.expr);
            out.result_ir = req.input_ir;
            detail::addStep(out, "No closed form", out.result_latex,
                            "solveset.no_closed_form");
            return out;
        }

        SolveOutcome out;
        out.handled = true;
        out.numeric_only = false;
        out.result_ir = *detail::irFromExpr(ode::Num(0));
        if (verified.empty()) {
            if (polynomial && poly.deg() >= 5) {
                out.closed_form = false;
                out.diagnostic_code = "exact.abel_ruffini_no_radicals";
                out.result_expr = detail::plain(p.expr);
                out.result_latex = detail::latex(p.expr);
                detail::addStep(out, "No radical closed form",
                                "\\text{irreducible degree }" + std::to_string(poly.deg()) +
                                    "\\text{ has no radical solution}",
                                "solveset.abel_ruffini");
            } else {
                out.closed_form = true;
                out.solution_set = "\\varnothing";
                out.result_expr = "\\varnothing";
                out.result_latex = "\\varnothing";
                detail::addStep(out, "No real solution", "\\varnothing", "solveset.empty");
            }
            return out;
        }
        out.closed_form = true;
        for (const auto& r : verified) out.finite_solutions.push_back(detail::plain(r));
        out.solution_set = "\\{";
        for (size_t i = 0; i < verified.size(); ++i) {
            if (i) out.solution_set += ",\\ ";
            out.solution_set += detail::latex(verified[i]);
        }
        out.solution_set += "\\}";
        out.result_expr = out.solution_set;
        out.result_latex = out.solution_set;
        out.result_ir = *detail::irFromExpr(verified.front());
        out.next_actions = {"simplify", "factor", "differentiate"};
        detail::addStep(out, "Solve exactly", out.solution_set, "solveset.exact");
        return out;
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeSolvesetPlugin() {
    return std::make_unique<SolvesetPlugin>();
}

} // namespace calc_kernel
