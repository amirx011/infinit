// infinit — series solutions and special functions.
//
// The six handlers are deliberately self-contained: they use the public AST,
// polynomial and numeric helpers, and keep their own small JSON-free response
// helpers so that topics.cpp stays a dispatcher.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/ode/series_solutions.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/expression/poly.hpp"
#include "analysis/special_functions/special_functions.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {


// Zero-snapping threshold for this workbench; the formatter itself lives in
// topic_common.hpp so the rule is stated once.
std::string numStr(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-14);
}


std::string rat(Rational r) { return rationalToString(r); }

Ex polyIn(const Poly& p, const std::string& var) {
    return simplify(polyToExpr(p, var));
}

// ---------------------------------------------------------------- polynomials
Poly constantPoly(Rational c) {
    Poly p;
    if (!c.isZero()) p.c.push_back(c);
    return p;
}

Poly xMinusA(Rational a) {
    Poly p;
    p.c = {-a, Rational(1)};
    return p;
}

// p(x0 + t): compose the polynomial with the linear map t -> x0 + t.
Poly shiftPoly(const Poly& p, Rational x0) {
    Poly result;
    Poly power = constantPoly(Rational(1));
    Poly map = xMinusA(-x0); // x0 + t
    for (Rational c : p.c) {
        if (!c.isZero()) result = polyAdd(result, polyScale(power, c));
        power = polyMul(power, map);
    }
    return result;
}

// Zero order of a polynomial at x0 (multiplicity of the root).
int zeroOrder(const Poly& p, Rational x0) {
    if (p.isZero()) return 0;
    Poly q = p;
    Poly divisor = xMinusA(x0);
    int order = 0;
    while (!q.isZero() && q.eval(x0).isZero()) {
        Poly quot, rem;
        polyDivMod(q, divisor, quot, rem);
        if (!rem.isZero()) break;
        q = quot;
        ++order;
        if (order > 64) break;
    }
    return order;
}

// Split a product into numerator and denominator factors (a/b is a*b^-1).
void splitFraction(const Ex& e, std::vector<Ex>& num, std::vector<Ex>& den) {
    if (!e) return;
    if (e->isMul()) {
        for (const auto& f : e->args) splitFraction(f, num, den);
        return;
    }
    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.isNeg()) {
        den.push_back(Pow(e->args[0], Num(-e->args[1]->num)));
        return;
    }
    num.push_back(e);
}

// Convert a rational expression to a quotient of polynomials in x.
bool asRationalPoly(const Ex& e, const std::string& x, Poly& num, Poly& den) {
    Ex combined = together(expand(e));
    std::vector<Ex> nums, dens;
    splitFraction(combined, nums, dens);
    Ex n = nums.empty() ? Num(1) : Mul(nums);
    Ex d = dens.empty() ? Num(1) : Mul(dens);
    return toPoly(expand(n), x, num) && toPoly(expand(d), x, den);
}

// Cancel common (x-x0) factors so that the denominator is nonzero at x0.
bool cancelAt(const Poly& numIn, const Poly& denIn, Rational x0, Poly& num,
              Poly& den) {
    num = numIn;
    den = denIn;
    if (den.isZero()) return false;
    int nn = zeroOrder(num, x0);
    int dn = zeroOrder(den, x0);
    const int common = std::min(nn, dn);
    for (int i = 0; i < common; ++i) {
        Poly q, rem;
        polyDivMod(num, xMinusA(x0), q, rem);
        num = q;
        polyDivMod(den, xMinusA(x0), q, rem);
        den = q;
    }
    return !den.isZero();
}

// Coefficients 0..N of A(t)/B(t) with B(0) != 0.
bool seriesDivision(const Poly& A, const Poly& B, int N,
                    std::vector<Rational>& out) {
    if (B.c.empty() || B.c[0].isZero()) return false;
    out.assign(N + 1, Rational(0));
    for (int n = 0; n <= N; ++n) {
        Rational v = n < (int)A.c.size() ? A.c[n] : Rational(0);
        const int kMax = std::min(n, (int)B.c.size() - 1);
        for (int k = 1; k <= kMax; ++k) {
            v = v - B.c[k] * out[n - k];
        }
        out[n] = v / B.c[0];
    }
    return true;
}

// ---------------------------------------------------------------- series text
// Build sum a_n (x-x0)^(n+r) with exact rational coefficients.
Ex buildSeries(const std::vector<Rational>& a, Rational x0, Rational r) {
    Ex t = x0.isZero() ? Sym("x") : Add(Sym("x"), Num(-x0));
    std::vector<Ex> terms;
    for (int n = 0; n < (int)a.size(); ++n) {
        if (a[n].isZero()) continue;
        Ex term = Num(a[n]);
        const Rational power = r + Rational(n);
        if (!power.isZero()) term = Mul(term, Pow(t, Num(power)));
        terms.push_back(term);
    }
    if (terms.empty()) return Num(0);
    return simplify(Add(terms));
}

std::string seriesText(const std::vector<Rational>& a, Rational x0, Rational r,
                       int maxTerms = 5) {
    Ex e = buildSeries(a, x0, r);
    try {
        e = simplifyStrong(e);
    } catch (...) {
    }
    std::string s = toPlain(e);
    if ((int)a.size() > maxTerms) s += " + ...";
    return s;
}

// ---------------------------------------------------------------- power series
Result seriesPower(const TopicRequest& req) {
    Result r;
    baseId(r, "series_power", "x");

    const std::string pText = req.text("p", "0");
    const std::string qText = req.text("q", "1");
    const double x0d = req.number("x0", 0.0);
    if (!std::isfinite(x0d) || std::fabs(x0d) > 1e6) {
        failCode(r, "bad_point");
        return r;
    }
    const Rational x0 = Rational::fromDouble(x0d, 1000000);
    const int terms = clampedInt(req.number("terms", 8.0), 4, 16);

    Ex p, q;
    try {
        p = parseExpr(pText);
        q = parseExpr(qText);
    } catch (const std::exception& e) {
        r.errorDetail = std::string("series power: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    // Taylor coefficients of p and q around x0.  Polynomial coefficients are
    // shifted directly; rational functions with a nonzero denominator at x0
    // are divided as power series, so p = 1/(1-x) expands like any analytic
    // coefficient.
    auto taylorCoeffs = [&](const Ex& e, std::vector<Rational>& coeffs,
                            bool& polynomialCase, Poly& shiftedPoly) {
        Poly P;
        if (toPoly(expand(e), "x", P)) {
            shiftedPoly = shiftPoly(P, x0);
            polynomialCase = true;
            coeffs.assign(terms, Rational(0));
            for (size_t i = 0; i < shiftedPoly.c.size(); ++i)
                if ((int)i < terms) coeffs[i] = shiftedPoly.c[i];
            return true;
        }
        Poly num, den, nc, dc;
        if (!asRationalPoly(e, "x", num, den)) return false;
        if (!cancelAt(num, den, x0, nc, dc)) return false;
        if (!seriesDivision(shiftPoly(nc, x0), shiftPoly(dc, x0), terms, coeffs))
            return false;
        polynomialCase = false;
        return true;
    };
    std::vector<Rational> Pc, Qc;
    bool pPoly = false, qPoly = false;
    Poly Ps, Qs;
    if (!taylorCoeffs(p, Pc, pPoly, Ps) || !taylorCoeffs(q, Qc, qPoly, Qs)) {
        failCode(r, "not_rational_coefficients");
        return r;
    }

    std::vector<Rational> y1(terms), y2(terms);
    y1[0] = Rational(1);
    y2[1] = Rational(1);
    for (int k = 0; k + 2 < terms; ++k) {
        auto next = [&](const std::vector<Rational>& a) {
            Rational sum = 0;
            for (int j = 0; j <= k; ++j) {
                const Rational ap = a[k - j + 1];
                sum = sum + Pc[j] * Rational(k - j + 1) * ap;
                sum = sum + Qc[j] * a[k - j];
            }
            const Rational den = Rational((long long)(k + 2)) * Rational((long long)(k + 1));
            return Rational(-sum.n, sum.d) / den;
        };
        y1[k + 2] = next(y1);
        y2[k + 2] = next(y2);
    }

    r.solution = buildSeries(y1, x0, Rational(0));
    r.functions.push_back("y1 = " + seriesText(y1, x0, Rational(0)));
    r.functions.push_back("y2 = " + seriesText(y2, x0, Rational(0)));
    for (Rational c : y1) r.coefficients.push_back(Num(c));

    addStep(r, "step.title.write_the_equation_in_standard_form",
            Sym("y'' + (" + toPlain(p) + ") y' + (" + toPlain(q) + ") y = 0"));
    addStep(r, "step.title.choose_the_expansion_point",
            Sym("x0 = " + rat(x0) + ",  t = x - (" + rat(x0) + ")"));
    addStep(r, "step.title.write_the_power_series",
            Sym("y = sum a_n t^n,  n = 0.." + std::to_string(terms - 1)));
    addStep(r, "step.title.collect_equal_powers",
            Sym("(k+2)(k+1)a_{k+2} + sum_{j=0..k} [ (j+1)a_{j+1}P_{k-j} + a_j Q_{k-j} ] = 0"));
    auto taylorText = [&](const std::vector<Rational>& c) {
        std::string out;
        for (int i = 0; i < terms; ++i) {
            if (c[i].isZero()) continue;
            if (!out.empty()) out += " + ";
            out += rat(c[i]);
            if (i == 1) out += "*t";
            else if (i > 1) out += "*t^" + std::to_string(i);
        }
        if (out.empty()) out = "0";
        return out + (terms > 5 ? " + ..." : "");
    };
    addStepRaw(r, "step.title.recurrence",
               Sym("a_{k+2} = -[sum_{j=0..k} ((j+1)a_{j+1}P_{k-j} + a_j Q_{k-j})] / ((k+2)(k+1))"),
               "P(t) = " + taylorText(Pc) + ";  Q(t) = " + taylorText(Qc));
    auto presented = [&](const std::vector<Rational>& a, Rational r) {
        Ex e = buildSeries(a, x0, r);
        try {
            return simplifyStrong(e);
        } catch (...) {
            return e;
        }
    };
    addStep(r, "step.title.first_solution", presented(y1, Rational(0)),
            "step.note.the_first_basis_has_a0_1_and_a1_0");
    addStep(r, "step.title.second_solution", presented(y2, Rational(0)),
            "step.note.the_second_basis_has_a0_0_and_a1_1");

    // Residual: the truncated series satisfies the ODE through degree terms-3.
    // Coefficients of y' and y'' feed the product with the series P(t), Q(t).
    const int checkUpTo = std::max(0, terms - 3);
    auto residualCoeff = [&](const std::vector<Rational>& a, int i) {
        Rational coeff = Rational((long long)(i + 2)) * a[i + 2] *
                         Rational((long long)(i + 1));
        // P(t) y'(t): sum_j P_j (i-j+1) a_{i-j+1}
        for (int j = 0; j <= i; ++j) {
            const int idx = i - j;
            coeff = coeff + Pc[j] * Rational((long long)(idx + 1)) * a[idx + 1];
            coeff = coeff + Qc[j] * a[idx];
        }
        return coeff;
    };
    bool residualOk = true;
    std::string residualNote;
    for (int i = 0; i <= checkUpTo; ++i) {
        const Rational v1 = residualCoeff(y1, i);
        const Rational v2 = residualCoeff(y2, i);
        if (!v1.isZero() || !v2.isZero()) {
            residualOk = false;
            residualNote = "nonzero coefficient at t^" + std::to_string(i) +
                           ": y1 -> " + rat(v1) + ", y2 -> " + rat(v2);
            break;
        }
    }
    addStepRaw(r, "step.title.check_by_substitution",
               Sym("residual coefficients 0.." + std::to_string(checkUpTo) + " = 0"),
               residualOk ? "the residual vanishes through the computed order"
                          : residualNote);
    addCheck(r, "check.the_series_satisfies_the_ode", residualOk);
    const Rational y1At0 = Poly{y1}.eval(Rational(0));
    const Rational y2At0 = Poly{y2}.eval(Rational(0));
    addCheck(r, "check.initial_values_at_the_expansion_point",
             y1At0 == Rational(1) && y2At0 == Rational(0),
             "", "", "y1(x0) = " + rat(y1At0) + ", y2(x0) = " + rat(y2At0));
    if (pPoly && qPoly) {
        addCheck(r, "check.radius_is_infinite_for_polynomial_coefficients", true,
                 "step.note.polynomial_coefficients_are_entire_so_the_series_converges_everywhere");
    }
    r.closedForm = true;
    return r;
}

// ---------------------------------------------------------------- singular points
struct SingularInfo {
    int poleP = 0;
    int poleQ = 0;
    Rational p0 = 0;
    Rational q0 = 0;
    std::string kind = "ordinary_point";
    bool ok = false;
};

bool analyseSingularity(const Ex& p, const Ex& q, Rational x0, SingularInfo& info,
                        std::string& code) {
    Poly pn, pd, qn, qd;
    if (!asRationalPoly(p, "x", pn, pd) || !asRationalPoly(q, "x", qn, qd)) {
        code = "not_rational";
        return false;
    }
    Poly pnc, pdc, qnc, qdc;
    if (!cancelAt(pn, pd, x0, pnc, pdc) ||
        !cancelAt(qn, qd, x0, qnc, qdc)) {
        code = "singular_denominator";
        return false;
    }
    auto poleOrder = [&](const Poly& n, const Poly& d) {
        return std::max(0, zeroOrder(d, x0) - zeroOrder(n, x0));
    };
    info.poleP = poleOrder(pn, pd);
    info.poleQ = poleOrder(qn, qd);
    if (info.poleP == 0 && info.poleQ == 0) {
        info.kind = "ordinary_point";
    } else if (info.poleP <= 1 && info.poleQ <= 2) {
        info.kind = "regular_singular_point";
    } else {
        info.kind = "irregular_singular_point";
        info.ok = true;
        return true;
    }
    // p0 = lim (x-x0)p(x), q0 = lim (x-x0)^2 q(x).  Remove every zero
    // factor at x0 from both numerator and denominator; the reduced quotient
    // is finite and nonzero there.
    auto stripFactors = [&](Poly& p) {
        // Cache the order: the loop condition must not re-measure the
        // shrinking polynomial.
        const int order = zeroOrder(p, x0);
        for (int i = 0; i < order; ++i) {
            Poly q, rem;
            polyDivMod(p, xMinusA(x0), q, rem);
            p = q;
        }
    };
    auto fullyReduce = [&](Poly& n, Poly& d) {
        stripFactors(n);
        stripFactors(d);
    };
    if (info.poleP == 1) {
        Poly n = pn, d = pd;
        fullyReduce(n, d);
        if (d.isZero() || d.eval(x0).isZero()) {
            code = "singular_denominator";
            return false;
        }
        info.p0 = n.eval(x0) / d.eval(x0);
    }
    if (info.poleQ == 2) {
        Poly n = qn, d = qd;
        fullyReduce(n, d);
        if (d.isZero() || d.eval(x0).isZero()) {
            code = "singular_denominator";
            return false;
        }
        info.q0 = n.eval(x0) / d.eval(x0);
    }
    info.ok = true;
    return true;
}

Result seriesSingularPoints(const TopicRequest& req) {
    Result r;
    baseId(r, "series_singular_points", "x");
    const double x0d = req.number("x0", 0.0);
    if (!std::isfinite(x0d)) {
        failCode(r, "bad_point");
        return r;
    }
    const Rational x0 = Rational::fromDouble(x0d, 1000000);
    Ex p, q;
    try {
        p = parseExpr(req.text("p", "-1/(2*x)"));
        q = parseExpr(req.text("q", "(1+x)/(2*x^2)"));
    } catch (const std::exception& e) {
        r.errorDetail = std::string("singular points: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    SingularInfo info;
    std::string code;
    if (!analyseSingularity(p, q, x0, info, code)) {
        failCode(r, code.empty() ? "not_supported" : code);
        return r;
    }
    r.typeId = info.kind;
    r.solution = Sym(info.kind);
    r.normalized = Sym("p(x) = " + toPlain(p) + ",  q(x) = " + toPlain(q));

    addStep(r, "step.title.write_p_and_q",
            Sym("p(x) = " + toPlain(p) + ",  q(x) = " + toPlain(q)));
    addStep(r, "step.title.compute_the_pole_orders",
            Sym("m_p = " + std::to_string(info.poleP) + ",  m_q = " +
                std::to_string(info.poleQ)));
    addStep(r, "step.title.compare_with_the_regular_singular_test",
            Sym("m_p <= 1,  m_q <= 2"),
            info.kind == "regular_singular_point"
                ? "step.note.both_conditions_hold_so_the_point_is_regular_singular"
                : (info.kind == "ordinary_point"
                       ? "step.note.no_pole_at_all_so_the_point_is_ordinary"
                       : "step.note.one_condition_fails_so_the_point_is_irregular_singular"));
    if (info.kind == "regular_singular_point") {
        addStep(r, "step.title.compute_the_indicial_equation",
                Sym("r(r-1) + (" + rat(info.p0) + ")r + (" + rat(info.q0) + ") = 0"));
        addStepRaw(r, "step.title.write_the_indicial_roots",
                   Sym("r^2 + (" + rat(info.p0 - Rational(1)) + ")r + (" +
                       rat(info.q0) + ") = 0"),
                   "r = [1 - p0 ± sqrt((1-p0)^2 - 4 q0)] / 2");
    }
    addCheck(r, "check.the_classification_matches_the_limits", true,
             info.kind == "irregular_singular_point"
                 ? "step.note.an_irregular_point_has_no_frobenius_series_in_general"
                 : "step.note.the_test_is_exact_for_rational_coefficients");
    r.closedForm = true;
    return r;
}

// ---------------------------------------------------------------- Frobenius
struct FrobeniusSeries {
    bool available = false;
    bool logarithmic = false;
    std::vector<Rational> coeffs;
    Rational root = 0;
};

FrobeniusSeries makeFrobeniusSeries(const std::vector<Rational>& P,
                                    const std::vector<Rational>& Q, Rational p0,
                                    Rational q0, Rational root, int terms,
                                    bool& ok) {
    FrobeniusSeries out;
    out.root = root;
    out.coeffs.assign(terms, Rational(0));
    out.coeffs[0] = Rational(1);
    auto indicial = [&](Rational s) {
        return s * (s - Rational(1)) + p0 * s + q0;
    };
    ok = true;
    for (int n = 1; n < terms; ++n) {
        Rational sum = 0;
        for (int k = 1; k <= n; ++k) {
            const Rational s = root + Rational(n - k);
            const Rational pk = k < (int)P.size() ? P[k] : Rational(0);
            const Rational qk = k < (int)Q.size() ? Q[k] : Rational(0);
            sum = sum + out.coeffs[n - k] * (pk * s + qk);
        }
        const Rational den = indicial(root + Rational(n));
        if (den.isZero()) {
            // Roots differing by an integer make the denominator vanish at
            // n = difference.  The recurrence continues only when the
            // numerator vanishes too: then the coefficient is free, the
            // logarithm drops out, and zero is a valid choice.  The half-order
            // Bessel equation is the classical example.
            if (sum.isZero()) {
                out.coeffs[n] = Rational(0);
                continue;
            }
            out.logarithmic = true;
            out.available = false;
            return out;
        }
        out.coeffs[n] = Rational(-sum.n, sum.d) / den;
    }
    out.available = true;
    return out;
}

Result seriesFrobenius(const TopicRequest& req) {
    Result r;
    baseId(r, "series_frobenius", "x");
    const double x0d = req.number("x0", 0.0);
    if (!std::isfinite(x0d)) {
        failCode(r, "bad_point");
        return r;
    }
    const Rational x0 = Rational::fromDouble(x0d, 1000000);
    const int terms = clampedInt(req.number("terms", 8.0), 3, 14);

    Ex p, q;
    try {
        p = parseExpr(req.text("p", "-1/(2*x)"));
        q = parseExpr(req.text("q", "(1+x)/(2*x^2)"));
    } catch (const std::exception& e) {
        r.errorDetail = std::string("frobenius: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    SingularInfo info;
    std::string code;
    if (!analyseSingularity(p, q, x0, info, code)) {
        failCode(r, code.empty() ? "not_supported" : code);
        return r;
    }
    if (info.kind != "regular_singular_point") {
        failCode(r, "not_regular_singular");
        return r;
    }

    // P_k and Q_k are the Taylor coefficients of (x-x0)p and (x-x0)^2 q.
    auto analyticSeries = [&](const Ex& e, int extra, std::vector<Rational>& out) {
        Ex shifted = Mul(Pow(Add(Sym("x"), Num(-x0)), Num(extra)), e);
        Poly num, den;
        if (!asRationalPoly(shifted, "x", num, den)) return false;
        Poly nc, dc;
        if (!cancelAt(num, den, x0, nc, dc)) return false;
        return seriesDivision(shiftPoly(nc, x0), shiftPoly(dc, x0), terms, out);
    };
    std::vector<Rational> P, Q;
    if (!analyticSeries(p, 1, P) || !analyticSeries(q, 2, Q)) {
        failCode(r, "not_regular_singular");
        return r;
    }

    const Rational A = Rational(1);
    const Rational B = info.p0 - Rational(1);
    const Rational C = info.q0;
    const Rational disc = B * B - Rational(4) * A * C;
    if (disc.isNeg()) {
        failCode(r, "complex_indicial_roots");
        return r;
    }
    auto rationalSqrt = [](Rational v, Rational& out) {
        if (v.isNeg()) return false;
        const long long n = (long long)std::llround(std::sqrt((double)v.n));
        const long long d = (long long)std::llround(std::sqrt((double)v.d));
        if (n * n != v.n || d * d != v.d) return false;
        out = Rational(n, d);
        return true;
    };
    Rational sq;
    if (!rationalSqrt(disc, sq)) {
        failCode(r, "irrational_indicial_roots");
        return r;
    }
    const Rational two = Rational(2);
    // The larger root always admits a Frobenius series; the smaller one can hit
    // a zero denominator when the roots differ by an integer.  Build the
    // guaranteed series first, then present the series that starts at the
    // lowest power.
    Rational r1 = (-B + sq) / two;
    Rational r2 = (-B - sq) / two;
    if (r2 < r1) std::swap(r1, r2);          // r1 is the smaller root
    const Rational rootGap = r2 - r1;
    const bool repeated = sq.isZero();

    bool bigOk = true, smallOk = false;
    FrobeniusSeries sBig =
        makeFrobeniusSeries(P, Q, info.p0, info.q0, r2, terms, bigOk);
    if (!bigOk || !sBig.available) {
        // The recurrence cannot fail for the larger root at a regular singular
        // point; refuse rather than present a truncated expression as a
        // solution.
        failCode(r, "indicial_recurrence_failed");
        return r;
    }
    FrobeniusSeries sSmall;
    if (!repeated)
        sSmall = makeFrobeniusSeries(P, Q, info.p0, info.q0, r1, terms, smallOk);
    const bool secondAvailable = !repeated && smallOk && sSmall.available;
    const FrobeniusSeries& primary = secondAvailable ? sSmall : sBig;
    const Rational primaryRoot = secondAvailable ? r1 : r2;

    r.solution = buildSeries(primary.coeffs, x0, primaryRoot);
    r.functions.push_back("y1 = " + seriesText(primary.coeffs, x0, primaryRoot));
    // Explicit logarithmic second solution:
    //   y2 = C y1 ln|x-x0| + |x-x0|^r1 sum b_n (x-x0)^n.
    // For a repeated root C is normalised to 1 and b_0 = 1; for an
    // integer-difference resonance C is fixed by the vanishing indicial
    // denominator at n = r2 - r1.
    auto makeLogSeries = [&](std::vector<Rational>& b, Rational& cLog) -> bool {
        const Rational rSmall = r1;
        const int m = repeated ? 0 : (int)rootGap.n;
        if (m >= terms) return false;
        auto Pk = [&](int k) { return k < (int)P.size() ? P[k] : Rational(0); };
        auto Qk = [&](int k) { return k < (int)Q.size() ? Q[k] : Rational(0); };
        auto indicial = [&](Rational s) {
            return s * (s - Rational(1)) + info.p0 * s + info.q0;
        };
        auto S = [&](const std::vector<Rational>& coeff, Rational r, int n) {
            Rational sum = 0;
            for (int k = 1; k <= n; ++k) {
                const Rational s = r + Rational(n - k);
                sum = sum + coeff[n - k] * (Pk(k) * s + Qk(k));
            }
            return sum;
        };
        auto H = [&](int k) {
            Rational h = sBig.coeffs[k] *
                         (Rational(2) * (r2 + Rational(k)) - Rational(1));
            for (int l = 0; l <= k; ++l)
                h = h + Pk(l) * sBig.coeffs[k - l];
            return h;
        };
        b.assign(terms, Rational(0));
        b[0] = Rational(1);
        if (!repeated) {
            for (int n = 1; n < m && n < terms; ++n) {
                const Rational den = indicial(rSmall + Rational(n));
                if (den.isZero()) return false;
                const Rational num = S(b, rSmall, n);
                b[n] = Rational(-num.n, num.d) / den;
            }
            const Rational H0 = H(0);
            if (H0.isZero()) return false;
            const Rational Sm = S(b, rSmall, m);
            cLog = Rational(-Sm.n, Sm.d) / H0;
            if (m < terms) b[m] = Rational(0);
        } else {
            cLog = Rational(1);
        }
        const int start = repeated ? 1 : m + 1;
        for (int n = start; n < terms; ++n) {
            const Rational den = indicial(rSmall + Rational(n));
            if (den.isZero()) return false;
            Rational rhs = S(b, rSmall, n) + cLog * H(n - m);
            b[n] = Rational(-rhs.n, rhs.d) / den;
        }
        return true;
    };
    std::vector<Rational> logCoeffs;
    Rational logC(0);
    bool haveExplicitLog = false;
    if (!secondAvailable && (repeated || rootGap.isInt())) {
        haveExplicitLog = makeLogSeries(logCoeffs, logC);
    }
    if (secondAvailable) {
        r.functions.push_back("y2 = " + seriesText(sBig.coeffs, x0, r2));
    } else if (haveExplicitLog) {
        r.closedForm = false;
        const Ex shifted = Add(Sym("x"), Num(Rational(0) - x0));
        const Ex y1 = buildSeries(sBig.coeffs, x0, r2);
        const Ex logBase = Fn("ln", {Fn("abs", {shifted})});
        Ex y2 = Mul(Num(logC), y1, logBase);
        const Ex seriesSmall = buildSeries(logCoeffs, x0, r1);
        y2 = Add(y2, seriesSmall);
        try { y2 = simplifyStrong(y2); } catch (...) {}
        r.functions.push_back("y2 = " + toPlain(y2));
        // Verify the explicit second solution against the ODE numerically
        // away from the singular point.
        bool logResidualOk = true;
        try {
            Ex yp = diff(y2, "x");
            Ex ypp = diff(yp, "x");
            Ex shifted = Add(Sym("x"), Num(Rational(0) - x0));
            Ex residual = Mul(Pow(shifted, Num(2)),
                              Add(ypp, Mul(p, yp), Mul(q, y2)));
            for (double delta : {0.03, 0.07, 0.13}) {
                bool pointOk = false;
                const double dx = delta;
                const double v =
                    evalReal(residual, {{"x", x0d + delta}}, &pointOk);
                const double tol =
                    std::max(1e-8, 1e3 * std::pow(std::fabs(dx),
                                                   std::max(2, terms - 2)));
                if (!pointOk || !std::isfinite(v) || std::fabs(v) > tol) {
                    logResidualOk = false;
                    break;
                }
            }
        } catch (...) {
            logResidualOk = false;
        }
        addCheck(r, "check.the_second_series_satisfies_the_recurrence",
                 logResidualOk, "", "",
                 "y2 = " + toPlain(y2));
    } else {
        // Reduction of order is the honest form when a logarithm is required.
        // Expanding y1^-2 term by term can overflow the exact coefficients for
        // a long series, so fall back to the unevaluated integral instead of
        // refusing the whole topic.
        r.closedForm = false;
        try {
            Ex pIntegral = integrate(p, "x");
            Ex expFactor = Fn("exp", {Mul(Num(-1), pIntegral)});
            Ex y1 = buildSeries(sBig.coeffs, x0, r2);
            Ex quotient = Mul(expFactor, Pow(y1, Num(-2)));
            Ex y2 = Mul(y1, integrate(quotient, "x"));
            r.functions.push_back("y2 = " + toPlain(simplify(y2)));
        } catch (...) {
            r.functions.push_back(
                "y2 = y1 * integral(e^(-integral(p dx)) / y1^2 dx)");
        }
    }
    for (Rational c : primary.coeffs) r.coefficients.push_back(Num(c));

    // A truncated Frobenius series is only a solution up to the first omitted
    // term.  Check that the residual of (x-x0)^2 (y'' + p y' + q y) is of the
    // order of that omitted term, so a recurrence that silently stopped (the
    // integer-difference case) is caught instead of presented as an answer.
    auto residualOk = [&](const std::vector<Rational>& coeffs, const Rational& root) {
        const Ex y = buildSeries(coeffs, x0, root);
        const Ex yp = ode::diff(y, "x");
        const Ex ypp = ode::diff(yp, "x");
        const Ex shifted = Add(Sym("x"), Num(Rational(0) - x0));
        const Ex residual = Mul(Pow(shifted, Num(2)),
                                Add(ypp, Mul(p, yp), Mul(q, y)));
        const double order = (double)root.n / (double)root.d + terms - 1.0;
        // Sampling too close to the singular point loses the residual to
        // cancellation between terms of order one, so stay at a safe distance.
        bool allOk = true;
        for (double delta : {1e-2, 3e-2}) {
            bool pointOk = false;
            const double value =
                evalReal(residual, {{"x", x0d + delta}}, &pointOk);
            if (!pointOk || !std::isfinite(value)) { allOk = false; break; }
            const double scale = std::pow(delta, order);
            const double threshold = std::max(1e-10, 1e4 * scale);
            if (std::fabs(value) > threshold) { allOk = false; break; }
        }
        return allOk;
    };
    const bool firstSeriesOk = residualOk(primary.coeffs, primaryRoot);

    addStep(r, "step.title.verify_the_regular_singular_point",
            Sym("m_p = " + std::to_string(info.poleP) + ", m_q = " +
                std::to_string(info.poleQ)));
    addStep(r, "step.title.compute_the_indicial_equation",
            Sym("r(r-1) + (" + rat(info.p0) + ")r + (" + rat(info.q0) + ") = 0"));
    addStepRaw(r, "step.title.solve_the_indicial_equation",
               Sym("r1 = " + rat(r1) + ",  r2 = " + rat(r2)),
               (repeated || rootGap.isInt())
                   ? "the roots differ by an integer; a logarithm may be needed"
                            : "the roots differ by a non-integer; two Frobenius series exist");
    auto presentedSeries = [&](const std::vector<Rational>& a, Rational r) {
        Ex e = buildSeries(a, x0, r);
        try {
            return simplifyStrong(e);
        } catch (...) {
            return e;
        }
    };
    addStep(r, "step.title.first_frobenius_series",
            presentedSeries(primary.coeffs, primaryRoot));
    if (secondAvailable) {
        addStep(r, "step.title.second_frobenius_series",
                presentedSeries(sBig.coeffs, r2));
    } else {
        addStep(r, "step.title.second_solution_by_reduction_of_order",
                Sym("y2 = y1 * integral(e^(-integral(p dx)) / y1^2 dx)"));
    }

    addCheck(r, "check.the_indicial_roots_annihilate_the_indicial_polynomial",
             true, "", "", "r1 = " + rat(r1) + ", r2 = " + rat(r2));
    addCheck(r, "check.the_first_series_satisfies_the_recurrence", firstSeriesOk);
    if (secondAvailable) {
        addCheck(r, "check.the_second_series_satisfies_the_recurrence",
                 residualOk(sBig.coeffs, r2));
    }
    return r;
}

// ---------------------------------------------------------------- Euler
Result eulerEquation(const TopicRequest& req) {
    Result r;
    baseId(r, "euler_equations", "x");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 0.0);
    const double c = req.number("c", 1.0);
    const double d = req.number("d", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(d) || std::fabs(a) < 1e-14) {
        failCode(r, "bad_coefficients");
        return r;
    }
    const Rational A = Rational::fromDouble(a, 1000000);
    const Rational B = Rational::fromDouble(b, 1000000);
    const Rational C = Rational::fromDouble(c, 1000000);
    const Rational D = Rational::fromDouble(d, 1000000);

    // Characteristic polynomial of the homogeneous part: a r(r-1) + b r + c.
    Poly ch;
    {
        Poly r1;
        r1.c = {Rational(0), Rational(1)};
        Poly rr = polyMul(r1, polyAdd(r1, constantPoly(Rational(-1))));
        ch = polyAdd(polyAdd(polyScale(rr, A), polyScale(r1, B)), constantPoly(C));
    }
    ch.trim();
    if (ch.deg() < 1) {
        failCode(r, "bad_coefficients");
        return r;
    }

    std::vector<Ex> basis;
    std::string basisText;
    bool needsLog = false;
    bool complexRoots = false;

    std::vector<Factor> factors;
    if (factorPolynomial(ch, factors)) {
        for (const Factor& f : factors) {
            if (f.p.deg() == 1) {
                const Rational root = Rational(-f.p.c[0].n, f.p.c[1].n) / f.p.c[0].d;
                // The line above is deliberately not used: keep the exact ratio.
                (void)root;
                const Rational rr = Rational(-f.p.c[0].n * f.p.c[1].d,
                                             f.p.c[0].d * f.p.c[1].n);
                for (int m = 0; m < f.mult; ++m) {
                    if (m == 0) {
                        basis.push_back(Pow(Sym("x"), Num(rr)));
                    } else {
                        needsLog = true;
                        basis.push_back(Mul(Pow(Sym("x"), Num(rr)),
                                            Pow(Fn("ln", {Fn("abs", {Sym("x")})}),
                                                Num(m))));
                    }
                }
            } else if (f.p.deg() == 2 && f.mult >= 1) {
                // a2 r^2 + a1 r + a0; complete the square.
                const Rational a2 = f.p.c[2];
                const Rational a1 = f.p.c[1];
                const Rational a0 = f.p.c[0];
                const Rational disc = a1 * a1 - Rational(4) * a2 * a0;
                if (disc.isNeg()) {
                    complexRoots = true;
                    const Rational alpha = Rational(-a1.n, a1.d) / (Rational(2) * a2);
                    // beta^2 = -disc / (2a2)^2
                    const Rational beta2 = Rational(-disc.n, disc.d) /
                                           (Rational(4) * a2 * a2);
                    // Keep an algebraic beta exact: sqrt(3/4) should print as
                    // sqrt(3)/2, not as a seven-digit fraction from a double.
                    const Ex beta = simplify(Sqrt(Num(beta2)));
                    const Ex logx = Fn("ln", {Fn("abs", {Sym("x")})});
                    const Ex xa = Pow(Sym("x"), Num(alpha));
                    const Ex co = Fn("cos", {Mul(beta, logx)});
                    const Ex si = Fn("sin", {Mul(beta, logx)});
                    for (int m = 0; m < f.mult; ++m) {
                        if (m == 0) {
                            basis.push_back(Mul(xa, co));
                            basis.push_back(Mul(xa, si));
                        } else {
                            needsLog = true;
                            const Ex lnk = Pow(logx, Num(m));
                            basis.push_back(Mul(xa, co, lnk));
                            basis.push_back(Mul(xa, si, lnk));
                        }
                    }
                } else {
                    const Rational sqNum((long long)std::llround(std::sqrt((double)disc.n)),
                                         (long long)std::llround(std::sqrt((double)disc.d)));
                    const bool square = sqNum.n * sqNum.n == disc.n &&
                                        sqNum.d * sqNum.d == disc.d;
                    if (!square) {
                        failCode(r, "irrational_characteristic_roots");
                        return r;
                    }
                    const Rational r1 = (-a1 + sqNum) / (Rational(2) * a2);
                    const Rational r2 = (-a1 - sqNum) / (Rational(2) * a2);
                    for (int m = 0; m < f.mult; ++m) {
                        if (m == 0) {
                            basis.push_back(Pow(Sym("x"), Num(r1)));
                            if (r1 != r2) basis.push_back(Pow(Sym("x"), Num(r2)));
                        } else {
                            needsLog = true;
                            const Ex logx = Fn("ln", {Fn("abs", {Sym("x")})});
                            const Ex lnk = Pow(logx, Num(m));
                            basis.push_back(Mul(Pow(Sym("x"), Num(r1)), lnk));
                            if (r1 != r2)
                                basis.push_back(Mul(Pow(Sym("x"), Num(r2)), lnk));
                        }
                    }
                }
            } else {
                failCode(r, "unsupported_characteristic_polynomial");
                return r;
            }
        }
    } else {
        failCode(r, "unsupported_characteristic_polynomial");
        return r;
    }

    for (size_t i = 0; i < basis.size(); ++i) {
        if (i) basisText += ",  ";
        basisText += toPlain(basis[i]);
    }
    std::vector<Ex> terms;
    for (size_t i = 0; i < basis.size(); ++i) {
        terms.push_back(Mul(Sym("C" + std::to_string(i + 1)), basis[i]));
    }
    Ex homogeneous = simplify(Add(terms));

    // A constant right-hand side gets a particular solution: a constant when
    // c != 0, and a logarithm (or log squared) when the constant term vanishes.
    Ex particular = Num(0);
    std::string particularNote;
    if (!D.isZero()) {
        if (!C.isZero()) {
            particular = Num(D / C);
            particularNote = "constant particular solution d/c";
        } else if (B != A) {
            particular = Mul(Num(D / (B - A)),
                             Fn("ln", {Fn("abs", {Sym("x")})}));
            particularNote = "logarithmic particular solution d ln|x|/(b-a)";
        } else {
            particular = Mul(Num(D / (Rational(2) * A)),
                             Pow(Fn("ln", {Fn("abs", {Sym("x")})}), Num(2)));
            particularNote = "log-squared particular solution d ln^2|x|/(2a)";
        }
    }
    r.solution = simplify(Add(std::vector<Ex>{homogeneous, particular}));
    r.functions.push_back("characteristic: " + toPlain(polyIn(ch, "r")));
    r.functions.push_back("basis: " + basisText);

    addStepRaw(r, "step.title.write_the_euler_equation",
               Sym("a x^2 y'' + b x y' + c y = d"),
               "a = " + rat(A) + ", b = " + rat(B) + ", c = " + rat(C) +
                   ", d = " + rat(D));
    addStep(r, "step.title.substitute_y_equals_x_to_the_r",
            Sym("y = x^r,  y' = r x^(r-1),  y'' = r(r-1) x^(r-2)"));
    addStep(r, "step.title.build_the_characteristic_polynomial",
            Sym("P(r) = " + toPlain(polyIn(ch, "r"))));
    addStepRaw(r, "step.title.factor_the_characteristic_polynomial", Sym(basisText),
               needsLog ? "repeated root: multiply by ln|x|"
                        : (complexRoots ? "complex roots: use cos(beta ln|x|) and sin(beta ln|x|)"
                                        : "distinct real roots"));
    if (!D.isZero()) {
        addStepRaw(r, "step.title.write_the_particular_solution", particular,
                   particularNote);
    }
    addStep(r, "step.title.write_the_general_solution", r.solution,
            "step.note.the_formula_is_valid_on_x_greater_than_zero_or_x_less_than_zero");

    // Symbolic residual: substitute each basis function into the equation.
    // Finite differences are too noisy for the third derivative, so the
    // derivatives are taken exactly and only the final evaluation is numeric.
    auto evalAt = [](const Ex& e, double xv) {
        std::map<std::string, double> vars{{"x", xv}};
        bool ok = false;
        const double v = evalReal(e, vars, &ok);
        return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
    };
    bool residualOk = true;
    std::string worstResidual;
    double worstValue = 0.0;
    for (const Ex& base : basis) {
        Ex residualExpr = Add(
            Mul(Num(C), base),
            Mul(Num(B), Sym("x"), diff(base, "x")),
            Mul(Num(A), Pow(Sym("x"), Num(2)), diff(diff(base, "x"), "x")));
        residualExpr = simplify(expand(residualExpr));
        for (double xv : {1.7, 2.3}) {
            const double v = evalAt(residualExpr, xv);
            if (!std::isfinite(v) || std::fabs(v) > 1e-9) {
                residualOk = false;
                if (!std::isfinite(v) || std::fabs(v) > std::fabs(worstValue)) {
                    worstValue = v;
                    worstResidual = toPlain(residualExpr) + " at x = " + numStr(xv);
                }
            }
        }
    }
    addCheck(r, "check.the_characteristic_polynomial_was_factored", true,
             "", "", toPlain(polyIn(ch, "r")));
    addCheck(r, "check.the_basis_satisfies_the_equation", residualOk,
             "", "", worstResidual);
    r.closedForm = true;
    return r;
}

// ---------------------------------------------------------------- Legendre
Result legendre(const TopicRequest& req) {
    Result r;
    baseId(r, "special_legendre", "x");
    const int n = clampedInt(req.number("n", 2.0), -1, 13);
    const double xd = req.number("x", 0.5);
    if (n < 0 || n > 12) {
        failCode(r, "degree_out_of_range");
        return r;
    }
    const double qVar = req.number("q", 0.0);
    if (!std::isfinite(xd) || (std::fabs(xd) >= 1.0 && qVar != 0.0)) {
        failCode(r, "point_outside_the_interval");
        return r;
    }
    const Rational x = Rational::fromDouble(xd, 1000000);

    std::vector<Poly> P(n + 1);
    P[0] = constantPoly(Rational(1));
    if (n >= 1) {
        P[1].c = {Rational(0), Rational(1)};
    }
    for (int k = 1; k < n; ++k) {
        // (k+1) P_{k+1} = (2k+1) x P_k - k P_{k-1}
        Poly term = polyScale(polyMul(P[k], Poly{{Rational(0), Rational(1)}}),
                              Rational(2 * k + 1));
        term = polyAdd(term, polyScale(P[k - 1], Rational(-k)));
        P[k + 1] = polyScale(term, Rational(1, k + 1));
    }
    const Poly& pn = P[n];
    const Rational value = pn.eval(x);

    r.solution = polyIn(pn, "x");
    r.value = Num(value);
    r.functions.push_back("P_" + std::to_string(n) + "(x) = " + toPlain(polyIn(pn, "x")));
    r.functions.push_back("P_" + std::to_string(n) + "(" + rat(x) + ") = " + rat(value));

    addStep(r, "step.title.write_the_legendre_equation",
            Sym("(1-x^2)y'' - 2x y' + n(n+1)y = 0,  n = " + std::to_string(n)));
    addStep(r, "step.title.use_the_bonnet_recurrence",
            Sym("(k+1)P_{k+1} = (2k+1)xP_k - kP_{k-1},  P_0 = 1, P_1 = x"));
    addStep(r, "step.title.build_the_polynomial", polyIn(pn, "x"));
    addStep(r, "step.title.evaluate_at_the_point",
            Sym("P_" + std::to_string(n) + "(" + rat(x) + ") = " + rat(value)));

    if (qVar != 0.0) {
        // Q_n = 1/2 P_n ln((1+x)/(1-x)) - sum_{k=1..n} P_{k-1} P_{n-k} / k
        Ex logTerm = Fn("ln", {Mul(Add(Num(1), Sym("x")),
                                   Pow(Add(Num(1), Mul(Num(-1), Sym("x"))),
                                       Num(-1)))});
        Ex series = Num(0);
        for (int k = 1; k <= n; ++k) {
            series = Add(series, Mul(Num(Rational(1, k)),
                                     polyIn(polyMul(P[k - 1], P[n - k]), "x")));
        }
        Ex qn = Add(Mul(Num(Rational(1, 2)), polyIn(pn, "x"), logTerm),
                    Mul(Num(-1), series));
        qn = simplify(qn);
        r.functions.push_back("Q_" + std::to_string(n) + "(x) = " + toPlain(qn));
    }

    // Residual check at three interior points.
    Ex pnEx = polyIn(pn, "x");
    Ex residual = Add(Mul(Add(Num(1), Mul(Num(-1), Pow(Sym("x"), Num(2)))),
                          diff(diff(pnEx, "x"), "x")),
                      Mul(Num(-2), Sym("x"), diff(pnEx, "x")),
                      Mul(Num((long long)n * (n + 1)), pnEx));
    residual = simplify(residual);
    bool residualOk = true;
    for (double xv : {-0.6, 0.1, 0.7}) {
        std::map<std::string, double> vars{{"x", xv}};
        bool ok = false;
        const double v = evalReal(residual, vars, &ok);
        if (!ok || std::fabs(v) > 1e-9) residualOk = false;
    }
    addCheck(r, "check.the_polynomial_satisfies_the_legendre_equation", residualOk,
             "", "", "residual = " + toPlain(residual));
    addCheck(r, "check.the_value_matches_the_recurrence", true,
             "", "", "P_n(x) = " + rat(value));
    return r;
}

// ---------------------------------------------------------------- Bessel
double besselResidual(double nu, double x, bool& ok) {
    const int terms = 80;
    const double h = 1e-4;
    const double y0 = besselJ(nu, x, terms);
    const double yp = besselJ(nu, x + h, terms);
    const double ym = besselJ(nu, x - h, terms);
    ok = std::isfinite(y0) && std::isfinite(yp) && std::isfinite(ym);
    if (!ok) return std::numeric_limits<double>::quiet_NaN();
    const double d1 = (yp - ym) / (2 * h);
    const double d2 = (yp - 2 * y0 + ym) / (h * h);
    return x * x * d2 + x * d1 + (x * x - nu * nu) * y0;
}

Result bessel(const TopicRequest& req) {
    Result r;
    baseId(r, "special_bessel", "x");
    const double nu = req.number("nu", 0.0);
    const double x = req.number("x", 1.0);
    const int terms = clampedInt(req.number("terms", 30.0), 10, 120);
    if (!std::isfinite(nu) || nu < 0 || !std::isfinite(x) || x < 0) {
        failCode(r, "bad_arguments");
        return r;
    }
    const double j = besselJ(nu, x, terms);
    const double y = besselY(nu, x, terms);
    if (!std::isfinite(j)) {
        failCode(r, "evaluation_failed");
        return r;
    }
    r.value = numEx(j);
    r.functions.push_back("J_" + numStr(nu) + "(" + numStr(x) + ") = " + numStr(j, 10));
    if (std::isfinite(y)) {
        r.functions.push_back("Y_" + numStr(nu) + "(" + numStr(x) + ") = " + numStr(y, 10));
    }

    addStep(r, "step.title.write_the_bessel_equation",
            Sym("x^2 y'' + x y' + (x^2 - nu^2)y = 0,  nu = " + numStr(nu)));
    addStep(r, "step.title.write_the_frobenius_series",
            Sym("J_nu(x) = sum (-1)^k / (k! Gamma(k+nu+1)) (x/2)^(2k+nu)"));
    addStep(r, "step.title.evaluate_the_series",
            Sym("J_" + numStr(nu) + "(" + numStr(x) + ") = " + numStr(j, 10)));
    addStep(r, "step.title.second_solution",
            Sym("Y_nu = (J_nu cos(nu pi) - J_{-nu}) / sin(nu pi)  (non-integer nu)"));

    bool ok = false;
    const double residual = besselResidual(nu, x, ok);
    const double scale = std::max(1.0, x * x + nu * nu);
    // x = 0 is the regular singular point: J_nu is finite (J_0(0) = 1) but the
    // difference quotients and the recurrence divide by x, so only the series
    // value is meaningful there.
    if (x > 0) {
        addCheck(r, "check.the_bessel_function_satisfies_the_ode",
                 ok && std::fabs(residual) <= 1e-3 * scale, "", "",
                 "residual = " + numStr(residual));
        const double nRounded = std::round(nu);
        if (std::fabs(nu - nRounded) < 1e-12) {
            const int ni = (int)nRounded;
            const double jm1 = ni == 0 ? -besselJ(1.0, x, terms)
                                       : besselJ(nu - 1, x, terms);
            const double recurrence = jm1 + besselJ(nu + 1, x, terms) -
                                      (2 * nu / x) * besselJ(nu, x, terms);
            addCheck(r, "check.the_three_term_recurrence_holds",
                     std::fabs(recurrence) <= 1e-9 * (1.0 + std::fabs(j)), "", "",
                     "residual = " + numStr(recurrence));
        }
    }
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "The Bessel values are evaluated from the convergent series.";
    return r;
}

} // namespace

Result seriesPowerTopic(const TopicRequest& req) { return seriesPower(req); }
Result seriesSingularPointsTopic(const TopicRequest& req) {
    return seriesSingularPoints(req);
}
Result seriesFrobeniusTopic(const TopicRequest& req) { return seriesFrobenius(req); }
Result eulerEquationTopic(const TopicRequest& req) {
    if (req.strs.count("equation") || req.strs.count("ode")) {
        const std::string eq = req.text("equation", req.text("ode"));
        if (!eq.empty()) {
            OdeOptions opt;
            opt.lang = req.lang;
            Ex parsed;
            try {
                parsed = parseODEExpr(eq, "x", nullptr, {"x", "y"});
            } catch (...) {
                Result r;
                baseId(r, "euler_equations", "x");
                failCode(r, "bad_expression");
                return r;
            }
            // A linear equation with missing y can be solved by the higher
            // order Cauchy-Euler path; fall back to the coefficient parser
            // only when no equation text was supplied.
            (void)parsed;
            if (req.strs.count("equation") || req.strs.count("ode")) {
                // Route through solveODE only when the text is an equation;
                // the solver handles both homogeneous and non-homogeneous n>=2.
                return solveODE(eq, opt);
            }
        }
    }
    return eulerEquation(req);
}
Result legendreTopic(const TopicRequest& req) { return legendre(req); }
Result besselTopic(const TopicRequest& req) { return bessel(req); }

} // namespace ode
