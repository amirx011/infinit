// Infinit Lab — foundational Euclidean and analytic geometry workbenches.
// SPDX-License-Identifier: Apache-2.0
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

namespace ode {
namespace {

Ex lineValue(const Ex& a, const Ex& b, const Ex& c, const Ex& x, const Ex& y) {
    return simplifyStrong(Add(Mul(a, x), Mul(b, y), c));
}

std::string pointText(const Ex& x, const Ex& y) {
    return "(" + toPlain(x) + ", " + toPlain(y) + ")";
}

std::string decimalText(double value, int digits) {
    std::ostringstream out;
    out << std::setprecision(digits) << value;
    return out.str();
}

}  // namespace

Result geomLine2dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_line_2d", "x");

    const Ex a1 = geom::parseCoord(req, "a1", "1");
    const Ex b1 = geom::parseCoord(req, "b1", "-1");
    const Ex c1 = geom::parseCoord(req, "c1", "0");
    const Ex a2 = geom::parseCoord(req, "a2", "1");
    const Ex b2 = geom::parseCoord(req, "b2", "1");
    const Ex c2 = geom::parseCoord(req, "c2", "-2");
    const Ex x0 = geom::parseCoord(req, "x0", "3");
    const Ex y0 = geom::parseCoord(req, "y0", "0");

    if ((geom::isZeroEx(a1) && geom::isZeroEx(b1)) ||
        (geom::isZeroEx(a2) && geom::isZeroEx(b2))) {
        geom::failCode(r, "geom_degenerate_line");
        return r;
    }

    const Ex L1 = lineValue(a1, b1, c1, Sym("x"), Sym("y"));
    const Ex L2 = lineValue(a2, b2, c2, Sym("x"), Sym("y"));
    geom::addStep(r, "step.title.geom_write_line_equations", L1,
                  "step.note.geom_second_line", "",
                  "L_2:\\;" + toLatex(L2) + " = 0");

    const Ex det = geom::det2(a1, b1, a2, b2);
    geom::addStep(r, "step.title.geom_compute_line_determinant", det,
                  "step.note.geom_det_zero_means_parallel_or_coincident");

    const auto sol = geom::solve2x2(a1, b1, Mul(Num(-1), c1),
                                    a2, b2, Mul(Num(-1), c2));
    if (!sol.unique) {
        const bool coincident =
            geom::isZeroEx(geom::det2(a1, c1, a2, c2)) &&
            geom::isZeroEx(geom::det2(b1, c1, b2, c2));
        geom::failCode(r, coincident ? "geom_coincident_lines"
                                     : "geom_parallel_lines");
        return r;
    }

    const Ex px = sol.x;
    const Ex py = sol.y;
    r.solution = Sym(pointText(px, py));
    r.functions.push_back("P = " + pointText(px, py));
    geom::addStep(r, "step.title.geom_intersection_point",
                  Sym("P = " + pointText(px, py)),
                  "step.note.geom_solved_by_cramers_rule");

    const Ex onL1 = lineValue(a1, b1, c1, px, py);
    const Ex onL2 = lineValue(a2, b2, c2, px, py);
    addCheck(r, "check.geom_point_on_first_line", geom::isZeroEx(onL1), "", "",
             "L_1(P) = " + toLatex(onL1));
    addCheck(r, "check.geom_point_on_second_line", geom::isZeroEx(onL2), "", "",
             "L_2(P) = " + toLatex(onL2));

    // Distance, foot and reflection use the first line as the mirror.
    const Ex n1sq = simplifyStrong(Add(Mul(a1, a1), Mul(b1, b1)));
    const Ex n2sq = simplifyStrong(Add(Mul(a2, a2), Mul(b2, b2)));
    const Ex signedAtQ = lineValue(a1, b1, c1, x0, y0);
    const Ex distance = simplifyStrong(
        Mul(Fn("abs", {signedAtQ}), Pow(n1sq, Num(Rational(-1, 2)))));
    geom::addStep(r, "step.title.geom_distance_to_line", distance,
                  "step.note.geom_distance_formula");
    r.functions.push_back("d = " + toPlain(distance));

    const Ex scale = simplifyStrong(Mul(signedAtQ, Pow(n1sq, Num(-1))));
    const Ex fx = simplifyStrong(Add(x0, Mul(Num(-1), Mul(scale, a1))));
    const Ex fy = simplifyStrong(Add(y0, Mul(Num(-1), Mul(scale, b1))));
    geom::addStep(r, "step.title.geom_foot_of_perpendicular",
                  Sym("F = " + pointText(fx, fy)),
                  "step.note.geom_foot_formula");
    r.functions.push_back("F = " + pointText(fx, fy));

    const Ex rx = simplifyStrong(Add(Mul(Num(2), fx), Mul(Num(-1), x0)));
    const Ex ry = simplifyStrong(Add(Mul(Num(2), fy), Mul(Num(-1), y0)));
    geom::addStep(r, "step.title.geom_reflection_point",
                  Sym("R = " + pointText(rx, ry)),
                  "step.note.geom_reflection_formula");
    r.functions.push_back("R = " + pointText(rx, ry));

    // The acute angle between the lines: cos(theta) = |dot| / (|n1| |n2|).
    const Ex dot = simplifyStrong(Add(Mul(a1, a2), Mul(b1, b2)));
    const Ex cosTheta = simplifyStrong(
        Mul(Fn("abs", {dot}),
            Pow(Mul(Sqrt(n1sq), Sqrt(n2sq)), Num(-1))));
    geom::addStep(r, "step.title.geom_angle_between_lines", cosTheta,
                  "step.note.geom_angle_formula");
    bool angleOk = false;
    const double cosValue = evalReal(cosTheta, {}, &angleOk);
    if (angleOk && std::isfinite(cosValue)) {
        const double clamped = std::max(-1.0, std::min(1.0, cosValue));
        const double degrees =
            std::acos(clamped) * 180.0 / 3.14159265358979323846;
        r.functions.push_back("theta = " + decimalText(degrees, 4) + " deg");
    }

    const Ex onFoot = lineValue(a1, b1, c1, fx, fy);
    addCheck(r, "check.geom_foot_on_first_line", geom::isZeroEx(onFoot), "", "",
             "L_1(F) = " + toLatex(onFoot));
    // Q - F is parallel to the normal (a1, b1), so its dot product with the
    // line direction (b1, -a1) is zero.
    const Ex perpendicular = simplifyStrong(Add(
        Mul(b1, Add(x0, Mul(Num(-1), fx))),
        Mul(Num(-1), Mul(a1, Add(y0, Mul(Num(-1), fy))))));
    addCheck(r, "check.geom_foot_is_perpendicular",
             geom::isZeroEx(perpendicular), "", "",
             toLatex(perpendicular) + " = 0");

    const Ex half = Num(Rational(1, 2));
    const Ex midX = simplifyStrong(
        Add(Mul(half, Add(x0, rx)), Mul(Num(-1), fx)));
    const Ex midY = simplifyStrong(
        Add(Mul(half, Add(y0, ry)), Mul(Num(-1), fy)));
    addCheck(r, "check.geom_foot_is_midpoint",
             geom::isZeroEx(midX) && geom::isZeroEx(midY), "", "",
             "(" + toLatex(midX) + ",\\;" + toLatex(midY) + ") = (0,\\;0)");

    const Ex reflected = lineValue(a1, b1, c1, rx, ry);
    addCheck(r, "check.geom_reflection_is_symmetric",
             geom::isZeroEx(Add(reflected, signedAtQ)), "", "",
             "L_1(R) + L_1(Q) = " + toLatex(Add(reflected, signedAtQ)));

    return r;
}

}  // namespace ode
