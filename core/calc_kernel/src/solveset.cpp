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
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <vector>

namespace calc_kernel {
namespace {

using detail::Ex;
using ode::Poly;
using ode::Rational;

// Numeric fallback.  Returns nothing when the expression is not a real finite
// number (complex branch, logarithm of a negative, division by zero, ...), so
// callers can reject a candidate instead of silently treating it as 0.
std::optional<double> tryApprox(const Ex& e) {
    if (!e) return std::nullopt;
    bool ok = false;
    try {
        const double v = ode::evalReal(e, {}, &ok);
        if (ok && std::isfinite(v)) return v;
    } catch (...) {}
    return std::nullopt;
}

// A notebook equation can still contain a derivative, e.g. `solve(f'(x) = 0)`
// after the session environment expands the prime.  The polynomial solver only
// understands the variable, so those nodes are differentiated exactly first.
// A body outside the exact calculus stays untouched for the plugin to report.
Ex evaluateDerivatives(const Ex& e, const std::string& var) {
    if (!e) return e;
    if (e->kind == ode::Kind::Func && e->name == "Deriv" &&
        e->args.size() == 3) {
        const std::string with =
            e->args[1]->isSym() ? e->args[1]->name : var;
        const int order = e->args[2]->isNum() ? int(e->args[2]->num.n) : 1;
        try {
            Ex body = evaluateDerivatives(e->args[0], with);
            for (int i = 0; i < (order < 1 ? 1 : order); ++i)
                body = ode::simplifyStrong(ode::diff(body, with));
            return body;
        } catch (...) {
            return e;
        }
    }
    if (e->kind == ode::Kind::Func &&
        (e->name == "diff" || e->name == "derivative" ||
         e->name == "differentiate")) {
        if (e->args.empty()) return e;
        std::string with = var;
        if (e->args.size() >= 2 && e->args[1]->isSym()) with = e->args[1]->name;
        try {
            return ode::simplifyStrong(
                ode::diff(evaluateDerivatives(e->args[0], with), with));
        } catch (...) {
            return e;
        }
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    bool changed = false;
    for (const auto& a : e->args) {
        Ex next = evaluateDerivatives(a, var);
        changed = changed || next != a;
        args.push_back(std::move(next));
    }
    if (!changed) return e;
    switch (e->kind) {
        case ode::Kind::Add: return ode::Add(args);
        case ode::Kind::Mul: return ode::Mul(args);
        case ode::Kind::Pow: return ode::Pow(args[0], args[1]);
        case ode::Kind::Func: return ode::Fn(e->name, args);
        default: return e;
    }
}

// Ordering key for root lists.  Values that cannot be evaluated numerically
// sort after every finite root; equality of the sentinel keeps the comparator
// a valid strict weak ordering (unlike NaN).
double approx(const Ex& e) {
    const auto v = tryApprox(e);
    return v ? *v : std::numeric_limits<double>::infinity();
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

bool sameValue(const Ex& a, const Ex& b) {
    if (!a || !b) return a == b;
    if (a.get() == b.get()) return true;
    try {
        if (isZeroExact(ode::Add(a, ode::Mul(ode::Num(-1), b)))) return true;
    } catch (...) {
    }
    try {
        return ode::toPlain(a) == ode::toPlain(b);
    } catch (...) {
        return false;
    }
}

// Remove exact duplicates without relying on floating point: radicals and
// trigonometric closed forms often do not evaluate to a double.
void dedupeRoots(std::vector<Ex>& roots) {
    std::vector<Ex> unique;
    for (const auto& r : roots) {
        if (!r) continue;
        bool duplicate = false;
        for (const auto& u : unique) {
            if (sameValue(r, u)) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) unique.push_back(r);
    }
    roots.swap(unique);
}

bool verifiesAt(const Ex& expr, const std::string& var, const Ex& root) {
    Ex value = ode::simplifyStrong(ode::substitute(expr, var, root));
    if (isZeroExact(value)) return true;
    bool ok = false;
    double v = 0;
    try {
        v = ode::evalReal(value, {}, &ok);
    } catch (...) {
        return false;
    }
    if (!ok || !std::isfinite(v)) return false;
    bool scaleOk = false;
    double scale = 0;
    try {
        Ex s = ode::substitute(ode::Add(ode::Num(1), ode::Pow(expr, ode::Num(2))),
                               var, root);
        scale = ode::evalReal(s, {}, &scaleOk);
    } catch (...) {
        scaleOk = false;
    }
    double bound = 1.0 + (scaleOk && std::isfinite(scale) ? std::fabs(scale) : 0.0);
    return std::fabs(v) <= 1e-9 * bound;
}

std::string rationalText(const Rational& r) {
    return r.d == 1 ? std::to_string(r.n) : std::to_string(r.n) + "/" + std::to_string(r.d);
}

// ------------------------------------------------------------- cubic / quartic

// Real odd root.  Pow(-8, 1/3) selects the complex principal branch, so for a
// negative base the sign is pulled outside the radical.  This keeps real roots
// numerically evaluable, which sign charts and root ordering rely on.
Ex realOddRoot(const Ex& base, long long degree) {
    const auto v = tryApprox(base);
    if (v && *v < 0.0) {
        return ode::Mul(
            ode::Num(-1),
            ode::Pow(ode::Mul(ode::Num(-1), base),
                     ode::Num(ode::Rational(1, degree))));
    }
    return ode::Pow(base, ode::Num(ode::Rational(1, degree)));
}

Ex cubeRoot(const Ex& e) {
    // Real cube root written as a power; the printer keeps it exact.
    return realOddRoot(e, 3);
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
        // arccos argument is 3q/(2p) * sqrt(-3/p); keep it symbolic.
        Ex inside = ode::Mul({ode::Num(Rational(3) * q / (Rational(2) * p)),
                              ode::Sqrt(ode::Num(-Rational(3) / p))});
        Ex theta = ode::Fn("acos", {inside});
        for (int k = 0; k < 3; ++k) {
            Ex angle = ode::Mul({ode::Num(Rational(1, 3)),
                                 ode::Add(theta, ode::Mul(ode::Num(Rational(-2 * k, 1)),
                                                          ode::Sym("pi")))});
            Ex root = ode::Add(ode::Mul({ode::Num(2), m, ode::Fn("cos", {angle})}),
                               ode::Num(shift));
            roots.push_back(ode::simplify(root));
        }
    }
    dedupeRoots(roots);
    std::stable_sort(roots.begin(), roots.end(), [](const Ex& x, const Ex& y) {
        return approx(x) < approx(y);
    });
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
        out.push_back(realOddRoot(ode::Num(value), n));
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
    if (!a || isZeroExact(a)) return false;
    Ex b = ode::simplifyStrong(ode::Add(arg, ode::Mul(ode::Num(-1), ode::Mul(a, ode::Sym(var)))));
    if (!b || ode::dependsOn(b, var)) return false;
    *slope = a;
    *offset = b;
    return true;
}

bool emptyRealSolutionSet(SolveOutcome* out);

Ex piTimes(long long n, long long d) {
    return ode::Mul(ode::Num(ode::Rational(n, d)), ode::Sym("pi"));
}

// Principal exact angle for the values that appear in textbook equations.
// The comparison is structural: sqrt(2)/2 and 1/sqrt(2) both square to 1/2.
Ex specialInverse(const std::string& fname, const Ex& c) {
    const Ex sq = ode::simplifyStrong(ode::Pow(c, ode::Num(2)));
    auto sqIs = [&](long long n, long long d) {
        return isZeroExact(ode::Add(
            sq, ode::Mul(ode::Num(-1), ode::Num(ode::Rational(n, d)))));
    };
    const auto numeric = tryApprox(c);
    if (!numeric) return nullptr;
    const double v = *numeric;
    auto signedPi = [&](long long n, long long d) {
        return piTimes(v < 0 ? -n : n, d);
    };
    if (isZeroExact(c)) {
        if (fname == "cos") return piTimes(1, 2);
        return ode::Num(0);
    }
    if (fname == "sin") {
        if (sqIs(1, 1)) return v < 0 ? piTimes(-1, 2) : piTimes(1, 2);
        if (sqIs(1, 4)) return signedPi(1, 6);
        if (sqIs(1, 2)) return signedPi(1, 4);
        if (sqIs(3, 4)) return signedPi(1, 3);
    } else if (fname == "cos") {
        if (sqIs(1, 1)) return v < 0 ? piTimes(1, 1) : ode::Num(0);
        if (sqIs(1, 4)) return v < 0 ? piTimes(2, 3) : piTimes(1, 3);
        if (sqIs(1, 2)) return v < 0 ? piTimes(3, 4) : piTimes(1, 4);
        if (sqIs(3, 4)) return v < 0 ? piTimes(5, 6) : piTimes(1, 6);
    } else if (fname == "tan") {
        if (sqIs(1, 1)) return signedPi(1, 4);
        if (sqIs(3, 1)) return signedPi(1, 3);
        if (sqIs(1, 3)) return signedPi(1, 6);
    }
    return nullptr;
}

SolveOutcome solveTrig(const SolveRequest& req, const Ex& lhs, const Ex& rhs,
                       const std::string& var) {
    SolveOutcome out;
    const Ex diff = ode::expand(ode::Add(lhs, ode::Mul(ode::Num(-1), rhs)));
    std::vector<Ex> terms = diff->isAdd() ? diff->args : std::vector<Ex>{diff};

    // Shared output builder for the one- and two-family image sets.
    auto finishFamilies = [&](std::vector<Ex> fams, const Ex& step) {
        dedupeRoots(fams);
        std::stable_sort(fams.begin(), fams.end(), [](const Ex& x, const Ex& y) {
            return approx(x) < approx(y);
        });
        std::string set, plainSet;
        for (size_t i = 0; i < fams.size(); ++i) {
            if (i) {
                set += " \\cup ";
                plainSet += " or ";
            }
            const bool zeroFamily = fams[i]->isNum() && fams[i]->num.isZero();
            if (!zeroFamily) {
                set += detail::latex(fams[i]) + " + ";
                plainSet += detail::plain(fams[i]) + " + ";
            }
            set += detail::latex(step) + "\\,k";
            plainSet += detail::plain(step) + "*k";
        }
        if (fams.empty()) {
            emptyRealSolutionSet(&out);
            return out;
        }
        out.handled = true;
        out.closed_form = true;
        out.numeric_only = false;
        out.solution_set = set;
        out.result_expr = plainSet;
        out.result_latex = set;
        out.result_ir = *detail::irFromExpr(fams[0]);
        out.next_actions = {"differentiate", "integrate"};
        detail::addStep(out, "Solve the trigonometric equation", set,
                        "solveset.trig_imageset");
        return out;
    };

    Ex fn, arg, constant = ode::Num(0), coefficient = ode::Num(1);
    int power = 1;

    // a*sin(u) + b*cos(u) = 0 is tan(u) = -b/a.  Homogeneous combinations are
    // common and reduce to the single-function path below.
    {
        Ex combArg, sinCoef = ode::Num(0), cosCoef = ode::Num(0);
        Ex combConst = ode::Num(0);
        int sinCount = 0, cosCount = 0;
        bool unusable = false;
        for (const auto& term : terms) {
            std::vector<Ex> factors = term->isMul() ? term->args : std::vector<Ex>{term};
            Ex trig;
            Ex coeff = ode::Num(1);
            for (const auto& f : factors) {
                if ((f->isFunc("sin") || f->isFunc("cos")) && f->args.size() == 1) {
                    if (trig) { unusable = true; break; }
                    trig = f;
                } else if (!ode::dependsOn(f, var)) {
                    coeff = ode::Mul(coeff, f);
                } else {
                    unusable = true;
                    break;
                }
            }
            if (unusable) break;
            if (!trig) {
                if (ode::dependsOn(term, var)) { unusable = true; break; }
                combConst = ode::Add(combConst, term);
                continue;
            }
            if (combArg && !sameValue(combArg, trig->args[0])) {
                unusable = true;
                break;
            }
            combArg = trig->args[0];
            if (trig->name == "sin") { sinCoef = ode::Add(sinCoef, coeff); ++sinCount; }
            else { cosCoef = ode::Add(cosCoef, coeff); ++cosCount; }
        }
        if (!unusable && sinCount == 1 && cosCount == 1 &&
            !isZeroExact(sinCoef) && !isZeroExact(cosCoef) &&
            isZeroExact(combConst)) {
            Ex t = ode::simplifyStrong(ode::Mul(
                ode::Mul(ode::Num(-1), cosCoef),
                ode::Pow(sinCoef, ode::Num(-1))));
            fn = ode::Fn("tan", {combArg});
            arg = combArg;
            coefficient = ode::Num(1);
            constant = ode::Mul(ode::Num(-1), t);
        }

        // Inhomogeneous a*sin(u) + b*cos(u) = d with numeric a, b: use the
        // auxiliary angle R = hypot(a, b), phi = atan2(b, a), so the equation
        // becomes R*sin(u + phi) = d.  A |d| above R has no real solution.
        if (!unusable && sinCount == 1 && cosCount == 1 &&
            sinCoef->isNum() && cosCoef->isNum() &&
            !ode::dependsOn(combConst, var) && !isZeroExact(combConst)) {
            const Rational sa = sinCoef->num;
            const Rational sb = cosCoef->num;
            const double a = double(sa.n) / double(sa.d);
            const double b = double(sb.n) / double(sb.d);
            Ex slopeU, offsetU;
            if (linearArg(combArg, var, &slopeU, &offsetU) && !sa.isZero()) {
                const Ex d = ode::Mul(ode::Num(-1), combConst);
                bool dvOk = false;
                double dv = 0.0;
                try { dv = ode::evalReal(d, {}, &dvOk); } catch (...) { dvOk = false; }
                const double radius = std::hypot(a, b);
                if (dvOk && std::fabs(dv) > radius + 1e-12) {
                    emptyRealSolutionSet(&out);
                    return out;
                }
                if (radius > 1e-12) {
                    const Rational sumSq = sa * sa + sb * sb;
                    const Ex radiusEx = ode::simplifyStrong(
                        ode::Pow(ode::Num(sumSq), ode::Num(Rational(1, 2))));
                    const Ex ratio = ode::simplifyStrong(
                        ode::Mul(d, ode::Pow(radiusEx, ode::Num(-1))));
                    const Ex alpha = ode::Fn("asin", {ratio});
                    Ex phi = ode::Fn("atan", {ode::Num(sb / sa)});
                    // atan2 branch correction for a negative sine coefficient:
                    // +pi when b >= 0, -pi otherwise.
                    if (sa.n < 0)
                        phi = ode::Add(phi, ode::Mul(ode::Num(sb.n >= 0 ? 1 : -1),
                                                    ode::Sym("pi")));
                    const Ex u1 = ode::Add(alpha, ode::Mul(ode::Num(-1), phi));
                    const Ex u2 = ode::Add(
                        ode::Add(ode::Sym("pi"), ode::Mul(ode::Num(-1), alpha)),
                        ode::Mul(ode::Num(-1), phi));
                    const Ex invSlopeU = ode::Pow(slopeU, ode::Num(-1));
                    std::vector<Ex> fams;
                    fams.push_back(ode::simplify(ode::Mul(
                        invSlopeU, ode::Add(u1, ode::Mul(ode::Num(-1), offsetU)))));
                    fams.push_back(ode::simplify(ode::Mul(
                        invSlopeU, ode::Add(u2, ode::Mul(ode::Num(-1), offsetU)))));
                    Ex absSlopeU = slopeU;
                    if (slopeU->isNum() && slopeU->num.n < 0)
                        absSlopeU = ode::Num(Rational(-slopeU->num.n, slopeU->num.d));
                    const Ex step = ode::simplify(ode::Mul(
                        ode::Mul(ode::Num(2), ode::Sym("pi")),
                        ode::Pow(absSlopeU, ode::Num(-1))));
                    return finishFamilies(fams, step);
                }
            }
        }
    }

    if (!fn) {
        auto consider = [&](const Ex& term) {
            Ex trig;
            int foundPower = 1;
            Ex coeff = ode::Num(1);
            auto take = [&](const Ex& f) -> bool {
                if (f->isFunc("sin") || f->isFunc("cos") || f->isFunc("tan")) {
                    if (trig) return false;
                    trig = f;
                    return true;
                }
                if (f->isPow() && f->args.size() == 2 && f->args[1]->isNum() &&
                    f->args[1]->num.d == 1 && f->args[1]->num.n >= 2 &&
                    f->args[1]->num.n <= 8 &&
                    (f->args[0]->isFunc("sin") || f->args[0]->isFunc("cos") ||
                     f->args[0]->isFunc("tan"))) {
                    if (trig) return false;
                    trig = f->args[0];
                    foundPower = static_cast<int>(f->args[1]->num.n);
                    return true;
                }
                if (ode::dependsOn(f, var)) return false;
                coeff = ode::Mul(coeff, f);
                return true;
            };
            if (term->isFunc("sin") || term->isFunc("cos") || term->isFunc("tan") ||
                term->isPow()) {
                if (!take(term)) return false;
            } else if (term->isMul()) {
                for (const auto& f : term->args)
                    if (!take(f)) return false;
            } else {
                return false;
            }
            if (!trig || fn) return false;
            fn = trig;
            arg = trig->args[0];
            coefficient = coeff;
            power = foundPower;
            return true;
        };
        for (const auto& term : terms) {
            if (!consider(term)) constant = ode::Add(constant, term);
        }
        if (!fn) return out;
    }

    Ex slope, offset;
    if (!linearArg(arg, var, &slope, &offset)) return out;
    Ex c = ode::simplifyStrong(
        ode::Mul(ode::Num(-1), ode::Mul(constant, ode::Pow(coefficient, ode::Num(-1)))));
    if (ode::dependsOn(c, var)) return out;

    const std::string fname = fn->name;
    auto baseAngles = [&](const Ex& value, std::vector<Ex>* base,
                          bool* periodicTwo) -> bool {
        *periodicTwo = true;
        if (fname == "sin") {
            if (isZeroExact(value)) *base = {ode::Num(0)};
            else if (Ex a = specialInverse("sin", value)) *base = {a};
            else *base = {ode::Fn("asin", {value})};
            return true;
        }
        if (fname == "cos") {
            if (isZeroExact(value)) {
                *base = {piTimes(1, 2)};
                *periodicTwo = false;
            } else if (Ex a = specialInverse("cos", value)) {
                *base = {a};
            } else {
                *base = {ode::Fn("acos", {value})};
            }
            return true;
        }
        if (fname == "tan") {
            *periodicTwo = false;
            if (Ex a = specialInverse("tan", value)) *base = {a};
            else *base = {ode::Fn("atan", {value})};
            return true;
        }
        return false;
    };

    // trig(u)^n = c.  Even powers give two branches, odd powers one.
    std::vector<Ex> targets;
    if (power == 1) {
        targets = {c};
    } else if (power % 2 == 0) {
        const auto cv = tryApprox(c);
        if ((c->isNum() && c->num.n < 0) || (cv && *cv < -1e-12)) {
            emptyRealSolutionSet(&out);
            return out;
        }
        Ex root = ode::simplifyStrong(ode::Pow(c, ode::Num(ode::Rational(1, power))));
        targets = {root, ode::Mul(ode::Num(-1), root)};
    } else {
        Ex root;
        if (c->isNum() && c->num.n < 0) {
            root = ode::Mul(ode::Num(-1), ode::simplifyStrong(ode::Pow(
                ode::Mul(ode::Num(-1), c), ode::Num(ode::Rational(1, power)))));
        } else {
            root = ode::simplifyStrong(ode::Pow(c, ode::Num(ode::Rational(1, power))));
        }
        targets = {root};
    }

    Ex invSlope = ode::Pow(slope, ode::Num(-1));
    // The image set is the same for k -> -k, but the printed step must stay
    // positive so a negative slope does not render as "+ -pi*k".
    Ex absSlope = slope;
    if (slope && slope->isNum() && slope->num.n < 0)
        absSlope = ode::Num(Rational(-slope->num.n, slope->num.d));
    Ex invAbsSlope = ode::Pow(absSlope, ode::Num(-1));
    std::vector<Ex> families;
    bool periodicTwo = true;
    for (const auto& value : targets) {
        if (fname == "sin" || fname == "cos") {
            bool numeric = false;
            double v = 0;
            try {
                v = ode::evalReal(value, {}, &numeric);
            } catch (...) {
                numeric = false;
            }
            if (numeric && (v > 1 + 1e-12 || v < -1 - 1e-12)) {
                emptyRealSolutionSet(&out);
                return out;
            }
        }
        std::vector<Ex> base;
        bool two = true;
        if (!baseAngles(value, &base, &two)) return out;
        if (!two) periodicTwo = false;
        for (const auto& b : base) {
            families.push_back(ode::simplify(ode::Mul(
                invSlope, ode::Add(b, ode::Mul(ode::Num(-1), offset)))));
            if (fname == "sin") {
                families.push_back(ode::simplify(ode::Mul(
                    invSlope, ode::Add(ode::Add(ode::Sym("pi"), ode::Mul(ode::Num(-1), b)),
                                       ode::Mul(ode::Num(-1), offset)))));
            } else if (fname == "cos" && !isZeroExact(value)) {
                families.push_back(ode::simplify(ode::Mul(
                    invSlope, ode::Add(ode::Mul(ode::Num(-1), b),
                                       ode::Mul(ode::Num(-1), offset)))));
            }
        }
    }
    dedupeRoots(families);
    const Ex period = periodicTwo ? ode::Mul(ode::Num(2), ode::Sym("pi"))
                                  : ode::Sym("pi");
    const Ex step = ode::simplify(ode::Mul(period, invAbsSlope));
    return finishFamilies(std::move(families), step);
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
int sturmVariations(const std::vector<Poly>& seq, bool plusInfinity) {
    int changes = 0, last = 0;
    for (const auto& p : seq) {
        if (p.c.empty()) continue;
        int s = p.c.back().n > 0 ? 1 : -1;
        if (!plusInfinity && p.deg() % 2 != 0) s = -s;
        if (last != 0 && s != last) ++changes;
        last = s;
    }
    return changes;
}

// Number of distinct real roots by the Sturm theorem.  The certificate is
// used to reject partial factorisations instead of dropping roots silently.
int sturmRealRootCount(const Poly& p0) {
    Poly p = p0;
    p.trim();
    if (p.deg() < 1) return 0;
    std::vector<Poly> seq;
    seq.push_back(p);
    Poly d = p.derivative();
    d.trim();
    if (d.isZero()) return 0;
    seq.push_back(d);
    while (seq.size() >= 2) {
        Poly q, r;
        ode::polyDivMod(seq[seq.size() - 2], seq[seq.size() - 1], q, r);
        r = ode::polyScale(r, Rational(-1));
        r.trim();
        if (r.isZero()) break;
        seq.push_back(r);
        if (seq.size() > 64) return -1;
    }
    return sturmVariations(seq, false) - sturmVariations(seq, true);
}

struct RootEntry {
    Ex at;
    int mult = 1;
};

// Multiplicity of a known real root; only called where the answer is cheap
// (a repeated rational root), never for a full irreducible factor.
int rootMultiplicity(const Poly& p0, const Ex& r) {
    std::vector<Rational> c = p0.c;
    c.resize(p0.deg() + 1);
    for (int k = 0; k <= p0.deg(); ++k) {
        Ex value = ode::Num(0);
        for (int i = (int)c.size() - 1; i >= 0; --i)
            value = ode::Add(ode::Mul(value, r), ode::Num(c[i]));
        if (!isZeroExact(value)) return k;
        for (size_t i = 0; i + 1 < c.size(); ++i)
            c[i] = c[i + 1] * Rational((long long)(i + 1));
        c.pop_back();
    }
    return p0.deg();
}

// Every distinct real root as an exact expression, with multiplicity.
// factorPolynomial splits over Q into linear and quadratic factors, so
// radicands stay exact; cubic factors go through the trigonometric/Cardano
// solver.  Sturm then checks that the list is complete, which keeps an
// unfactored residual from producing a wrong sign chart.
bool collectExactRoots(const Poly& p0, std::vector<RootEntry>* roots) {
    Poly p = p0;
    p.trim();
    roots->clear();
    if (p.deg() < 1) return true;
    const int expected = sturmRealRootCount(p);
    if (expected < 0) return false;
    std::vector<RootEntry> found;
    std::vector<ode::Factor> factors;
    if (ode::factorPolynomial(p, factors)) {
        for (const auto& f : factors) {
            const Poly& q = f.p;
            if (q.deg() == 1) {
                found.push_back({ode::Num(-q.c[0] / q.c[1]), f.mult});
            } else if (q.deg() == 2) {
                const Rational disc =
                    q.c[1] * q.c[1] - Rational(4) * q.c[2] * q.c[0];
                std::vector<Ex> r =
                    ode::solveQuadraticExact(q.c[2], q.c[1], q.c[0]);
                if (disc.isZero() && r.size() == 1) {
                    found.push_back({r[0], 2 * f.mult});
                } else {
                    for (const auto& x : r) found.push_back({x, f.mult});
                }
            } else if (q.deg() == 3) {
                std::vector<Ex> r =
                    solveCubic(q.c[3], q.c[2], q.c[1], q.c[0]);
                // A rational cubic factor is square-free unless its
                // discriminant vanishes; only that case needs a check.
                const Rational b = q.c[2], c = q.c[1], d = q.c[0];
                const Rational disc =
                    Rational(18) * q.c[3] * b * c * d -
                    Rational(4) * b * b * b * d + b * b * c * c -
                    Rational(4) * q.c[3] * c * c * c -
                    Rational(27) * q.c[3] * q.c[3] * d * d;
                for (const auto& x : r) {
                    const int mult = disc.isZero()
                                         ? rootMultiplicity(q, x) * f.mult
                                         : f.mult;
                    found.push_back({x, mult});
                }
            } else {
                return false;
            }
        }
    } else {
        std::vector<Ex> r = ode::solvePoly(ode::polyToExpr(p, "x"), "x", 4);
        if (r.empty() && p.deg() == 3)
            r = solveCubic(p.c[3], p.c[2], p.c[1], p.c[0]);
        for (const auto& x : r) found.push_back({x, 1});
    }

    // Merge coincident roots (a shared factor can appear twice) and count
    // distinct roots for the Sturm certificate.
    std::vector<RootEntry> unique;
    for (const auto& r : found) {
        if (!r.at) continue;
        bool merged = false;
        for (auto& u : unique) {
            if (sameValue(u.at, r.at)) {
                u.mult += r.mult;
                merged = true;
                break;
            }
        }
        if (!merged) unique.push_back(r);
    }
    if ((int)unique.size() != expected) return false;
    std::stable_sort(unique.begin(), unique.end(),
                     [](const RootEntry& a, const RootEntry& b) {
                         return approx(a.at) < approx(b.at);
                     });
    for (size_t i = 1; i < unique.size(); ++i) {
        if (!(approx(unique[i].at) > approx(unique[i - 1].at))) return false;
    }
    *roots = unique;
    return true;
}

// Move base^power to the numerator or denominator.  The full exponent is
// preserved: 1/(x-1)^2 must stay a double pole, not become a simple one.
void addSignedFactor(const Ex& base, const Rational& power,
                     std::vector<Ex>* num, std::vector<Ex>* den) {
    if (!base || power.isZero()) return;
    if (base->isMul()) {
        for (const auto& f : base->args) addSignedFactor(f, power, num, den);
        return;
    }
    if (base->isPow() && base->args.size() == 2 && base->args[1]->isNum()) {
        addSignedFactor(base->args[0], power * base->args[1]->num, num, den);
        return;
    }
    const Rational magnitude =
        power.isNeg() ? Rational(-power.n, power.d) : power;
    Ex factor = magnitude.isOne() ? base : ode::Pow(base, ode::Num(magnitude));
    (power.isNeg() ? den : num)->push_back(factor);
}

// Split a rational expression into numerator and denominator factors without
// expanding the quotient.
void splitRationalFactors(const Ex& e, std::vector<Ex>* num, std::vector<Ex>* den) {
    if (!e) return;
    if (e->isMul()) {
        for (const auto& a : e->args) splitRationalFactors(a, num, den);
        return;
    }
    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.isInt()) {
        addSignedFactor(e->args[0], e->args[1]->num, num, den);
        return;
    }
    num->push_back(e);
}

struct IntervalPiece {
    Ex lo;
    Ex hi;
    bool unboundedLow = false;
    bool unboundedHigh = false;
    bool lowClosed = false;
    bool highClosed = false;
    bool point = false;
};

// A sign chart over the real zeros of N and the poles of N/D.  Endpoints are
// exact expressions (rationals or radicals).  Signs come from the leading
// coefficient and root multiplicities instead of rational probes, so a radical
// boundary needs no approximate substitution.  Sturm certifies that every root
// was found before any set is emitted.
std::string signChartSet(const Ex& numerator, const Ex& denominator,
                         const std::string& var, const std::string& relation) {
    Poly numPoly, denPoly;
    if (!ode::toPoly(ode::expand(numerator), var, numPoly)) return {};
    const bool oneDen = isZeroExact(ode::Add(denominator, ode::Num(-1)));
    if (!oneDen && (!ode::toPoly(ode::expand(denominator), var, denPoly) ||
                    denPoly.deg() < 1))
        return {};
    numPoly.trim();
    denPoly.trim();

    std::vector<RootEntry> numRoots, denRoots;
    if (!collectExactRoots(numPoly, &numRoots)) return {};
    if (!oneDen && !collectExactRoots(denPoly, &denRoots)) return {};

    struct Cut {
        Ex at;
        bool pole;
    };
    std::vector<Cut> cuts;
    for (const auto& r : numRoots) cuts.push_back({r.at, false});
    if (!oneDen)
        for (const auto& r : denRoots) cuts.push_back({r.at, true});

    std::stable_sort(cuts.begin(), cuts.end(), [](const Cut& a, const Cut& b) {
        return approx(a.at) < approx(b.at);
    });
    std::vector<Cut> uniqueCuts;
    for (const auto& c : cuts) {
        bool merged = false;
        for (auto& u : uniqueCuts) {
            if (sameValue(u.at, c.at)) {
                u.pole = u.pole || c.pole;
                merged = true;
                break;
            }
        }
        if (!merged) uniqueCuts.push_back(c);
    }
    cuts.swap(uniqueCuts);
    for (size_t i = 1; i < cuts.size(); ++i) {
        if (!(approx(cuts[i].at) > approx(cuts[i - 1].at))) return {};
    }

    const bool wantPositive = relation == ">" || relation == ">=";
    const bool strict = relation == ">" || relation == "<";

    if (numPoly.deg() < 0 || numPoly.isZero()) {
        if (strict) return "\\varnothing";
        std::vector<Ex> poles;
        for (const auto& c : cuts)
            if (c.pole) poles.push_back(c.at);
        if (poles.empty()) return "\\mathbb{R}";
        std::string set;
        auto add = [&](const std::string& text) {
            if (!set.empty()) set += " \\cup ";
            set += text;
        };
        add("(-\\infty," + detail::latex(poles.front()) + ")");
        for (size_t i = 0; i + 1 < poles.size(); ++i)
            add("(" + detail::latex(poles[i]) + "," +
                detail::latex(poles[i + 1]) + ")");
        add("(" + detail::latex(poles.back()) + ",\\infty)");
        return set;
    }

    const int numLead = numPoly.lead().n > 0 ? 1 : -1;
    const int denLead = oneDen || denPoly.lead().n > 0 ? 1 : -1;
    // sign = leading sign * (-1)^(number of odd-multiplicity roots to the
    // right of the interval).
    auto signOn = [&](const std::vector<RootEntry>& roots, int lead,
                      size_t interval) -> int {
        int oddRight = 0;
        for (const auto& r : roots) {
            const bool right = interval == 0 ||
                               approx(r.at) > approx(cuts[interval - 1].at);
            if (right && (r.mult % 2 != 0)) ++oddRight;
        }
        return (oddRight % 2 != 0) ? -lead : lead;
    };

    std::vector<IntervalPiece> pieces;
    const size_t intervals = cuts.size() + 1;
    for (size_t i = 0; i < intervals; ++i) {
        int s = signOn(numRoots, numLead, i);
        if (!oneDen) s *= signOn(denRoots, denLead, i);
        if (s == 0) return {};
        if ((s > 0) != wantPositive) continue;
        IntervalPiece piece;
        piece.unboundedLow = (i == 0);
        piece.unboundedHigh = (i == cuts.size());
        if (!piece.unboundedLow) {
            piece.lo = cuts[i - 1].at;
            piece.lowClosed = !strict && !cuts[i - 1].pole;
        }
        if (!piece.unboundedHigh) {
            piece.hi = cuts[i].at;
            piece.highClosed = !strict && !cuts[i].pole;
        }
        pieces.push_back(piece);
    }
    if (!strict) {
        for (const auto& c : cuts) {
            if (c.pole) continue;
            IntervalPiece dot;
            dot.lo = dot.hi = c.at;
            dot.lowClosed = dot.highClosed = true;
            dot.point = true;
            pieces.push_back(dot);
        }
    }
    if (pieces.empty()) return "\\varnothing";

    std::stable_sort(pieces.begin(), pieces.end(),
                     [](const IntervalPiece& a, const IntervalPiece& b) {
        if (a.unboundedLow != b.unboundedLow) return a.unboundedLow;
        if (!a.unboundedLow && !sameValue(a.lo, b.lo))
            return approx(a.lo) < approx(b.lo);
        if (a.unboundedHigh != b.unboundedHigh) return !a.unboundedHigh;
        if (!a.unboundedHigh && !sameValue(a.hi, b.hi))
            return approx(a.hi) < approx(b.hi);
        if (a.point != b.point) return a.point;
        if (a.lowClosed != b.lowClosed) return a.lowClosed;
        return a.highClosed && !b.highClosed;
    });

    std::vector<IntervalPiece> merged;
    for (const auto& piece : pieces) {
        if (merged.empty()) {
            merged.push_back(piece);
            continue;
        }
        IntervalPiece& last = merged.back();
        bool touch = false;
        if (last.unboundedHigh) {
            touch = true;
        } else if (!piece.unboundedLow) {
            if (sameValue(piece.lo, last.hi)) {
                touch = last.highClosed && piece.lowClosed;
            } else if (approx(piece.lo) < approx(last.hi)) {
                touch = true;
            }
        }
        if (!touch) {
            merged.push_back(piece);
            continue;
        }
        if (piece.unboundedHigh) {
            last.unboundedHigh = true;
        } else if (!last.unboundedHigh) {
            if (approx(last.hi) < approx(piece.hi) ||
                (sameValue(last.hi, piece.hi) && piece.highClosed)) {
                last.hi = piece.hi;
                last.highClosed = piece.highClosed;
            }
        }
        last.point = false;
    }

    std::string out;
    auto append = [&](const std::string& piece) {
        if (!out.empty()) out += " \\cup ";
        out += piece;
    };
    for (const auto& p : merged) {
        if (p.point) {
            append("\\{" + detail::latex(p.lo) + "\\}");
            continue;
        }
        std::string text;
        if (p.unboundedLow) text += "(-\\infty,";
        else text += std::string(p.lowClosed ? "[" : "(") +
                     detail::latex(p.lo) + ",";
        if (p.unboundedHigh) text += "\\infty)";
        else text += detail::latex(p.hi) +
                     std::string(p.highClosed ? "]" : ")");
        append(text);
    }
    return out.empty() ? "\\varnothing" : out;
}

std::string solvePolynomialInequality(const Ex& diff, const std::string& var,
                                      const std::string& relation) {
    std::vector<Ex> numFactors, denFactors;
    splitRationalFactors(ode::together(diff), &numFactors, &denFactors);
    Ex numerator = numFactors.empty() ? ode::Num(1) : ode::Mul(numFactors);
    Ex denominator = denFactors.empty() ? ode::Num(1) : ode::Mul(denFactors);
    return signChartSet(numerator, denominator, var, relation);
}


void collectAbsAtoms(const Ex& e, std::vector<Ex>* atoms) {
    if (!e) return;
    if (e->isFunc("abs") && e->args.size() == 1) {
        const std::string key = ode::toPlain(e);
        for (const auto& a : *atoms)
            if (ode::toPlain(a) == key) return;
        atoms->push_back(e);
        return;
    }
    for (const auto& a : e->args) collectAbsAtoms(a, atoms);
}

// |u| < k, |u| <= k, |u| > k, |u| >= k reduce to a polynomial inequality in
// u through u^2 < k^2 and its variants.  That keeps the exact sign chart and
// avoids intersecting interval sets.  Only a single absolute value with a
// constant offset is accepted; anything else falls through to the generic
// path, which reports exact.unsupported_inequality instead of guessing.
bool solveAbsInequality(const SolveRequest& req, const Ex& f,
                        const std::string& var, const std::string& relation,
                        SolveOutcome* out) {
    std::vector<Ex> atoms;
    collectAbsAtoms(f, &atoms);
    if (atoms.size() != 1) return false;
    Ex t = ode::Sym("__a");
    Ex sub = ode::simplifyStrong(ode::substituteSubexpr(f, atoms[0], t));
    if (!sub || ode::dependsOn(sub, var)) return false;
    Poly p;
    if (!ode::toPoly(ode::expand(sub), "__a", p) || p.deg() != 1) return false;
    const Rational A = p.c[1], B = p.c[0];
    if (A.isZero()) return false;

    const Rational k = -B / A;
    bool greater = relation == ">" || relation == ">=";
    const bool strict = relation == ">" || relation == "<";
    if (A.isNeg()) greater = !greater;

    const Ex& arg = atoms[0]->args[0];
    const Ex square = ode::Pow(arg, ode::Num(2));
    std::string set;
    if (greater) {
        if (k.isNeg() || (k.isZero() && !strict)) {
            // |u| >= 0 holds wherever u is defined; the sign chart on u^2
            // removes poles such as the one in |1/x| >= 0.
            set = solvePolynomialInequality(square, var, ">=");
        } else if (k.isZero()) {
            set = solvePolynomialInequality(square, var, ">");
        } else {
            const Ex diff = ode::expand(ode::Add(square, ode::Num(-(k * k))));
            set = solvePolynomialInequality(diff, var, strict ? ">" : ">=");
        }
    } else {
        if (k.isNeg()) {
            set = "\\varnothing";
        } else if (k.isZero()) {
            set = strict ? "\\varnothing"
                         : solvePolynomialInequality(ode::expand(square), var, "<=");
        } else {
            const Ex diff = ode::expand(ode::Add(square, ode::Num(-(k * k))));
            set = solvePolynomialInequality(diff, var, strict ? "<" : "<=");
        }
    }
    if (set.empty()) return false;

    out->handled = true;
    out->numeric_only = false;
    out->closed_form = true;
    out->solution_set = set;
    out->result_expr = set;
    out->result_latex = set;
    out->result_ir = *detail::irFromExpr(ode::Num(0));
    detail::addStep(*out, "Absolute value branches", set, "solveset.inequality_abs");
    return true;
}

// Equations that are rational in a single radical with an affine base, such
// as 1/sqrt(x) = 2 or x*sqrt(x) = 8.  Writing base(x) = t^q turns every
// fractional power into an integer power, so the equation becomes rational in
// t.  Candidates are mapped back through x = (t^q - intercept)/slope and are
// still verified against the original equation by the caller.
//
// Returns true only when the substitution applied and the polynomial in t was
// solved completely; an empty root list is then a genuine empty solution set.
bool solveRadicalSubstitution(const Ex& f, const std::string& var,
                              std::vector<Ex>* roots) {
    struct RadicalAtom {
        Ex atom;
        Rational exponent;
        Ex base;
    };
    std::vector<RadicalAtom> atoms;
    std::function<void(const Ex&)> collect = [&](const Ex& e) {
        if (!e) return;
        if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
            !e->args[1]->num.isInt() && ode::dependsOn(e->args[0], var)) {
            atoms.push_back({e, e->args[1]->num, e->args[0]});
            // Nested radicals are outside this single-base substitution.
            return;
        }
        for (const auto& a : e->args) collect(a);
    };
    collect(f);
    if (atoms.empty()) return false;

    // Every radical must share the same base, and that base must be affine so
    // the substitution can be inverted exactly.
    const Ex base = atoms.front().base;
    Poly basePoly;
    if (!ode::toPoly(ode::expand(base), var, basePoly) || basePoly.deg() != 1)
        return false;
    for (const auto& a : atoms)
        if (!sameValue(a.base, base)) return false;

    long long q = 1;
    for (const auto& a : atoms) {
        const long long d = a.exponent.d;
        if (d < 2 || d > 6) return false;
        q = std::lcm(q, d);
        if (q > 6) return false;
    }

    // A fresh symbol keeps the substitution separate from the variable and
    // from any parameter already in the equation.
    std::vector<std::string> symbols;
    ode::collectSymbols(f, symbols);
    std::string tName = "t";
    for (int suffix = 0;
         std::find(symbols.begin(), symbols.end(), tName) != symbols.end();
         ++suffix)
        tName = "t" + std::to_string(suffix + 1);
    const Ex t = ode::Sym(tName);

    // base^(p/q) becomes t^p because base = t^q on this branch.
    Ex substituted = f;
    for (const auto& a : atoms) {
        const long long p = a.exponent.n * (q / a.exponent.d);
        substituted = ode::substituteSubexpr(
            substituted, a.atom, ode::Pow(t, ode::Num(p)));
    }
    const Ex inverse = ode::expand(ode::Mul(
        ode::Add(ode::Pow(t, ode::Num(q)), ode::Num(-basePoly.c[0])),
        ode::Pow(ode::Num(basePoly.c[1]), ode::Num(-1))));
    substituted =
        ode::simplifyStrong(ode::substitute(substituted, var, inverse));

    std::vector<Ex> numFactors, denFactors;
    splitRationalFactors(ode::together(substituted), &numFactors, &denFactors);
    const Ex numerator =
        numFactors.empty() ? ode::Num(1) : ode::Mul(numFactors);
    const Ex denominator =
        denFactors.empty() ? ode::Num(1) : ode::Mul(denFactors);
    Poly poly;
    if (!ode::toPoly(ode::expand(numerator), tName, poly)) return false;
    // Only degrees one through three have a complete exact method here.
    if (poly.deg() < 1 || poly.deg() > 3) return false;

    std::vector<Ex> tRoots;
    if (poly.deg() == 1) {
        tRoots.push_back(ode::Num(-poly.c[0] / poly.c[1]));
    } else if (poly.deg() == 2) {
        tRoots = ode::solveQuadraticExact(poly.c[2], poly.c[1], poly.c[0]);
    } else {
        tRoots = ode::solvePoly(numerator, tName, 3);
        if (tRoots.empty())
            tRoots = solveCubic(poly.c[3], poly.c[2], poly.c[1], poly.c[0]);
        if (tRoots.empty()) return false;
    }

    for (const auto& r : tRoots) {
        // A pole in t is not a solution of the original equation.
        if (isZeroExact(ode::substitute(denominator, tName, r))) continue;
        roots->push_back(
            ode::simplifyStrong(ode::substitute(inverse, tName, r)));
    }
    return true;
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
        // The variable is part of the call: read it before parsing the body so
        // `solve(..., y)` builds its polynomial in y.
        if (p.is_call && (p.call == "inequality" || p.call == "solve" ||
                          p.call == "roots")) {
            if (p.call_args.empty()) return {};
            if (p.call_args.size() >= 2) {
                std::string candidate = detail::trim(p.call_args[1]);
                if (!candidate.empty()) var = candidate;
            }
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], var);
            if (!sub.ok) return {};
            p = sub;
        }
        // Dispatching also differentiates equations from the notebook, where a
        // prime expands to `diff(body, x)` before the polynomial solver runs.
        p.lhs = evaluateDerivatives(p.lhs, var);
        p.rhs = evaluateDerivatives(p.rhs, var);
        p.expr = evaluateDerivatives(p.expr, var);
        if (!p.is_relation) {
            // A bare expression: solve expr = 0.
            p.is_relation = true;
            p.relation = "=";
            p.lhs = p.expr;
            p.rhs = ode::Num(0);
            p.expr = p.lhs;
        }

        if (p.relation != "=") {
            // Coefficient growth in Sturm/factorisation can exceed int64.
            // Report that honestly rather than letting an internal overflow
            // escape as a different error.
            std::string set;
            try {
                SolveOutcome abs;
                if (solveAbsInequality(req, p.expr, var, p.relation, &abs)) return abs;
                set = solvePolynomialInequality(p.expr, var, p.relation);
            } catch (const ode::OverflowError&) {
                set.clear();
            } catch (const std::runtime_error&) {
                set.clear();
            }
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
        // Log equations first: a negative power such as ln(1/x) must be
        // rewritten before the generic substitution reaches 0^-1.
        if (solveLogEquation(req, p.expr, var, &trans)) return trans;
        if (solveTranscendentalEquation(req, p.expr, var, &trans)) return trans;
        if (solveExponentialPolynomial(req, p.expr, var, &trans)) return trans;
        if (solveAbsEquation(req, p.expr, var, &trans)) return trans;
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
            else if (poly.deg() == 3) {
                // Rational roots keep the answer short; Cardano only runs for a
                // genuinely irreducible cubic.
                roots = ode::solvePoly(diff, var, 3);
                if (roots.empty())
                    roots = solveCubic(poly.c[3], poly.c[2], poly.c[1], poly.c[0]);
            }
            else if (poly.deg() > 3) {
                roots = ode::solvePoly(diff, var, poly.deg());
                if (roots.empty() && poly.deg() % 2 == 0)
                    roots = solveEvenPoly(poly, var);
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
                           e->args[1]->num.isInt() && e->args[1]->num.n < 0) {
                    walk(e->args[0], !inDen);
                } else {
                    (inDen ? dens : nums).push_back(e);
                }
            };
            walk(ode::together(diff), false);
            if (!dens.empty()) {
                Ex N = nums.empty() ? ode::Num(1) : ode::Mul(nums);
                Ex D = dens.size() == 1 ? dens[0] : ode::Mul(dens);
                // Only a polynomial numerator of degree at most four has an
                // exact root method here.  Anything else must fall through to
                // the honest "unsupported" result, not an empty set.
                Poly nPoly;
                if (ode::toPoly(ode::expand(N), var, nPoly) && nPoly.deg() <= 4) {
                    rationalAttempted = true;
                    std::vector<Ex> nr = ode::solvePoly(N, var, 4);
                    for (const auto& r : nr) {
                        Ex d = ode::substitute(D, var, r);
                        if (!isZeroExact(d)) roots.push_back(r);
                    }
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
                std::function<bool(const Ex&)> hasVarRadical = [&](const Ex& e) -> bool {
                    if (!e) return false;
                    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                        !e->args[1]->num.isInt() && ode::dependsOn(e->args[0], var))
                        return true;
                    for (const auto& a : e->args)
                        if (hasVarRadical(a)) return true;
                    return false;
                };
                Ex rad = findRadical(diff);
                if (rad) {
                    // Write diff == c*rad + rest.  Squaring is only valid when
                    // diff is genuinely linear in this radical and nothing in
                    // c or rest still carries a fractional power of var.
                    Ex radCoeff = ode::Num(0), rest = ode::Num(0);
                    bool linear = true;
                    const std::vector<Ex> diffTerms =
                        diff->isAdd() ? diff->args : std::vector<Ex>{diff};
                    for (const auto& term : diffTerms) {
                        std::vector<Ex> factors =
                            term->isMul() ? term->args : std::vector<Ex>{term};
                        size_t hit = factors.size();
                        for (size_t i = 0; i < factors.size(); ++i) {
                            if (sameValue(factors[i], rad)) { hit = i; break; }
                        }
                        if (hit == factors.size()) {
                            if (hasVarRadical(term)) { linear = false; break; }
                            rest = ode::Add(rest, term);
                            continue;
                        }
                        Ex coeff = ode::Num(1);
                        for (size_t i = 0; i < factors.size() && linear; ++i) {
                            if (i == hit) continue;
                            if (hasVarRadical(factors[i])) { linear = false; break; }
                            coeff = ode::Mul(coeff, factors[i]);
                        }
                        if (!linear) break;
                        radCoeff = ode::Add(radCoeff, coeff);
                    }
                    if (linear && !isZeroExact(radCoeff) && !hasVarRadical(radCoeff) &&
                        !hasVarRadical(rest)) {
                        Ex squared = ode::expand(ode::Add(
                            ode::Mul(ode::Pow(radCoeff, ode::Num(2)), rad->args[0]),
                            ode::Mul(ode::Num(-1), ode::Pow(rest, ode::Num(2)))));
                        Poly sqPoly;
                        if (ode::toPoly(squared, var, sqPoly) && sqPoly.deg() <= 4) {
                            rationalAttempted = true;
                            roots = ode::solvePoly(squared, var, 4);
                        }
                    }
                }
            }
            // Two radicals: sqrt(A) +/- sqrt(B) = C, squared twice.
            if (roots.empty()) {
                if (Ex polyEq = twoRadicalPolynomial(diff, var)) {
                    Poly rp;
                    if (ode::toPoly(polyEq, var, rp) && rp.deg() >= 1 && rp.deg() <= 8) {
                        rationalAttempted = true;
                        roots = ode::solvePoly(polyEq, var, rp.deg());
                    }
                }
            }
            // Rational in one affine radical: substitute base = t^q.  This
            // covers reciprocal radicals such as 1/sqrt(x) = 2.
            if (roots.empty()) {
                std::vector<Ex> radicalRoots;
                if (solveRadicalSubstitution(diff, var, &radicalRoots)) {
                    rationalAttempted = true;
                    roots = std::move(radicalRoots);
                }
            }
        }

        // Verify every candidate in the original equation and drop extraneous
        // roots.  This is mandatory for radical and rational equations.
        std::vector<Ex> verified;
        for (const auto& r : roots) {
            if (verifiesAt(p.expr, var, r)) verified.push_back(r);
        }
        dedupeRoots(verified);
        std::stable_sort(verified.begin(), verified.end(), [](const Ex& a, const Ex& b) {
            return approx(a) < approx(b);
        });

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
        for (const auto& r : verified) {
            out.finite_solutions.push_back(detail::plain(r));
            out.finite_solutions_latex.push_back(detail::latex(r));
        }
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
