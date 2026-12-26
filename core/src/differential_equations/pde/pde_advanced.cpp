// infinit — advanced PDE workbenches.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/pde/pde_advanced.hpp"

#include "analysis/special_functions/special_functions.hpp"
#include "workbenches/internal.hpp"
#include "differential_equations/pde/internal.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;
using namespace pde_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace pde_detail {

double evalOne(const Ex& e, const char* var, double v, bool* okOut) {
    bool ok = false;
    const double out = evalReal(e, {{var, v}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

double evalXY(const Ex& e, double x, double y, bool* okOut) {
    bool ok = false;
    const double out = evalReal(e, {{"x", x}, {"y", y}, {"r", x}, {"theta", y}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

double evalRT(const Ex& e, double r, double theta, bool* okOut) {
    bool ok = false;
    const double out = evalReal(e, {{"r", r}, {"theta", theta}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

double simpson(const std::function<double(double)>& g, double a, double b,
               int intervals) {
    if (intervals % 2) ++intervals;
    if (!(b > a) || !std::isfinite(a) || !std::isfinite(b)) return 0.0;
    const double h = (b - a) / intervals;
    double sum = g(a) + g(b);
    if (!std::isfinite(sum)) return std::numeric_limits<double>::quiet_NaN();
    for (int i = 1; i < intervals; ++i) {
        const double v = g(a + i * h);
        if (!std::isfinite(v)) return std::numeric_limits<double>::quiet_NaN();
        sum += (i % 2 ? 4.0 : 2.0) * v;
    }
    return (h / 3.0) * sum;
}

bool containsDecimal(const Ex& e) {
    if (!e) return false;
    if (e->isFunc() && e->name == "decimal") return true;
    for (const auto& a : e->args)
        if (containsDecimal(a)) return true;
    return false;
}

Ex simplifySafe(const Ex& e) {
    if (!e) return nullptr;
    try { return simplify(e); } catch (...) { return e; }
}

Ex fourierCoeffEx(double v) { return exactCoeff(v); }

Result parseSeriesProfile(Result& r, const std::string& textIn, const char* what,
                          Ex& out) {
    try {
        out = parseExpr(textIn);
    } catch (const std::exception& e) {
        failFrom(r, e, what);
        return r;
    }
    const std::string unknown = unknownFunction(out);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    return r;
}

} // namespace pde_detail

namespace {

// Keep the inline check-recording path local to this translation unit so the
// split does not export a new libstdc++ weak template instantiation.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
void addCheckPde(Result& r, const std::string& nameKey, bool ok,
                 const std::string& detailKey, const std::string& params,
                 const std::string& detailMath) {
    addCheck(r, nameKey, ok, detailKey, params, detailMath);
}

} // namespace

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

namespace {

double legendrePoly(double n, double mu) {
    return legendreP(static_cast<int>(std::llround(n)), mu);
}

} // namespace

// ---------------------------------------------------------------- variable coefficient classification
Result pdeClassifyVarTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_classify_var", "x");
    Ex A, B, C;
    try {
        A = parseExpr(req.text("A", "y"));
        B = parseExpr(req.text("B", "0"));
        C = parseExpr(req.text("C", "1"));
    } catch (const std::exception& e) {
        failFrom(r, e, "variable classification");
        return r;
    }
    for (const Ex* e : {&A, &B, &C}) {
        const std::string u = unknownFunction(*e);
        if (!u.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + u;
            return r;
        }
    }
    Ex delta = simplifySafe(Add(Mul(B, B),
                                Mul(Num(-4), A, C)));
    if (!delta) {
        failCode(r, "bad_expression");
        return r;
    }
    r.normalized = Sym("A u_xx + B u_xy + C u_yy + ... = 0,  Delta = B^2 - 4 A C");
    r.functions.push_back("Delta(x,y) = " + toPlain(delta));
    // Try an exact affine threshold in y (or x), which covers the Tricomi
    // equation y u_xx + u_yy = 0 and constant-coefficient limits.
    double affineRoot = 0.0;
    auto affineIn = [&](const std::string& var, std::string& desc, int& signVar) {
        signVar = 0;
        if (!dependsOn(delta, var)) return false;
        Ex d0 = simplifySafe(substitute(delta, var, Num(0)));
        Ex d1 = simplifySafe(substitute(delta, var, Num(1)));
        Ex dm1 = simplifySafe(substitute(delta, var, Num(-1)));
        if (!d0 || !d1 || !dm1) return false;
        if (dependsOn(d0, var) || dependsOn(d1, var) || dependsOn(dm1, var))
            return false;
        // Check affine symmetry: d(1)+d(-1) = 2 d(0).
        Ex lhs = simplifySafe(Add(d1, dm1));
        Ex rhs = simplifySafe(Mul(Num(2), d0));
        double lv = evalXY(lhs, 0, 0), rv = evalXY(rhs, 0, 0);
        if (!std::isfinite(lv) || !std::isfinite(rv) || std::fabs(lv - rv) > 1e-8)
            return false;
        double c0 = evalXY(d0, 0, 0);
        double c1 = evalXY(d1, 0, 0);
        double slope = c1 - c0;
        if (std::fabs(slope) < 1e-12) return false;
        const std::string rel = var == "y" ? "y" : "x";
        std::ostringstream s;
        // Delta = c0 + slope * var; root var0 = -c0/slope.
        const double root = -c0 / slope;
        const std::string rootText = numStr(root, 8);
        if (slope > 0)
            s << "hyperbolic for " << rel << " > " << rootText
              << "; parabolic at " << rel << " = " << rootText
              << "; elliptic for " << rel << " < " << rootText;
        else
            s << "hyperbolic for " << rel << " < " << rootText
              << "; parabolic at " << rel << " = " << rootText
              << "; elliptic for " << rel << " > " << rootText;
        desc = s.str();
        signVar = slope > 0 ? 1 : -1;
        affineRoot = root;
        return true;
    };
    std::string regionText;
    int signOwner = 0;
    if (!affineIn("y", regionText, signOwner) &&
        !affineIn("x", regionText, signOwner)) {
        // Constant discriminant: classify the whole plane.
        bool depX = dependsOn(delta, "x"), depY = dependsOn(delta, "y");
        if (!depX && !depY) {
            const double v = evalXY(delta, 0, 0);
            regionText = v > 1e-10 ? "hyperbolic everywhere"
                                   : (v < -1e-10 ? "elliptic everywhere"
                                                 : "parabolic everywhere");
        } else {
            // Honest sampled sign map for a general discriminant.
            bool hasH = false, hasE = false, hasP = false;
            for (int ix = 0; ix <= 8; ++ix) {
                for (int iy = 0; iy <= 8; ++iy) {
                    const double x = -2.0 + 4.0 * ix / 8.0;
                    const double y = -2.0 + 4.0 * iy / 8.0;
                    const double v = evalXY(delta, x, y);
                    if (!std::isfinite(v)) continue;
                    if (v > 1e-8) hasH = true;
                    else if (v < -1e-8) hasE = true;
                    else hasP = true;
                }
            }
            regionText = std::string("sign varies on the sampled domain:") +
                         (hasH ? " hyperbolic regions" : "") +
                         (hasE ? " elliptic regions" : "") +
                         (hasP ? " parabolic locus" : "");
        }
    }
    r.solution = Sym(regionText);
    r.functions.push_back(regionText);
    // Independent sign check at sample points derived from the reported map.
    auto classifyAt = [&](double x, double y) {
        const double v = evalXY(delta, x, y);
        if (!std::isfinite(v)) return std::string("nan");
        if (v > 1e-8) return std::string("hyperbolic");
        if (v < -1e-8) return std::string("elliptic");
        return std::string("parabolic");
    };
    bool signsOk = true;
    std::ostringstream detail;
    if (regionText.find("hyperbolic for") != std::string::npos) {
        const bool inY = regionText.find("for y") != std::string::npos;
        const double yHyp = affineRoot + (signOwner > 0 ? 1.0 : -1.0);
        const double x = inY ? 0.37 : yHyp;
        const double y = inY ? yHyp : 0.37;
        const std::string got = classifyAt(x, y);
        const bool expectHyper = true;
        signsOk = (got == "hyperbolic") == expectHyper;
        detail << "Delta(" << numStr(x) << ", " << numStr(y) << ") = "
               << numStr(evalXY(delta, x, y), 5) << " (" << got << ")";
    } else {
        const double v = evalXY(delta, 0.3, 0.4);
        const std::string got = classifyAt(0.3, 0.4);
        signsOk = (regionText.find(got) != std::string::npos);
        detail << "Delta(0.3, 0.4) = " << numStr(v, 5) << " (" << got << ")";
    }
    addCheckPde(r, "check.discriminant_sign", signsOk, "", "", detail.str());
    addStep(r, "step.title.write_the_model",
            Sym("A u_xx + B u_xy + C u_yy = 0"));
    addStep(r, "step.title.compute_the_residual",
            Sym("Delta = " + toPlain(delta)));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym(regionText));
    r.value = numEx(evalXY(delta, 0.0, 1.0));
    return r;
}

} // namespace ode
