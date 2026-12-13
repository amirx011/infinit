// Fragment of solveset.cpp — compiled in the same translation unit and
// anonymous namespace, so internal linkage and behavior are unchanged.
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
