// infinit — complex analysis workbench: Cauchy–Riemann equations, harmonic
// conjugates, complex transcendental identities, Cauchy contour integrals and
// residues.
// SPDX-License-Identifier: Apache-2.0
#include "analysis/calculus/calculus_topics.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace {

std::string lowerText(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string numStr(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-12);
}

std::string complexText(const std::complex<double>& z, int digits = 8) {
    const double re = std::fabs(z.real()) < 1e-12 * (1.0 + std::abs(z.real()))
                          ? 0.0
                          : z.real();
    const double im = std::fabs(z.imag()) < 1e-12 * (1.0 + std::abs(z.imag()))
                          ? 0.0
                          : z.imag();
    if (im == 0.0) return numStr(re, digits);
    if (re == 0.0) {
        if (im == 1.0) return "i";
        if (im == -1.0) return "-i";
        return numStr(im, digits) + "*i";
    }
    const double absIm = std::fabs(im);
    const std::string imPart =
        absIm == 1.0 ? "i" : numStr(absIm, digits) + "*i";
    return numStr(re, digits) + (im < 0.0 ? " - " : " + ") + imPart;
}

bool parseTopicExpr(const std::string& raw, Ex& out, std::string& detail) {
    try {
        out = parseExpr(raw);
        if (!out) {
            detail = "empty expression";
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        detail = e.what();
        return false;
    } catch (...) {
        detail = "expression could not be parsed";
        return false;
    }
}

Ex simp(const Ex& e) { return simplifyStrong(e); }

bool zeroExact(const Ex& e) {
    if (!e) return false;
    try {
        if (simplifyStrong(expand(e))->isZero()) return true;
        if (simplifyStrong(e)->isZero()) return true;
    } catch (...) {
    }
    return false;
}

bool zeroVerified(const Ex& e, const std::vector<std::string>& vars) {
    if (zeroExact(e)) return true;
    try {
        return numericallyZero(e, vars, 8, 1e-8);
    } catch (...) {
        return false;
    }
}

bool parseComplexValue(const std::string& raw, std::complex<double>& out) {
    Ex e;
    std::string detail;
    if (!parseTopicExpr(raw, e, detail)) return false;
    bool ok = false;
    out = evalComplex(e, {}, &ok);
    return ok && std::isfinite(out.real()) && std::isfinite(out.imag());
}

bool splitComplexFunction(const Ex& f, Ex& u, Ex& v, const std::string& xv,
                          const std::string& yv) {
    Ex substituted = substitute(f, "z", Add(Sym(xv), Mul(Sym("i"), Sym(yv))));
    Ex expanded = simplifyStrong(expand(substituted));
    Ex re, im;
    if (!splitRealImag(expanded, re, im)) return false;
    u = simp(re);
    v = simp(im);
    return u != nullptr && v != nullptr;
}

std::complex<double> contourIntegral(
    const Ex& f, const std::complex<double>& center, double radius, int n,
    const std::string& var, bool divideByCenter, bool& ok) {
    ok = false;
    if (radius <= 0.0 || !std::isfinite(radius) || n < 4) return {0.0, 0.0};
    std::complex<double> sum(0.0, 0.0);
    const double dt = 2.0 * kPi / static_cast<double>(n);
    for (int k = 0; k < n; ++k) {
        const double t = dt * static_cast<double>(k);
        const std::complex<double> unit(std::cos(t), std::sin(t));
        const std::complex<double> z = center + radius * unit;
        bool tok = false;
        const std::complex<double> fv = evalComplex(f, {{var, z}}, &tok);
        if (!tok || !std::isfinite(fv.real()) || !std::isfinite(fv.imag()))
            return {0.0, 0.0};
        // dz/dt = i R e^{it} = i R unit
        std::complex<double> dzdt = std::complex<double>(0.0, radius) * unit;
        std::complex<double> value = fv * dzdt;
        if (divideByCenter) {
            const std::complex<double> denom = z - center;
            if (std::abs(denom) <= 1e-300) return {0.0, 0.0};
            value /= denom;
        }
        sum += value;
    }
    ok = true;
    return sum * dt;
}

// ---------------------------------------------------------------- Cauchy–Riemann
void runCauchyRiemann(const TopicRequest& req, Result& r) {
    const std::string xv = req.text("x", "x");
    const std::string yv = req.text("y", "y");
    std::string uRaw = req.text("u", "");
    std::string vRaw = req.text("v", "");
    std::string fRaw = req.text("f", "");

    Ex u, v;
    if (uRaw.empty() || vRaw.empty()) {
        if (fRaw.empty()) {
            uRaw = "x^2 - y^2";
            vRaw = "2*x*y";
        } else {
            Ex f;
            std::string detail;
            if (!parseTopicExpr(fRaw, f, detail)) {
                r.errorDetail = detail;
                failCode(r, "bad_expression");
                return;
            }
            if (!splitComplexFunction(f, u, v, xv, yv)) {
                failCode(r, "unsupported_form");
                return;
            }
        }
    }
    std::string detail;
    if (!u) {
        if (!parseTopicExpr(uRaw, u, detail)) {
            r.errorDetail = "u: " + detail;
            failCode(r, "bad_expression");
            return;
        }
        u = simp(u);
    }
    if (!v) {
        if (!parseTopicExpr(vRaw, v, detail)) {
            r.errorDetail = "v: " + detail;
            failCode(r, "bad_expression");
            return;
        }
        v = simp(v);
    }

    const Ex ux = simp(diff(u, xv));
    const Ex uy = simp(diff(u, yv));
    const Ex vx = simp(diff(v, xv));
    const Ex vy = simp(diff(v, yv));
    Ex residual1 = simp(expand(Add(ux, Mul(Num(-1), vy))));
    Ex residual2 = simp(expand(Add(uy, vx)));
    const bool cr1 = zeroVerified(residual1, {xv, yv});
    const bool cr2 = zeroVerified(residual2, {xv, yv});
    addCheck(r, "check.complex_cauchy_riemann_ux_equals_vy", cr1, "", "",
             "u_x - v_y = " + toPlain(residual1));
    addCheck(r, "check.complex_cauchy_riemann_uy_equals_neg_vx", cr2, "", "",
             "u_y + v_x = " + toPlain(residual2));

    const Ex derivative =
        simp(Add(ux, Mul(Sym("i"), vx)));
    addStep(r, "step.title.complex_write_cauchy_riemann",
            Sym("u = " + toPlain(u) + ",   v = " + toPlain(v)),
            "step.note.complex_cauchy_riemann_conditions");
    addStep(r, "step.title.complex_analytic_derivative",
            Sym("f'(z) = u_x + i v_x = " + toPlain(derivative)));
    r.functions.push_back("u_x = " + toPlain(ux));
    r.functions.push_back("u_y = " + toPlain(uy));
    r.functions.push_back("v_x = " + toPlain(vx));
    r.functions.push_back("v_y = " + toPlain(vy));
    r.functions.push_back("f'(z) = " + toPlain(derivative));
    r.solution = Sym("f'(z) = " + toPlain(derivative) + ",   f(z) = " +
                     toPlain(u) + " + i (" + toPlain(v) + ")");
    r.closedForm = true;
    r.numericOnly = false;
    r.method = "Cauchy-Riemann equations with exact symbolic derivatives";
}

// ---------------------------------------------------------------- harmonic
void runHarmonic(const TopicRequest& req, Result& r) {
    const std::string xv = req.text("x", "x");
    const std::string yv = req.text("y", "y");
    std::string uRaw = req.text("u", "");
    const std::string uKey = uRaw;
    Ex u;
    std::string detail;
    if (uKey.empty()) {
        const std::string fRaw = req.text("f", "");
        if (!fRaw.empty()) {
            Ex f;
            if (!parseTopicExpr(fRaw, f, detail)) {
                r.errorDetail = detail;
                failCode(r, "bad_expression");
                return;
            }
            Ex v;
            if (!splitComplexFunction(f, u, v, xv, yv)) {
                failCode(r, "unsupported_form");
                return;
            }
        } else {
            uRaw = "x^2 - y^2";
        }
    }
    if (!u) {
        if (!parseTopicExpr(uRaw, u, detail)) {
            r.errorDetail = detail;
            failCode(r, "bad_expression");
            return;
        }
        u = simp(u);
    }

    const Ex ux = simp(diff(u, xv));
    const Ex uy = simp(diff(u, yv));
    const Ex uxx = simp(diff(ux, xv));
    const Ex uyy = simp(diff(uy, yv));
    Ex laplacian = simp(expand(Add(uxx, uyy)));
    const bool harmonic = zeroVerified(laplacian, {xv, yv});
    addCheck(r, "check.complex_harmonic_laplacian_zero", harmonic, "", "",
             "Delta u = u_xx + u_yy = " + toPlain(laplacian));

    // Construct a harmonic conjugate v = integral(u_x dy) + g(x) with
    // v_x = -u_y.  Then g'(x) = -u_y - d/dx integral(u_x dy).
    bool vClosed = true;
    Ex v0 = nullptr;
    try {
        v0 = integrate(ux, yv, &vClosed);
    } catch (...) {
        v0 = nullptr;
    }
    Ex v = nullptr;
    bool conjugateOk = false;
    if (v0 && vClosed && !hasUnevaluatedIntegral(v0)) {
        v0 = simp(v0);
        const Ex v0x = simp(diff(v0, xv));
        const Ex gPrime = simp(Add(Mul(Num(-1), uy), Mul(Num(-1), v0x)));
        bool gClosed = true;
        Ex g = nullptr;
        try {
            g = integrate(gPrime, xv, &gClosed);
        } catch (...) {
            g = nullptr;
        }
        if (g && gClosed && !hasUnevaluatedIntegral(g)) {
            v = simp(Add(v0, g));
            const Ex vx = simp(diff(v, xv));
            const Ex vy = simp(diff(v, yv));
            const Ex cr1 = simp(expand(Add(vx, uy)));
            const Ex cr2 = simp(expand(Add(vy, Mul(Num(-1), ux))));
            const bool ok1 = zeroVerified(cr1, {xv, yv});
            const bool ok2 = zeroVerified(cr2, {xv, yv});
            conjugateOk = ok1 && ok2;
            addCheck(r, "check.complex_harmonic_conjugate_cauchy_riemann",
                     conjugateOk, "", "",
                     "v_x + u_y = " + toPlain(cr1) + ",  v_y - u_x = " +
                         toPlain(cr2));
        }
    }
    if (!conjugateOk) {
        addCheck(r, "check.complex_harmonic_conjugate_cauchy_riemann", false,
                 "", "", "harmonic conjugate could not be constructed");
    }

    addStep(r, "step.title.complex_laplacian",
            Sym("u_xx = " + toPlain(uxx) + ",   u_yy = " + toPlain(uyy) +
                ",   Delta u = " + toPlain(laplacian)),
            "step.note.complex_laplacian_zero");
    if (v) {
        addStep(r, "step.title.complex_harmonic_conjugate",
                Sym("v = " + toPlain(v) + ",   f(z) = u + i v"),
                "step.note.complex_conjugate_construction");
    }
    r.functions.push_back("u_xx = " + toPlain(uxx));
    r.functions.push_back("u_yy = " + toPlain(uyy));
    r.functions.push_back("Delta u = " + toPlain(laplacian));
    if (v) {
        r.functions.push_back("v = " + toPlain(v));
        r.functions.push_back("f(z) = " + toPlain(u) + " + i (" +
                              toPlain(v) + ")");
        r.solution = Sym("v(x, y) = " + toPlain(v) + ",   f(z) = u + i v = " +
                         toPlain(u) + " + i (" + toPlain(v) + ")");
    } else {
        r.solution = Sym("Delta u = " + toPlain(laplacian));
    }
    r.closedForm = v != nullptr && vClosed;
    r.numericOnly = false;
    r.method = "Laplacian and harmonic-conjugate integration";
}

// ---------------------------------------------------------------- transcendental
void runTranscendental(const TopicRequest& req, Result& r) {
    const std::string zRaw = req.text("z0", "");
    double x0 = req.number("x0", 0.7);
    double y0 = req.number("y0", 0.4);
    if (!zRaw.empty()) {
        std::complex<double> zc;
        if (!parseComplexValue(zRaw, zc)) {
            failCode(r, "bad_expression");
            return;
        }
        x0 = zc.real();
        y0 = zc.imag();
    }
    if (!std::isfinite(x0) || !std::isfinite(y0)) {
        failCode(r, "bad_argument");
        return;
    }
    const std::complex<double> zc(x0, y0);
    if (std::abs(zc) <= 1e-14) {
        failCode(r, "bad_argument");
        return;
    }

    auto evalFn = [&](const std::string& name, bool& ok) {
        Ex e = parseExpr(name + "(z)");
        const std::complex<double> v = evalComplex(e, {{"z", zc}}, &ok);
        return v;
    };
    bool okSin = false, okCos = false, okSinh = false, okCosh = false;
    bool okLog = false, okExpLog = false;
    const std::complex<double> sv = evalFn("sin", okSin);
    const std::complex<double> cv = evalFn("cos", okCos);
    const std::complex<double> shv = evalFn("sinh", okSinh);
    const std::complex<double> chv = evalFn("cosh", okCosh);
    const std::complex<double> lv = evalFn("ln", okLog);

    Ex sinExpr = parseExpr("sin(z)");
    Ex cosExpr = parseExpr("cos(z)");
    Ex expExpr = parseExpr("exp(z)");
    Ex logExpr = parseExpr("ln(z)");
    const std::complex<double> ez = evalComplex(expExpr, {{"z", lv}}, &okExpLog);

    const bool baseOk = okSin && okCos && okSinh && okCosh && okLog && okExpLog;
    const double scale =
        std::max({1.0, std::abs(sv), std::abs(cv), std::abs(zc)});
    const std::complex<double> py = sv * sv + cv * cv;
    const bool pythagorean =
        baseOk && std::abs(py - std::complex<double>(1.0, 0.0)) <=
                      1e-9 * scale * scale;
    const double expLogErr =
        baseOk ? std::abs(ez - zc) / std::max(1.0, std::abs(zc))
               : std::numeric_limits<double>::infinity();
    const bool expLogOk = baseOk && expLogErr <= 1e-9;

    bool okEuler = false;
    Ex eulerExpr = parseExpr("(exp(i*z) - exp(-i*z))/(2*i)");
    const std::complex<double> euler =
        evalComplex(eulerExpr, {{"z", zc}}, &okEuler);
    const bool eulerOk =
        okEuler && okSin && std::abs(euler - sv) <= 1e-9 * scale;
    bool okHyper = false;
    Ex hyperExpr = parseExpr("cosh(z)^2 - sinh(z)^2");
    const std::complex<double> hyper =
        evalComplex(hyperExpr, {{"z", zc}}, &okHyper);
    const bool hyperOk =
        okHyper && okSinh && okCosh &&
        std::abs(hyper - std::complex<double>(1.0, 0.0)) <=
            1e-9 * std::max(1.0, std::abs(chv) * std::abs(chv));

    addCheck(r, "check.complex_transcendental_pythagorean", pythagorean, "", "",
             "|sin^2(z) + cos^2(z) - 1|");
    addCheck(r, "check.complex_transcendental_exp_log", expLogOk, "", "",
             "e^{ln z} = z, relative error = " + numStr(expLogErr, 6));
    addCheck(r, "check.complex_transcendental_euler", eulerOk && hyperOk, "", "",
             "Euler formula and cosh^2 - sinh^2 = 1");

    addStep(r, "step.title.complex_transcendental_values",
            Sym("z0 = " + complexText(zc, 8) + ",   sin(z0) = " +
                complexText(sv, 8) + ",   cos(z0) = " +
                complexText(cv, 8)));
    addStep(r, "step.title.complex_transcendental_identities",
            Sym("exp(ln(z0)) - z0 = " + numStr(std::abs(ez - zc), 6) +
                ",   sin^2(z0) + cos^2(z0) = " + complexText(py, 8)));
    r.functions.push_back("z0 = " + complexText(zc, 8));
    r.functions.push_back("sin(z0) = " + complexText(sv, 8));
    r.functions.push_back("cos(z0) = " + complexText(cv, 8));
    r.functions.push_back("sinh(z0) = " + complexText(shv, 8));
    r.functions.push_back("cosh(z0) = " + complexText(chv, 8));
    r.functions.push_back("ln(z0) = " + complexText(lv, 8));
    r.solution = Sym("z0 = " + complexText(zc, 8) + ",   sin(z0) = " +
                     complexText(sv, 8) + ",   cos(z0) = " +
                     complexText(cv, 8) + ",   sinh(z0) = " +
                     complexText(shv, 8) + ",   ln(z0) = " +
                     complexText(lv, 8));
    r.closedForm = false;
    r.numericOnly = true;
    r.method = "Complex evaluation with Euler and exp(log) identities";
    (void)sinExpr;
    (void)cosExpr;
    (void)logExpr;
}

// ---------------------------------------------------------------- Cauchy integral
void runCauchyIntegral(const TopicRequest& req, Result& r) {
    const std::string fRaw = req.text("f", "exp(z)");
    Ex f;
    std::string detail;
    if (!parseTopicExpr(fRaw, f, detail)) {
        r.errorDetail = "f: " + detail;
        failCode(r, "bad_expression");
        return;
    }
    std::complex<double> center(0.0, 0.0);
    const std::string zRaw = req.text("z0", "");
    if (!zRaw.empty()) {
        if (!parseComplexValue(zRaw, center)) {
            failCode(r, "bad_expression");
            return;
        }
    } else {
        center = {req.number("x0", 0.0), req.number("y0", 0.0)};
    }
    double radius = req.number("R", req.number("radius", 1.0));
    if (!std::isfinite(radius) || radius <= 0.0) {
        failCode(r, "bad_argument");
        return;
    }

    bool ok64 = false, ok128 = false, okCenter = false;
    const std::complex<double> i64 =
        contourIntegral(f, center, radius, 64, "z", true, ok64);
    const std::complex<double> i128 =
        contourIntegral(f, center, radius, 128, "z", true, ok128);
    const std::complex<double> fCenter = evalComplex(f, {{"z", center}}, &okCenter);
    const std::complex<double> formula = 2.0 * kPi * std::complex<double>(0.0, 1.0) * fCenter;
    const double scale = std::max({1.0, std::abs(i128), std::abs(formula)});
    const double convErr = ok64 && ok128 ? std::abs(i128 - i64) / scale
                                         : std::numeric_limits<double>::infinity();
    const double formulaErr =
        ok128 && okCenter ? std::abs(i128 - formula) / scale
                          : std::numeric_limits<double>::infinity();
    const bool converges = ok64 && ok128 && convErr <= 1e-8;
    const bool matches = ok128 && okCenter && formulaErr <= 1e-8;
    addCheck(r, "check.complex_cauchy_integral_converges", converges, "", "",
             "relative difference between N=64 and N=128 = " +
                 numStr(convErr, 6));
    addCheck(r, "check.complex_cauchy_integral_formula", matches, "", "",
             "relative Cauchy formula residual = " + numStr(formulaErr, 6));

    addStep(r, "step.title.complex_contour_setup",
            Sym("f(z) = " + fRaw + ",   z0 = " + complexText(center, 8) +
                ",   R = " + numStr(radius, 8)),
            "step.note.complex_contour_parameterization");
    addStep(r, "step.title.complex_contour_integral",
            Sym("(1/(2*pi*i)) * integral = " + complexText(i128, 8) +
                ",   f(z0) = " + complexText(fCenter, 8)),
            "step.note.complex_trapezoidal_rule");
    r.functions.push_back("contour integral N=64 = " + complexText(i64, 8));
    r.functions.push_back("contour integral N=128 = " + complexText(i128, 8));
    r.functions.push_back("2*pi*i*f(z0) = " + complexText(formula, 8));
    r.solution = Sym("integral_{|z-z0|=R} f(z)/(z-z0) dz = " +
                     complexText(i128, 8) + ",   2*pi*i*f(z0) = " +
                     complexText(formula, 8));
    r.closedForm = false;
    r.numericOnly = true;
    r.method = "Spectral trapezoidal contour integration on a circle";
}

// ---------------------------------------------------------------- residue
void runResidue(const TopicRequest& req, Result& r) {
    const std::string fRaw = req.text("f", "1/((z-1)*(z-2))");
    const std::string z0Raw = req.text("z0", "1");
    const int order = clampedInt(req.number("order", 1.0), 1, 8);
    double radius = req.number("r", req.number("radius", 0.1));
    if (!std::isfinite(radius) || radius <= 0.0) radius = 0.1;

    Ex f;
    std::string detail;
    if (!parseTopicExpr(fRaw, f, detail)) {
        r.errorDetail = "f: " + detail;
        failCode(r, "bad_expression");
        return;
    }
    Ex zpoint;
    if (!parseTopicExpr(z0Raw, zpoint, detail)) {
        r.errorDetail = "z0: " + detail;
        failCode(r, "bad_expression");
        return;
    }
    zpoint = simp(zpoint);
    std::complex<double> zc;
    if (!parseComplexValue(z0Raw, zc)) {
        failCode(r, "bad_expression");
        return;
    }

    Ex zeta = Add(Sym("z"), Mul(Num(-1), zpoint));
    Ex g = simplify(cancelCommon(together(Mul(Pow(zeta, Num(order)), f))));
    Ex h = g;
    for (int k = 0; k < order - 1; ++k) {
        h = simp(diff(h, "z"));
    }
    Ex res = substitute(h, "z", zpoint);
    try {
        res = simplifyStrong(expand(simp(res)));
    } catch (...) {
        res = simp(res);
    }
    long long fact = 1;
    for (int k = 1; k <= order - 1; ++k) fact *= (long long)k;
    if (fact > 1) res = simp(Mul(res, Num(Rational(1, fact))));

    bool symbolicOk = false;
    std::complex<double> resNum(0.0, 0.0);
    try {
        bool numOk = false;
        resNum = evalComplex(res, {{"z", zc}}, &numOk);
        symbolicOk = numOk && std::isfinite(resNum.real()) &&
                     std::isfinite(resNum.imag()) &&
                     !hasUnevaluatedIntegral(res);
    } catch (...) {
        symbolicOk = false;
    }
    addCheck(r, "check.complex_residue_symbolic", symbolicOk, "", "",
             "Res(f, z0) = " + toPlain(res));

    bool contourOk = false;
    const int N = 256;
    const std::complex<double> integral =
        contourIntegral(f, zc, radius, N, "z", false, contourOk);
    const std::complex<double> contourRes =
        contourOk ? integral / (2.0 * kPi * std::complex<double>(0.0, 1.0))
                  : std::complex<double>(0.0, 0.0);
    const double scale = std::max({1.0, std::abs(resNum), std::abs(contourRes)});
    const double diff = symbolicOk && contourOk
                            ? std::abs(resNum - contourRes) / scale
                            : std::numeric_limits<double>::infinity();
    const bool matches = symbolicOk && contourOk && diff <= 1e-8;
    addCheck(r, "check.complex_residue_contour", matches, "", "",
             "relative contour difference = " + numStr(diff, 6));

    std::string resText =
        res ? toPlain(res) : std::string("unavailable");
    addStep(r, "step.title.complex_residue_definition",
            Sym("Res(f, z0) = lim_{z->z0} 1/(m-1)! d^{m-1}/dz^{m-1} ((z-z0)^m f(z))"),
            "step.note.complex_residue_definition");
    addStep(r, "step.title.complex_residue_contour",
            Sym("(1/(2*pi*i)) * integral = " + complexText(contourRes, 8)),
            "step.note.complex_trapezoidal_rule");
    r.functions.push_back("Res(f, z0) = " + resText);
    r.functions.push_back("contour residue = " + complexText(contourRes, 8));
    r.solution = Sym("Res(f, z0) = " + resText + ",   contour = " +
                     complexText(contourRes, 8));
    r.closedForm = symbolicOk;
    r.numericOnly = !symbolicOk;
    r.method = "Symbolic residue formula cross-checked by contour integration";
}

} // namespace

Result complexAnalysisTopic(const TopicRequest& req) {
    Result r;
    baseId(r, "complex_analysis", "z");
    std::string mode = lowerText(req.text("case", "cauchy_riemann"));
    if (mode == "derivatives" || mode == "cr" || mode == "cauchy-riemann")
        mode = "cauchy_riemann";
    if (mode == "cauchy" || mode == "integral" || mode == "cauchy-integral")
        mode = "cauchy_integral";
    if (mode == "residues") mode = "residue";

    if (mode == "cauchy_riemann") {
        runCauchyRiemann(req, r);
    } else if (mode == "harmonic") {
        runHarmonic(req, r);
    } else if (mode == "transcendental") {
        runTranscendental(req, r);
    } else if (mode == "cauchy_integral") {
        runCauchyIntegral(req, r);
    } else if (mode == "residue") {
        runResidue(req, r);
    } else {
        failCode(r, "bad_argument");
    }
    return r;
}

} // namespace ode
