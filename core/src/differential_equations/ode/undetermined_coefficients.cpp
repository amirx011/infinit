// infinit — ordinary differential equation solver: undetermined coefficients implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// L_k[g] where L = sum a_j D^j and y = e^(k x) g. This avoids carrying the
// exponential through every derivative.
Ex shiftedOperator(const std::vector<Ex>& a, const Ex& k, const Ex& g,
                          const std::string& x) {
    Ex total = Num(0);
    for (int j = 0; j < (int)a.size(); ++j) {
        if (!a[j] || a[j]->isZero()) continue;
        Ex inner = Num(0);
        for (int i = 0; i <= j; ++i) {
            Ex term = Mul(Num(binomialSmall(j, i)), intPow(k, j - i), diffN(g, x, i));
            inner = Add(inner, term);
        }
        total = Add(total, Mul(a[j], inner));
    }
    return simplify(expand(total));
}

// Multiplicity of k + i b as a root of the characteristic polynomial. The
// inputs are rational, so a numeric probe only has to decide which derivative
// is the first non-zero one.
int characteristicMultiplicity(const std::vector<Ex>& a, const Ex& k, const Ex& b) {
    const int n = (int)a.size() - 1;
    if (n < 1 || !k->isNum() || !b->isNum()) return 0;
    const std::complex<double> z(k->num.toDouble(), b->num.toDouble());
    std::vector<double> c(n + 1, 0.0);
    for (int i = 0; i <= n; ++i) c[i] = a[i]->isNum() ? a[i]->num.toDouble() : 0.0;
    for (int j = 0; j <= n; ++j) {
        std::complex<double> val(0.0, 0.0);
        double scale = 0.0;
        for (int m = j; m <= n; ++m) {
            double fact = 1.0;
            for (int q = 0; q < j; ++q) fact *= (double)(m - q);
            std::complex<double> term = c[m] * fact * std::pow(z, m - j);
            val += term;
            scale += std::abs(term);
        }
        if (std::abs(val) > 1e-8 * (1.0 + scale)) return j;
    }
    return n + 1;
}

// Split a forcing term into e^(k x) * poly(x) * cos/sin(b x). Anything that is
// not of this shape is reported as unsupported so the caller can explain it.
bool decomposeForcingTerm(const Ex& term, const std::string& x,
                                 Ex& k, Ex& b, int& trig, Ex& poly) {
    Ex t = expand(term);
    std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
    Rational ksum(0);
    bool haveExp = false, haveTrig = false;
    std::vector<Ex> polyFacs;
    b = Num(0);
    trig = 0;
    for (auto& f : facs) {
        if (f->isFunc("exp") && f->args.size() == 1) {
            Ex arg = expand(f->args[0]);
            std::vector<Ex> ac;
            if (!polyCoeffs(arg, x, ac) || ac.size() > 2) return false;
            Rational c0(0), c1(0);
            if (!ac[0]->isNum()) return false;
            c0 = ac[0]->num;
            if (ac.size() == 2) {
                if (!ac[1]->isNum()) return false;
                c1 = ac[1]->num;
            }
            if (!c0.isZero()) return false; // e^(k x + const) is not supported
            ksum = ksum + c1;
            haveExp = true;
            continue;
        }
        if ((f->isFunc("sin") || f->isFunc("cos")) && f->args.size() == 1) {
            if (haveTrig) return false;
            Ex arg = expand(f->args[0]);
            std::vector<Ex> ac;
            if (!polyCoeffs(arg, x, ac) || ac.size() > 2) return false;
            Rational c0(0), c1(0);
            if (!ac[0]->isNum()) return false;
            c0 = ac[0]->num;
            if (ac.size() == 2) {
                if (!ac[1]->isNum()) return false;
                c1 = ac[1]->num;
            }
            if (!c0.isZero() || c1.isZero()) return false;
            b = Num(c1);
            trig = f->isFunc("cos") ? 1 : 2;
            haveTrig = true;
            continue;
        }
        polyFacs.push_back(f);
    }
    if (haveExp) k = Num(ksum);
    else k = Num(0);
    if (polyFacs.empty()) poly = Num(1);
    else if (polyFacs.size() == 1) poly = polyFacs[0];
    else poly = Mul(polyFacs);
    poly = expand(poly);
    std::vector<Ex> pc;
    if (!polyCoeffs(poly, x, pc)) return false;
    for (auto& c : pc) if (!c->isNum()) return false;
    return true;
}

bool extractTrigCoeffs(const Ex& h, const std::string& x, const Ex& b, int maxDeg,
                              std::vector<Ex>& cc, std::vector<Ex>& ss) {
    Ex C = Sym("__C"), S = Sym("__S");
    Ex X = Sym(x);
    Ex sub = substituteSubexpr(h, Fn("cos", {Mul(b, X)}), C);
    sub = substituteSubexpr(sub, Fn("sin", {Mul(b, X)}), S);
    sub = expand(sub);
    std::vector<Ex> pc;
    if (!polyCoeffs(sub, x, pc) || (int)pc.size() > maxDeg + 1) return false;
    cc.assign(maxDeg + 1, Num(0));
    ss.assign(maxDeg + 1, Num(0));
    for (int p = 0; p < (int)pc.size(); ++p) {
        Ex e = expand(pc[p]);
        Ex c0 = simplify(substitute(substitute(e, "__C", Num(1)), "__S", Num(0)));
        Ex c1 = simplify(substitute(substitute(e, "__C", Num(0)), "__S", Num(1)));
        if (dependsOn(c0, "__C") || dependsOn(c0, "__S") ||
            dependsOn(c1, "__C") || dependsOn(c1, "__S")) return false;
        cc[p] = c0;
        ss[p] = c1;
    }
    return true;
}

Ex particularForTerm(const std::vector<Ex>& a, const Ex& k, const Ex& b, int trig,
                            const Ex& poly, const std::string& x, Builder& bld, bool en) {
    std::vector<Ex> pc;
    if (!polyCoeffs(poly, x, pc) || pc.empty()) return nullptr;
    for (auto& c : pc) if (!c->isNum()) return nullptr;
    const int d = (int)pc.size() - 1;
    const int s = characteristicMultiplicity(a, k, b);
    if (s < 0 || s > (int)a.size()) return nullptr;
    const int maxDeg = s + d;
    Ex X = Sym(x);
    Ex trigArg = Mul(b, X);

    const Ex expFactor = k->isZero() ? Num(1) : expOf(Mul(k, X));
    // `e^(1·x)` reads worse than `e^x`, so fold the unit exponent.
    std::string expLabel;
    if (!k->isZero()) {
        const std::string arg = toPretty(Mul(k, X));
        expLabel = (arg == "x" ? "e^x" : "e^(" + arg + ")") + "*";
    }
    std::vector<Ex> basis;
    std::vector<std::string> labels;
    // The unknowns of the ansatz are named A1, A2, ... so the coefficient
    // system printed later can refer to the same letters and never collides
    // with the integration constants C, C2.
    auto powerText = [](int j) {
        if (j == 0) return std::string();
        if (j == 1) return std::string("x");
        return "x^" + std::to_string(j);
    };
    auto coefName = [](int i) { return "A" + std::to_string(i + 1); };
    for (int j = s; j <= s + d; ++j) {
        Ex xj = Pow(X, Num(j));
        const std::string pw = powerText(j);
        const std::string mult = pw.empty() ? "" : "*" + pw;
        if (b->isZero()) {
            basis.push_back(xj);
            labels.push_back(expLabel + coefName((int)labels.size()) + mult);
        } else {
            basis.push_back(Mul(xj, Fn("cos", {trigArg})));
            labels.push_back(expLabel + coefName((int)labels.size()) + mult +
                             "*cos(" + toPretty(trigArg) + ")");
            basis.push_back(Mul(xj, Fn("sin", {trigArg})));
            labels.push_back(expLabel + coefName((int)labels.size()) + mult +
                             "*sin(" + toPretty(trigArg) + ")");
        }
    }
    if (basis.empty()) return nullptr;
    const int ncol = (int)basis.size();
    const int nrow = b->isZero() ? (maxDeg + 1) : (2 * (maxDeg + 1));
    std::vector<std::vector<Ex>> M(nrow, std::vector<Ex>(ncol, Num(0)));
    std::vector<Ex> rhs(nrow, Num(0));

    for (int col = 0; col < ncol; ++col) {
        Ex h = shiftedOperator(a, k, basis[col], x);
        if (b->isZero()) {
            std::vector<Ex> hc;
            if (!polyCoeffs(h, x, hc)) return nullptr;
            for (int p = 0; p < (int)hc.size() && p <= maxDeg; ++p) M[p][col] = hc[p];
        } else {
            std::vector<Ex> cc, ss;
            if (!extractTrigCoeffs(h, x, b, maxDeg, cc, ss)) return nullptr;
            for (int p = 0; p <= maxDeg; ++p) {
                M[p][col] = cc[p];
                M[maxDeg + 1 + p][col] = ss[p];
            }
        }
    }
    for (int p = 0; p <= d; ++p) {
        if (b->isZero()) {
            rhs[p] = pc[p];
        } else if (trig == 1) {
            rhs[p] = pc[p];
        } else {
            rhs[maxDeg + 1 + p] = pc[p];
        }
    }

    std::vector<Ex> coef;
    if (!solveRationalSystem(M, rhs, coef)) return nullptr;
    Ex part = Num(0);
    for (int i = 0; i < ncol; ++i) part = Add(part, Mul(coef[i], expFactor, basis[i]));
    part = simplify(expand(part));

    std::string ansatz = "y_p = ";
    for (int i = 0; i < ncol; ++i) {
        if (i) ansatz += " + ";
        ansatz += (i < (int)labels.size() ? labels[i] : "term");
    }
    bld.step("ode.t.forcing_ansatz", poly, "ode.n.forcing_ansatz",
             pjson({{"mult", std::to_string(s)}, {"ansatz", ansatz}}));

    // Write the coefficient system that matching like terms produces, then its
    // solution.  Without these two steps the reader only sees the ansatz and
    // the finished particular solution, with no way to check the arithmetic.
    auto coefficientText = [](const Ex& c) {
        return c->isNum() ? rationalToString(c->num) : toPlain(c);
    };
    std::string equations;
    for (int r = 0; r < nrow; ++r) {
        std::string row;
        bool any = false;
        for (int j = 0; j < ncol; ++j) {
            Ex c = simplify(M[r][j]);
            if (c->isZero()) continue;
            const std::string cs = coefficientText(c);
            std::string term;
            const std::string name = "A" + std::to_string(j + 1);
            if (cs == "1") term = name;
            else if (cs == "-1") term = "-" + name;
            else term = cs + "*" + name;
            if (any) {
                if (term[0] == '-') {
                    row += " - " + term.substr(1);
                } else {
                    row += " + " + term;
                }
            } else {
                row += term;
            }
            any = true;
        }
        if (!any) continue;
        row += " = " + coefficientText(simplify(rhs[r]));
        if (!equations.empty()) equations += ",  ";
        equations += row;
    }
    if (!equations.empty())
        bld.step("step.title.write_the_system", Sym(equations),
                 "step.note.solve_the_linear_system_for_the_constants");

    std::string values;
    for (int i = 0; i < ncol; ++i) {
        if (i) values += ",  ";
        values += "A" + std::to_string(i + 1) + " = " + coefficientText(coef[i]);
    }
    bld.step("ode.t.solve_coefficients", Sym(values), "ode.n.solve_coefficients");
    bld.step("step.title.particular_solution", part);
    return part;
}

// cosh and sinh are exponential combinations; expanding them first lets the
// undetermined-coefficient solver treat forcings such as cosh(2x).
Ex expandHyperbolic(const Ex& a) {
    if (!a) return a;
    if (a->isFunc() && a->args.size() == 1) {
        Ex u = expandHyperbolic(a->args[0]);
        if (a->name == "cosh")
            return Mul(Num(Rational(1, 2)),
                       Add(Fn("exp", {u}), Fn("exp", {Mul(Num(-1), u)})));
        if (a->name == "sinh")
            return Mul(Num(Rational(1, 2)),
                       Add(Fn("exp", {u}), Mul(Num(-1), Fn("exp", {Mul(Num(-1), u)}))));
        return Fn(a->name, {u});
    }
    if (a->args.empty()) return a;
    std::vector<Ex> v;
    for (auto& c : a->args) v.push_back(expandHyperbolic(c));
    switch (a->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(a->name, v);
        default: return a;
    }
}

// cos^2, sin^2, cos^3, sin^3 and sin*cos are products of sines and cosines,
// so the right-hand side is eligible for undetermined coefficients; the trial
// form only understands single-frequency terms, so reduce the powers first.
Ex reduceTrigPowers(const Ex& a) {
    if (!a) return a;
    if (a->kind == Kind::Pow && a->args.size() == 2 && a->args[1]->isNum() &&
        a->args[1]->num.isInt()) {
        Ex base = reduceTrigPowers(a->args[0]);
        const int n = (int)a->args[1]->num.n;
        if (base->isFunc() && base->args.size() == 1 &&
            (base->name == "sin" || base->name == "cos") && (n == 2 || n == 3)) {
            const Ex u = base->args[0];
            const Ex twoU = Mul(Num(2), u);
            if (base->name == "cos" && n == 2)
                return Add(Num(Rational(1, 2)),
                           Mul(Num(Rational(1, 2)), Fn("cos", {twoU})));
            if (base->name == "sin" && n == 2)
                return Add(Num(Rational(1, 2)),
                           Mul(Num(Rational(-1, 2)), Fn("cos", {twoU})));
            if (base->name == "cos" && n == 3)
                return Add(Mul(Num(Rational(3, 4)), Fn("cos", {u})),
                           Mul(Num(Rational(1, 4)),
                               Fn("cos", {Mul(Num(3), u)})));
            if (base->name == "sin" && n == 3)
                return Add(Mul(Num(Rational(3, 4)), Fn("sin", {u})),
                           Mul(Num(Rational(-1, 4)),
                               Fn("sin", {Mul(Num(3), u)})));
        }
        return Pow(base, a->args[1]);
    }
    if (a->kind == Kind::Mul) {
        std::vector<Ex> facs;
        facs.reserve(a->args.size());
        for (auto& c : a->args) facs.push_back(reduceTrigPowers(c));
        for (size_t i = 0; i < facs.size(); ++i) {
            if (!facs[i]->isFunc() || facs[i]->args.size() != 1) continue;
            for (size_t j = i + 1; j < facs.size(); ++j) {
                if (!facs[j]->isFunc() || facs[j]->args.size() != 1) continue;
                const Ex& l = facs[i];
                const Ex& r = facs[j];
                const bool sinCos =
                    (l->name == "sin" && r->name == "cos") ||
                    (l->name == "cos" && r->name == "sin");
                if (sinCos && toPlain(l->args[0]) == toPlain(r->args[0])) {
                    std::vector<Ex> rest;
                    for (size_t k = 0; k < facs.size(); ++k)
                        if (k != i && k != j) rest.push_back(facs[k]);
                    rest.push_back(Mul(Num(Rational(1, 2)),
                                       Fn("sin", {Mul(Num(2), l->args[0])})));
                    return reduceTrigPowers(Mul(rest));
                }
            }
        }
        return Mul(facs);
    }
    if (a->args.empty()) return a;
    std::vector<Ex> v;
    for (auto& c : a->args) v.push_back(reduceTrigPowers(c));
    switch (a->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(a->name, v);
        default: return a;
    }
}

Ex particularSolution(const std::vector<Ex>& a, const Ex& rhs, const std::string& x,
                             Builder& b, bool en) {
    Ex expanded = expand(reduceTrigPowers(expandHyperbolic(rhs)));
    std::vector<Ex> terms = expanded->isAdd() ? expanded->args : std::vector<Ex>{expanded};
    Ex total = Num(0);
    for (auto& term : terms) {
        if (term->isZero()) continue;
        Ex k, bb, poly;
        int trig = 0;
        if (!decomposeForcingTerm(term, x, k, bb, trig, poly)) return nullptr;
        Ex part = particularForTerm(a, k, bb, trig, poly, x, b, en);
        if (!part) return nullptr;
        total = Add(total, part);
    }
    return simplify(expand(total));
}

// Order reduction is the first match for equations that miss y (or x), even
// when they are also linear with constant coefficients.  In that case the
// reader can use a direct method; say so, but only while the direct method is
// not longer than the reduction that was actually used.
void suggestDirectMethod(Builder& b, const Ex& F, int order) {
    if (order < 2) return;
    std::vector<Ex> a;
    Ex rhs;
    if (!extractLinearODE(F, b.y, b.x, a, rhs)) return;
    if (!rhs || rhs->isZero()) return;
    if (a.empty()) return;
    for (auto& c : a)
        if (!c || !c->isNum()) return;
    if (a.back()->isZero()) return;

    Ex expanded = expand(expandHyperbolic(rhs));
    std::vector<Ex> terms =
        expanded->isAdd() ? expanded->args : std::vector<Ex>{expanded};
    bool undetermined = order <= 3;
    for (auto& term : terms) {
        Ex k, bb, poly;
        int trig = 0;
        if (!decomposeForcingTerm(term, b.x, k, bb, trig, poly)) {
            undetermined = false;
            break;
        }
        std::vector<Ex> pc;
        if (!polyCoeffs(poly, b.x, pc) || pc.size() > 5) undetermined = false;
    }
    if (undetermined) {
        b.warn("ode.w.alt_undetermined");
    } else if (order == 2) {
        // Variation of parameters handles any continuous forcing, but for a
        // third-order equation the Wronskian and the three integrals are
        // usually longer than the reduction, so only mention it for order 2.
        b.warn("ode.w.alt_variation");
    }
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
