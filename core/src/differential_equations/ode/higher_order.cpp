// infinit — ordinary differential equation solver: higher_order implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- higher order
// True when e contains any derivative of y with respect to x.  dependsOn()
// deliberately treats y′ as an independent jet variable, so a nonlinear term
// such as (y′)² would otherwise be mistaken for a forcing term.
bool containsDerivOf(const Ex& e, const std::string& y, const std::string& x) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(y) && e->args[1]->isSym(x))
        return true;
    for (auto& c : e->args) if (containsDerivOf(c, y, x)) return true;
    return false;
}

bool extractLinearODE(const Ex& F, const std::string& y, const std::string& x,
                             std::vector<Ex>& a, Ex& rhs) {
    Ex e = expand(F);
    std::vector<Ex> terms = e->isAdd() ? e->args : std::vector<Ex>{e};
    a.clear();
    rhs = Num(0);
    for (auto& t : terms) {
        // find exactly one y-related factor
        std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
        int order = -1;
        Ex coef = Num(1);
        bool bad = false;
        for (auto& f : facs) {
            if (isDeriv(f) && f->args[0]->isSym(y) && f->args[1]->isSym(x)) {
                if (order != -1) { bad = true; break; }
                order = derivOrder(f);
                if (order < 1 || order > 8) { bad = true; break; }
                continue;
            }
            if (f->isSym(y)) {
                if (order != -1) { bad = true; break; }
                order = 0;
                continue;
            }
            if (!dependsOn(f, y) && !containsDerivOf(f, y, x)) {
                coef = Mul(coef, f);
                continue;
            }
            bad = true;
            break;
        }
        if (bad) return false;
        if (order == -1) {
            if (dependsOn(coef, y) || containsDerivOf(coef, y, x)) return false;
            rhs = Add(rhs, Mul(Num(-1), coef));
            continue;
        }
        if ((int)a.size() <= order) a.resize(order + 1, Num(0));
        a[order] = Add(a[order], coef);
    }
    if (a.empty()) return false;
    while (a.size() > 1 && a.back()->isZero()) a.pop_back();
    return true;
}

Ex constCoeffSolution(const std::vector<Ex>& a, const std::string& x, Builder& b,
                              bool emitGeneral) {
    int n = (int)a.size() - 1;
    if (n < 1) return nullptr;
    for (auto& c : a) if (!c->isNum()) return nullptr;
    Poly ch;
    for (auto& c : a) ch.c.push_back(c->num);
    // characteristic polynomial in r
    Ex charExpr = polyToExpr(ch, "r");
    std::vector<Factor> facs;
    if (!factorPolynomial(ch, facs)) {
        // fall back: rational roots only
        facs.clear();
    }
    // build roots with multiplicity
    struct Root { Ex re, im; int mult; bool cplx; };
    std::vector<Root> roots;
    for (auto& f : facs) {
        if (f.p.deg() == 1) {
            Rational r = -f.p.c[0] / f.p.c[1];
            roots.push_back({Num(r), Num(0), f.mult, false});
        } else if (f.p.deg() == 2) {
            const Rational a2 = f.p.c[2], b1 = f.p.c[1], c0 = f.p.c[0];
            const Rational disc = b1 * b1 - Rational(4) * a2 * c0;
            if (disc.isNeg()) {
                const Rational alpha = -b1 / (Rational(2) * a2);
                const Ex beta = simplify(Mul(
                    Sqrt(Num(-disc)),
                    Pow(Num(Rational(2) * a2.abs()), Num(-1))));
                roots.push_back({Num(alpha), beta, f.mult, true});
            } else if (disc.isZero()) {
                roots.push_back({Num(-b1 / (Rational(2) * a2)), Num(0),
                                 2 * f.mult, false});
            } else {
                const auto real = solveQuadraticExact(a2, b1, c0);
                for (const auto& root : real)
                    roots.push_back({root, Num(0), f.mult, false});
            }
        } else {
            return nullptr;
        }
    }
    Ex X = Sym(x);
    std::vector<Ex> terms;
    int ci = 1;
    for (auto& rr : roots) {
        for (int m = 0; m < rr.mult; ++m) {
            Ex polyFactor = Pow(X, Num(m));
            if (rr.cplx) {
                Ex alpha = rr.re, beta = rr.im;
                Ex env = expOf(Mul(alpha, X));
                Ex cs = Mul(Cst(ci++), polyFactor, env, Fn("cos", {Mul(beta, X)}));
                Ex sn = Mul(Cst(ci++), polyFactor, env, Fn("sin", {Mul(beta, X)}));
                terms.push_back(cs);
                terms.push_back(sn);
            } else {
                terms.push_back(Mul(Cst(ci++), polyFactor, expOf(Mul(rr.re, X))));
            }
        }
    }
    if (terms.empty()) return nullptr;
    Ex sol = Add(terms);

    std::string rootsMath;
    for (auto& rt : roots) {
        Ex term = rt.cplx ? Add({rt.re, Mul(rt.im, Sym("i"))}) : rt.re;
        if (!rootsMath.empty()) rootsMath += ", ";
        rootsMath += "r = " + toPretty(term);
        if (rt.mult > 1) rootsMath += " (" + std::to_string(rt.mult) + ")";
    }
    const bool singleComplex = roots.size() == 1 && roots[0].cplx;
    b.step("ode.t46", charExpr,
           singleComplex ? "ode.n.roots_complex" : "ode.n.roots_real",
           pjson({{"roots", rootsMath}}));
    if (emitGeneral) b.step("ode.t47", sol, "ode.n44");
    return sol;
}

// A basis of the homogeneous equation with constant coefficients, one entry
// per root of the characteristic polynomial (multiplicity included).
bool constCoeffBasis(const std::vector<Ex>& a, const std::string& x,
                            std::vector<Ex>& basis) {
    for (auto& c : a) if (!c->isNum()) return false;
    Poly ch;
    for (auto& c : a) ch.c.push_back(c->num);
    std::vector<Factor> facs;
    if (!factorPolynomial(ch, facs)) return false;
    struct Root { Ex re, im; int mult; bool cplx; };
    std::vector<Root> roots;
    for (auto& f : facs) {
        if (f.p.deg() == 1) {
            roots.push_back({Num(-f.p.c[0] / f.p.c[1]), Num(0), f.mult, false});
        } else if (f.p.deg() == 2) {
            const Rational a2 = f.p.c[2], b1 = f.p.c[1], c0 = f.p.c[0];
            const Rational disc = b1 * b1 - Rational(4) * a2 * c0;
            if (disc.isNeg()) {
                const Rational alpha = -b1 / (Rational(2) * a2);
                const Ex beta = simplify(Mul(
                    Sqrt(Num(-disc)),
                    Pow(Num(Rational(2) * a2.abs()), Num(-1))));
                roots.push_back({Num(alpha), beta, f.mult, true});
            } else if (disc.isZero()) {
                roots.push_back({Num(-b1 / (Rational(2) * a2)), Num(0),
                                 2 * f.mult, false});
            } else {
                for (const auto& root : solveQuadraticExact(a2, b1, c0))
                    roots.push_back({root, Num(0), f.mult, false});
            }
        } else {
            return false;
        }
    }
    Ex X = Sym(x);
    basis.clear();
    for (auto& rt : roots) {
        for (int m = 0; m < rt.mult; ++m) {
            Ex xm = m == 0 ? Num(1) : Pow(X, Num(m));
            if (rt.cplx) {
                Ex env = expOf(Mul(rt.re, X));
                Ex arg = Mul(rt.im, X);
                basis.push_back(simplify(Mul(xm, env, Fn("cos", {arg}))));
                basis.push_back(simplify(Mul(xm, env, Fn("sin", {arg}))));
            } else {
                basis.push_back(simplify(Mul(xm, expOf(Mul(rt.re, X)))));
            }
        }
    }
    return !basis.empty();
}

// ------------------------------------------------- non-homogeneous const coeff
// A small exact linear solver for the undetermined-coefficient systems. Every
// entry is a rational number, so Gaussian elimination stays exact.
bool solveRationalSystem(std::vector<std::vector<Ex>> M, std::vector<Ex> rhs,
                                std::vector<Ex>& out) {
    const int m = (int)M.size();
    if (m == 0 || M[0].empty()) return false;
    const int n = (int)M[0].size();
    for (int col = 0; col < n; ++col) {
        int piv = -1;
        for (int r = col; r < m; ++r) {
            if (M[r][col] && !simplify(M[r][col])->isZero()) { piv = r; break; }
        }
        if (piv < 0) return false; // rank deficient ansatz
        if (piv != col) {
            std::swap(M[piv], M[col]);
            std::swap(rhs[piv], rhs[col]);
        }
        Ex pv = simplify(M[col][col]);
        if (pv->isZero()) return false;
        for (int j = col; j < n; ++j) M[col][j] = simplify(Mul(M[col][j], Pow(pv, Num(-1))));
        rhs[col] = simplify(Mul(rhs[col], Pow(pv, Num(-1))));
        for (int r = 0; r < m; ++r) {
            if (r == col) continue;
            Ex f = simplify(M[r][col]);
            if (f->isZero()) continue;
            for (int j = col; j < n; ++j) M[r][j] = simplify(Add(M[r][j], Mul(Num(-1), f, M[col][j])));
            rhs[r] = simplify(Add(rhs[r], Mul(Num(-1), f, rhs[col])));
        }
    }
    for (int r = n; r < m; ++r) {
        if (!simplify(rhs[r])->isZero()) return false; // inconsistent overdetermined system
    }
    out.assign(n, Num(0));
    for (int i = 0; i < n; ++i) out[i] = simplify(rhs[i]);
    return true;
}

long long binomialSmall(int n, int k) {
    if (k < 0 || k > n) return 0;
    long long r = 1;
    for (int i = 1; i <= k; ++i) r = r * (n - k + i) / i;
    return r;
}

Ex intPow(const Ex& base, int e) {
    if (e == 0) return Num(1);
    return Pow(base, Num(e));
}

Ex diffN(const Ex& g, const std::string& x, int n) {
    Ex r = g;
    for (int i = 0; i < n; ++i) r = diff(r, x);
    return r;
}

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

// A short symbol that does not occur in F, used for the reduction variable.
// Identifiers beginning with an underscore confuse the implicit-product
// preprocessor, so only plain letters are considered.
std::string freshSymbol(const Ex& F) {
    std::vector<std::string> syms;
    collectSymbols(F, syms);
    for (const char* cand : {"p", "q", "r", "w", "u", "v", "s", "k"}) {
        bool used = false;
        for (auto& s : syms) if (s == cand) { used = true; break; }
        if (!used) return cand;
    }
    return "p";
}

// Highest derivative of y with respect to x that occurs in F.
int maxOrderOf(const Ex& F, const std::string& x) {
    int best = 0;
    std::function<void(const Ex&)> scan = [&](const Ex& e) {
        if (!e) return;
        if (isDeriv(e) && e->args.size() == 3 && e->args[1]->isSym(x))
            best = std::max(best, derivOrder(e));
        for (auto& c : e->args) scan(c);
    };
    scan(F);
    return best;
}

// y'' = p·dp/dy, y' = p, ... for the missing-independent-variable reduction.
// Only first and second derivatives are needed by the second-order method.
Ex reduceMissingX(const Ex& e, const std::string& y, const std::string& x,
                         const std::string& p, bool& ok) {
    if (!e) return e;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(y) && e->args[1]->isSym(x)) {
        const int k = derivOrder(e);
        if (k == 1) return Sym(p);
        if (k == 2) return Mul(Sym(p), Deriv(Sym(p), y, 1));
        ok = false;
        return e;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    for (auto& a : e->args) v.push_back(reduceMissingX(a, y, x, p, ok));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

// Autonomous second-order equation F(y'', y') = 0 that is quadratic in y''.
// Writing p = y' and q = y'' gives q = q(p); separating dx = dp/q and
// dy = p dp/q yields a parametric solution (x(p), y(p)).
bool solveAutonomousQuadratic(Builder& b, const Ex& F) {
    const std::string pName = freshSymbol(F);
    const std::string qName = pName == "q" ? "r" : "q";
    std::function<Ex(const Ex&)> toPQ = [&](const Ex& e) -> Ex {
        if (!e) return e;
        if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(b.y) &&
            e->args[1]->isSym(b.x)) {
            const int k = derivOrder(e);
            if (k == 2) return Sym(qName);
            if (k == 1) return Sym(pName);
            return e;
        }
        if (e->args.empty()) return e;
        std::vector<Ex> v;
        for (auto& a : e->args) v.push_back(toPQ(a));
        switch (e->kind) {
            case Kind::Add: return Add(v);
            case Kind::Mul: return Mul(v);
            case Kind::Pow: return Pow(v[0], v[1]);
            case Kind::Func: return Fn(e->name, v);
            default: return e;
        }
    };
    Ex G = toPQ(F);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), qName, cs) || cs.size() != 3) return false;
    Ex A = cs[2], B = cs[1], C = cs[0];
    for (const Ex* e : {&A, &B, &C}) {
        if (!*e) return false;
        if (dependsOn(*e, b.x) || dependsOn(*e, b.y) || dependsOn(*e, qName))
            return false;
    }
    if (!A || A->isZero()) return false;
    // When the linear term vanishes, q² = -C/A avoids the discriminant's
    // spurious √-1 factor and keeps the result on the real branch.
    if (B->isZero()) {
        Ex r2 = simplify(Mul(Num(-1), C, Pow(A, Num(-1))));
        if (!r2 || dependsOn(r2, b.x) || dependsOn(r2, b.y)) return false;
        Ex root2 = Sqrt(r2);
        for (int branch = 0; branch < 2; ++branch) {
            Ex qsol = branch == 0 ? root2 : Mul(Num(-1), root2);
            if (!qsol || qsol->isZero() || !dependsOn(qsol, pName)) continue;
            Ex xp = simplify(Add(integrate(Pow(qsol, Num(-1)), pName), Cst(1)));
            Ex yp = simplify(
                Add(integrate(Mul(Sym(pName), Pow(qsol, Num(-1))), pName), Cst(2)));
            if (hasUnevaluatedIntegral(xp) || hasUnevaluatedIntegral(yp)) continue;
            b.r.order = 2;
            b.step("ode.t.autonomous_quadratic", F, "ode.n.autonomous_quadratic");
            b.r.paramX = xp;
            b.r.paramY = yp;
            b.r.paramName = pName;
            b.r.ok = true;
            b.r.typeId = "reduction_missing_x";
            b.r.closedForm = true;
            b.r.normalized = F;
            b.r.checks.clear();
            return true;
        }
        return false;
    }
    Ex disc = simplify(Add(Pow(B, Num(2)), Mul(Num(-4), A, C)));
    if (!disc || dependsOn(disc, b.x) || dependsOn(disc, b.y)) return false;
    Ex root = Sqrt(disc);
    for (int branch = 0; branch < 2; ++branch) {
        Ex qsol = simplify(Mul(Add(Mul(Num(-1), B),
                                   branch == 0 ? root : Mul(Num(-1), root)),
                               Pow(Mul(Num(2), A), Num(-1))));
        if (!qsol || qsol->isZero()) continue;
        if (dependsOn(qsol, b.x) || dependsOn(qsol, b.y)) continue;
        if (!dependsOn(qsol, pName)) continue;
        Ex xp = simplify(Add(integrate(Pow(qsol, Num(-1)), pName), Cst(1)));
        Ex yp = simplify(
            Add(integrate(Mul(Sym(pName), Pow(qsol, Num(-1))), pName), Cst(2)));
        if (hasUnevaluatedIntegral(xp) || hasUnevaluatedIntegral(yp)) continue;
        b.r.order = 2;
        b.step("ode.t.autonomous_quadratic", F, "ode.n.autonomous_quadratic");
        b.r.paramX = xp;
        b.r.paramY = yp;
        b.r.paramName = pName;
        b.r.ok = true;
        b.r.typeId = "reduction_missing_x";
        b.r.closedForm = true;
        b.r.normalized = F;
        b.r.checks.clear();
        return true;
    }
    return false;
}

// y^(k) = p^(k-1) for the missing-dependent-variable reduction (p = y').
Ex reduceMissingY(const Ex& e, const std::string& y, const std::string& x,
                         const std::string& p) {
    if (!e) return e;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(y) && e->args[1]->isSym(x)) {
        const int k = derivOrder(e);
        if (k <= 1) return Sym(p);
        return Deriv(Sym(p), x, k - 1);
    }
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    for (auto& a : e->args) v.push_back(reduceMissingY(a, y, x, p));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

// ∫ dy/p(y) for the final step of the missing-x reduction.  The general
// integrator needs numeric quadratic coefficients, so a symbolic constant
// (the C from the p-equation) leaves forms such as 1/(y²+2C) unevaluated.
// Complete the square and return the elementary antiderivative in that case.
Ex integrateReciprocal(const Ex& p, const std::string& y) {
    Ex q = simplify(Pow(p, Num(-1)));
    bool closed = false;
    Ex direct = integrate(q, y, &closed);
    if (direct && !hasUnevaluatedIntegral(direct)) return direct;

    Ex coeff = Num(1), den = nullptr, expo = nullptr;
    Ex t = simplify(q);
    std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
    for (auto& f : facs) {
        if (f->isPow() && f->args[1]->isNum() && f->args[1]->num.isNeg() && !den) {
            den = f->args[0];
            expo = f->args[1];
        } else if (!dependsOn(f, y)) {
            coeff = Mul(coeff, f);
        } else {
            den = nullptr;
            break;
        }
    }
    if (!den) return direct;
    // sqrt(Q)^(-1) may survive simplification as Q^(-1/2).
    if (den->isPow() && den->args[1]->isNum() && den->args[1]->num == Rational(1, 2) &&
        expo->isNum() && expo->num == Rational(-1)) {
        den = den->args[0];
        expo = Num(Rational(-1, 2));
    }
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(den), y, cs) || cs.size() != 3) return direct;
    Ex A = cs[2], B = cs[1], C = cs[0];
    if (!A->isNum() || !B->isNum()) return direct;

    // den = A u^2 + K with u = y + B/(2A).
    Ex u = Add(Sym(y), Mul(B, Pow(Mul(Num(2), A), Num(-1))));
    Ex K = simplify(Add(C, Mul(Num(-1), Pow(B, Num(2)), Pow(Mul(Num(4), A), Num(-1)))));
    if (K->isZero()) {
        if (expo->isNum() && expo->num == Rational(-1))
            return simplify(Mul(Num(-1), coeff, Pow(A, Num(-1)), Pow(u, Num(-1))));
        if (expo->isNum() && expo->num == Rational(-1, 2))
            return simplify(Mul(coeff, Pow(Sqrt(A), Num(-1)),
                                Fn("ln", {Fn("abs", {u})})));
        return direct;
    }
    const bool negA = A->isNum() && A->num.isNeg();
    const bool negK = K->isNum() && K->num.isNeg();
    // ∫ du/(K + A u²): the coefficient carries the sign of A, and the
    // antiderivative switches from atan to artanh when A and K differ in sign.
    if (expo->isNum() && expo->num == Rational(-1)) {
        if (K->isNum() && (negA != negK)) {
            Ex out = Mul(coeff, negA ? Num(1) : Num(-1), Pow(Sqrt(Mul(Num(-1), A, K)), Num(-1)),
                         Fn("atanh", {Mul(u, Sqrt(Mul(Num(-1), A, Pow(K, Num(-1)))))}));
            return simplify(out);
        }
        // K is symbolic: present the branch where K has the sign of A, which
        // keeps the square root real.  The other sign is obtained by
        // analytically continuing the arbitrary constant.
        Ex out = Mul(coeff, negA ? Num(-1) : Num(1), Pow(Sqrt(Mul(A, K)), Num(-1)),
                     Fn("atan", {Mul(u, Sqrt(Mul(A, Pow(K, Num(-1)))))}));
        return simplify(out);
    }
    if (expo->isNum() && expo->num == Rational(-1, 2)) {
        if (negA) {
            // ∫ du/√(K − |A|u²) = asin(u√(|A|/K))/√|A| (K > 0 branch).
            Ex out = Mul(coeff, Pow(Sqrt(Mul(Num(-1), A)), Num(-1)),
                         Fn("asin", {Mul(u, Sqrt(Mul(Num(-1), A, Pow(K, Num(-1)))))}));
            return simplify(out);
        }
        if (K->isNum() && negK) {
            // ∫ du/√(A u² − |K|) = arcosh(u√(A/|K|))/√A.
            Ex out = Mul(coeff, Pow(Sqrt(A), Num(-1)),
                         Fn("acosh", {Mul(u, Sqrt(Mul(A, Pow(Mul(Num(-1), K), Num(-1)))))}));
            return simplify(out);
        }
        Ex out = Mul(coeff, Pow(Sqrt(A), Num(-1)),
                     Fn("asinh", {Mul(u, Sqrt(Mul(A, Pow(K, Num(-1)))))}));
        return simplify(out);
    }
    return direct;
}

// Isolate p from an implicit relation u(y,p) = C, including the quadratic
// energy relations produced by p·dp/dy = f(y).
Ex isolatePFromRelation(const Ex& u, const std::string& indep, const std::string& p) {
    Ex lin = tryExplicit(Add(u, Mul(Num(-1), Cst(1))), indep, p);
    if (lin) return lin;
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(u), p, cs) || cs.size() != 3) return nullptr;
    Ex A = cs[2], B = cs[1], C0 = cs[0];
    if (!A || A->isZero()) return nullptr;
    Ex C1 = Add(C0, Mul(Num(-1), Cst(1)));
    Ex disc = simplify(Add(Pow(B, Num(2)), Mul(Num(-4), A, C1)));
    Ex sq = Sqrt(disc);
    return simplify(Mul(Add(Mul(Num(-1), B), sq), Num(Rational(1, 2)), Pow(A, Num(-1))));
}

bool solveMissingDependent(Builder& b, const Ex& F, int order) {
    const std::string pName = freshSymbol(F);
    Ex G = reduceMissingY(F, b.y, b.x, pName);
    // If nothing was substituted the dependent variable is not the base of any
    // derivative in F.  The recursive call would see the same equation with the
    // same shape and never terminate, so refuse instead.
    if (toPlain(G) == toPlain(F)) {
        b.fail("ode.f16");
        return true;
    }
    // If only the highest derivative occurs, this is plain repeated
    // integration y^(n) = f(x); keep the established type id for that case.
    bool onlyHighest = true;
    std::function<void(const Ex&)> scan = [&](const Ex& e) {
        if (!e) return;
        if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(b.y) &&
            e->args[1]->isSym(b.x) && derivOrder(e) < order)
            onlyHighest = false;
        for (auto& c : e->args) scan(c);
    };
    scan(F);
    const std::string typeId = onlyHighest ? "direct_integration" : "reduction_missing_y";

    // y^(n) = f(x): repeated quadrature is clearer than a p-substitution.
    if (onlyHighest) {
        std::vector<Ex> a;
        Ex rhs;
        if (extractLinearODE(F, b.y, b.x, a, rhs)) {
            const int n = (int)a.size() - 1;
            if (n == order && n >= 1 && !a[n]->isZero()) {
                Ex f = simplify(Mul(rhs, Pow(a[n], Num(-1))));
                b.step("ode.t48", F, "ode.n45", pjson({{"n0", std::to_string(n)}, {"n1", std::to_string(n)}}));
                Ex cur = f;
                for (int k = 1; k <= n; ++k) {
                    cur = integrate(cur, b.x);
                    cur = Add(cur, Cst(k));
                    cur = expand(cur);
                    const std::string cname = k == 1 ? "C" : "C" + std::to_string(k);
                    b.step("ode.t49", cur, "ode.n46", pjson({{"t0", std::to_string(k)}, {"n0", cname}}));
                }
                setSolution(b.r, typeId, cur, true, cur);
                b.r.normalized = F;
                b.r.checks.clear();
                verifyExplicit(b.r, F, cur, b.x, b.y, b.en);
                return true;
            }
        }
    }

    b.step("ode.t50", F, "ode.n47", pjson({{"n0", std::to_string(order)}}));
    b.step("ode.t51", G, "ode.n48", pjson({{"t0", pName}, {"n0", pName}, {"n1", pName}, {"n2", pName}, {"n3", pName}, {"n4", pName}}));

    OdeOptions o = b.opt;
    o.x = b.x;
    o.y = pName;
    o.particular.clear();
    o.simplifyAttempts = 0;
    Result rr;
    try {
        rr = solveODE(toPlain(G) + " = 0", o);
    } catch (...) {
        b.fail("ode.f1");
        return true;
    }
    if (rr.ok)
        b.text("ode.t52", "ode.n49", pjson({{"n0", pName}, {"n1", pName}}));
    for (auto& s : rr.steps) b.r.steps.push_back(s);
    if (!rr.ok) {
        b.fail("ode.f2", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }
    if (rr.numericOnly || (!rr.isExplicit && !rr.solution)) {
        b.fail("ode.f2", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }

    Ex pSol = rr.isExplicit ? rr.explicitY : nullptr;
    if (!pSol && rr.solution)
        pSol = tryExplicit(Add(rr.solution, Mul(Num(-1), Cst(1))), b.x, pName, true);
    if (!pSol) {
        Ex rel = substituteSubexpr(rr.solution, Sym(pName), Deriv(b.Y, b.x, 1));
        b.step("ode.t53", rel, "ode.n50", pjson({{"n0", pName}, {"n1", pName}}));
        setSolution(b.r, typeId, rel, false, nullptr);
        b.r.normalized = F;
        b.r.checks.clear();
        suggestDirectMethod(b, F, order);
        return true;
    }

    Ex y = Add(integrate(pSol, b.x), Cst(order));
    // Keep square roots over the whole radicand: simplify() may split
    // sqrt(-2(C+x)) into sqrt(-2)sqrt(C+x), which obscures the real domain.
    y = expand(y);
    b.step("ode.t54", y, "ode.n51", pjson({{"n0", pName}, {"n1", std::to_string(order)}}));
    setSolution(b.r, typeId, y, true, y);
    b.r.normalized = F;
    b.r.checks.clear();
    verifyExplicit(b.r, F, y, b.x, b.y, b.en);
    suggestDirectMethod(b, F, order);
    return true;
}


// Autonomous conservative equation y'' = f(y): multiply by y' and integrate
// once to the energy first integral E = y'^2/2 + V(y) = C1 with V' = -f.
// The general second integral is often non-elementary (y'' + y^3 = 0 has an
// elliptic integral), but the energy relation is exact and independently
// checkable: dE/dx = y' (y'' - f(y)) = 0.
bool solveConservativeSecondOrder(Builder& b, const Ex& F) {
    Ex marker = Sym("__q");
    Ex G = substituteSubexpr(F, Deriv(Sym(b.y), b.x, 2), marker);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2 ||
        cs[1]->isZero())
        return false;
    Ex rhs = simplify(expand(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1)))));
    if (!rhs) return false;
    const Ex velocity = Deriv(Sym(b.y), b.x, 1);
    Ex rhsV = substituteSubexpr(rhs, velocity, Sym("__v"));
    if (dependsOn(rhsV, b.x) || dependsOn(rhsV, "__v") ||
        dependsOn(rhsV, "__q"))
        return false;
    if (!dependsOn(rhsV, b.y)) return false;
    std::vector<std::string> rhsSyms;
    collectSymbols(rhsV, rhsSyms);
    for (const auto& name : rhsSyms)
        if (name != b.y) return false;

    // V(y) = - integral f(y) dy; reject when the quadrature is not elementary.
    Ex V = integrate(Mul(Num(-1), rhs), b.y);
    if (!V || hasUnevaluatedIntegral(V)) return false;
    V = simplify(V);
    Ex dV = simplify(diff(V, b.y));
    Ex symbolicResidual = simplify(expand(Add(rhs, dV)));
    const bool symbolicOk = symbolicResidual && symbolicResidual->isZero();
    if (!symbolicOk) return false;

    // Independent chain-rule check of the energy along the ODE.
    Ex yp = Deriv(Sym(b.y), b.x, 1);
    Ex energy = Add(Mul(Num(1), Pow(yp, Num(2)), Pow(Num(2), Num(-1))), V);
    Ex dEdx = simplify(expand(Add(Mul(yp, rhs), Mul(yp, dV))));
    const bool derivOk = dEdx && dEdx->isZero();

    // Numerical energy stability from a sample initial state (y(0)=1, y'(0)=0).
    bool numericOk = false;
    double drift = std::numeric_limits<double>::infinity();
    numeric::OdeNumOptions nopt;
    nopt.rtol = 1e-8;
    nopt.atol = 1e-10;
    nopt.denseOutput = false;
    nopt.events = false;
    numeric::OdeTrajectory traj;
    const bool integrated = numeric::integrateSymbolicRhs(
        rhs, b.x, b.y, 2, 0.0, {1.0, 0.0}, 1.0, traj, nopt);
    if (integrated && !traj.t.empty() && traj.t.size() == traj.y.size()) {
        bool evOk = false;
        const double v0 = evalReal(V, {{b.y, 1.0}}, &evOk);
        if (evOk && std::isfinite(v0)) {
            const double e0 = 0.5 * 0.0 * 0.0 + v0;
            double maxDrift = 0.0;
            bool allFinite = true;
            for (size_t i = 0; i < traj.t.size(); ++i) {
                if (traj.y[i].size() < 2) { allFinite = false; break; }
                bool ok = false;
                const double vi = evalReal(V, {{b.y, traj.y[i][0]}}, &ok);
                if (!ok || !std::isfinite(vi) ||
                    !std::isfinite(traj.y[i][1])) {
                    allFinite = false;
                    break;
                }
                const double e = 0.5 * traj.y[i][1] * traj.y[i][1] + vi;
                maxDrift = std::max(maxDrift, std::fabs(e - e0));
            }
            drift = maxDrift;
            numericOk = allFinite && std::isfinite(maxDrift) && maxDrift <= 1e-5;
        }
    }

    b.r.ok = true;
    b.r.order = 2;
    b.r.normalized = F;
    Ex relation = simplify(Add(energy, Mul(Num(-1), Cst(1))));
    setSolution(b.r, "reduction_missing_x", relation, false, nullptr);
    b.r.method = "energy_first_integral";
    b.r.steps.clear();
    b.step("ode.t.energy_first_integral", F, "ode.n.energy_first_integral",
           pjson({{"V", toPlain(V)}}));
    b.step("ode.t.energy_relation", relation, "ode.n.energy_relation");
    b.r.checks.clear();
    const bool energyOk = symbolicOk && derivOk && numericOk;
    addCheckKey(b.r, "ode.c_energy", energyOk,
                energyOk ? "ode.c_energy_ok"
                         : "ode.c_energy_numeric_fail",
                pjson({{"drift", std::to_string(drift)}}));
    if (integrated && !traj.t.empty()) {
        b.r.trajectoryX = traj.t;
        b.r.trajectoryY = traj.y;
        b.r.numericMethod = traj.method;
        b.r.numericSteps = traj.steps;
    }
    b.r.verified = energyOk;
    return true;
}

// Equations with no explicit x: substitute y′ = p(y), y″ = p·dp/dy.  Solve the
// resulting first-order equation for p(y), then separate dy/p(y) = dx.
bool solveMissingIndependentGeneric(Builder& b, const Ex& F, int order) {
    if (order != 2) {
        b.fail("ode.f3");
        return true;
    }
    const std::string pName = freshSymbol(F);
    bool reducible = true;
    Ex G = reduceMissingX(F, b.y, b.x, pName, reducible);
    if (!reducible) {
        b.fail("ode.f4");
        return true;
    }
    // Same guard as the missing-y reduction: an unchanged expression would be
    // handed back to the solver unchanged, forever.
    if (toPlain(G) == toPlain(F)) {
        b.fail("ode.f16");
        return true;
    }
    b.step("ode.t55", F, "ode.n52");
    b.step("ode.t56", G, "ode.n53", pjson({{"t0", pName}, {"n0", pName}, {"n1", pName}, {"n2", pName}, {"n3", pName}, {"n4", pName}, {"n5", pName}, {"n6", pName}}));

    OdeOptions o = b.opt;
    o.x = b.y;   // the reduced equation's independent variable is the old y
    o.y = pName;
    o.particular.clear();
    o.simplifyAttempts = 0;
    Result rr;
    try {
        rr = solveODE(toPlain(G) + " = 0", o);
    } catch (...) {
        b.fail("ode.f5", pjson({{"p0", pName}}));
        return true;
    }
    if (rr.ok)
        b.text("ode.t57", "ode.n54", pjson({{"n0", pName}, {"n1", pName}}));
    for (auto& s : rr.steps) b.r.steps.push_back(s);
    if (!rr.ok) {
        b.fail("ode.f6", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }
    if (rr.numericOnly || (!rr.isExplicit && !rr.solution)) {
        b.fail("ode.f6", pjson({{"p0", pName}, {"p1", rr.error}}));
        return true;
    }

    Ex pSol = rr.isExplicit ? rr.explicitY : nullptr;
    if (!pSol && rr.solution) pSol = isolatePFromRelation(rr.solution, b.y, pName);
    if (!pSol) {
        Ex rel = substituteSubexpr(rr.solution, Sym(pName), Deriv(b.Y, b.x, 1));
        b.step("ode.t58", rel, "ode.n55", pjson({{"n0", pName}, {"n1", pName}}));
        setSolution(b.r, "reduction_missing_x", rel, false, nullptr);
        b.r.normalized = F;
        b.r.checks.clear();
        return true;
    }
    b.step("ode.t59", pSol, "ode.n56", pjson({{"t0", pName}, {"n0", pName}}));

    // Separate: dy/p(y) = dx, then integrate both sides.
    Ex antider = integrateReciprocal(pSol, b.y);
    Ex relation = simplify(Add(antider, Mul(Num(-1), Sym(b.x)), Mul(Num(-1), Cst(2))));
    b.step("ode.t60", relation, "ode.n57", pjson({{"n0", pName}, {"n1", pName}}));
    Ex ysol = tryExplicit(relation, b.x, b.y);
    b.r.normalized = F;
    b.r.checks.clear();
    if (ysol) {
        b.step("ode.t61", ysol, "ode.n58");
        setSolution(b.r, "reduction_missing_x", ysol, true, ysol);
        verifyExplicit(b.r, F, ysol, b.x, b.y, b.en);
    } else {
        setSolution(b.r, "reduction_missing_x", relation, false, nullptr);
        // u(x,y) = 0 solves y' = p(y) when u_x + p(y) u_y = 0.
        Ex ux = simplify(diff(relation, b.x));
        Ex uy = simplify(diff(relation, b.y));
        Ex cond = simplify(Add(ux, Mul(pSol, uy)));
        std::vector<std::string> syms;
        collectSymbols(cond, syms);
        bool good = cond->isZero() || numericallyZero(cond, syms, 8, 1e-6);
        addCheckKey(b.r, "ode.c_implicit", good,
                    good ? "ode.c_implicit_ok" : "ode.c_implicit_fail");
    }
    suggestDirectMethod(b, F, order);
    return true;
}

// Prefer the generic p = y' reduction whenever it yields a verified, finite
// relation.  Autonomous conservative equations whose second integral is
// non-elementary (for example y'' + y^3 = 0) fall back to the exact energy
// first integral, which is still independently checkable.
bool solveMissingIndependent(Builder& b, const Ex& F, int order) {
    if (order != 2) {
        b.fail("ode.f3");
        return true;
    }
    if (solveAutonomousQuadratic(b, F)) return true;
    const Result before = b.r;
    const bool genericReturned = solveMissingIndependentGeneric(b, F, order);
    const Result generic = b.r;
    bool genericUsable = genericReturned && generic.ok && generic.solution &&
                         !hasUnevaluatedIntegral(generic.solution);
    for (const auto& c : generic.checks)
        if (!c.ok) genericUsable = false;
    if (genericUsable) return true;
    b.r = before;
    if (solveConservativeSecondOrder(b, F)) return true;
    b.r = generic;
    return genericReturned;
}

// Honest numeric fallback for a second-order equation with no supported closed
// form. The RHS is isolated as y'' = f(x, y, y') and the UI integrates it with
// RK4; no symbolic formula is fabricated.
bool tryNumericSecondOrder(Builder& b, const Ex& F) {
    if (maxOrderOf(F, b.x) != 2) return false;
    Ex marker = Sym("__q");
    Ex G = substituteSubexpr(F, Deriv(Sym(b.y), b.x, 2), marker);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2 || cs[1]->isZero()) return false;
    Ex rhs = simplify(expand(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1)))));
    Ex velocity = Sym("__v");
    Ex rhsV = substituteSubexpr(rhs, Deriv(Sym(b.y), b.x, 1), velocity);
    // Keep the fallback for autonomous equations. Variable-coefficient forms
    // such as Euler–Cauchy stay in the honest "unsupported" bucket instead of
    // being approximated by a trajectory that hides their exact structure.
    if (dependsOn(rhsV, b.x)) return false;

    b.r.ok = true;
    b.r.order = 2;
    b.r.normalized = F;
    // The symbolic attempt may have set a failure code before the numeric
    // fallback took over; a successful answer must not carry it.
    b.r.errorCode.clear();
    b.r.errorParams.clear();
    b.r.errorDetail.clear();
    b.r.typeId = "numeric_second_order";
    b.r.method = "runge_kutta";
    b.r.closedForm = false;
    b.r.verified = false;
    b.r.numericOnly = true;
    b.r.numericRhs = toPlain(rhs);
    b.r.numericNote = "ode.n.numeric_second_order";
    b.r.numericNoteParams = pjson({{"rhs", toPlain(rhs)}});
    b.r.steps.clear();
    b.step("ode.t62", F, "ode.n59");
    b.step("ode.t63", Add({Deriv(Sym(b.y), b.x, 1), Mul(Num(-1), velocity)}), "ode.n60");
    b.step("ode.t64", Sym(b.y), "ode.n61");
    addCheckKey(b.r, "ode.c11", true, "ode.c12");
    b.r.warnings.push_back("ode.w2");
    return true;
}

// ---------------------------------------------------------------- Cauchy–Euler
// A linear equation is Cauchy–Euler when, relative to the leading
// coefficient, every coefficient is a rational constant times a power of one
// affine base theta = x + tau.  The substitution theta = e^u turns it into a
// constant-coefficient equation; roots r of the characteristic polynomial map
// back to theta^r (and theta^r ln(theta) for repeated roots).
bool cauchyEulerBase(const std::vector<Ex>& a, int n, const std::string& x,
                            Ex& theta, Rational& tau, std::vector<Rational>& d) {
    if ((int)a.size() != n + 1 || n < 2) return false;
    if (!a[n] || a[n]->isZero()) return false;
    int j = -1;
    for (int k = 0; k <= n; ++k)
        if (a[k] && !a[k]->isZero()) { j = k; break; }
    if (j < 0 || j == n) return false;
    const int m = n - j;
    Ex ratio = simplify(Mul(a[n], Pow(a[j], Num(-1))));
    std::vector<Ex> cs;
    if (!ratio || !polyCoeffs(expand(ratio), x, cs)) return false;
    if ((int)cs.size() != m + 1) return false;
    for (auto& c : cs)
        if (!c->isNum()) return false;
    const Rational lead = cs[m]->num;
    if (lead.isZero()) return false;
    tau = Rational(0);
    if (m >= 1) tau = cs[m - 1]->num / (lead * Rational(m));
    Ex th = Add(Sym(x), Num(tau));
    // ratio must equal lead * (x + tau)^m exactly.
    if (!simplify(Add(expand(ratio), Mul(Num(-1), expand(Mul(Num(lead), Pow(th, Num(m)))))))->isZero())
        return false;

    // Read the reduced coefficients at theta = 1, where a_k(x0)/a_n(x0) is
    // exactly d_k/d_n.  Evaluating there avoids symbolic cancellation between
    // an expanded a_k and the factored power of theta.
    auto numericAt = [&](const Ex& e, const Rational& xv, Rational& out) -> bool {
        Ex v = simplify(substitute(e, x, Num(xv)));
        if (!v || !v->isNum()) return false;
        out = v->num;
        return true;
    };
    const Rational x0 = Rational(1) - tau;
    Rational an0;
    if (!numericAt(a[n], x0, an0) || an0.isZero()) return false;
    d.assign(n + 1, Rational(0));
    for (int k = 0; k <= n; ++k) {
        if (!a[k] || a[k]->isZero()) continue;
        Rational ak0;
        if (!numericAt(a[k], x0, ak0)) return false;
        d[k] = ak0 / an0;
    }
    if (d[n].isZero() || d[n] != Rational(1)) return false;

    // Confirm a_k = d_k theta^(k-n) a_n at a few nonzero theta values.  Every
    // quantity is an exact rational there, so this is a real check, not a
    // floating-point probe.
    for (const Rational& tv : {Rational(2), Rational(3), Rational(-1)}) {
        const Rational xv = tv - tau;
        Rational anv;
        if (!numericAt(a[n], xv, anv)) return false;
        for (int k = 0; k <= n; ++k) {
            Rational akv;
            if (!numericAt(a[k], xv, akv)) return false;
            Rational rhs = d[k] * anv;
            rhs = rhs * Rational(1);
            // multiply by tv^(k-n)
            if (k >= n) {
                for (int t = 0; t < k - n; ++t) rhs = rhs * tv;
            } else {
                for (int t = 0; t < n - k; ++t) rhs = rhs / tv;
            }
            if (akv != rhs) return false;
        }
    }
    theta = th;
    return true;
}

bool cauchyEulerCharPoly(const std::vector<Rational>& d, Poly& ch) {
    ch.c.assign(d.size(), Rational(0));
    for (int k = 0; k < (int)d.size(); ++k) {
        if (d[k].isZero()) continue;
        // falling factorial r(r-1)...(r-k+1)
        Poly ff;
        ff.c = {Rational(1)};
        for (int t = 0; t < k; ++t) {
            Poly nx;
            nx.c.assign(ff.c.size() + 1, Rational(0));
            for (size_t i = 0; i < ff.c.size(); ++i) {
                nx.c[i] = nx.c[i] + ff.c[i] * Rational(-t);
                nx.c[i + 1] = nx.c[i + 1] + ff.c[i];
            }
            ff = nx;
        }
        for (size_t i = 0; i < ff.c.size() && i < ch.c.size(); ++i)
            ch.c[i] = ch.c[i] + d[k] * ff.c[i];
    }
    ch.trim();
    return !ch.isZero();
}

bool cauchyEulerRoots(const Poly& ch, std::vector<CharRoot>& roots) {
    std::vector<Factor> facs;
    if (!factorPolynomial(ch, facs)) return false;
    for (auto& f : facs) {
        if (f.p.deg() == 1) {
            if (f.p.c[1].isZero()) return false;
            roots.push_back({Num(-f.p.c[0] / f.p.c[1]), Num(0), f.mult, false});
        } else if (f.p.deg() == 2) {
            const Rational a2 = f.p.c[2], b1 = f.p.c[1], c0 = f.p.c[0];
            const Rational disc = b1 * b1 - Rational(4) * a2 * c0;
            if (disc.isNeg()) {
                const Rational alpha = -b1 / (Rational(2) * a2);
                const Ex beta = simplify(Mul(
                    Sqrt(Num(-disc)),
                    Pow(Num(Rational(2) * a2.abs()), Num(-1))));
                roots.push_back({Num(alpha), beta, f.mult, true});
            } else if (disc.isZero()) {
                roots.push_back({Num(-b1 / (Rational(2) * a2)), Num(0),
                                 2 * f.mult, false});
            } else {
                for (const auto& root : solveQuadraticExact(a2, b1, c0))
                    roots.push_back({root, Num(0), f.mult, false});
            }
        } else {
            return false;
        }
    }
    return !roots.empty();
}

// Fundamental solutions in theta.  Real root r: theta^r; multiplicity adds
// ln(theta) factors.  Complex pair a +/- ib: theta^a cos(b ln theta) and
// theta^a sin(b ln theta).
void cauchyEulerBasis(const std::vector<CharRoot>& roots, const Ex& theta,
                             std::vector<Ex>& basis) {
    const Ex logTheta = Fn("ln", {theta});
    for (auto& rt : roots) {
        for (int m = 0; m < rt.mult; ++m) {
            Ex logPow = m == 0 ? Num(1) : Pow(logTheta, Num(m));
            if (rt.cplx) {
                Ex env = Pow(theta, rt.re);
                Ex arg = Mul(rt.im, logTheta);
                basis.push_back(simplify(Mul(logPow, env, Fn("cos", {arg}))));
                basis.push_back(simplify(Mul(logPow, env, Fn("sin", {arg}))));
            } else {
                basis.push_back(simplify(Mul(logPow, Pow(theta, rt.re))));
            }
        }
    }
}

// Residual of a2 y'' + a1 y' + a0 y = rhs at sampled points, used to accept a
// variation-of-parameters particular only when it really solves the equation.
bool residualVanishes(const std::vector<Ex>& a, const Ex& rhs, const Ex& y,
                             const std::string& x) {
    Ex res = Num(0);
    for (int k = 0; k < (int)a.size(); ++k)
        res = Add(res, Mul(a[k], diffN(y, x, k)));
    res = simplify(Add(res, Mul(Num(-1), rhs)));
    if (res->isZero()) return true;
    int good = 0;
    for (double xv : {0.23, 0.47, 0.71, 1.07, 1.43, 1.91, 2.39, 2.87}) {
        bool ok = false;
        const double v = evalReal(res, {{x, xv}}, &ok);
        if (!ok || !std::isfinite(v)) continue;
        double scale = 1.0;
        for (const Ex& t : {rhs, y}) {
            bool o = false;
            const double d = evalReal(t, {{x, xv}}, &o);
            if (o && std::isfinite(d)) scale += std::fabs(d);
        }
        if (scale > 1e6) continue;
        ++good;
        if (std::fabs(v) > 1e-6 * scale) return false;
    }
    return good >= 3;
}

bool solveCauchyEuler(Builder& b, const Ex& F, const std::vector<Ex>& a,
                             const Ex& rhs, int n) {
    Ex theta;
    Rational tau(0);
    std::vector<Rational> d;
    if (!cauchyEulerBase(a, n, b.x, theta, tau, d)) return false;
    Poly ch;
    if (!cauchyEulerCharPoly(d, ch)) return false;
    std::vector<CharRoot> roots;
    if (!cauchyEulerRoots(ch, roots)) return false;
    std::vector<Ex> basis;
    cauchyEulerBasis(roots, theta, basis);
    if ((int)basis.size() != n) return false;

    Ex hom = Num(0);
    for (int i = 0; i < (int)basis.size(); ++i)
        hom = Add(hom, Mul(Cst(i + 1), basis[i]));
    hom = simplify(hom);

    Ex sol = hom;
    if (!rhs->isZero()) {
        // Work in u with theta = e^u, where the equation has constant
        // coefficients d_k.  The forcing becomes G(u) = rhs(theta - tau)
        // * theta^n / a_n; this handles sec(ln x), x^3 and x^2 ln x at once.
        const std::string uName = freshSymbol(F);
        Ex U = Sym(uName);
        Ex xOfU = Add(expOf(U), Num(-tau));
        Ex G = simplify(Mul(substitute(rhs, b.x, xOfU),
                            Pow(substitute(a[n], b.x, xOfU), Num(-1)),
                            Pow(expOf(U), Num(n))));
        std::vector<Ex> A;
        A.reserve(n + 1);
        for (int k = 0; k <= n; ++k)
            A.push_back(Num(k < (int)ch.c.size() ? ch.c[k] : Rational(0)));
        const size_t stepMark = b.r.steps.size();
        Ex part;
        bool got = false;
        if (!hasUnevaluatedIntegral(G)) {
            Ex partU;
            const bool transformedOk =
                n == 2 ? variationOfParameters(A, G, uName, b, partU)
                       : variationOfParametersN(A, G, uName, b, partU);
            if (transformedOk) {
                part = simplify(substitute(partU, uName, Fn("ln", {theta})));
                got = part != nullptr && residualVanishes(a, rhs, part, b.x);
            }
        }
        if (!got && n == 2) {
            b.r.steps.resize(stepMark);
            // Fall back to variation of parameters directly in x.  Some
            // forcings (x^m e^x) integrate more easily before the
            // logarithm is taken.
            const Ex y1 = basis[0], y2 = basis[1];
            const Ex W = simplify(Add(Mul(y1, diff(y2, b.x)),
                                      Mul(Num(-1), Mul(diff(y1, b.x), y2))));
            if (W && !W->isZero()) {
                const Ex den = simplify(Mul(a[n], W));
                if (den && !den->isZero()) {
                    Ex u1 = integrate(simplify(Mul(y2, rhs, Pow(den, Num(-1)))), b.x);
                    Ex u2 = integrate(simplify(Mul(y1, rhs, Pow(den, Num(-1)))), b.x);
                    if (!hasUnevaluatedIntegral(u1) && !hasUnevaluatedIntegral(u2)) {
                        Ex cand = simplify(Add(Mul(Num(-1), y1, u1), Mul(y2, u2)));
                        if (cand && residualVanishes(a, rhs, cand, b.x)) part = cand;
                    }
                }
            }
        } else if (!got) {
            b.r.steps.resize(stepMark);
        }
        if (!part) return false;
        sol = simplify(Add(hom, part));
        b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
               pjson({{"n", std::to_string(n)}}));
        b.step("ode.t69", hom, "ode.n66");
        b.step("ode.t70", sol, "ode.n67");
    } else {
        b.step("ode.t.type_identification", F, "ode.n.linear_homogeneous_order",
               pjson({{"n", std::to_string(n)}}));
    }
    setSolution(b.r, "linear_higher", sol, true, sol);
    b.r.method = "cauchy_euler";
    verifyExplicit(b.r, F, sol, b.x, b.y, b.en);
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
