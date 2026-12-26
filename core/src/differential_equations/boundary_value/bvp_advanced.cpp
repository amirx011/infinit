// infinit — advanced boundary value problems.
//
// Nonlinear shooting, 3-stage Lobatto IIIa collocation with a second-order
// finite-difference fallback, the fourth-order Euler–Bernoulli beam, and the
// exact constant-coefficient BVP / Green's function workbench.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/boundary_value/bvp.hpp"

#include "differential_equations/boundary_value/internal.hpp"
#include "differential_equations/numerical/ode_numeric.hpp"
#include "differential_equations/ode/internal.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {

double eval2(const Ex& e, double x, double s, bool* okOut = nullptr) {
    bool ok = false;
    const double v = evalReal(e, {{"x", x}, {"s", s}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(v);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

}  // namespace

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace bvp_detail {

std::string numStr(double v, int digits) {
    return formatNumber(v, digits, 1e-13);
}

bool hasHighDerivative(const Ex& e, const std::string& dep, const std::string& x,
                       int minOrder) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(dep) &&
        e->args[1]->isSym(x) && derivOrder(e) >= minOrder)
        return true;
    for (const auto& child : e->args)
        if (hasHighDerivative(child, dep, x, minOrder)) return true;
    return false;
}

bool hasAnyDerivative(const Ex& e, const std::string& x) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[1]->isSym(x)) return true;
    for (const auto& child : e->args)
        if (hasAnyDerivative(child, x)) return true;
    return false;
}

// Parse either `y'' = f(x,y,y')` (full equation) or just the right-hand side.
// The second derivative is isolated with a marker substitution so a nonlinear
// right-hand side in y and y' remains welcome.
bool parseSecondOrder(const TopicRequest& req, Result& r, Ex& rhs,
                      std::string& dep) {
    std::string eqText = req.text("equation", "");
    if (eqText.empty()) eqText = req.text("eq", "");
    dep = "y";
    try {
        if (!eqText.empty()) {
            std::string detected;
            Ex F = parseODEExpr(eqText, "x", &detected, {"x", "y", "c"});
            if (!detected.empty()) dep = detected;
            const Ex marker = Sym("__ypp");
            Ex Fm = substituteSubexpr(F, Deriv(Sym(dep), "x", 2), marker);
            if (!dependsOn(Fm, "__ypp")) {
                failCode(r, "unsupported_derivative");
                r.errorDetail = "the equation must contain y'' as its highest derivative";
                return false;
            }
            Ex isolated = solveLinear(Fm, "__ypp");
            if (!isolated) {
                failCode(r, "unsupported_derivative");
                r.errorDetail = "the equation must be linear in y''";
                return false;
            }
            rhs = simplify(isolated);
        } else {
            std::string rhsText = req.text("rhs", "");
            if (rhsText.empty()) rhsText = req.text("f", "0");
            std::string detected;
            Ex parsed = parseODEExpr(rhsText, "x", &detected, {"x", "y", "c"});
            if (!detected.empty()) dep = detected;
            rhs = parsed;
            // A full equation passed through f/rhs is accepted too.
            if (hasHighDerivative(rhs, dep, "x", 2)) {
                Ex Fm = substituteSubexpr(rhs, Deriv(Sym(dep), "x", 2), Sym("__ypp"));
                if (dependsOn(Fm, "__ypp")) {
                    Ex isolated = solveLinear(Fm, "__ypp");
                    if (!isolated) {
                        failCode(r, "unsupported_derivative");
                        return false;
                    }
                    rhs = simplify(isolated);
                }
            }
        }
    } catch (const std::exception& e) {
        r.errorDetail = e.what();
        failCode(r, "bad_expression");
        return false;
    }
    if (!rhs) {
        failCode(r, "bad_expression");
        return false;
    }
    if (hasHighDerivative(rhs, dep, "x", 2)) {
        failCode(r, "unsupported_derivative");
        r.errorDetail = "the right-hand side may only contain y and y'";
        return false;
    }
    return true;
}

bool readSecondOrderData(const TopicRequest& req, Result& r, SecondOrderData& d) {
    d.a = req.number("a", 0.0);
    d.b = req.number("b", 1.0);
    d.ya = req.number("ya", req.number("alpha", 0.0));
    d.alpha2 = req.number("alpha2", 1.0);
    d.beta2 = req.number("beta2", 0.0);
    d.gamma2 = req.number("gamma2", req.number("yb", req.number("beta", 0.0)));
    if (!std::isfinite(d.a) || !std::isfinite(d.b) || d.b <= d.a) {
        failCode(r, "bad_interval");
        return false;
    }
    if (!std::isfinite(d.ya) || !std::isfinite(d.alpha2) ||
        !std::isfinite(d.beta2) || !std::isfinite(d.gamma2) ||
        (std::fabs(d.alpha2) < 1e-15 && std::fabs(d.beta2) < 1e-15)) {
        failCode(r, "bad_boundary_conditions");
        r.errorDetail = "the right endpoint needs a nonzero coefficient on y or y'";
        return false;
    }
    return parseSecondOrder(req, r, d.rhs, d.dep);
}

std::string secondOrderBcText(const SecondOrderData& d) {
    auto right = [&]() {
        if (std::fabs(d.beta2) < 1e-15)
            return "y(" + numStr(d.b) + ") = " + numStr(d.gamma2 / d.alpha2);
        if (std::fabs(d.alpha2) < 1e-15)
            return "y'(" + numStr(d.b) + ") = " + numStr(d.gamma2 / d.beta2);
        return numStr(d.alpha2) + "*y(" + numStr(d.b) + ") + " + numStr(d.beta2) +
               "*y'(" + numStr(d.b) + ") = " + numStr(d.gamma2);
    };
    return "y(" + numStr(d.a) + ") = " + numStr(d.ya) + ", " + right();
}

}  // namespace bvp_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

}  // namespace ode
