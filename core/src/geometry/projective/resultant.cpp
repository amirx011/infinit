// infinit — projective and 2D geometry workbenches: resultant implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

// ---------------------------------------------------------------- resultant
std::vector<Ex> trimPoly(std::vector<Ex> p) {
    while (!p.empty() && geom::isZeroEx(p.back())) p.pop_back();
    return p;
}

std::vector<Ex> polyRemainder(const std::vector<Ex>& a,
                              const std::vector<Ex>& b) {
    std::vector<Ex> rem = a;
    const size_t db = b.size() - 1;
    while (rem.size() >= b.size() && !rem.empty()) {
        const size_t shift = rem.size() - b.size();
        const Ex factor = simplifyStrong(
            Mul(rem.back(), Pow(b.back(), Num(-1))));
        for (size_t i = 0; i <= db; ++i) {
            rem[shift + i] = simplifyStrong(
                Add({rem[shift + i],
                     Mul(Num(-1), Mul(factor, b[i]))}));
        }
        rem = trimPoly(rem);
    }
    return rem;
}

std::vector<Ex> polyGcd(std::vector<Ex> a, std::vector<Ex> b) {
    a = trimPoly(a);
    b = trimPoly(b);
    while (!b.empty()) {
        std::vector<Ex> rem = polyRemainder(a, b);
        a = b;
        b = rem;
    }
    if (a.empty()) return a;
    const Ex lead = a.back();
    for (Ex& c : a) c = simplifyStrong(Mul(c, Pow(lead, Num(-1))));
    return a;
}

bool numericPoly(const std::vector<Ex>& p) {
    for (const Ex& c : p)
        if (!c->isNum()) return false;
    return true;
}

// A coefficient that is a complex number a + b i: only rational constants and
// the imaginary unit, with no polynomial variables or parameters.
bool complexConstant(const Ex& c) {
    if (!c) return false;
    if (c->isNum()) return true;
    if (c->isSym()) return c->name == "i";
    for (const Ex& a : c->args)
        if (!complexConstant(a)) return false;
    return true;
}

bool complexNumericPoly(const std::vector<Ex>& p) {
    for (const Ex& c : p)
        if (!complexConstant(c)) return false;
    return true;
}

std::vector<std::vector<Ex>> sylvesterMatrix(const std::vector<Ex>& p,
                                             const std::vector<Ex>& q) {
    const size_t m = p.size() - 1;
    const size_t n = q.size() - 1;
    std::vector<std::vector<Ex>> s(m + n,
                                   std::vector<Ex>(m + n, Num(0)));
    for (size_t row = 0; row < n; ++row) {
        for (size_t i = 0; i <= m; ++i)
            s[row][row + i] = p[m - i];
    }
    for (size_t row = 0; row < m; ++row) {
        for (size_t i = 0; i <= n; ++i)
            s[n + row][row + i] = q[n - i];
    }
    return s;
}

Ex polyToExpr(const std::vector<Ex>& p, const std::string& var) {
    Ex out = Num(0);
    for (size_t i = 0; i < p.size(); ++i)
        out = Add({out, Mul(p[i], Pow(Sym(var), Num(i)))});
    return out;
}

std::string polyText(const std::vector<Ex>& p, const std::string& var) {
    std::vector<std::pair<Ex, std::string>> terms;
    for (size_t i = 0; i < p.size(); ++i) {
        if (geom::isZeroEx(p[i])) continue;
        std::string body;
        if (i == 1)
            body = var;
        else if (i > 1)
            body = var + "^" + std::to_string(i);
        terms.push_back({p[i], body});
    }
    return geom::sumTerms(terms);
}

Result geomResultantElimTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::string mode = req.text("case", "resultant");
    if (mode == "implicitize") {
        const std::string param = req.text("param", "t");
        const std::string xText = req.text("x_expr", "t");
        const std::string yText = req.text("y_expr", "t^2");
        Ex xExpr = simplify(expand(parseExpr(xText)));
        Ex yExpr = simplify(expand(parseExpr(yText)));
        if (!xExpr || !yExpr) {
            geom::failCode(r, "geom_bad_polynomial", xText + "; " + yText);
            return r;
        }
        const Ex xSym = Sym("x");
        const Ex ySym = Sym("y");
        Ex px = simplify(expand(Add({xSym, Mul(Num(-1), xExpr)})));
        Ex py = simplify(expand(Add({ySym, Mul(Num(-1), yExpr)})));
        std::vector<Ex> cp, cq;
        if (!polyCoeffs(px, param, cp) || !polyCoeffs(py, param, cq)) {
            geom::failCode(r, "geom_bad_polynomial",
                           "the parametrisation must be polynomial in " +
                               param);
            return r;
        }
        cp = trimPoly(cp);
        cq = trimPoly(cq);
        if (cp.empty() || cq.empty()) {
            geom::failCode(r, "geom_bad_polynomial",
                           "a zero parametric component has no implicit form");
            return r;
        }
        const int m = static_cast<int>(cp.size()) - 1;
        const int n = static_cast<int>(cq.size()) - 1;
        Ex implicit = Num(0);
        if (m == 0 || n == 0) {
            // A constant component fixes a line (or a point), so the
            // resultant is the constant factor or zero.
            if (m == 0 && n == 0)
                implicit = geom::isZeroEx(cp[0]) || geom::isZeroEx(cq[0])
                               ? Num(0)
                               : Num(1);
            else if (m == 0)
                implicit = geom::isZeroEx(cp[0])
                               ? Num(0)
                               : simplifyStrong(Pow(cp[0], Num(n)));
            else
                implicit = geom::isZeroEx(cq[0])
                               ? Num(0)
                               : simplifyStrong(Pow(cq[0], Num(m)));
        } else {
            implicit = simplifyStrong(detEx(sylvesterMatrix(cp, cq)));
        }
        implicit = simplifyStrong(expand(implicit));
        geom::addStep(r, "step.title.geom_implicitize",
                      Sym("Res_t(x - x(t), y - y(t)) = F(x, y)"),
                      "step.note.geom_implicitize");
        r.solution = Sym("implicit = " + toPlain(implicit) + " = 0");
        r.functions.push_back("case = implicitize");
        r.functions.push_back("param = " + param);
        r.functions.push_back("x_expr = " + toPlain(xExpr));
        r.functions.push_back("y_expr = " + toPlain(yExpr));
        r.functions.push_back("degree_x = " + std::to_string(m));
        r.functions.push_back("degree_y = " + std::to_string(n));
        r.functions.push_back("implicit = " + toPlain(implicit));
        bool vanishes = true;
        for (const Ex& sample : {Num(0), Num(1), Num(-1), Num(2)}) {
            Ex value = substitute(implicit, "x", xExpr);
            value = substitute(value, "y", yExpr);
            value = substitute(value, param, sample);
            if (!geom::isZeroEx(simplifyStrong(expand(value)))) {
                vanishes = false;
                break;
            }
        }
        addCheck(r, "check.geom_implicitize_vanishing", vanishes, "", "",
                 "F(x(t), y(t)) = 0 for every t");
        if (geom::isZeroEx(implicit))
            r.warnings.push_back("warning.geom_implicitize_degenerate");
        return r;
    }
    if (mode != "resultant") {
        geom::failCode(r, "geom_unknown_case", mode);
        return r;
    }
    const std::string var = req.text("var", "x");
    const std::string pText = req.text("p", "x^2 - 1");
    const std::string qText = req.text("q", "x - 2");
    Ex p = simplify(expand(parseExpr(pText)));
    Ex q = simplify(expand(parseExpr(qText)));
    if (!p || !q) {
        geom::failCode(r, "geom_bad_polynomial", pText + "; " + qText);
        return r;
    }
    std::vector<Ex> cp, cq;
    if (!polyCoeffs(p, var, cp) || !polyCoeffs(q, var, cq)) {
        geom::failCode(r, "geom_bad_polynomial", pText + "; " + qText);
        return r;
    }
    cp = trimPoly(cp);
    cq = trimPoly(cq);
    const int m = static_cast<int>(cp.size()) - 1;
    const int n = static_cast<int>(cq.size()) - 1;
    if (cp.empty() || cq.empty()) {
        r.solution = Sym("resultant = 0");
        r.functions.push_back("p = " + toPlain(p));
        r.functions.push_back("q = " + toPlain(q));
        r.functions.push_back("degree_p = " + std::to_string(m));
        r.functions.push_back("degree_q = " + std::to_string(n));
        r.functions.push_back("sylvester = []");
        r.functions.push_back("resultant = 0");
        r.functions.push_back("gcd = 0");
        addCheck(r, "check.geom_resultant_zero", true, "", "",
                 "a zero polynomial gives resultant zero");
        return r;
    }

    geom::addStep(r, "step.title.geom_resultant_sylvester",
                  Sym("Res(p, q) = det(Sylvester(p, q))"),
                  "step.note.geom_resultant_sylvester");
    geom::addStep(r, "step.title.geom_resultant_elimination",
                  Sym("Res(p, q) = 0 iff p and q share a root"),
                  "step.note.geom_resultant_elimination");

    Ex resultant = Num(0);
    std::string sylvester = "[]";
    if (m == 0 || n == 0) {
        if (m == 0 && n == 0)
            resultant = geom::isZeroEx(cp[0]) || geom::isZeroEx(cq[0])
                            ? Num(0)
                            : Num(1);
        else if (m == 0)
            resultant = geom::isZeroEx(cp[0])
                            ? Num(0)
                            : simplifyStrong(Pow(cp[0], Num(n)));
        else
            resultant = geom::isZeroEx(cq[0])
                            ? Num(0)
                            : simplifyStrong(Pow(cq[0], Num(m)));
    } else {
        const auto s = sylvesterMatrix(cp, cq);
        resultant = detEx(s);
        sylvester = "[[";
        for (size_t i = 0; i < s.size(); ++i) {
            if (i) sylvester += "], [";
            for (size_t j = 0; j < s[i].size(); ++j) {
                if (j) sylvester += ", ";
                sylvester += toPlain(s[i][j]);
            }
        }
        sylvester += "]]";
    }

    const bool numeric = numericPoly(cp) && numericPoly(cq);
    const bool complexNumeric =
        numeric || (complexNumericPoly(cp) && complexNumericPoly(cq));
    std::vector<Ex> gcd;
    std::string gcdText = "1";
    std::string rootsText;
    if (complexNumeric) {
        gcd = polyGcd(cp, cq);
        if (gcd.size() > 1) {
            gcdText = polyText(gcd, var);
            if (numeric) {
                const std::vector<Ex> roots = solvePoly(
                    polyToExpr(gcd, var), var,
                    std::min<int>(4, static_cast<int>(gcd.size()) - 1));
                for (size_t i = 0; i < roots.size(); ++i) {
                    if (i) rootsText += ", ";
                    rootsText += toPlain(roots[i]);
                }
            }
        }
    }

    r.solution = Sym("resultant = " + toPlain(resultant));
    r.functions.push_back("p = " + toPlain(p));
    r.functions.push_back("q = " + toPlain(q));
    r.functions.push_back("degree_p = " + std::to_string(m));
    r.functions.push_back("degree_q = " + std::to_string(n));
    r.functions.push_back("sylvester = " + sylvester);
    r.functions.push_back("resultant = " + toPlain(resultant));
    r.functions.push_back("gcd = " + gcdText);
    if (!rootsText.empty())
        r.functions.push_back("common_roots = " + rootsText);

    // Anti-symmetry: Res(q, p) = (-1)^{mn} Res(p, q).
    Ex swapped = Num(0);
    if (m > 0 && n > 0) {
        swapped = detEx(sylvesterMatrix(cq, cp));
    } else if (m == 0 && n == 0) {
        swapped = resultant;
    } else if (m == 0) {
        swapped = simplifyStrong(Pow(cp[0], Num(n)));
    } else {
        swapped = simplifyStrong(Pow(cq[0], Num(m)));
    }
    const Ex sign = ((m * n) % 2 == 0) ? Num(1) : Num(-1);
    addCheck(r, "check.geom_resultant_antisymmetry",
             geom::isZeroEx(Add({swapped, Mul(Num(-1), Mul(sign, resultant))})),
             "", "", "Res(q, p) = (-1)^{mn} Res(p, q)");

    if (complexNumeric) {
        const bool zero = geom::isZeroEx(resultant);
        const bool shared = gcd.size() > 1;
        addCheck(r, "check.geom_resultant_gcd", zero == shared, "", "",
                 "Res(p, q) = 0 iff gcd(p, q) is non-constant");
    }

    // Independent product formula when the roots are available.
    if (numeric && m >= 1 && m <= 4) {
        const std::vector<Ex> roots = solvePoly(polyToExpr(cp, var), var, 4);
        if (static_cast<int>(roots.size()) == m) {
            Ex product = simplifyStrong(Pow(cp[m], Num(n)));
            for (const Ex& root : roots) {
                Ex value = Num(0);
                for (size_t i = 0; i < cq.size(); ++i)
                    value = Add({value, Mul(cq[i], Pow(root, Num(i)))});
                product = simplifyStrong(Mul(product, value));
            }
            addCheck(r, "check.geom_resultant_product",
                     geom::isZeroEx(Add({resultant, Mul(Num(-1), product)})),
                     "", "", "Res(p, q) = lead(p)^n prod q(root_i)");
        }
    }
    return r;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
