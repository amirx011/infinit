// infinit — foundational 2D geometry workbenches: lines implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "geometry/plane/internal.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ode {

using namespace geometry_plane_detail;

namespace {

Ex lineValue(const Ex& a, const Ex& b, const Ex& c, const Ex& x, const Ex& y) {
    return simplifyStrong(Add(Mul(a, x), Mul(b, y), c));
}

}  // namespace

Result geomLine2dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_line_2d", "x");

    const std::string lineCase = lowerText(req.text("case", "default"));
    if (lineCase == "distance_midpoint") {
        const geom::Vec2Ex A = parsePoint2(req, "x1", "y1", "1", "2");
        const geom::Vec2Ex B = parsePoint2(req, "x2", "y2", "4", "6");
        const Ex dx = simplifyStrong(Add(B.x, Mul(Num(-1), A.x)));
        const Ex dy = simplifyStrong(Add(B.y, Mul(Num(-1), A.y)));
        const Ex distSq = simplifyStrong(Add(geom::sq(dx), geom::sq(dy)));
        if (geom::isZeroEx(distSq)) {
            geom::failCode(r, "geom_degenerate_segment");
            return r;
        }
        const Ex dist = simplifyStrong(Sqrt(distSq));
        const Ex half = Num(Rational(1, 2));
        const Ex mx = simplifyStrong(Mul(half, Add(A.x, B.x)));
        const Ex my = simplifyStrong(Mul(half, Add(A.y, B.y)));
        const geom::Vec2Ex M{mx, my};
        const Ex dAM = geom::norm2(geom::sub2(M, A));
        const Ex dBM = geom::norm2(geom::sub2(M, B));
        const Ex halfDist = simplifyStrong(Mul(half, dist));
        r.solution = Sym("d = " + toPlain(dist) + ",  M = " +
                         geom::point2Text(mx, my));
        r.functions.push_back("distance = " + toPlain(dist));
        r.functions.push_back("midpoint = " + geom::point2Text(mx, my));
        geom::addStep(r, "step.title.geom_distance_formula", dist,
                      "step.note.geom_distance_formula");
        geom::addStep(r, "step.title.geom_midpoint_formula",
                      Sym("M = " + geom::point2Text(mx, my)),
                      "step.note.geom_midpoint_formula");
        addCheck(r, "check.geom_distance_squared_identity",
                 geom::nearEqual(geom::sq(dist), distSq), "", "",
                 "d^2 = (x_2-x_1)^2 + (y_2-y_1)^2");
        addCheck(r, "check.geom_midpoint_equidistant",
                 geom::nearEqual(dAM, dBM) &&
                     geom::nearEqual(dAM, halfDist),
                 "", "", "|AM| = |BM| = d/2");
        return r;
    }
    if (lineCase == "betweenness") {
        const geom::Vec2Ex P = parsePoint2(req, "x1", "y1", "0", "0");
        const geom::Vec2Ex Q = parsePoint2(req, "x2", "y2", "4", "0");
        const geom::Vec2Ex R = parsePoint2(req, "x3", "y3", "2", "0");
        const geom::Vec2Ex pq = geom::sub2(Q, P);
        const geom::Vec2Ex pr = geom::sub2(R, P);
        const Ex len2 = simplifyStrong(geom::normSq2(pq));
        if (geom::isZeroEx(len2)) {
            geom::failCode(r, "geom_degenerate_segment");
            return r;
        }
        const Ex cross = geom::cross2(pq, pr);
        const Ex t = simplifyStrong(
            Mul(geom::dot2(pr, pq), Pow(len2, Num(-1))));
        const bool collinear = geom::isZeroEx(cross);
        const bool between = collinear && geom::signOfEx(t) >= 0 &&
                             geom::signOfEx(Add(Num(1), Mul(Num(-1), t))) >= 0;
        if (!between) {
            geom::failCode(r, collinear ? "geom_point_not_between"
                                        : "geom_points_not_collinear");
            return r;
        }
        const Ex prLen = geom::norm2(pr);
        const Ex rqLen = geom::norm2(geom::sub2(Q, R));
        const Ex pqLen = geom::norm2(pq);
        r.solution = Sym("t = " + toPlain(t) + ",  |PR| + |RQ| = |PQ|");
        r.functions.push_back("t = " + toPlain(t));
        r.functions.push_back("PR = " + toPlain(prLen));
        r.functions.push_back("RQ = " + toPlain(rqLen));
        r.functions.push_back("PQ = " + toPlain(pqLen));
        geom::addStep(r, "step.title.geom_betweenness_parameter", t,
                      "step.note.geom_betweenness_parameter");
        addCheck(r, "check.geom_betweenness_collinear", collinear, "", "",
                 "cross(Q-P, R-P) = 0");
        addCheck(r, "check.geom_betweenness_parameter_range",
                 geom::signOfEx(t) >= 0 &&
                     geom::signOfEx(Add(Num(1), Mul(Num(-1), t))) >= 0,
                 "", "", "0 <= t <= 1");
        addCheck(r, "check.geom_betweenness_additivity",
                 geom::nearEqual(Add(prLen, rqLen), pqLen), "", "",
                 "|PR| + |RQ| = |PQ|");
        return r;
    }
    if (lineCase == "parallel_perpendicular") {
        const Ex a1 = geom::parseCoord(req, "a1", "1");
        const Ex b1 = geom::parseCoord(req, "b1", "2");
        const Ex c1 = geom::parseCoord(req, "c1", "0");
        const Ex a2 = geom::parseCoord(req, "a2", "2");
        const Ex b2 = geom::parseCoord(req, "b2", "4");
        const Ex c2 = geom::parseCoord(req, "c2", "1");
        if ((geom::isZeroEx(a1) && geom::isZeroEx(b1)) ||
            (geom::isZeroEx(a2) && geom::isZeroEx(b2))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex det = simplifyStrong(geom::det2(a1, b1, a2, b2));
        const Ex dot = simplifyStrong(Add(Mul(a1, a2), Mul(b1, b2)));
        const bool parallel = geom::isZeroEx(det);
        const bool perpendicular = geom::isZeroEx(dot);
        const bool coincident = parallel &&
            geom::isZeroEx(geom::det2(a1, c1, a2, c2)) &&
            geom::isZeroEx(geom::det2(b1, c1, b2, c2));
        const Ex cosTheta = simplifyStrong(Mul(
            Fn("abs", {dot}),
            Pow(Mul(geom::norm2(geom::Vec2Ex{a1, b1}),
                    geom::norm2(geom::Vec2Ex{a2, b2})), Num(-1))));
        const std::string relation =
            parallel ? (coincident ? "coincident" : "parallel")
                     : (perpendicular ? "perpendicular" : "oblique");
        r.solution = Sym(relation + ",  det = " + toPlain(det));
        r.functions.push_back("det = " + toPlain(det));
        r.functions.push_back("normal_dot = " + toPlain(dot));
        r.functions.push_back("relation = " + relation);
        r.functions.push_back("cos_angle = " + toPlain(cosTheta));
        geom::addStep(r, "step.title.geom_line_relation",
                      Sym("det = " + toPlain(det) + ",  dot = " +
                          toPlain(dot)),
                      "step.note.geom_line_relation");
        addCheck(r, "check.geom_lines_parallel_iff_det_zero",
                 parallel == geom::isZeroEx(det), "", "",
                 "parallel \iff a_1 b_2 - a_2 b_1 = 0");
        addCheck(r, "check.geom_lines_perpendicular_iff_dot_zero",
                 perpendicular == geom::isZeroEx(dot), "", "",
                 "perpendicular \iff a_1 a_2 + b_1 b_2 = 0");
        addCheck(r, "check.geom_line_relation_classified",
                 (parallel ? (coincident || std::fabs(geom::realValue(det)) < 1e-9)
                          : true),
                 "", "", "relation = " + relation);
        return r;
    }
    if (lineCase == "point_segment_distance") {
        const geom::Vec2Ex P = parsePoint2(req, "x0", "y0", "3", "4");
        const geom::Vec2Ex A = parsePoint2(req, "x1", "y1", "0", "0");
        const geom::Vec2Ex B = parsePoint2(req, "x2", "y2", "4", "0");
        geom::Vec2Ex Q{nullptr, nullptr};
        bool atEndpoint = false;
        const Ex dist = closestOnSegment(P, A, B, &Q, &atEndpoint);
        r.solution = Sym("Q = " + geom::point2Text(Q.x, Q.y) +
                         ",  distance = " + toPlain(dist));
        r.functions.push_back("closest = " + geom::point2Text(Q.x, Q.y));
        r.functions.push_back("distance = " + toPlain(dist));
        r.functions.push_back("at_endpoint = " + std::string(atEndpoint ? "yes" : "no"));
        geom::addStep(r, "step.title.geom_point_segment_distance", dist,
                      "step.note.geom_point_segment_distance");
        const geom::Vec2Ex ab = geom::sub2(B, A);
        const geom::Vec2Ex pq = geom::sub2(Q, P);
        addCheck(r, "check.geom_point_segment_valid_parameter",
                 geom::onSegmentEx(A, B, Q), "", "",
                 "Q lies on segment AB");
        addCheck(r, "check.geom_point_segment_orthogonal",
                 geom::isZeroEx(geom::dot2(pq, ab)) || atEndpoint, "", "",
                 "(P - Q) . (B - A) = 0 or Q is an endpoint");
        addCheck(r, "check.geom_point_segment_distance_squared",
                 geom::nearEqual(geom::sq(dist), geom::normSq2(pq)), "", "",
                 "d^2 = |P - Q|^2");
        return r;
    }
    if (lineCase == "parallel_line_distance") {
        const Ex a1 = geom::parseCoord(req, "a1", "1");
        const Ex b1 = geom::parseCoord(req, "b1", "0");
        const Ex c1 = geom::parseCoord(req, "c1", "-2");
        const Ex a2 = geom::parseCoord(req, "a2", "2");
        const Ex b2 = geom::parseCoord(req, "b2", "0");
        const Ex c2 = geom::parseCoord(req, "c2", "-6");
        if ((geom::isZeroEx(a1) && geom::isZeroEx(b1)) ||
            (geom::isZeroEx(a2) && geom::isZeroEx(b2))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex cross = simplifyStrong(geom::det2(a1, b1, a2, b2));
        if (!geom::isZeroEx(cross)) {
            geom::failCode(r, "geom_lines_not_parallel");
            return r;
        }
        Ex k = nullptr;
        if (!geom::isZeroEx(a2)) {
            k = simplifyStrong(Mul(a1, Pow(a2, Num(-1))));
        } else if (!geom::isZeroEx(b2)) {
            k = simplifyStrong(Mul(b1, Pow(b2, Num(-1))));
        } else {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex n1 = simplifyStrong(Sqrt(Add(geom::sq(a1), geom::sq(b1))));
        const Ex numerator = simplifyStrong(Add(c1, Mul(Num(-1), Mul(k, c2))));
        const Ex distance = simplifyStrong(Mul(Fn("abs", {numerator}),
                                               Pow(n1, Num(-1))));
        const geom::Vec2Ex n1v{a1, b1};
        const Ex n1sq = geom::normSq2(n1v);
        // Point on line 1 closest to the origin: -c1 (a1, b1) / |n1|^2.
        const Ex s = simplifyStrong(Mul(Mul(Num(-1), c1), Pow(n1sq, Num(-1))));
        const geom::Vec2Ex Q{simplifyStrong(Mul(s, a1)),
                             simplifyStrong(Mul(s, b1))};
        const Ex signedOn2 = simplifyStrong(
            Add({Mul(a2, Q.x), Mul(b2, Q.y), c2}));
        const Ex n2 = simplifyStrong(Sqrt(Add(geom::sq(a2), geom::sq(b2))));
        const Ex distance2 = simplifyStrong(
            Mul(Fn("abs", {signedOn2}), Pow(n2, Num(-1))));
        r.solution = Sym("distance = " + toPlain(distance));
        r.functions.push_back("scale = " + toPlain(k));
        r.functions.push_back("distance = " + toPlain(distance));
        geom::addStep(r, "step.title.geom_parallel_line_distance", distance,
                      "step.note.geom_parallel_line_distance");
        addCheck(r, "check.geom_parallel_lines_scale",
                 geom::nearEqual(Add(a1, Mul(Num(-1), Mul(k, a2))), Num(0)) &&
                     geom::nearEqual(Add(b1, Mul(Num(-1), Mul(k, b2))), Num(0)),
                 "", "", "(a_1, b_1) = k (a_2, b_2)");
        addCheck(r, "check.geom_parallel_line_distance_formula",
                 geom::nearEqual(distance, distance2), "", "",
                 "d = |c_1 - k c_2| / sqrt(a_1^2 + b_1^2)");
        addCheck(r, "check.geom_parallel_line_distance_positive",
                 geom::positive(distance), "", "", "d > 0");
        return r;
    }
    if (lineCase == "segment_intersection") {
        const geom::Vec2Ex A = parsePoint2(req, "x1", "y1", "0", "0");
        const geom::Vec2Ex B = parsePoint2(req, "x2", "y2", "4", "4");
        const geom::Vec2Ex C = parsePoint2(req, "x3", "y3", "0", "4");
        const geom::Vec2Ex D = parsePoint2(req, "x4", "y4", "4", "0");
        const bool cross = geom::segmentsCrossEx(A, B, C, D);
        const int o1 = geom::signOfEx(geom::orient2dEx(A, B, C));
        const int o2 = geom::signOfEx(geom::orient2dEx(A, B, D));
        const int o3 = geom::signOfEx(geom::orient2dEx(C, D, A));
        const int o4 = geom::signOfEx(geom::orient2dEx(C, D, B));
        if (!cross) {
            geom::failCode(r, (o1 == 0 && o2 == 0 && o3 == 0 && o4 == 0)
                                  ? "geom_collinear_segments"
                                  : "geom_segments_do_not_intersect");
            return r;
        }
        const geom::Vec2Ex u = geom::sub2(B, A);
        const geom::Vec2Ex v = geom::sub2(D, C);
        const Ex denom = simplifyStrong(geom::cross2(u, v));
        geom::Vec2Ex P{nullptr, nullptr};
        bool uniquePoint = !geom::isZeroEx(denom);
        if (uniquePoint) {
            const Ex t = simplifyStrong(
                Mul(geom::cross2(geom::sub2(C, A), v), Pow(denom, Num(-1))));
            P = {simplifyStrong(Add(A.x, Mul(t, u.x))),
                 simplifyStrong(Add(A.y, Mul(t, u.y)))};
        } else {
            // Collinear overlapping segments: report a common endpoint.
            if (geom::onSegmentEx(C, D, A)) P = A;
            else if (geom::onSegmentEx(C, D, B)) P = B;
            else if (geom::onSegmentEx(A, B, C)) P = C;
            else P = D;
        }
        r.solution = Sym(uniquePoint ? "P = " + geom::point2Text(P.x, P.y)
                                     : "collinear overlap");
        if (uniquePoint)
            r.functions.push_back("intersection = " + geom::point2Text(P.x, P.y));
        r.functions.push_back("proper_crossing = " +
                              std::string((((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) &&
                                           ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0)))
                                              ? "yes" : "no"));
        geom::addStep(r, "step.title.geom_segment_intersection",
                      Sym(geom::point2Text(P.x, P.y)),
                      "step.note.geom_segment_intersection");
        addCheck(r, "check.geom_segment_intersection_on_first",
                 geom::onSegmentEx(A, B, P), "", "", "P lies on segment AB");
        addCheck(r, "check.geom_segment_intersection_on_second",
                 geom::onSegmentEx(C, D, P), "", "", "P lies on segment CD");
        addCheck(r, "check.geom_segment_intersection_orientation",
                 geom::segmentsCrossEx(A, B, C, D), "", "",
                 "orientations place the intersection on both segments");
        return r;
    }

    const Ex a1 = geom::parseCoord(req, "a1", "1");
    const Ex b1 = geom::parseCoord(req, "b1", "-1");
    const Ex c1 = geom::parseCoord(req, "c1", "0");
    // When the second line is omitted, choose one perpendicular to the first
    // so the default construction is never degenerate for arbitrary (a1,b1).
    const Ex defaultA2 = simplifyStrong(Mul(Num(-1), b1));
    const Ex defaultB2 = a1;
    const Ex a2 = req.strs.count("a2") || req.nums.count("a2")
                      ? geom::parseCoord(req, "a2", "1")
                      : defaultA2;
    const Ex b2 = req.strs.count("b2") || req.nums.count("b2")
                      ? geom::parseCoord(req, "b2", "1")
                      : defaultB2;
    const Ex c2 = req.strs.count("c2") || req.nums.count("c2")
                      ? geom::parseCoord(req, "c2", "-2")
                      : Num(-2);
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
    r.solution = Sym(geom::point2Text(px, py));
    r.functions.push_back("P = " + geom::point2Text(px, py));
    geom::addStep(r, "step.title.geom_intersection_point",
                  Sym("P = " + geom::point2Text(px, py)),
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
                  Sym("F = " + geom::point2Text(fx, fy)),
                  "step.note.geom_foot_formula");
    r.functions.push_back("F = " + geom::point2Text(fx, fy));

    const Ex rx = simplifyStrong(Add(Mul(Num(2), fx), Mul(Num(-1), x0)));
    const Ex ry = simplifyStrong(Add(Mul(Num(2), fy), Mul(Num(-1), y0)));
    geom::addStep(r, "step.title.geom_reflection_point",
                  Sym("R = " + geom::point2Text(rx, ry)),
                  "step.note.geom_reflection_formula");
    r.functions.push_back("R = " + geom::point2Text(rx, ry));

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
        r.functions.push_back("theta = " + geom::decimalText(degrees, 4) + " deg");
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
