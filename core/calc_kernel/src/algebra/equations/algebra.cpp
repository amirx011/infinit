// infinit — exact equation solver plugin: algebra implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/equations/internal.hpp"

#include "algebra/linear_algebra/advanced_linear.hpp"

#include <complex>

namespace calc_kernel {

using namespace solveset_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace solveset_detail {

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

Ex piTimes(long long n, long long d) {
    return ode::Mul(ode::Num(ode::Rational(n, d)), ode::Sym("pi"));
}

// Principal exact angle for the values that appear in textbook equations.
// The comparison is structural: sqrt(2)/2 and 1/sqrt(2) both square to 1/2.
Ex specialInverse(const std::string& fname, const Ex& c) {
    Ex sq;
    try {
        sq = ode::simplifyStrong(ode::Pow(c, ode::Num(2)));
    } catch (const ode::OverflowError&) {
        // High-precision decimal coefficients cannot be squared exactly in
        // int64; let the caller use the general inverse-function branch.
        return nullptr;
    } catch (const std::exception&) {
        return nullptr;
    }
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


namespace {

bool numericAffineArg(const Ex& arg, const std::string& var, double* a, double* b) {
    if (!arg || !ode::dependsOn(arg, var)) return false;
    try {
        bool ok0 = false, ok1 = false, ok2 = false;
        const double y0 = ode::evalReal(ode::substitute(arg, var, ode::Num(0)), {}, &ok0);
        const double y1 = ode::evalReal(ode::substitute(arg, var, ode::Num(1)), {}, &ok1);
        const double y2 = ode::evalReal(ode::substitute(arg, var, ode::Num(2)), {}, &ok2);
        if (!ok0 || !ok1 || !ok2) return false;
        const double slope = y1 - y0;
        if (!std::isfinite(slope) || std::fabs(slope) < 1e-14) return false;
        if (std::fabs((y2 - y1) - slope) > 1e-8 * (1.0 + std::fabs(slope))) return false;
        *a = slope;
        *b = y0;
        return true;
    } catch (...) {
        return false;
    }
}

bool numericConstantValue(const Ex& e, const std::string& var, double* v) {
    if (!e || ode::dependsOn(e, var)) return false;
    const auto val = tryApprox(e);
    if (!val || !std::isfinite(*val)) return false;
    *v = *val;
    return true;
}

bool matchUnaryFunctionSide(const Ex& lhs, const Ex& rhs, const std::string& var,
                            const std::string& name, const Ex** inner,
                            double* constant) {
    if (lhs && lhs->isFunc(name) && lhs->args.size() == 1 &&
        numericConstantValue(rhs, var, constant)) {
        *inner = &lhs->args[0];
        return true;
    }
    if (rhs && rhs->isFunc(name) && rhs->args.size() == 1 &&
        numericConstantValue(lhs, var, constant)) {
        *inner = &rhs->args[0];
        return true;
    }
    return false;
}

SolveOutcome numericPrincipalOutcome(const SolveRequest& req, double root,
                                     const std::string& rule) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    Ex value;
    try {
        value = ode::Num(ode::Rational::fromDouble(root, 1000000000LL));
    } catch (...) {
        value = ode::Num(ode::Rational::fromDouble(root, 1000000LL));
    }
    (void)req;
    out.finite_solutions.push_back(detail::plain(value));
    out.finite_solutions_latex.push_back(detail::latex(value));
    out.solution_set = "\\{" + detail::latex(value) + "\\}";
    out.result_expr = detail::plain(value);
    out.result_latex = detail::latex(value);
    out.result_ir = *detail::irFromExpr(value);
    out.next_actions = {"differentiate", "integrate"};
    detail::addStep(out, "Solve the equation", out.result_latex, rule);
    return out;
}

void emptyOutcome(SolveOutcome& out) {
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    out.solution_set = "\\varnothing";
    out.result_expr = "\\varnothing";
    out.result_latex = "\\varnothing";
    detail::addStep(out, "No real solution", "\\varnothing", "solveset.empty");
}

} // namespace

SolveOutcome solveNumericTrigEquation(const SolveRequest& req, const Ex& lhs,
                                      const Ex& rhs, const std::string& var) {
    SolveOutcome out;
    for (const std::string& name : {"sin", "cos", "tan"}) {
        const Ex* inner = nullptr;
        double c = 0.0;
        if (!matchUnaryFunctionSide(lhs, rhs, var, name, &inner, &c)) continue;
        double a = 0.0, b = 0.0;
        if (!numericAffineArg(*inner, var, &a, &b)) continue;
        double target = 0.0;
        if (name == "sin") {
            if (c > 1.0 + 1e-12 || c < -1.0 - 1e-12) {
                emptyOutcome(out);
                return out;
            }
            c = std::max(-1.0, std::min(1.0, c));
            target = std::asin(c);
        } else if (name == "cos") {
            if (c > 1.0 + 1e-12 || c < -1.0 - 1e-12) {
                emptyOutcome(out);
                return out;
            }
            c = std::max(-1.0, std::min(1.0, c));
            target = std::acos(c);
        } else {
            target = std::atan(c);
        }
        const double root = (target - b) / a;
        if (!std::isfinite(root)) continue;
        return numericPrincipalOutcome(req, root, "solveset.trig_numeric_principal");
    }
    return out;
}

SolveOutcome solveInverseTrigEquation(const SolveRequest& req, const Ex& lhs,
                                      const Ex& rhs, const std::string& var) {
    SolveOutcome out;
    for (const std::string& name : {"asin", "acos", "atan"}) {
        const Ex* inner = nullptr;
        double c = 0.0;
        if (!matchUnaryFunctionSide(lhs, rhs, var, name, &inner, &c)) continue;
        double a = 0.0, b = 0.0;
        if (!numericAffineArg(*inner, var, &a, &b)) continue;
        double target = 0.0;
        if (name == "asin") {
            const double pi = 3.14159265358979323846;
            if (c < -pi / 2.0 - 1e-12 || c > pi / 2.0 + 1e-12) {
                emptyOutcome(out);
                return out;
            }
            target = std::sin(c);
        } else if (name == "acos") {
            const double pi = 3.14159265358979323846;
            if (c < -1e-12 || c > pi + 1e-12) {
                emptyOutcome(out);
                return out;
            }
            target = std::cos(c);
        } else {
            target = std::tan(c);
        }
        const double root = (target - b) / a;
        if (!std::isfinite(root)) continue;
        return numericPrincipalOutcome(req, root, "solveset.inverse_trig_principal");
    }
    return out;
}


// ------------------------------------------------------- complex polynomials

namespace {

bool hasImagUnit(const Ex& e) {
    if (!e) return false;
    if (e->isSym("i")) return true;
    for (const auto& a : e->args)
        if (hasImagUnit(a)) return true;
    return false;
}

Ex makeRationalEx(const Rational& r) { return ode::Num(r); }

Ex complexRect(const Ex& re, const Ex& im) {
    Ex rr = ode::simplifyStrong(re);
    Ex ii = ode::simplifyStrong(im);
    if (!rr || !ii) return nullptr;
    if (ii->isZero()) return rr;
    return ode::simplifyStrong(ode::Add(rr, ode::Mul(ode::Sym("i"), ii)));
}

std::vector<Ex> purePowerRootsComplex(const Rational& constant,
                                      const Rational& lead, int n) {
    std::vector<Ex> out;
    if (lead.isZero() || n <= 0) return out;
    const Rational value = -constant / lead;
    if (value.isZero()) {
        out.push_back(ode::Num(0));
        return out;
    }
    const bool negative = value.n < 0;
    const Rational mag = negative ? -value : value;
    Ex radius = ode::Pow(ode::Num(mag), ode::Num(Rational(1, n)));
    radius = ode::simplifyStrong(radius);
    for (int k = 0; k < n; ++k) {
        // Negative value: angles are (2k+1)*pi/n; positive: 2k*pi/n.
        const Rational coeff(negative ? (2LL * k + 1) : (2LL * k), n);
        Ex angle = ode::Mul(ode::Num(coeff), ode::Sym("pi"));
        Ex root = ode::simplifyStrong(
            ode::Fn("polar", {radius, angle}));
        if (root) out.push_back(root);
    }
    return out;
}

std::vector<Ex> quadraticRootsComplex(const Rational& a, const Rational& b,
                                      const Rational& c) {
    std::vector<Ex> out;
    if (a.isZero()) {
        if (!b.isZero()) out.push_back(ode::Num(-c / b));
        return out;
    }
    const Rational disc = b * b - Rational(4) * a * c;
    const Rational inv2a = Rational(1, 2) / a;
    const Ex center = ode::Num(-b * inv2a);
    if (disc.n >= 0) {
        Ex rad = ode::Pow(ode::Num(disc), ode::Num(Rational(1, 2)));
        Ex scale = ode::Num(inv2a);
        out.push_back(ode::simplifyStrong(ode::Add(center, ode::Mul(scale, rad))));
        out.push_back(ode::simplifyStrong(ode::Add(center, ode::Mul(ode::Num(-1), ode::Mul(scale, rad)))));
    } else {
        Ex rad = ode::Mul(
            ode::Sym("i"),
            ode::Pow(ode::Num(-disc), ode::Num(Rational(1, 2))));
        Ex scale = ode::Num(inv2a);
        out.push_back(ode::simplifyStrong(ode::Add(center, ode::Mul(scale, rad))));
        out.push_back(ode::simplifyStrong(ode::Add(center, ode::Mul(ode::Num(-1), ode::Mul(scale, rad)))));
    }
    return out;
}

std::vector<Ex> cubicRootsComplex(const Rational& a, const Rational& b,
                                  const Rational& c, const Rational& d) {
    // Call the real solver for the repeated/casus-irreducibilis branches,
    // which already produce all three real roots there.
    const Rational A = b / a, B = c / a, C = d / a;
    const Rational p = B - A * A / Rational(3);
    const Rational q = A * A * A * Rational(2, 27) - A * B / Rational(3) + C;
    const Rational halfQ = q / Rational(2);
    const Rational thirdP = p / Rational(3);
    const Rational disc = halfQ * halfQ + thirdP * thirdP * thirdP;
    if (disc.n <= 0) return solveCubic(a, b, c, d);
    const Rational shift = -A / Rational(3);
    const Ex sq = ode::Sqrt(ode::Num(disc));
    const Ex u = cubeRoot(ode::Add(ode::Num(-halfQ), sq));
    const Ex v = cubeRoot(ode::Add(ode::Num(-halfQ), ode::Mul(ode::Num(-1), sq)));
    const Ex sum = ode::Add(u, v);
    std::vector<Ex> out;
    out.push_back(ode::simplifyStrong(ode::Add(sum, ode::Num(shift))));
    Ex center = ode::Add(ode::Mul(ode::Num(Rational(-1, 2)), sum), ode::Num(shift));
    Ex amp = ode::Mul(
        ode::Mul(ode::Num(Rational(1, 2)), ode::Pow(ode::Num(3), ode::Num(Rational(1, 2)))),
        ode::Add(u, ode::Mul(ode::Num(-1), v)));
    Ex imag = ode::Mul(ode::Sym("i"), amp);
    out.push_back(ode::simplifyStrong(ode::Add(center, imag)));
    out.push_back(ode::simplifyStrong(ode::Add(center, ode::Mul(ode::Num(-1), imag))));
    return out;
}

bool syntheticDivide(const std::vector<Rational>& p, const Rational& root,
                     std::vector<Rational>& q) {
    const int n = int(p.size()) - 1;
    if (n < 1) return false;
    q.assign(size_t(n), Rational(0));
    Rational carry = p[size_t(n)];
    q[size_t(n - 1)] = carry;
    for (int i = n - 1; i >= 1; --i) {
        carry = p[size_t(i)] + carry * root;
        q[size_t(i - 1)] = carry;
    }
    const Rational rem = p[0] + carry * root;
    return rem.isZero();
}

Ex polyRationalToExpr(const std::vector<Rational>& c, const std::string& var) {
    ode::Poly p;
    p.c = c;
    return ode::polyToExpr(p, var);
}

Ex numericComplexToEx(const std::complex<double>& z) {
    auto rat = [](double v) {
        if (!std::isfinite(v)) return Rational(0);
        const double scale = 1e9;
        const double scaled = std::round(v * scale);
        if (std::fabs(scaled) > 9e18) return Rational(0);
        return Rational(static_cast<long long>(scaled), 1000000000LL);
    };
    const Rational rr = rat(z.real() + 0.0);
    const Rational ii = rat(z.imag() + 0.0);
    Ex out = ode::Num(rr);
    if (!ii.isZero()) out = ode::Add(out, ode::Mul(ode::Sym("i"), ode::Num(ii)));
    return ode::simplify(out);
}

bool numericComplexRoots(const std::vector<Ex>& coeffs,
                         std::vector<Ex>& roots) {
    using C = std::complex<double>;
    std::vector<C> c;
    c.reserve(coeffs.size());
    for (const auto& coeff : coeffs) {
        bool ok = false;
        C v(0.0, 0.0);
        try { v = ode::evalComplex(coeff, {}, &ok); } catch (...) { ok = false; }
        if (!ok || !std::isfinite(v.real()) || !std::isfinite(v.imag())) return false;
        c.push_back(v);
    }
    while (c.size() > 1 && std::abs(c.back()) < 1e-14 * (1.0 + std::abs(c.front())))
        c.pop_back();
    int n = int(c.size()) - 1;
    if (n <= 0) return true;
    if (std::abs(c.back()) == 0.0) return false;
    // Companion matrix for c_n z^n + ... + c_0.
    ode::linalg_adv::CMat A(size_t(n), std::vector<C>(size_t(n), C(0.0, 0.0)));
    for (int i = 1; i < n; ++i) A[size_t(i)][size_t(i - 1)] = C(1.0, 0.0);
    for (int i = 0; i < n; ++i)
        A[size_t(i)][size_t(n - 1)] = -c[size_t(i)] / c[size_t(n)];
    ode::linalg_adv::CMat Q, T;
    bool schurOk = false;
    try { schurOk = ode::linalg_adv::complexSchur(A, Q, T, nullptr); }
    catch (...) { schurOk = false; }
    std::vector<C> rootsC;
    if (schurOk && int(T.size()) == n) {
        for (int i = 0; i < n; ++i) rootsC.push_back(T[size_t(i)][size_t(i)]);
    } else {
        // Durand-Kerner fallback.
        const C seed(0.4, 0.9);
        for (int i = 0; i < n; ++i) {
            C z = std::pow(seed, i);
            rootsC.push_back(z);
        }
        for (int it = 0; it < 200; ++it) {
            double maxDelta = 0.0;
            for (int i = 0; i < n; ++i) {
                C p = c[size_t(n)];
                for (int j = n - 1; j >= 0; --j) p = p * rootsC[size_t(i)] + c[size_t(j)];
                C den(1.0, 0.0);
                for (int j = 0; j < n; ++j)
                    if (j != i) den *= (rootsC[size_t(i)] - rootsC[size_t(j)]);
                if (std::abs(den) < 1e-30) continue;
                C delta = p / den;
                rootsC[size_t(i)] -= delta;
                maxDelta = std::max(maxDelta, std::abs(delta));
            }
            if (maxDelta < 1e-13) break;
        }
    }
    // Newton-Horner refinement.
    for (auto& z : rootsC) {
        for (int it = 0; it < 20; ++it) {
            C p = c[size_t(n)], dp(0.0, 0.0);
            for (int j = n - 1; j >= 0; --j) {
                dp = dp * z + p;
                p = p * z + c[size_t(j)];
            }
            if (std::abs(dp) < 1e-14) break;
            C delta = p / dp;
            z -= delta;
            if (std::abs(delta) < 1e-14 * (1.0 + std::abs(z))) break;
        }
    }
    // Clean tiny numerical noise and pair conjugate roots when the original
    // coefficients are real.
    double maxCoeff = 0.0;
    for (const auto& coeff : c) maxCoeff = std::max(maxCoeff, std::abs(coeff));
    bool realCoeffs = true;
    for (const auto& coeff : c)
        if (std::fabs(coeff.imag()) > 1e-12 * (1.0 + std::fabs(coeff.real()))) {
            realCoeffs = false;
            break;
        }
    if (realCoeffs) {
        for (auto& z : rootsC)
            if (std::fabs(z.imag()) <= 1e-7 * (1.0 + maxCoeff)) {
                z = C(z.real(), 0.0);
            }
    }
    roots.clear();
    for (const auto& z : rootsC) roots.push_back(numericComplexToEx(z));
    return true;
}

} // namespace

bool solveComplexPolynomial(const Ex& eq, const std::string& var,
                            std::vector<Ex>& roots, bool& exact) {
    exact = true;
    roots.clear();
    std::vector<Ex> coeffs;
    if (!ode::polyCoeffs(ode::expand(eq), var, coeffs)) return false;
    while (coeffs.size() > 1 && coeffs.back()->isZero()) coeffs.pop_back();
    const int degree = int(coeffs.size()) - 1;
    if (degree <= 0) return true;

    bool allNum = true;
    std::vector<Rational> rc;
    rc.reserve(coeffs.size());
    for (const auto& c : coeffs) {
        if (c && c->isNum()) rc.push_back(c->num);
        else { allNum = false; break; }
    }
    if (!allNum) {
        exact = false;
        if (!numericComplexRoots(coeffs, roots)) return false;
        return true;
    }

    // Pure power a*x^n + b = 0.
    bool purePower = true;
    for (int i = 1; i < degree; ++i)
        if (!rc[size_t(i)].isZero()) { purePower = false; break; }
    if (purePower) {
        roots = purePowerRootsComplex(rc.front(), rc.back(), degree);
        return true;
    }

    // Deflate rational roots to keep the remaining symbolic computation small.
    std::vector<Rational> work = rc;
    bool residualNeedsNumeric = false;
    while (int(work.size()) - 1 > 0) {
        const int deg = int(work.size()) - 1;
        if (deg == 1) {
            roots.push_back(ode::Num(-work[0] / work[1]));
            work.assign(1, work[1]);
            break;
        }
        if (deg == 2) {
            for (auto& r : quadraticRootsComplex(work[2], work[1], work[0]))
                roots.push_back(r);
            work.assign(1, work[2]);
            break;
        }
        // Look for rational roots via the existing exact solver on this
        // reduced polynomial.  A clean rational root is preferred over a
        // trigonometric cubic closed form even at degree three.
        Ex current = polyRationalToExpr(work, var);
        std::vector<Ex> cands;
        try { cands = ode::solvePoly(current, var, deg); } catch (...) { cands.clear(); }
        bool divided = false;
        for (const auto& cand : cands) {
            if (!cand || !cand->isNum()) continue;
            std::vector<Rational> q;
            if (syntheticDivide(work, cand->num, q)) {
                roots.push_back(cand);
                work = q;
                divided = true;
                break;
            }
        }
        if (divided) continue;
        if (deg == 3) {
            for (auto& r : cubicRootsComplex(work[3], work[2], work[1], work[0]))
                roots.push_back(r);
            work.assign(1, work[3]);
            break;
        }
        if (deg == 4 && work[3].isZero() && work[1].isZero()) {
            // Biquadratic: solve in y = x^2.
            std::vector<Ex> ys = quadraticRootsComplex(work[4], work[2], work[0]);
            bool allRealYs = true;
            std::vector<Ex> derived;
            for (const auto& y : ys) {
                if (!y || !y->isNum()) { allRealYs = false; break; }
                const Rational yr = y->num;
                if (yr.n >= 0) {
                    Ex s = ode::simplifyStrong(ode::Pow(ode::Num(yr), ode::Num(Rational(1, 2))));
                    derived.push_back(s);
                    derived.push_back(ode::simplifyStrong(ode::Mul(ode::Num(-1), s)));
                } else {
                    Ex s = ode::simplifyStrong(ode::Mul(
                        ode::Sym("i"),
                        ode::Pow(ode::Num(-yr), ode::Num(Rational(1, 2)))));
                    derived.push_back(s);
                    derived.push_back(ode::simplifyStrong(ode::Mul(ode::Num(-1), s)));
                }
            }
            if (allRealYs) {
                for (auto& r : derived) roots.push_back(r);
                work.assign(1, work[4]);
                break;
            }
        }
        residualNeedsNumeric = true;
        break;
    }
    if (residualNeedsNumeric && int(work.size()) - 1 > 0) {
        std::vector<Ex> numericRoots;
        std::vector<Ex> residualCoeffs;
        residualCoeffs.reserve(work.size());
        for (const auto& r : work) residualCoeffs.push_back(ode::Num(r));
        if (!numericComplexRoots(residualCoeffs, numericRoots)) return false;
        for (auto& r : numericRoots) roots.push_back(r);
        exact = false;
    }
    return true;
}

} // namespace solveset_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
