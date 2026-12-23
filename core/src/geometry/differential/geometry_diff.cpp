// infinit — curves, Frenet frames, arc length, isoclines and phase geometry.
//
// Phase 2 of the geometry campaign.  The derivations follow Shifrin,
// Differential Geometry: A First Course (sections 1.1-1.2 and chapter 2),
// Crane, Discrete Differential Geometry (section 3.3), Fuller & Tarwater for
// the analytic conventions, and Strang / Hoffman & Kunze for the 2x2 spectral
// geometry behind the phase portrait.  Every reported quantity is exact where
// the engine can close the form, and every result carries machine-checked
// identities; the numeric branch is labelled and never replaces the exact one.
// SPDX-License-Identifier: Apache-2.0
#include "geometry/geometry.hpp"

#include "analysis/calculus/calculus_ext.hpp"
#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace ode {
namespace {

Ex exprParam(const TopicRequest& req, const std::string& key,
             const std::string& fallback) {
    const std::string raw = req.text(key, fallback);
    Ex e = simplify(parseExpr(raw));
    if (!e) throw EngineError("bad_characters", "invalid expression", key);
    return e;
}

Ex atPoint(const Ex& e, const std::string& var, const Ex& point) {
    return simplifyStrong(substitute(e, var, point));
}

bool zeroAt(const Ex& e, const std::string& var, double point,
            double tol = 1e-8) {
    if (geom::isZeroEx(e)) return true;
    bool ok = false;
    const double value = evalReal(e, {{var, point}}, &ok);
    return ok && std::isfinite(value) && std::fabs(value) <= tol;
}

bool numericPoint(const Ex& e, double* out) {
    bool ok = false;
    const double value = evalReal(e, {}, &ok);
    if (!ok || !std::isfinite(value)) return false;
    *out = value;
    return true;
}

// ---------------------------------------------------------------- 2D curve

struct Curve2 {
    Ex x, y;
    Ex dx, dy;
    Ex ddx, ddy;
    Ex speedSq, speed;
};

Curve2 makeCurve2(const Ex& x, const Ex& y, const std::string& var) {
    Curve2 c;
    c.x = simplifyStrong(x);
    c.y = simplifyStrong(y);
    c.dx = simplifyStrong(diff(c.x, var));
    c.dy = simplifyStrong(diff(c.y, var));
    c.ddx = simplifyStrong(diff(c.dx, var));
    c.ddy = simplifyStrong(diff(c.dy, var));
    c.speedSq = simplifyStrong(Add(geom::sq(c.dx), geom::sq(c.dy)));
    c.speed = simplifyStrong(Sqrt(c.speedSq));
    return c;
}

bool curve2FromRequest(const TopicRequest& req, const std::string& form,
                       const std::string& var, Ex* x, Ex* y) {
    if (form == "explicit") {
        *x = Sym(var);
        *y = exprParam(req, "y", "(" + var + ")^2");
        return true;
    }
    if (form == "polar") {
        const Ex radius = exprParam(req, "r", "1");
        *x = Mul(radius, Fn("cos", {Sym(var)}));
        *y = Mul(radius, Fn("sin", {Sym(var)}));
        return true;
    }
    if (form == "parametric") {
        *x = exprParam(req, "x", "cos(" + var + ")");
        *y = exprParam(req, "y", "sin(" + var + ")");
        return true;
    }
    return false;
}

Ex signedCurvature2(const Curve2& c) {
    const Ex numerator =
        Add(Mul(c.dx, c.ddy), Mul(Num(-1), Mul(c.dy, c.ddx)));
    return simplifyStrong(Mul(numerator, Pow(c.speed, Num(-3))));
}

geom::Vec2Ex tangent2(const Curve2& c) {
    const Ex inv = Pow(c.speed, Num(-1));
    return {simplify(Mul(c.dx, inv)), simplify(Mul(c.dy, inv))};
}

geom::Vec2Ex leftNormal2(const Curve2& c) {
    const Ex inv = Pow(c.speed, Num(-1));
    return {simplify(Mul(Num(-1), Mul(c.dy, inv))),
            simplify(Mul(c.dx, inv))};
}

// ---------------------------------------------------------------- 3D curve

struct Curve3 {
    Ex x, y, z;
    geom::Vec3Ex r1, r2, r3;
    Ex speedSq, speed;
};

Curve3 makeCurve3(const Ex& x, const Ex& y, const Ex& z,
                  const std::string& var) {
    Curve3 c;
    c.x = simplifyStrong(x);
    c.y = simplifyStrong(y);
    c.z = simplifyStrong(z);
    c.r1 = {simplifyStrong(diff(c.x, var)), simplifyStrong(diff(c.y, var)),
            simplifyStrong(diff(c.z, var))};
    c.r2 = {simplifyStrong(diff(c.r1.x, var)),
            simplifyStrong(diff(c.r1.y, var)),
            simplifyStrong(diff(c.r1.z, var))};
    c.r3 = {simplifyStrong(diff(c.r2.x, var)),
            simplifyStrong(diff(c.r2.y, var)),
            simplifyStrong(diff(c.r2.z, var))};
    c.speedSq = simplifyStrong(geom::normSq3(c.r1));
    c.speed = simplifyStrong(Sqrt(c.speedSq));
    return c;
}

std::string vec3Text(const geom::Vec3Ex& v) {
    return "(" + toPlain(v.x) + ", " + toPlain(v.y) + ", " + toPlain(v.z) +
           ")";
}

std::string planeText(const geom::Vec3Ex& normal, const Ex& d) {
    return geom::plane3Text(normal.x, normal.y, normal.z, d);
}

// ------------------------------------------------------------------ topics

}  // namespace

Result geomCurve2dDiffTopic(const TopicRequest& req) {
    Result r;
    const std::string form = req.text("form", "parametric");
    const std::string var = req.text("var", "t");
    geom::baseId(r, "geom_curve_2d_diff", var);

    Ex x, y;
    if (!curve2FromRequest(req, form, var, &x, &y)) {
        geom::failCode(r, "geom_unknown_curve_form", form);
        return r;
    }
    const Curve2 c = makeCurve2(x, y, var);
    const Ex t0 = geom::parseCoord(req, "at", "0");

    bool tOk = false;
    const double t0Value = geom::realValue(t0, &tOk);
    if (!tOk || !std::isfinite(t0Value)) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t0));
        return r;
    }
    if (zeroAt(c.speedSq, var, t0Value)) {
        geom::failCode(r, "geom_non_regular_curve", toPlain(t0));
        return r;
    }

    const Ex kappa = signedCurvature2(c);
    const geom::Vec2Ex T = tangent2(c);
    const geom::Vec2Ex N = leftNormal2(c);

    const Ex Tx = atPoint(T.x, var, t0);
    const Ex Ty = atPoint(T.y, var, t0);
    const Ex Nx = atPoint(N.x, var, t0);
    const Ex Ny = atPoint(N.y, var, t0);
    const Ex kappa0 = atPoint(kappa, var, t0);
    const Ex speed0 = atPoint(c.speed, var, t0);

    geom::addStep(r, "step.title.geom_curve_derivatives",
                  Sym("r' = (" + toPlain(c.dx) + ", " + toPlain(c.dy) + ")"),
                  "step.note.geom_curve_derivatives");
    geom::addStep(r, "step.title.geom_curve_speed", c.speed,
                  "step.note.geom_curve_speed");
    geom::addStep(r, "step.title.geom_curve_frame",
                  Sym("T = (" + toPlain(T.x) + ", " + toPlain(T.y) +
                      "),  N = (" + toPlain(N.x) + ", " + toPlain(N.y) + ")"),
                  "step.note.geom_curve_frame");
    geom::addStep(r, "step.title.geom_curve_curvature", kappa,
                  "step.note.geom_curve_curvature");

    r.solution = Sym("kappa = " + toPlain(kappa0));
    r.functions.push_back("r = (" + toPlain(c.x) + ", " + toPlain(c.y) + ")");
    r.functions.push_back("r' = (" + toPlain(c.dx) + ", " + toPlain(c.dy) + ")");
    r.functions.push_back("speed = " + toPlain(c.speed));
    r.functions.push_back("T = (" + toPlain(Tx) + ", " + toPlain(Ty) + ")");
    r.functions.push_back("N = (" + toPlain(Nx) + ", " + toPlain(Ny) + ")");
    r.functions.push_back("kappa = " + toPlain(kappa0));
    r.functions.push_back("kappa(" + var + ") = " + toPlain(kappa));
    if (!geom::nearZero(kappa0)) {
        const Ex rho =
            simplifyStrong(Pow(Fn("abs", {kappa0}), Num(-1)));
        r.functions.push_back("rho = " + toPlain(rho));
    } else {
        r.warnings.push_back("warning.geom_zero_curvature");
    }

    addCheck(r, "check.geom_curve_regular",
             !zeroAt(c.speedSq, var, t0Value), "", "",
             "||r'|| = " + toPlain(speed0));
    addCheck(r, "check.geom_tangent_unit",
             zeroAt(Add(geom::sq(T.x), geom::sq(T.y), Num(-1)), var, t0Value),
             "", "", toPlain(speed0) + " != 0");
    addCheck(r, "check.geom_normal_unit",
             zeroAt(Add(geom::sq(N.x), geom::sq(N.y), Num(-1)), var, t0Value));
    addCheck(r, "check.geom_tangent_normal_orthogonal",
             zeroAt(Add(Mul(T.x, N.x), Mul(T.y, N.y)), var, t0Value));
    const Ex dTx = diff(T.x, var);
    const Ex dTy = diff(T.y, var);
    const Ex frenetX = Add(dTx, Mul(Num(-1), Mul(kappa, c.speed, N.x)));
    const Ex frenetY = Add(dTy, Mul(Num(-1), Mul(kappa, c.speed, N.y)));
    addCheck(r, "check.geom_frenet_equation_2d",
             zeroAt(frenetX, var, t0Value) && zeroAt(frenetY, var, t0Value),
             "", "", "T' = kappa v N");
    return r;
}

Result geomOsculatingEvoluteTopic(const TopicRequest& req) {
    Result r;
    const std::string form = req.text("form", "parametric");
    const std::string var = req.text("var", "t");
    geom::baseId(r, "geom_osculating_evolute", var);

    Ex x, y;
    if (!curve2FromRequest(req, form, var, &x, &y)) {
        geom::failCode(r, "geom_unknown_curve_form", form);
        return r;
    }
    const Curve2 c = makeCurve2(x, y, var);
    const Ex t0 = geom::parseCoord(req, "at", "0");
    bool tOk = false;
    const double t0Value = geom::realValue(t0, &tOk);
    if (!tOk || !std::isfinite(t0Value)) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t0));
        return r;
    }
    if (zeroAt(c.speedSq, var, t0Value)) {
        geom::failCode(r, "geom_non_regular_curve", toPlain(t0));
        return r;
    }

    const Ex kappa = signedCurvature2(c);
    const Ex kappa0 = atPoint(kappa, var, t0);
    if (geom::nearZero(kappa0)) {
        geom::failCode(r, "geom_zero_curvature", toPlain(t0));
        return r;
    }

    const geom::Vec2Ex N = leftNormal2(c);
    const geom::Vec2Ex C{
        simplify(Add(c.x, Mul(N.x, Pow(kappa, Num(-1))))),
        simplify(Add(c.y, Mul(N.y, Pow(kappa, Num(-1)))))};
    const Ex rho = simplifyStrong(Pow(Fn("abs", {kappa}), Num(-1)));

    const Ex Cx = atPoint(C.x, var, t0);
    const Ex Cy = atPoint(C.y, var, t0);
    const Ex rho0 = atPoint(rho, var, t0);

    geom::addStep(r, "step.title.geom_osculating_circle",
                  Sym("C = (" + toPlain(Cx) + ", " + toPlain(Cy) + ")"),
                  "step.note.geom_osculating_circle");
    geom::addStep(r, "step.title.geom_evolute",
                  Sym("E(" + var + ") = (" + toPlain(C.x) + ", " +
                      toPlain(C.y) + ")"),
                  "step.note.geom_evolute");

    r.solution = Sym("C = (" + toPlain(Cx) + ", " + toPlain(Cy) + ")");
    r.functions.push_back("kappa = " + toPlain(kappa0));
    r.functions.push_back("kappa(" + var + ") = " + toPlain(kappa));
    r.functions.push_back("rho = " + toPlain(rho0));
    r.functions.push_back("C = (" + toPlain(Cx) + ", " + toPlain(Cy) + ")");
    r.functions.push_back("E(" + var + ") = (" + toPlain(C.x) + ", " +
                          toPlain(C.y) + ")");

    // The involute needs the arc length; keep it only when that integral is
    // elementary, otherwise the result is explicitly marked as not closed.
    bool closed = false;
    const Ex arc = integrate(c.speed, var, &closed);
    if (closed && !hasUnevaluatedIntegral(arc)) {
        const Ex arc0 = atPoint(arc, var, t0);
        const geom::Vec2Ex T = tangent2(c);
        const geom::Vec2Ex I{
            simplify(Add(c.x, Mul(Num(-1), Mul(Add(arc, Mul(Num(-1), arc0)),
                                              T.x)))),
            simplify(Add(c.y, Mul(Num(-1), Mul(Add(arc, Mul(Num(-1), arc0)),
                                              T.y))))};
        geom::addStep(r, "step.title.geom_involute",
                      Sym("I(" + var + ") = (" + toPlain(I.x) + ", " +
                          toPlain(I.y) + ")"),
                      "step.note.geom_involute");
        r.functions.push_back("s(" + var + ") = " + toPlain(arc));
        r.functions.push_back("I(" + var + ") = (" + toPlain(I.x) + ", " +
                              toPlain(I.y) + ")");
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_arc_length_not_elementary");
    }

    const geom::Vec2Ex T = tangent2(c);
    const Ex radialX = Add(C.x, Mul(Num(-1), c.x));
    const Ex radialY = Add(C.y, Mul(Num(-1), c.y));
    addCheck(r, "check.geom_osculating_center_on_normal",
             zeroAt(Add(Mul(radialX, T.x), Mul(radialY, T.y)), var, t0Value),
             "", "", "(C - r) . T = 0");
    addCheck(r, "check.geom_osculating_radius",
             zeroAt(Add(geom::sq(radialX), geom::sq(radialY),
                        Mul(Num(-1), geom::sq(rho))),
                    var, t0Value),
             "", "", "|C - r| = rho");
    addCheck(r, "check.geom_curve_regular",
             !zeroAt(c.speedSq, var, t0Value));
    return r;
}

Result geomFrenet3dTopic(const TopicRequest& req) {
    Result r;
    const std::string var = req.text("var", "t");
    geom::baseId(r, "geom_frenet_3d", var);

    const Ex x = exprParam(req, "x", "cos(" + var + ")");
    const Ex y = exprParam(req, "y", "sin(" + var + ")");
    const Ex z = exprParam(req, "z", var);
    const Curve3 c = makeCurve3(x, y, z, var);
    const Ex t0 = geom::parseCoord(req, "at", "0");
    bool tOk = false;
    const double t0Value = geom::realValue(t0, &tOk);
    if (!tOk || !std::isfinite(t0Value)) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t0));
        return r;
    }
    if (zeroAt(c.speedSq, var, t0Value)) {
        geom::failCode(r, "geom_non_regular_curve", toPlain(t0));
        return r;
    }

    const geom::Vec3Ex c12 = geom::cross3(c.r1, c.r2);
    const Ex c12Sq = simplifyStrong(geom::normSq3(c12));
    if (zeroAt(c12Sq, var, t0Value)) {
        // A straight line has kappa = 0 and no Frenet frame; that is a valid
        // answer, not a failure.
        r.solution = Sym("kappa = 0");
        r.functions.push_back("kappa = 0");
        r.functions.push_back("kappa(" + var + ") = 0");
        r.warnings.push_back("warning.geom_straight_line_frame_undefined");
        addCheck(r, "check.geom_curve_regular",
                 !zeroAt(c.speedSq, var, t0Value), "", "",
                 "||r'|| = " + toPlain(atPoint(c.speed, var, t0)));
        return r;
    }

    const Ex c12Norm = simplifyStrong(Sqrt(c12Sq));
    const Ex kappa = simplifyStrong(Mul(c12Norm, Pow(c.speed, Num(-3))));
    const Ex tau =
        simplifyStrong(Mul(geom::dot3(c12, c.r3), Pow(c12Sq, Num(-1))));

    const Ex invSpeed = Pow(c.speed, Num(-1));
    const geom::Vec3Ex T = geom::scale3(invSpeed, c.r1);
    const geom::Vec3Ex B = geom::scale3(Pow(c12Norm, Num(-1)), c12);
    const geom::Vec3Ex N = geom::cross3(B, T);

    const geom::Vec3Ex T0{atPoint(T.x, var, t0), atPoint(T.y, var, t0),
                          atPoint(T.z, var, t0)};
    const geom::Vec3Ex N0{atPoint(N.x, var, t0), atPoint(N.y, var, t0),
                          atPoint(N.z, var, t0)};
    const geom::Vec3Ex B0{atPoint(B.x, var, t0), atPoint(B.y, var, t0),
                          atPoint(B.z, var, t0)};
    const Ex kappa0 = atPoint(kappa, var, t0);
    const Ex tau0 = atPoint(tau, var, t0);
    const geom::Vec3Ex r0{atPoint(c.x, var, t0), atPoint(c.y, var, t0),
                          atPoint(c.z, var, t0)};

    const Ex oscD = simplifyStrong(
        Mul(Num(-1), geom::dot3(B0, r0)));
    const Ex normD = simplifyStrong(
        Mul(Num(-1), geom::dot3(T0, r0)));
    const Ex rectD = simplifyStrong(
        Mul(Num(-1), geom::dot3(N0, r0)));

    geom::addStep(r, "step.title.geom_frenet_frame",
                  Sym("T = " + vec3Text(T0) + ",  N = " + vec3Text(N0) +
                      ",  B = " + vec3Text(B0)),
                  "step.note.geom_frenet_frame");
    geom::addStep(r, "step.title.geom_frenet_curvature",
                  Sym("kappa = " + toPlain(kappa0) + ",  tau = " +
                      toPlain(tau0)),
                  "step.note.geom_frenet_curvature");
    geom::addStep(r, "step.title.geom_frenet_planes",
                  Sym("osculating: " + planeText(B0, oscD)),
                  "step.note.geom_frenet_planes");

    r.solution = Sym("kappa = " + toPlain(kappa0));
    r.functions.push_back("kappa = " + toPlain(kappa0));
    r.functions.push_back("tau = " + toPlain(tau0));
    r.functions.push_back("kappa(" + var + ") = " + toPlain(kappa));
    r.functions.push_back("tau(" + var + ") = " + toPlain(tau));
    r.functions.push_back("T = " + vec3Text(T0));
    r.functions.push_back("N = " + vec3Text(N0));
    r.functions.push_back("B = " + vec3Text(B0));
    r.functions.push_back("osculating_plane = " + planeText(B0, oscD));
    r.functions.push_back("normal_plane = " + planeText(T0, normD));
    r.functions.push_back("rectifying_plane = " + planeText(N0, rectD));

    addCheck(r, "check.geom_frenet_unit_tangent",
             zeroAt(Add(geom::normSq3(T), Num(-1)), var, t0Value));
    addCheck(r, "check.geom_frenet_unit_normal",
             zeroAt(Add(geom::normSq3(N), Num(-1)), var, t0Value));
    addCheck(r, "check.geom_frenet_unit_binormal",
             zeroAt(Add(geom::normSq3(B), Num(-1)), var, t0Value));
    addCheck(r, "check.geom_frenet_orthogonality",
             zeroAt(geom::dot3(T, N), var, t0Value) &&
                 zeroAt(geom::dot3(T, B), var, t0Value) &&
                 zeroAt(geom::dot3(N, B), var, t0Value),
             "", "", "T.N = T.B = N.B = 0");
    const Ex dT = simplifyStrong(diff(T.x, var));
    const Ex dTy = simplifyStrong(diff(T.y, var));
    const Ex dTz = simplifyStrong(diff(T.z, var));
    const Ex rhsX = Mul(kappa, c.speed, N.x);
    const Ex rhsY = Mul(kappa, c.speed, N.y);
    const Ex rhsZ = Mul(kappa, c.speed, N.z);
    addCheck(r, "check.geom_frenet_equation",
             zeroAt(Add(dT, Mul(Num(-1), rhsX)), var, t0Value) &&
                 zeroAt(Add(dTy, Mul(Num(-1), rhsY)), var, t0Value) &&
                 zeroAt(Add(dTz, Mul(Num(-1), rhsZ)), var, t0Value),
             "", "", "T' = kappa v N");
    return r;
}

Result geomArcReparamTopic(const TopicRequest& req) {
    Result r;
    const std::string var = req.text("var", "t");
    geom::baseId(r, "geom_arc_reparam", var);

    const Ex x = exprParam(req, "x", "cos(" + var + ")");
    const Ex y = exprParam(req, "y", "sin(" + var + ")");
    const Ex z = exprParam(req, "z", "0");
    const Curve3 c = makeCurve3(x, y, z, var);
    const Ex t0 = geom::parseCoord(req, "t0", "0");
    const Ex t1 = geom::parseCoord(req, "t1", "2*pi");
    bool ok0 = false;
    bool ok1 = false;
    const double t0Value = geom::realValue(t0, &ok0);
    const double t1Value = geom::realValue(t1, &ok1);
    if (!ok0 || !ok1 || !std::isfinite(t0Value) || !std::isfinite(t1Value)) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t0));
        return r;
    }
    if (!(t1Value > t0Value)) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t1));
        return r;
    }
    if (zeroAt(c.speedSq, var, t0Value)) {
        geom::failCode(r, "geom_non_regular_curve", toPlain(t0));
        return r;
    }

    bool closed = false;
    Ex arc = integrate(c.speed, var, &closed);
    if (hasUnevaluatedIntegral(arc)) closed = false;

    r.functions.push_back("speed = " + toPlain(c.speed));
    geom::addStep(r, "step.title.geom_arc_length", c.speed,
                  "step.note.geom_arc_length");

    if (closed) {
        const Ex arc0 = atPoint(arc, var, t0);
        const Ex arcShifted = simplifyStrong(Add(arc, Mul(Num(-1), arc0)));
        r.functions.push_back("s(t) = " + toPlain(arcShifted));
        const Ex ds = simplifyStrong(diff(arcShifted, var));
        const Ex dds = simplifyStrong(diff(ds, var));
        if (geom::isZeroEx(dds) && !geom::isZeroEx(ds)) {
            const Ex inv = simplifyStrong(Pow(ds, Num(-1)));
            const Ex tOfS =
                simplifyStrong(Add(t0, Mul(Sym("s"), inv)));
            r.functions.push_back("t(s) = " + toPlain(tOfS));
            geom::addStep(r, "step.title.geom_arc_inversion", tOfS,
                          "step.note.geom_arc_inversion");
        } else {
            r.warnings.push_back("warning.geom_arc_inversion_numeric");
        }
        addCheck(r, "check.geom_arc_speed_derivative",
                 zeroAt(Add(ds, Mul(Num(-1), c.speed)), var, t0Value),
                 "", "", "ds/dt = ||r'(t)||");
        bool qok = false;
        const double numeric = quadratureAdaptive(
            [&](double t) {
                bool eok = false;
                const double v = evalReal(c.speed, {{var, t}}, &eok);
                return eok ? v : std::numeric_limits<double>::quiet_NaN();
            },
            t0Value, t1Value);
        qok = std::isfinite(numeric);
        bool sok = false;
        const double exact = evalReal(arcShifted, {{var, t1Value}}, &sok);
        addCheck(r, "check.geom_arc_numeric_matches",
                 qok && sok && std::isfinite(numeric) &&
                     std::fabs(numeric - exact) <=
                         1e-6 * std::max(1.0, std::fabs(exact)),
                 "", "", "s(" + toPlain(t1) + ") = " + toPlain(arcShifted));
        r.solution = Sym("s(t) = " + toPlain(arcShifted));
    } else {
        r.closedForm = false;
        const double numeric = quadratureAdaptive(
            [&](double t) {
                bool eok = false;
                const double v = evalReal(c.speed, {{var, t}}, &eok);
                return eok ? v : std::numeric_limits<double>::quiet_NaN();
            },
            t0Value, t1Value);
        r.functions.push_back("s(" + toPlain(t1) + ") ~ " +
                              geom::decimalText(numeric, 8));
        r.warnings.push_back("warning.geom_arc_length_not_elementary");
        addCheck(r, "check.geom_arc_numeric_positive",
                 std::isfinite(numeric) && numeric > 0.0, "", "",
                 "s = " + geom::decimalText(numeric, 8));
        r.solution = Sym("s(t) = integral");
    }
    return r;
}

Result geomIsoclinesTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_isoclines", "x");

    const std::string xv = req.text("x", "x");
    const std::string yv = req.text("y", "y");
    const std::string rawF = req.text("f", "");
    Ex p, q, slope;
    bool fromField = false;
    if (!rawF.empty()) {
        fromField = true;
        slope = simplify(parseExpr(rawF));
        if (!slope) {
            geom::failCode(r, "geom_bad_expression", rawF);
            return r;
        }
    } else {
        p = exprParam(req, "p", "1");
        q = exprParam(req, "q", "y - x");
        if (geom::isZeroEx(p)) {
            geom::failCode(r, "geom_degenerate_field", "p = 0");
            return r;
        }
        slope = simplifyStrong(Mul(q, Pow(p, Num(-1))));
    }

    std::vector<Ex> slopes;
    const std::string rawM = req.text("m", "0");
    std::string piece;
    try {
        for (size_t i = 0; i <= rawM.size(); ++i) {
            if (i == rawM.size() || rawM[i] == ',') {
                if (!piece.empty()) {
                    const Ex m = simplify(parseExpr(piece));
                    if (!m) {
                        geom::failCode(r, "geom_bad_expression", piece);
                        return r;
                    }
                    slopes.push_back(m);
                }
                piece.clear();
            } else if (!std::isspace(static_cast<unsigned char>(rawM[i]))) {
                piece.push_back(rawM[i]);
            }
        }
    } catch (const EngineError&) {
        geom::failCode(r, "geom_bad_expression", rawM);
        return r;
    }
    if (slopes.empty()) slopes.push_back(Num(0));

    r.solution = Sym("dy/dx = " + toPlain(slope));
    r.functions.push_back("dy/dx = " + toPlain(slope));
    if (!fromField) {
        r.functions.push_back("singular = " + toPlain(p) + " = 0");
    }

    geom::addStep(r, "step.title.geom_isocline_family",
                  Sym("dy/dx = " + toPlain(slope)),
                  "step.note.geom_isocline_family");

    for (const Ex& m : slopes) {
        const Ex iso = simplifyStrong(
            fromField ? Add(slope, Mul(Num(-1), m))
                      : Add(q, Mul(Num(-1), Mul(m, p))));
        r.functions.push_back("isocline(" + toPlain(m) + ") = " +
                              toPlain(iso) + " = 0");

        // Numeric witness: find a point on the level curve and verify that the
        // direction field there really has slope m.
        bool found = false;
        double wx = 0.0;
        double wy = 0.0;
        for (int xi = -6; xi <= 6 && !found; ++xi) {
            const double x = xi * 0.5;
            double prevY = -3.0;
            bool prevOk = false;
            double prev = evalReal(iso, {{xv, x}, {yv, prevY}}, &prevOk);
            for (int yi = -11; yi <= 12 && !found; ++yi) {
                const double y = yi * 0.25;
                bool curOk = false;
                const double cur = evalReal(iso, {{xv, x}, {yv, y}}, &curOk);
                if (curOk && std::isfinite(cur) &&
                    std::fabs(cur) <= 1e-12) {
                    wx = x;
                    wy = y;
                    found = true;
                    break;
                }
                if (prevOk && curOk && std::isfinite(prev) &&
                    std::isfinite(cur) && prev * cur < 0.0) {
                    double lo = prevY;
                    double hi = y;
                    double fLo = prev;
                    for (int it = 0; it < 60; ++it) {
                        const double mid = 0.5 * (lo + hi);
                        bool mok = false;
                        const double mv =
                            evalReal(iso, {{xv, x}, {yv, mid}}, &mok);
                        if (!mok || !std::isfinite(mv)) break;
                        if (mv * fLo <= 0.0) {
                            hi = mid;
                        } else {
                            lo = mid;
                            fLo = mv;
                        }
                    }
                    wx = x;
                    wy = 0.5 * (lo + hi);
                    found = true;
                    break;
                }
                prevY = y;
                prev = cur;
                prevOk = curOk;
            }
        }
        if (found) {
            bool rok = false;
            const double residual = evalReal(iso, {{xv, wx}, {yv, wy}}, &rok);
            addCheck(r, "check.geom_isocline_equation",
                     rok && std::isfinite(residual) &&
                         std::fabs(residual) < 1e-6,
                     "", "",
                     "at (" + geom::decimalText(wx, 4) + ", " +
                         geom::decimalText(wy, 4) + "): " +
                         toPlain(iso) + " = " + geom::decimalText(residual, 8));
            bool sok = false;
            const double got = evalReal(slope, {{xv, wx}, {yv, wy}}, &sok);
            bool mok = false;
            const double want = evalReal(m, {}, &mok);
            addCheck(r, "check.geom_isocline_slope",
                     sok && mok && std::isfinite(got) &&
                         std::fabs(got - want) < 1e-6,
                     "", "",
                     "at (" + geom::decimalText(wx, 4) + ", " +
                         geom::decimalText(wy, 4) + "): " +
                         geom::decimalText(got, 6));
        }
    }
    return r;
}

// Exact 2x2 spectral geometry for the phase portrait.
struct Eigen2 {
    Ex tr, det, disc;
    Ex l1, l2;      // real eigenvalues when disc >= 0
    Ex alpha, beta; // complex pair alpha +/- i beta when disc < 0
    bool real = true;
    bool repeated = false;
    std::string kind;
    geom::Vec2Ex v1, v2;
};

std::string phaseKind(double tr, double det, double disc) {
    if (std::fabs(det) <= 1e-12) {
        if (std::fabs(tr) <= 1e-12) return "degenerate_zero";
        return tr < 0.0 ? "stable_line_of_equilibria"
                        : "unstable_line_of_equilibria";
    }
    if (det < 0.0) return "saddle";
    if (disc > 0.0) return tr < 0.0 ? "stable_node" : "unstable_node";
    if (disc == 0.0) return tr < 0.0 ? "stable_degenerate_node"
                                     : "unstable_degenerate_node";
    if (std::fabs(tr) < 1e-12) return "center";
    return tr < 0.0 ? "stable_spiral" : "unstable_spiral";
}

Eigen2 eigen2(const Ex& a, const Ex& b, const Ex& c, const Ex& d) {
    Eigen2 e;
    e.tr = simplifyStrong(Add(a, d));
    e.det = simplifyStrong(Add(Mul(a, d), Mul(Num(-1), Mul(b, c))));
    e.disc = simplifyStrong(Add(Mul(e.tr, e.tr), Mul(Num(-4), e.det)));

    double tr = 0.0, det = 0.0, disc = 0.0;
    const bool numeric = numericPoint(e.tr, &tr) &&
                         numericPoint(e.det, &det) &&
                         numericPoint(e.disc, &disc);
    if (numeric) {
        if (std::fabs(disc) < 1e-12) disc = 0.0;
        e.real = disc >= 0.0;
        e.repeated = std::fabs(disc) < 1e-12;
        e.kind = phaseKind(tr, det, disc);
    } else {
        e.real = true;
        e.repeated = geom::isZeroEx(e.disc);
        e.kind = "unknown";
    }

    if (e.real) {
        const Ex root = simplifyStrong(Sqrt(e.disc));
        e.l1 = simplifyStrong(Mul(Add(e.tr, root), Num(Rational(1, 2))));
        e.l2 = simplifyStrong(Mul(Add(e.tr, Mul(Num(-1), root)),
                                  Num(Rational(1, 2))));
        auto eig = [&](const Ex& lam, geom::Vec2Ex* v) {
            if (!geom::isZeroEx(b)) {
                v->x = b;
                v->y = simplifyStrong(Add(lam, Mul(Num(-1), a)));
            } else if (!geom::isZeroEx(c)) {
                v->x = simplifyStrong(Add(lam, Mul(Num(-1), d)));
                v->y = c;
            } else if (geom::nearEqual(lam, a)) {
                v->x = Num(1);
                v->y = Num(0);
            } else {
                v->x = Num(0);
                v->y = Num(1);
            }
        };
        eig(e.l1, &e.v1);
        eig(e.l2, &e.v2);
        if (geom::isZeroEx(b) && geom::isZeroEx(c) &&
            geom::nearEqual(a, d)) {
            e.v1.x = Num(1);
            e.v1.y = Num(0);
            e.v2.x = Num(0);
            e.v2.y = Num(1);
        }
    } else {
        e.alpha = simplifyStrong(Mul(e.tr, Num(Rational(1, 2))));
        e.beta = simplifyStrong(
            Mul(Sqrt(simplifyStrong(Mul(Num(-1), e.disc))),
                Num(Rational(1, 2))));
    }
    return e;
}

Result geomPhaseGeometryTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_phase_geometry", "t");

    const std::string rawF = req.text("f", "");
    const std::string rawG = req.text("g", "");
    const bool nonlinear = !rawF.empty() || !rawG.empty();

    Ex a;
    Ex b;
    Ex c;
    Ex d;
    Ex nonlinearF;
    Ex nonlinearG;
    Ex equilibriumF;
    Ex equilibriumG;
    double eqX = 0.0;
    double eqY = 0.0;
    std::string nullX;
    std::string nullY;

    if (nonlinear) {
        nonlinearF = exprParam(req, "f", "0");
        nonlinearG = exprParam(req, "g", "0");
        const Ex x0 = geom::parseCoord(req, "x0", "0");
        const Ex y0 = geom::parseCoord(req, "y0", "0");
        bool xOk = false;
        bool yOk = false;
        eqX = geom::realValue(x0, &xOk);
        eqY = geom::realValue(y0, &yOk);
        if (!xOk || !yOk || !std::isfinite(eqX) || !std::isfinite(eqY)) {
            geom::failCode(r, "geom_bad_parameter", toPlain(x0));
            return r;
        }
        const Ex fx = simplifyStrong(diff(nonlinearF, "x"));
        const Ex fy = simplifyStrong(diff(nonlinearF, "y"));
        const Ex gx = simplifyStrong(diff(nonlinearG, "x"));
        const Ex gy = simplifyStrong(diff(nonlinearG, "y"));
        auto at2 = [&](const Ex& e) {
            return simplifyStrong(
                substitute(substitute(e, "x", x0), "y", y0));
        };
        equilibriumF = at2(nonlinearF);
        equilibriumG = at2(nonlinearG);
        if (!geom::nearZero(equilibriumF) ||
            !geom::nearZero(equilibriumG)) {
            geom::failCode(r, "geom_not_equilibrium",
                           "(" + toPlain(x0) + ", " + toPlain(y0) + ")");
            return r;
        }
        a = at2(fx);
        b = at2(fy);
        c = at2(gx);
        d = at2(gy);
        nullX = toPlain(nonlinearF) + " = 0";
        nullY = toPlain(nonlinearG) + " = 0";
        geom::addStep(
            r, "step.title.geom_phase_nonlinear",
            Sym("X' = (" + toPlain(nonlinearF) + ", " +
                toPlain(nonlinearG) + ")"),
            "step.note.geom_phase_nonlinear");
        geom::addStep(
            r, "step.title.geom_phase_jacobian",
            Sym("J = [[" + toPlain(fx) + ", " + toPlain(fy) + "], [" +
                toPlain(gx) + ", " + toPlain(gy) + "]]"),
            "step.note.geom_phase_jacobian");
        r.functions.push_back("f = " + toPlain(nonlinearF));
        r.functions.push_back("g = " + toPlain(nonlinearG));
        r.functions.push_back("equilibrium = (" + toPlain(x0) + ", " +
                              toPlain(y0) + ")");
        r.functions.push_back("jacobian = [[" + toPlain(a) + ", " +
                              toPlain(b) + "], [" + toPlain(c) + ", " +
                              toPlain(d) + "]]");
    } else {
        a = geom::parseCoord(req, "a", "0");
        b = geom::parseCoord(req, "b", "1");
        c = geom::parseCoord(req, "c", "-1");
        d = geom::parseCoord(req, "d", "0");
        nullX = geom::line2Text(a, b, Num(0));
        nullY = geom::line2Text(c, d, Num(0));
        geom::addStep(r, "step.title.geom_phase_matrix",
                      Sym("A = [[" + toPlain(a) + ", " + toPlain(b) + "], [" +
                          toPlain(c) + ", " + toPlain(d) + "]]"),
                      "step.note.geom_phase_matrix");
    }

    const Eigen2 e = eigen2(a, b, c, d);

    geom::addStep(r, "step.title.geom_phase_eigen",
                  Sym("tr = " + toPlain(e.tr) + ",  det = " +
                      toPlain(e.det) + ",  disc = " + toPlain(e.disc)),
                  "step.note.geom_phase_eigen");

    r.functions.push_back("tr = " + toPlain(e.tr));
    r.functions.push_back("det = " + toPlain(e.det));
    if (e.real) {
        r.functions.push_back("lambda_1 = " + toPlain(e.l1));
        r.functions.push_back("lambda_2 = " + toPlain(e.l2));
        r.functions.push_back("v_1 = (" + toPlain(e.v1.x) + ", " +
                              toPlain(e.v1.y) + ")");
        r.functions.push_back("v_2 = (" + toPlain(e.v2.x) + ", " +
                              toPlain(e.v2.y) + ")");
    } else {
        r.functions.push_back("lambda = " + toPlain(e.alpha) + " +/- i " +
                              toPlain(e.beta));
    }
    r.functions.push_back("type = " + e.kind);
    r.functions.push_back("nullcline_x = " + nullX);
    r.functions.push_back("nullcline_y = " + nullY);

    if (e.real) {
        std::string stable = "none";
        std::string unstable = "none";
        if (e.kind == "saddle") {
            bool o1 = false;
            bool o2 = false;
            const double l1 = geom::realValue(e.l1, &o1);
            const double l2 = geom::realValue(e.l2, &o2);
            if (o1 && o2 && l1 < 0.0 && l2 > 0.0) {
                stable = "span(v_1)";
                unstable = "span(v_2)";
            } else if (o1 && o2 && l2 < 0.0 && l1 > 0.0) {
                stable = "span(v_2)";
                unstable = "span(v_1)";
            } else {
                stable = "the negative eigenline";
                unstable = "the positive eigenline";
            }
        } else if (e.kind == "stable_line_of_equilibria" ||
                   e.kind == "unstable_line_of_equilibria") {
            const bool v1Nonzero = !geom::isZeroEx(e.l1);
            const std::string line = v1Nonzero ? "span(v_1)" : "span(v_2)";
            if (e.kind == "stable_line_of_equilibria")
                stable = line;
            else
                unstable = line;
        } else if (e.kind == "degenerate_zero") {
            // Zero field: every point is an equilibrium.
        } else if (e.kind.rfind("stable", 0) == 0) {
            stable = "span(v_1, v_2)";
        } else if (e.kind.rfind("unstable", 0) == 0) {
            unstable = "span(v_1, v_2)";
        }
        r.functions.push_back("stable_subspace = " + stable);
        r.functions.push_back("unstable_subspace = " + unstable);
        geom::addStep(r, "step.title.geom_phase_subspaces",
                      Sym("stable = " + stable + ",  unstable = " + unstable),
                      "step.note.geom_phase_subspaces");
    } else {
        const std::string kind =
            e.kind == "center" ? "center"
            : (e.kind == "stable_spiral" ? "stable focus"
                                         : "unstable focus");
        r.functions.push_back("focus = " + kind);
        geom::addStep(r, "step.title.geom_phase_subspaces",
                      Sym("complex pair: " + kind),
                      "step.note.geom_phase_subspaces");
    }

    // Trace and determinant identities hold in every case.
    if (e.real) {
        addCheck(r, "check.geom_phase_trace",
                 geom::isZeroEx(Add(e.tr, Mul(Num(-1), Add(e.l1, e.l2)))),
                 "", "", "tr = lambda_1 + lambda_2");
        addCheck(r, "check.geom_phase_determinant",
                 geom::isZeroEx(Add(e.det, Mul(Num(-1), Mul(e.l1, e.l2)))),
                 "", "", "det = lambda_1 lambda_2");
        const Ex av1x = simplifyStrong(Add(Mul(a, e.v1.x), Mul(b, e.v1.y)));
        const Ex av1y = simplifyStrong(Add(Mul(c, e.v1.x), Mul(d, e.v1.y)));
        addCheck(r, "check.geom_phase_eigenvector_1",
                 geom::isZeroEx(Add(av1x, Mul(Num(-1), Mul(e.l1, e.v1.x)))) &&
                     geom::isZeroEx(Add(av1y,
                                       Mul(Num(-1), Mul(e.l1, e.v1.y)))),
                 "", "", "A v_1 = lambda_1 v_1");
        const Ex av2x = simplifyStrong(Add(Mul(a, e.v2.x), Mul(b, e.v2.y)));
        const Ex av2y = simplifyStrong(Add(Mul(c, e.v2.x), Mul(d, e.v2.y)));
        addCheck(r, "check.geom_phase_eigenvector_2",
                 geom::isZeroEx(Add(av2x, Mul(Num(-1), Mul(e.l2, e.v2.x)))) &&
                     geom::isZeroEx(Add(av2y,
                                       Mul(Num(-1), Mul(e.l2, e.v2.y)))),
                 "", "", "A v_2 = lambda_2 v_2");
    } else {
        addCheck(r, "check.geom_phase_trace",
                 geom::isZeroEx(Add(e.tr, Mul(Num(-2), e.alpha))), "", "",
                 "tr = 2 alpha");
        addCheck(r, "check.geom_phase_determinant",
                 geom::isZeroEx(Add(e.det,
                                   Mul(Num(-1), Add(geom::sq(e.alpha),
                                                    geom::sq(e.beta))))),
                 "", "", "det = alpha^2 + beta^2");
    }

    if (nonlinear) {
        addCheck(r, "check.geom_phase_equilibrium",
                 geom::nearZero(equilibriumF) &&
                     geom::nearZero(equilibriumG),
                 "", "",
                 "f = " + toPlain(equilibriumF) + ", g = " +
                     toPlain(equilibriumG));
        const double h = 1e-6;
        auto field = [&](const Ex& expr, double x, double y) {
            bool fok = false;
            const double v = evalReal(expr, {{"x", x}, {"y", y}}, &fok);
            return fok ? v : std::numeric_limits<double>::quiet_NaN();
        };
        const double fxNum =
            (field(nonlinearF, eqX + h, eqY) -
             field(nonlinearF, eqX - h, eqY)) /
            (2.0 * h);
        const double fyNum =
            (field(nonlinearF, eqX, eqY + h) -
             field(nonlinearF, eqX, eqY - h)) /
            (2.0 * h);
        const double gxNum =
            (field(nonlinearG, eqX + h, eqY) -
             field(nonlinearG, eqX - h, eqY)) /
            (2.0 * h);
        const double gyNum =
            (field(nonlinearG, eqX, eqY + h) -
             field(nonlinearG, eqX, eqY - h)) /
            (2.0 * h);
        const double ax = geom::realValue(a);
        const double bx = geom::realValue(b);
        const double cx = geom::realValue(c);
        const double dx = geom::realValue(d);
        addCheck(r, "check.geom_phase_jacobian",
                 std::isfinite(fxNum) && std::isfinite(fyNum) &&
                     std::isfinite(gxNum) && std::isfinite(gyNum) &&
                     std::fabs(fxNum - ax) < 1e-5 &&
                     std::fabs(fyNum - bx) < 1e-5 &&
                     std::fabs(gxNum - cx) < 1e-5 &&
                     std::fabs(gyNum - dx) < 1e-5,
                 "", "",
                 "J = [[" + geom::decimalText(ax, 6) + ", " +
                     geom::decimalText(bx, 6) + "], [" +
                     geom::decimalText(cx, 6) + ", " +
                     geom::decimalText(dx, 6) + "]]");
    }

    r.solution = Sym("type = " + e.kind);
    return r;
}

}  // namespace ode
