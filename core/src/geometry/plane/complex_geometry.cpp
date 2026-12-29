// infinit — complex plane geometry workbenches: Möbius maps, inversion,
// stereographic projection and conformal angle preservation.
// SPDX-License-Identifier: Apache-2.0
#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <string>
#include <vector>

namespace ode {
namespace {

Ex simp(const Ex& e) { return simplifyStrong(e); }

struct CEx {
    Ex re, im;
};

CEx cZero() { return {Num(0), Num(0)}; }
CEx cReal(const Ex& e) { return {simp(e), Num(0)}; }

CEx cAdd(const CEx& a, const CEx& b) {
    return {simp(Add(a.re, b.re)), simp(Add(a.im, b.im))};
}
CEx cSub(const CEx& a, const CEx& b) {
    return {simp(Add(a.re, Mul(Num(-1), b.re))),
            simp(Add(a.im, Mul(Num(-1), b.im)))};
}
CEx cMul(const CEx& a, const CEx& b) {
    return {simp(Add(Mul(a.re, b.re), Mul(Num(-1), Mul(a.im, b.im)))),
            simp(Add(Mul(a.re, b.im), Mul(a.im, b.re)))};
}
CEx cConj(const CEx& a) {
    return {a.re, simp(Mul(Num(-1), a.im))};
}
Ex cNormSq(const CEx& a) {
    return simp(Add(Mul(a.re, a.re), Mul(a.im, a.im)));
}
bool cIsZero(const CEx& a) {
    return simp(a.re)->isZero() && simp(a.im)->isZero();
}
CEx cDiv(const CEx& a, const CEx& b) {
    const Ex d = cNormSq(b);
    const CEx num = cMul(a, cConj(b));
    return {simp(Mul(num.re, Pow(d, Num(-1)))),
            simp(Mul(num.im, Pow(d, Num(-1))))};
}
CEx cScale(const Ex& k, const CEx& a) {
    return {simp(Mul(k, a.re)), simp(Mul(k, a.im))};
}
CEx cNeg(const CEx& a) { return cScale(Num(-1), a); }

Ex cAbsApprox(const CEx& a) {
    return simp(Sqrt(cNormSq(a)));
}

std::string cText(const CEx& a) {
    const Ex re = simp(a.re);
    const Ex im = simp(a.im);
    if (re->isZero() && im->isZero()) return "0";
    if (im->isZero()) return toPlain(re);
    if (re->isZero()) {
        if (im->isNum() && im->num.n == 1 && im->num.d == 1) return "i";
        if (im->isNum() && im->num.n == -1 && im->num.d == 1) return "-i";
        return toPlain(im) + "*i";
    }
    return toPlain(re) + (im->isNum() && im->num.n < 0 ? " - " : " + ") +
           (im->isNum() && std::llabs(im->num.n) == 1 && im->num.d == 1
                ? "i"
                : toPlain(im->isNum() && im->num.n < 0 ? Num(-im->num) : im) +
                      "*i");
}

// Long decimal literals are parsed as exact rationals with huge powers of
// ten in the denominator.  Repeated complex arithmetic on them overflows the
// int64 rational representation; collapse such coordinates to a nearby small
// rational (well within the comparison tolerance) while keeping genuine exact
// fractions untouched.
Ex compactComplexPart(const Ex& e) {
    if (!e || !e->isNum()) return simp(e);
    if (e->num.d <= 1000) return simp(e);
    return Num(Rational::fromDouble(e->num.toDouble(), 1000));
}

bool isTerminatingDecimalDen(long long d) {
    while (d % 2 == 0) d /= 2;
    while (d % 5 == 0) d /= 5;
    return d == 1;
}

// Compact long decimal literals in the parsed tree before any simplification
// runs, so repeated complex arithmetic never starts from ~10^17 denominators.
Ex compactDecimalTree(const Ex& e) {
    if (!e) return e;
    if (e->isNum()) {
        const Rational& r = e->num;
        if (r.d > 1000 && isTerminatingDecimalDen(r.d)) {
            try {
                return Num(Rational::fromDouble(r.toDouble(), 1000));
            } catch (...) {
                return e;
            }
        }
        return e;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    bool changed = false;
    for (const auto& a : e->args) {
        Ex next = compactDecimalTree(a);
        changed = changed || next != a;
        args.push_back(std::move(next));
    }
    if (!changed) return e;
    switch (e->kind) {
        case Kind::Add: return Add(args);
        case Kind::Mul: return Mul(args);
        case Kind::Pow: return Pow(args[0], args[1]);
        case Kind::Func: return Fn(e->name, args);
        default: return e;
    }
}

bool parseComplex(const TopicRequest& req, const std::string& key,
                  const std::string& fallback, CEx* out) {
    const std::string raw = req.text(key, fallback);
    Ex e = compactDecimalTree(parseExpr(raw));
    if (!e) return false;
    e = simplifyStrong(simplify(e));
    Ex re, im;
    if (!splitRealImag(e, re, im)) return false;
    *out = {compactComplexPart(re), compactComplexPart(im)};
    return true;
}

bool parseComplexText(const std::string& raw, CEx* out) {
    Ex e = compactDecimalTree(parseExpr(raw));
    if (!e) return false;
    e = simplifyStrong(simplify(e));
    Ex re, im;
    if (!splitRealImag(e, re, im)) return false;
    *out = {compactComplexPart(re), compactComplexPart(im)};
    return true;
}

void addCStep(Result& r, const std::string& titleKey, const CEx& z,
              const std::string& noteKey) {
    geom::addStep(r, titleKey, Sym(cText(z)), noteKey);
}

std::string cdText(const std::complex<double>& z) {
    const double re = z.real(), im = z.imag();
    if (std::fabs(im) < 1e-12) return geom::decimalText(re, 10);
    if (std::fabs(re) < 1e-12) {
        if (std::fabs(im - 1.0) < 1e-12) return "i";
        if (std::fabs(im + 1.0) < 1e-12) return "-i";
        return geom::decimalText(im, 10) + "*i";
    }
    return geom::decimalText(re, 10) +
           (im < 0 ? " - " : " + ") +
           geom::decimalText(std::fabs(im), 10) + "*i";
}

// Numeric Mobius fallback used when repeated exact complex rational
// arithmetic overflows int64 on high-precision decimal inputs.
Result geomComplexPlaneMobiusNumeric(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_complex_plane", "x");
    CEx a, b, c, d;
    if (!parseComplex(req, "a", "1", &a) ||
        !parseComplex(req, "b", "i", &b) ||
        !parseComplex(req, "c", "1", &c) ||
        !parseComplex(req, "d", "i", &d)) {
        geom::failCode(r, "geom_bad_data");
        return r;
    }
    std::vector<CEx> z(4);
    const char* zKeys[] = {"z1", "z2", "z3", "z4"};
    const char* zFalls[] = {"0", "1", "2", "3"};
    for (int i = 0; i < 4; ++i) {
        if (!parseComplex(req, zKeys[i], zFalls[i], &z[static_cast<size_t>(i)])) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
    }
    auto toCd = [](const CEx& x, std::complex<double>* out) {
        bool okr = false, oki = false;
        const double re = geom::realValue(x.re, &okr);
        const double im = geom::realValue(x.im, &oki);
        if (!okr || !oki || !std::isfinite(re) || !std::isfinite(im)) return false;
        *out = {re, im};
        return true;
    };
    std::complex<double> A, B, C, D;
    std::complex<double> Z[4];
    bool parsed = toCd(a, &A) && toCd(b, &B) && toCd(c, &C) && toCd(d, &D);
    for (int i = 0; i < 4 && parsed; ++i)
        parsed = toCd(z[static_cast<size_t>(i)], &Z[i]);
    if (!parsed) {
        geom::failCode(r, "geom_bad_data");
        return r;
    }
    {
        const std::complex<double> det = A * D - B * C;
        if (std::abs(det) < 1e-12) {
            geom::failCode(r, "geom_singular_mobius");
            return r;
        }
        auto T = [&](std::complex<double> w) { return (A * w + B) / (C * w + D); };
        auto crossRatio = [](const std::complex<double> v[4]) {
            return ((v[0] - v[2]) * (v[1] - v[3])) /
                   ((v[0] - v[3]) * (v[1] - v[2]));
        };
        std::complex<double> img[4];
        for (int i = 0; i < 4; ++i) img[i] = T(Z[i]);
        const std::complex<double> crBefore = crossRatio(Z);
        const std::complex<double> crAfter = crossRatio(img);
        const std::complex<double> invT = T(Z[0]);
        const std::complex<double> invImage =
            (D * invT - B) / (-C * invT + A);
        const bool invOk = std::abs(invImage - Z[0]) < 1e-6;
        std::vector<std::string> fixed;
        if (std::abs(C) < 1e-12) {
            if (std::abs(D - A) > 1e-12) fixed.push_back(cdText(B / (D - A)));
        } else {
            const std::complex<double> disc =
                std::sqrt((D - A) * (D - A) + 4.0 * C * B);
            fixed.push_back(cdText(((A - D) + disc) / (2.0 * C)));
            fixed.push_back(cdText(((A - D) - disc) / (2.0 * C)));
        }
        r.solution = Sym("T(z1) = " + cdText(img[0]));
        r.functions.push_back("T(z) = (" + cdText(A) + " z + " + cdText(B) +
                              ") / (" + cdText(C) + " z + " + cdText(D) + ")");
        r.functions.push_back("det = " + cdText(det));
        for (int i = 0; i < 4; ++i)
            r.functions.push_back("T(z" + std::to_string(i + 1) + ") = " +
                                  cdText(img[i]));
        r.functions.push_back("cross_ratio_before = " + cdText(crBefore));
        r.functions.push_back("cross_ratio_after = " + cdText(crAfter));
        for (size_t i = 0; i < fixed.size(); ++i)
            r.functions.push_back("fixed" + std::to_string(i + 1) + " = " + fixed[i]);
        geom::addStep(r, "step.title.geom_mobius_map", Sym(cdText(img[0])),
                      "step.note.geom_mobius_map");
        geom::addStep(r, "step.title.geom_mobius_cross_ratio",
                      Sym(cdText(crBefore) + " = " + cdText(crAfter)),
                      "step.note.geom_mobius_cross_ratio");
        addCheck(r, "check.geom_mobius_determinant_nonzero",
                 std::abs(det) > 1e-12, "", "", "a d - b c != 0");
        addCheck(r, "check.geom_mobius_cross_ratio_invariant",
                 std::abs(crBefore - crAfter) < 1e-6, "", "",
                 "CR(Tz_1, Tz_2, Tz_3, Tz_4) = CR(z_1, z_2, z_3, z_4)");
        addCheck(r, "check.geom_mobius_inverse_round_trip", invOk, "", "",
                 "T^{-1}(T(z_1)) = z_1");
        addCheck(r, "check.geom_mobius_denominator_nonzero",
                 std::abs(C * Z[0] + D) > 1e-12, "", "", "c z_1 + d != 0");
        return r;
    }
}

// Differentiate an expression in the symbol z (real formal rules; complex
// coefficients are carried as ordinary expressions).
Ex diffZ(const Ex& e) {
    if (!e) return Num(0);
    if (e->isNum()) return Num(0);
    if (e->isSym("z")) return Num(1);
    if (e->isSym()) return Num(0);
    if (e->isAdd()) {
        Ex s = Num(0);
        for (const auto& a : e->args) s = Add(s, diffZ(a));
        return simp(s);
    }
    if (e->isMul()) {
        Ex sum = Num(0);
        for (size_t i = 0; i < e->args.size(); ++i) {
            Ex product = diffZ(e->args[i]);
            for (size_t j = 0; j < e->args.size(); ++j)
                if (j != i) product = Mul(product, e->args[j]);
            sum = Add(sum, product);
        }
        return simp(sum);
    }
    if (e->isPow() && e->args.size() == 2) {
        const Ex& base = e->args[0];
        const Ex& exp = e->args[1];
        // Only constant exponents are needed for analytic test functions.
        Ex db = diffZ(base);
        return simp(Mul(Mul(exp, Pow(base, Add(exp, Num(-1)))), db));
    }
    if (e->isFunc() && e->args.size() == 1) {
        const std::string& f = e->name;
        Ex inner = diffZ(e->args[0]);
        if (f == "sin")
            return simp(Mul(Fn("cos", {e->args[0]}), inner));
        if (f == "cos")
            return simp(Mul(Mul(Num(-1), Fn("sin", {e->args[0]})), inner));
        if (f == "exp") return simp(Mul(Fn("exp", {e->args[0]}), inner));
        if (f == "ln" || f == "log")
            return simp(Mul(Pow(e->args[0], Num(-1)), inner));
    }
    return Num(0);
}

bool evalCEx(const Ex& e, const CEx& z, CEx* out) {
    if (!e) return false;
    if (e->isNum()) {
        const Ex re = simp(e);
        *out = {re, Num(0)};
        return true;
    }
    if (e->isSym("z")) { *out = z; return true; }
    if (e->isSym("i")) { *out = {Num(0), Num(1)}; return true; }
    if (e->isSym("pi")) { *out = {Sym("pi"), Num(0)}; return true; }
    if (e->isSym()) return false;
    if (e->isAdd()) {
        CEx sum = cZero();
        for (const auto& a : e->args) {
            CEx v;
            if (!evalCEx(a, z, &v)) return false;
            sum = cAdd(sum, v);
        }
        *out = sum;
        return true;
    }
    if (e->isMul()) {
        CEx prod = cReal(Num(1));
        for (const auto& a : e->args) {
            CEx v;
            if (!evalCEx(a, z, &v)) return false;
            prod = cMul(prod, v);
        }
        *out = prod;
        return true;
    }
    if (e->isPow() && e->args.size() == 2) {
        double n = 0.0;
        bool ok = false;
        const Ex ev = simp(e->args[1]);
        if (!ev->isNum()) return false;
        n = evalReal(ev, {}, &ok);
        if (!ok || !std::isfinite(n) || std::fabs(n - std::round(n)) > 1e-9)
            return false;
        const int k = static_cast<int>(std::llround(n));
        CEx base;
        if (!evalCEx(e->args[0], z, &base)) return false;
        if (k >= 0) {
            CEx r = cReal(Num(1));
            for (int j = 0; j < k; ++j) r = cMul(r, base);
            *out = r;
            return true;
        }
        CEx r = cReal(Num(1));
        for (int j = 0; j < -k; ++j) r = cMul(r, base);
        if (cIsZero(r)) return false;
        *out = cDiv(cReal(Num(1)), r);
        return true;
    }
    if (e->isFunc() && e->args.size() == 1) {
        CEx a;
        if (!evalCEx(e->args[0], z, &a)) return false;
        const std::string& f = e->name;
        if (f == "exp") {
            // exp(a+bi) = exp(a)(cos b + i sin b) for numeric a.
            bool ok = false;
            const double ar = geom::realValue(a.re, &ok);
            if (!ok) return false;
            const double ai = geom::realValue(a.im, &ok);
            if (!ok) return false;
            const Ex eA = Num(Rational::fromDouble(std::exp(ar)));
            const Ex c = Fn("cos", {a.im});
            const Ex s = Fn("sin", {a.im});
            *out = {simp(Mul(eA, c)), simp(Mul(eA, s))};
            return true;
        }
        return false;
    }
    return false;
}

}  // namespace

Result geomComplexPlaneTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_complex_plane", "x");
    const std::string mode =
        [&]() {
            std::string t = req.text("case", "mobius");
            std::transform(t.begin(), t.end(), t.begin(),
                           [](unsigned char c) { return std::tolower(c); });
            return t;
        }();

    if (mode == "mobius") {
      try {
        CEx a, b, c, d;
        if (!parseComplex(req, "a", "1", &a) ||
            !parseComplex(req, "b", "i", &b) ||
            !parseComplex(req, "c", "1", &c) ||
            !parseComplex(req, "d", "i", &d)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        const CEx det = cSub(cMul(a, d), cMul(b, c));
        if (cIsZero(det)) {
            geom::failCode(r, "geom_singular_mobius");
            return r;
        }
        std::vector<CEx> z(4);
        const char* zKeys[] = {"z1", "z2", "z3", "z4"};
        const char* zFalls[] = {"0", "1", "2", "3"};
        for (int i = 0; i < 4; ++i) {
            if (!parseComplex(req, zKeys[i], zFalls[i], &z[static_cast<size_t>(i)])) {
                geom::failCode(r, "geom_bad_data");
                return r;
            }
        }
        auto T = [&](const CEx& w) {
            const CEx num = cAdd(cMul(a, w), b);
            const CEx den = cAdd(cMul(c, w), d);
            return cDiv(num, den);
        };
        auto crossRatio = [&](const std::vector<CEx>& v) {
            const CEx num = cMul(cSub(v[0], v[2]), cSub(v[1], v[3]));
            const CEx den = cMul(cSub(v[0], v[3]), cSub(v[1], v[2]));
            return cDiv(num, den);
        };
        std::vector<CEx> img(4);
        for (int i = 0; i < 4; ++i) img[static_cast<size_t>(i)] = T(z[static_cast<size_t>(i)]);
        const CEx crBefore = crossRatio(z);
        const CEx crAfter = crossRatio(img);
        const CEx crDiff = cSub(crBefore, crAfter);
        // Inverse map coefficients (d, -b, -c, a).
        const CEx invT = T(z[0]);
        // T^{-1}(T(z0)) using inverse formula.
        const CEx invImage = cDiv(
            cAdd(cMul(d, invT), cNeg(b)),
            cAdd(cMul(cNeg(c), invT), a));
        const Ex invErr = cNormSq(cSub(invImage, z[0]));
        const bool invOk = geom::nearEqual(invErr, Num(0), 1e-8);
        // Fixed points of c z^2 + (d-a) z - b = 0.
        std::vector<std::string> fixed;
        const bool linear = cIsZero(c);
        if (linear) {
            const CEx denom = cSub(d, a);
            if (!cIsZero(denom)) {
                const CEx fp = cDiv(b, denom);
                fixed.push_back(cText(fp));
            }
        } else {
            // Use numeric quadratic roots for the presentation.
            auto cval = [](const CEx& x, double* re, double* im) {
                *re = geom::realValue(x.re);
                *im = geom::realValue(x.im);
                return std::isfinite(*re) && std::isfinite(*im);
            };
            double ar, ai, br, bi, cr, ci, dr, di;
            cval(a, &ar, &ai); cval(b, &br, &bi);
            cval(c, &cr, &ci); cval(d, &dr, &di);
            const std::complex<double> Ac(cr, ci), Bc(dr - ar, di - ai),
                Cc(-br, -bi);
            const std::complex<double> disc =
                std::sqrt(Bc * Bc - 4.0 * Ac * Cc);
            const std::complex<double> r1 = (-Bc + disc) / (2.0 * Ac);
            const std::complex<double> r2 = (-Bc - disc) / (2.0 * Ac);
            auto fmt = [](const std::complex<double>& q) {
                std::string s = geom::decimalText(q.real(), 8);
                if (std::fabs(q.imag()) > 1e-12)
                    s += (q.imag() < 0 ? " - " : " + ") +
                         geom::decimalText(std::fabs(q.imag()), 8) + "*i";
                return s;
            };
            fixed.push_back(fmt(r1));
            fixed.push_back(fmt(r2));
        }
        r.solution = Sym("T(z1) = " + cText(img[0]));
        r.functions.push_back("T(z) = (" + cText(a) + " z + " + cText(b) +
                              ") / (" + cText(c) + " z + " + cText(d) + ")");
        r.functions.push_back("det = " + cText(det));
        for (int i = 0; i < 4; ++i)
            r.functions.push_back("T(z" + std::to_string(i + 1) + ") = " +
                                  cText(img[static_cast<size_t>(i)]));
        r.functions.push_back("cross_ratio_before = " + cText(crBefore));
        r.functions.push_back("cross_ratio_after = " + cText(crAfter));
        for (size_t i = 0; i < fixed.size(); ++i)
            r.functions.push_back("fixed" + std::to_string(i + 1) + " = " + fixed[i]);
        addCStep(r, "step.title.geom_mobius_map", img[0],
                 "step.note.geom_mobius_map");
        geom::addStep(r, "step.title.geom_mobius_cross_ratio",
                      Sym(cText(crBefore) + " = " + cText(crAfter)),
                      "step.note.geom_mobius_cross_ratio");
        addCheck(r, "check.geom_mobius_determinant_nonzero",
                 !cIsZero(det), "", "", "a d - b c != 0");
        addCheck(r, "check.geom_mobius_cross_ratio_invariant",
                 geom::nearEqual(cNormSq(crDiff), Num(0), 1e-8), "", "",
                 "CR(Tz_1, Tz_2, Tz_3, Tz_4) = CR(z_1, z_2, z_3, z_4)");
        addCheck(r, "check.geom_mobius_inverse_round_trip", invOk, "", "",
                 "T^{-1}(T(z_1)) = z_1");
        addCheck(r, "check.geom_mobius_denominator_nonzero",
                 !cIsZero(cAdd(cMul(c, z[0]), d)), "", "", "c z_1 + d != 0");
        return r;
      } catch (const std::exception&) {
        r = Result();
        return geomComplexPlaneMobiusNumeric(req);
      }
    }

    if (mode == "inversion") {
        CEx z, center;
        if (!parseComplex(req, "z", "1+i", &z) ||
            !parseComplex(req, "c", "0", &center)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        const Ex R = geom::parseCoord(req, "R", "2");
        const Ex r2 = simp(geom::sq(R));
        if (!geom::positive(R)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const CEx diff = cSub(z, center);
        if (cIsZero(diff)) {
            geom::failCode(r, "geom_inversion_center");
            return r;
        }
        const CEx image = cAdd(center, cDiv(cReal(r2), cConj(diff)));
        // Involutivity I(I(z)) = z.
        const CEx diff2 = cSub(image, center);
        if (cIsZero(diff2)) {
            geom::failCode(r, "geom_inversion_center");
            return r;
        }
        const CEx image2 = cAdd(center, cDiv(cReal(r2), cConj(diff2)));
        const CEx roundTrip = cSub(image2, z);
        const Ex prod = simp(Mul(cAbsApprox(diff), cAbsApprox(diff2)));
        r.solution = Sym("z' = " + cText(image));
        r.functions.push_back("z = " + cText(z));
        r.functions.push_back("center = " + cText(center));
        r.functions.push_back("radius = " + toPlain(R));
        r.functions.push_back("image = " + cText(image));
        r.functions.push_back("image_twice = " + cText(image2));
        r.functions.push_back("distance_product = " + toPlain(prod));
        addCStep(r, "step.title.geom_circle_inversion", image,
                 "step.note.geom_circle_inversion");
        geom::addStep(r, "step.title.geom_inversion_involution",
                      Sym("I(I(z)) = " + cText(image2)),
                      "step.note.geom_inversion_involution");
        addCheck(r, "check.geom_inversion_involution",
                 geom::nearEqual(cNormSq(roundTrip), Num(0), 1e-8), "", "",
                 "I(I(z)) = z");
        addCheck(r, "check.geom_inversion_distance_product",
                 geom::nearEqual(prod, R, 1e-8), "", "",
                 "|z - c| |z' - c| = R^2");
        const Ex collinearErr = simp(Add(Mul(diff.re, diff2.im),
                                         Mul(Num(-1),
                                             Mul(diff.im, diff2.re))));
        addCheck(r, "check.geom_inversion_collinear",
                 geom::nearEqual(collinearErr, Num(0), 1e-8), "", "",
                 "(z - c) and (z' - c) have the same argument");
        return r;
    }

    if (mode == "stereographic") {
        CEx zInput;
        bool hasZ = req.strs.find("z") != req.strs.end() ||
                    req.nums.find("z") != req.nums.end();
        Ex X, Y, Z;
        if (hasZ) {
            if (!parseComplex(req, "z", "0", &zInput)) {
                geom::failCode(r, "geom_bad_data");
                return r;
            }
            const Ex n2 = cNormSq(zInput);
            const Ex den = simp(Add(n2, Num(1)));
            X = simp(Mul(Num(2), Mul(zInput.re, Pow(den, Num(-1)))));
            Y = simp(Mul(Num(2), Mul(zInput.im, Pow(den, Num(-1)))));
            Z = simp(Mul(Add(n2, Num(-1)), Pow(den, Num(-1))));
        } else {
            X = geom::parseCoord(req, "X", "3/5");
            Y = geom::parseCoord(req, "Y", "4/5");
            Z = geom::parseCoord(req, "Z", "0");
        }
        const Ex normSq = simp(Add({geom::sq(X), geom::sq(Y), geom::sq(Z)}));
        if (!geom::nearEqual(normSq, Num(1), 1e-8)) {
            geom::failCode(r, "geom_point_not_on_sphere");
            return r;
        }
        const Ex den = simp(Add(Num(1), Mul(Num(-1), Z)));
        if (geom::isZeroEx(den)) {
            geom::failCode(r, "geom_stereographic_north_pole");
            return r;
        }
        const CEx zMap{simp(Mul(X, Pow(den, Num(-1)))),
                       simp(Mul(Y, Pow(den, Num(-1))))};
        const Ex n2 = cNormSq(zMap);
        const Ex denInv = simp(Add(n2, Num(1)));
        const Ex X2 = simp(Mul(Num(2), Mul(zMap.re, Pow(denInv, Num(-1)))));
        const Ex Y2 = simp(Mul(Num(2), Mul(zMap.im, Pow(denInv, Num(-1)))));
        const Ex Z2 = simp(Mul(Add(n2, Num(-1)), Pow(denInv, Num(-1))));
        r.solution = Sym("z = " + cText(zMap));
        r.functions.push_back("sphere = (" + toPlain(X) + ", " + toPlain(Y) +
                              ", " + toPlain(Z) + ")");
        r.functions.push_back("plane = " + cText(zMap));
        r.functions.push_back("round_trip = (" + toPlain(X2) + ", " +
                              toPlain(Y2) + ", " + toPlain(Z2) + ")");
        addCStep(r, "step.title.geom_stereographic_forward", zMap,
                 "step.note.geom_stereographic_forward");
        geom::addStep(r, "step.title.geom_stereographic_inverse",
                      Sym("(" + toPlain(X2) + ", " + toPlain(Y2) + ", " +
                          toPlain(Z2) + ")"),
                      "step.note.geom_stereographic_inverse");
        addCheck(r, "check.geom_stereographic_unit_sphere",
                 geom::nearEqual(normSq, Num(1), 1e-8), "", "",
                 "X^2 + Y^2 + Z^2 = 1");
        addCheck(r, "check.geom_stereographic_round_trip",
                 geom::nearEqual(X2, X, 1e-8) &&
                     geom::nearEqual(Y2, Y, 1e-8) &&
                     geom::nearEqual(Z2, Z, 1e-8),
                 "", "", "inverse(forward(P)) = P");
        addCheck(r, "check.geom_stereographic_pole_excluded",
                 !geom::isZeroEx(den), "", "", "1 - Z != 0");
        addCheck(r, "check.geom_stereographic_plane_identity",
                 geom::nearEqual(Add(geom::sq(X2), geom::sq(Y2), geom::sq(Z2)),
                                 Num(1), 1e-8),
                 "", "", "the inverse image lies on the unit sphere");
        return r;
    }

    if (mode == "conformal") {
        const std::string fRaw = req.text("f", "z^2");
        Ex f = simplify(parseExpr(fRaw));
        if (!f) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        CEx z0, v1, v2;
        if (!parseComplex(req, "z0", "1+i", &z0) ||
            !parseComplex(req, "v1", "1", &v1) ||
            !parseComplex(req, "v2", "i", &v2)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        const CEx df = [&]() {
            Ex der = diffZ(f);
            CEx val;
            if (evalCEx(der, z0, &val)) return val;
            return cZero();
        }();
        const CEx fval = [&]() {
            CEx val;
            if (evalCEx(f, z0, &val)) return val;
            return cZero();
        }();
        if (cIsZero(df)) {
            geom::failCode(r, "geom_conformal_critical_point");
            return r;
        }
        if (cIsZero(v1) || cIsZero(v2)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        const CEx w1 = cMul(df, v1);
        const CEx w2 = cMul(df, v2);
        auto angleBetween = [&](const CEx& p, const CEx& q) {
            double pr = geom::realValue(p.re), pi = geom::realValue(p.im);
            double qr = geom::realValue(q.re), qi = geom::realValue(q.im);
            return std::atan2(pr * qi - pi * qr, pr * qr + pi * qi);
        };
        const double angBefore = angleBetween(v1, v2);
        const double angAfter = angleBetween(w1, w2);
        const double angleDiff = std::fabs(angBefore - angAfter);
        const Ex scale1Sq = cNormSq(df);
        const double ratio1 = geom::realValue(cNormSq(w1)) /
                              std::max(1e-18, geom::realValue(cNormSq(v1)));
        const double ratio2 = geom::realValue(cNormSq(w2)) /
                              std::max(1e-18, geom::realValue(cNormSq(v2)));
        const double derivativeSize = geom::realValue(scale1Sq);
        r.solution = Sym("f'(z0) = " + cText(df));
        r.functions.push_back("f(z0) = " + cText(fval));
        r.functions.push_back("derivative = " + cText(df));
        r.functions.push_back("v1_image = " + cText(w1));
        r.functions.push_back("v2_image = " + cText(w2));
        r.functions.push_back("angle_before = " +
                              geom::decimalText(angBefore * 180.0 / geom::kPi, 6) +
                              " deg");
        r.functions.push_back("angle_after = " +
                              geom::decimalText(angAfter * 180.0 / geom::kPi, 6) +
                              " deg");
        geom::addStep(r, "step.title.geom_conformal_derivative",
                      Sym(cText(df)),
                      "step.note.geom_conformal_derivative");
        geom::addStep(r, "step.title.geom_conformal_angle_preservation",
                      Sym("angle = " +
                          geom::decimalText(angAfter * 180.0 / geom::kPi, 6) +
                          " deg"),
                      "step.note.geom_conformal_angle_preservation");
        addCheck(r, "check.geom_conformal_derivative_nonzero",
                 !cIsZero(df), "", "", "f'(z_0) != 0");
        addCheck(r, "check.geom_conformal_angle_preserved",
                 angleDiff <= 1e-7 ||
                     std::fabs(angleDiff - 2.0 * geom::kPi) <= 1e-7,
                 "", "", "arg(f'(z_0) v_1) - arg(f'(z_0) v_2) = arg(v_1) - arg(v_2)");
        addCheck(r, "check.geom_conformal_scale_equality",
                 std::fabs(ratio1 - ratio2) <=
                     1e-7 * std::max(1.0, std::max(ratio1, ratio2)),
                 "", "", "|df(v_1)| / |v_1| = |df(v_2)| / |v_2| = |f'(z_0)|");
        addCheck(r, "check.geom_conformal_scale_factor",
                 std::fabs(ratio1 - derivativeSize) <=
                     1e-7 * std::max(1.0, derivativeSize),
                 "", "", "|df(v)| = |f'(z_0)| |v|");
        addCheck(r, "check.geom_conformal_tangent_vectors",
                 !cIsZero(v1) && !cIsZero(v2), "", "",
                 "v_1 and v_2 are nonzero tangent vectors");
        return r;
    }

    geom::failCode(r, "geom_unknown_case", mode);
    return r;
}

}  // namespace ode
