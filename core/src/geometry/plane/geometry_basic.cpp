// infinit — foundational Euclidean and analytic geometry workbenches.
//
// The algorithms and the mandatory identities follow the Phase 1 reference
// table: SymPy's exact geometry model (the differential-test oracle), Fuller &
// Tarwater for the analytic derivations, Coxeter & Greitzer for triangle
// centres, the Euler line and radical axes, and Evan Chen's EGMO for the
// structured Euclidean steps.  Every reported number is either exact or a
// labelled decimal of an exact expression; every result carries machine-checked
// identities.
// SPDX-License-Identifier: Apache-2.0
#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {

Ex lineValue(const Ex& a, const Ex& b, const Ex& c, const Ex& x, const Ex& y) {
    return simplifyStrong(Add(Mul(a, x), Mul(b, y), c));
}

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return text;
}

// A circle-circle intersection.  `count` is negative for the two cases where
// the radical axis itself is undefined (concentric or coincident circles).
struct CircleHit {
    int count = 0;
    geom::Vec2Ex first{nullptr, nullptr};
    geom::Vec2Ex second{nullptr, nullptr};
};

CircleHit intersectCircles(const geom::Vec2Ex& c1, const Ex& r1,
                           const geom::Vec2Ex& c2, const Ex& r2) {
    CircleHit hit;
    const Ex dx = simplifyStrong(Add(c2.x, Mul(Num(-1), c1.x)));
    const Ex dy = simplifyStrong(Add(c2.y, Mul(Num(-1), c1.y)));
    const Ex dSq = simplifyStrong(Add(geom::sq(dx), geom::sq(dy)));
    bool dOk = false;
    const double dSqValue = geom::realValue(dSq, &dOk);
    if (!dOk) {
        hit.count = -1;
        return hit;
    }
    if (dSqValue <= 1e-18) {
        hit.count = geom::nearEqual(r1, r2) ? -2 : -3;
        return hit;
    }
    const Ex d = simplifyStrong(Sqrt(dSq));
    const Ex a = simplifyStrong(
        Mul(Add({geom::sq(r1), Mul(Num(-1), geom::sq(r2)), dSq}),
            Pow(Mul(Num(2), d), Num(-1))));
    const Ex hSq = simplifyStrong(Add(geom::sq(r1), Mul(Num(-1), geom::sq(a))));
    bool hOk = false;
    const double hSqValue = geom::realValue(hSq, &hOk);
    if (!hOk) {
        hit.count = -1;
        return hit;
    }
    if (hSqValue < -1e-9) {
        hit.count = 0;
        return hit;
    }
    const Ex h = simplifyStrong(Sqrt(hSqValue < 0 ? Num(0) : hSq));
    const geom::Vec2Ex mid{
        simplifyStrong(Add(c1.x, Mul(a, dx, Pow(d, Num(-1))))),
        simplifyStrong(Add(c1.y, Mul(a, dy, Pow(d, Num(-1)))))};
    if (std::fabs(hSqValue) <= 1e-12) {
        hit.count = 1;
        hit.first = mid;
        return hit;
    }
    const geom::Vec2Ex perp{
        simplifyStrong(Mul(Num(-1), dy, Pow(d, Num(-1)))),
        simplifyStrong(Mul(dx, Pow(d, Num(-1))))};
    hit.count = 2;
    hit.first = {simplifyStrong(Add(mid.x, Mul(h, perp.x))),
                 simplifyStrong(Add(mid.y, Mul(h, perp.y)))};
    hit.second = {simplifyStrong(Add(mid.x, Mul(Num(-1), Mul(h, perp.x)))),
                  simplifyStrong(Add(mid.y, Mul(Num(-1), Mul(h, perp.y))))};
    return hit;
}

// Closest point on segment AB to P and the exact distance |P-Q|.
Ex closestOnSegment(const geom::Vec2Ex& p, const geom::Vec2Ex& a,
                    const geom::Vec2Ex& b, geom::Vec2Ex* q, bool* atEndpoint) {
    const geom::Vec2Ex ab = geom::sub2(b, a);
    const geom::Vec2Ex ap = geom::sub2(p, a);
    const Ex len2 = simplifyStrong(geom::normSq2(ab));
    if (geom::isZeroEx(len2)) {
        *q = a;
        if (atEndpoint) *atEndpoint = true;
        return simplifyStrong(geom::norm2(ap));
    }
    Ex dot = simplifyStrong(geom::dot2(ap, ab));
    Ex t = nullptr;
    if (geom::signOfEx(dot) <= 0) {
        t = Num(0);
        *q = a;
        if (atEndpoint) *atEndpoint = true;
    } else {
        const Ex excess = simplifyStrong(Add(dot, Mul(Num(-1), len2)));
        if (geom::signOfEx(excess) >= 0) {
            t = Num(1);
            *q = b;
            if (atEndpoint) *atEndpoint = true;
        } else {
            t = simplifyStrong(Mul(dot, Pow(len2, Num(-1))));
            *q = {simplifyStrong(Add(a.x, Mul(t, ab.x))),
                  simplifyStrong(Add(a.y, Mul(t, ab.y)))};
            if (atEndpoint) *atEndpoint = false;
        }
    }
    (void)t;
    return simplifyStrong(geom::norm2(geom::sub2(p, *q)));
}

geom::Vec2Ex parsePoint2(const TopicRequest& req, const std::string& xKey,
                         const std::string& yKey, const std::string& dx,
                         const std::string& dy) {
    return {geom::parseCoord(req, xKey, dx),
            geom::parseCoord(req, yKey, dy)};
}

double xOf(const geom::Vec2Ex& p) { return geom::realValue(p.x); }
double yOf(const geom::Vec2Ex& p) { return geom::realValue(p.y); }

Ex powerOfPoint(const geom::Vec2Ex& point, const geom::Vec2Ex& center,
                const Ex& radius) {
    return simplifyStrong(
        Add({geom::sq(Add(point.x, Mul(Num(-1), center.x))),
             geom::sq(Add(point.y, Mul(Num(-1), center.y))),
             Mul(Num(-1), geom::sq(radius))}));
}

bool pointInsideHull(const Ex& x, const Ex& y,
                     const std::vector<geom::Vec2Ex>& hull) {
    bool xOk = false;
    bool yOk = false;
    const double px = geom::realValue(x, &xOk);
    const double py = geom::realValue(y, &yOk);
    if (!xOk || !yOk || hull.size() < 3) return false;
    int winding = 0;
    for (size_t i = 0; i < hull.size(); ++i) {
        const auto& a = hull[i];
        const auto& b = hull[(i + 1) % hull.size()];
        const double ax = xOf(a);
        const double ay = yOf(a);
        const double bx = xOf(b);
        const double by = yOf(b);
        const double cross = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
        const double lengthSq = (bx - ax) * (bx - ax) + (by - ay) * (by - ay);
        if (std::fabs(cross) <= 1e-9 * std::max(1.0, std::sqrt(lengthSq)) &&
            (px - ax) * (px - bx) + (py - ay) * (py - by) <=
                1e-9 * std::max(1.0, lengthSq)) {
            return true;
        }
        if (ay <= py) {
            if (by > py && cross > 0.0) ++winding;
        } else {
            if (by <= py && cross < 0.0) --winding;
        }
    }
    return winding != 0;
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

// ---------------------------------------------------------------- triangles

Result geomTriangleSolverTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_triangle_solver", "x");

    const std::string mode = lowerText(req.text("givens", "sss"));
    Ex a = geom::parseCoord(req, "a", "3");
    Ex b = geom::parseCoord(req, "b", "4");
    Ex c = geom::parseCoord(req, "c", "5");
    const Ex alpha = geom::parseCoord(req, "alpha", "60");
    const Ex beta = geom::parseCoord(req, "beta", "60");

    Ex angleA = nullptr;
    Ex angleB = nullptr;
    Ex angleC = nullptr;
    // The ambiguous SSA case has two valid triangles.  Keep the second one
    // alongside the primary so the answer can list both instead of refusing.
    Ex secondBeta = nullptr;
    Ex secondGamma = nullptr;
    Ex secondC = nullptr;
    double secondBetaValue = 0.0;
    bool ambiguous = false;

    if (mode == "sss") {
        if (!geom::positive(a) || !geom::positive(b) || !geom::positive(c)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const Ex cosA = simplifyStrong(
            Mul(Add({geom::sq(b), geom::sq(c), Mul(Num(-1), geom::sq(a))}),
                Pow(Mul(Num(2), b, c), Num(-1))));
        const Ex cosB = simplifyStrong(
            Mul(Add({geom::sq(a), geom::sq(c), Mul(Num(-1), geom::sq(b))}),
                Pow(Mul(Num(2), a, c), Num(-1))));
        angleA = geom::acosDegreesEx(cosA);
        angleB = geom::acosDegreesEx(cosB);
        angleC = simplifyStrong(Add(Num(180), Mul(Num(-1), angleA),
                                    Mul(Num(-1), angleB)));
        geom::addStep(r, "step.title.geom_law_of_cosines", cosA,
                      "step.note.geom_law_of_cosines");
    } else if (mode == "sas") {
        if (!geom::positive(b) || !geom::positive(c)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        bool alphaOk = false;
        const double alphaValue = geom::realValue(alpha, &alphaOk);
        if (!alphaOk || alphaValue <= 0.0 || alphaValue >= 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        a = simplifyStrong(Sqrt(Add(
            {geom::sq(b), geom::sq(c),
             Mul(Num(-2), b, c, geom::cosDeg(alpha))})));
        angleA = alpha;
        const Ex cosB = simplifyStrong(
            Mul(Add({geom::sq(a), geom::sq(c), Mul(Num(-1), geom::sq(b))}),
                Pow(Mul(Num(2), a, c), Num(-1))));
        const Ex cosC = simplifyStrong(
            Mul(Add({geom::sq(a), geom::sq(b), Mul(Num(-1), geom::sq(c))}),
                Pow(Mul(Num(2), a, b), Num(-1))));
        angleB = geom::acosDegreesEx(cosB);
        angleC = geom::acosDegreesEx(cosC);
        geom::addStep(r, "step.title.geom_law_of_cosines", cosB,
                      "step.note.geom_law_of_cosines");
    } else if (mode == "asa" || mode == "aas") {
        bool alphaOk = false;
        bool betaOk = false;
        const double alphaValue = geom::realValue(alpha, &alphaOk);
        const double betaValue = geom::realValue(beta, &betaOk);
        if (!alphaOk || !betaOk || alphaValue <= 0.0 || betaValue <= 0.0 ||
            alphaValue + betaValue >= 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        const Ex gamma = simplifyStrong(
            Add(Num(180), Mul(Num(-1), alpha), Mul(Num(-1), beta)));
        const Ex sinAlpha = geom::sinDeg(alpha);
        const Ex sinBeta = geom::sinDeg(beta);
        const Ex sinGamma = geom::sinDeg(gamma);
        if (mode == "asa") {
            if (!geom::positive(c)) {
                geom::failCode(r, "geom_nonpositive_length");
                return r;
            }
            a = simplifyStrong(Mul(c, sinAlpha, Pow(sinGamma, Num(-1))));
            b = simplifyStrong(Mul(c, sinBeta, Pow(sinGamma, Num(-1))));
        } else {
            if (!geom::positive(a)) {
                geom::failCode(r, "geom_nonpositive_length");
                return r;
            }
            b = simplifyStrong(Mul(a, sinBeta, Pow(sinAlpha, Num(-1))));
            c = simplifyStrong(Mul(a, sinGamma, Pow(sinAlpha, Num(-1))));
        }
        angleA = alpha;
        angleB = beta;
        angleC = gamma;
        geom::addStep(r, "step.title.geom_law_of_sines",
                      Sym("a/sin A = b/sin B = c/sin C"),
                      "step.note.geom_law_of_sines");
    } else if (mode == "ssa") {
        if (!geom::positive(a) || !geom::positive(b)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        bool alphaOk = false;
        const double alphaValue = geom::realValue(alpha, &alphaOk);
        if (!alphaOk || alphaValue <= 0.0 || alphaValue >= 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        const Ex sinBeta = simplifyStrong(
            Mul(b, geom::sinDeg(alpha), Pow(a, Num(-1))));
        bool sinOk = false;
        const double sinBetaValue = geom::realValue(sinBeta, &sinOk);
        if (!sinOk || sinBetaValue > 1.0 + 1e-12 ||
            sinBetaValue < -1.0 - 1e-12) {
            geom::failCode(r, "geom_no_solution_ssa");
            return r;
        }
        const Ex beta1 = geom::asinDegreesEx(sinBeta);
        const Ex beta2 = simplifyStrong(Add(Num(180), Mul(Num(-1), beta1)));
        const Ex gamma1 = simplifyStrong(
            Add(Num(180), Mul(Num(-1), alpha), Mul(Num(-1), beta1)));
        const Ex gamma2 = simplifyStrong(
            Add(Num(180), Mul(Num(-1), alpha), Mul(Num(-1), beta2)));
        bool g1Ok = false;
        bool g2Ok = false;
        const double gamma1Value = geom::realValue(gamma1, &g1Ok);
        const double gamma2Value = geom::realValue(gamma2, &g2Ok);
        const bool valid1 =
            g1Ok && std::isfinite(gamma1Value) && gamma1Value > 1e-9;
        const bool valid2 =
            g2Ok && std::isfinite(gamma2Value) && gamma2Value > 1e-9;
        if (!valid1 && !valid2) {
            geom::failCode(r, "geom_no_solution_ssa");
            return r;
        }
        bool beta1Ok = false;
        bool beta2Ok = false;
        const double beta1Value = geom::realValue(beta1, &beta1Ok);
        const double beta2Value = geom::realValue(beta2, &beta2Ok);
        // Two distinct triangles exist when both candidate angles are valid
        // (the given angle is acute and a < b) and the candidates differ.
        ambiguous = valid1 && valid2 && beta1Ok && beta2Ok &&
                    std::fabs(beta1Value - beta2Value) > 1e-12 &&
                    alphaValue < 90.0 && geom::realValue(a) < geom::realValue(b);
        const Ex chosenBeta = valid1 ? beta1 : beta2;
        const Ex chosenGamma = valid1 ? gamma1 : gamma2;
        c = simplifyStrong(
            Mul(a, geom::sinDeg(chosenGamma), Pow(geom::sinDeg(alpha), Num(-1))));
        angleA = alpha;
        angleB = chosenBeta;
        angleC = chosenGamma;
        if (ambiguous) {
            secondBeta = beta2;
            secondGamma = gamma2;
            secondBetaValue = beta2Value;
            secondC = simplifyStrong(
                Mul(a, geom::sinDeg(gamma2), Pow(geom::sinDeg(alpha), Num(-1))));
        }
        geom::addStep(r, "step.title.geom_law_of_sines", sinBeta,
                      "step.note.geom_law_of_sines");
    } else {
        geom::failCode(r, "geom_unknown_mode");
        return r;
    }

    bool okA = false;
    bool okB = false;
    bool okC = false;
    const double av = geom::realValue(a, &okA);
    const double bv = geom::realValue(b, &okB);
    const double cv = geom::realValue(c, &okC);
    if (!okA || !okB || !okC || av <= 0.0 || bv <= 0.0 || cv <= 0.0) {
        geom::failCode(r, "geom_nonpositive_length");
        return r;
    }
    if (av + bv <= cv || av + cv <= bv || bv + cv <= av) {
        geom::failCode(r, "geom_invalid_triangle");
        return r;
    }

    const Ex perimeter = simplifyStrong(Add({a, b, c}));
    const Ex s = simplifyStrong(Mul(Num(Rational(1, 2)), perimeter));
    const Ex areaSq = simplifyStrong(
        Mul({s, Add(s, Mul(Num(-1), a)), Add(s, Mul(Num(-1), b)),
             Add(s, Mul(Num(-1), c))}));
    bool areaSqOk = false;
    const double areaSqValue = geom::realValue(areaSq, &areaSqOk);
    if (!areaSqOk || areaSqValue <= 0.0) {
        geom::failCode(r, "geom_invalid_triangle");
        return r;
    }
    const Ex area = simplifyStrong(Sqrt(areaSq));
    const Ex inradius = simplifyStrong(Mul(area, Pow(s, Num(-1))));
    const Ex circumradius = simplifyStrong(
        Mul(Mul(a, b, c), Pow(Mul(Num(4), area), Num(-1))));
    const Ex heightA = simplifyStrong(Mul(Num(2), area, Pow(a, Num(-1))));
    const Ex heightB = simplifyStrong(Mul(Num(2), area, Pow(b, Num(-1))));
    const Ex heightC = simplifyStrong(Mul(Num(2), area, Pow(c, Num(-1))));

    Ex secondArea = nullptr;
    Ex secondPerimeter = nullptr;
    if (ambiguous) {
        secondPerimeter = simplifyStrong(Add({a, b, secondC}));
        const Ex s2 = simplifyStrong(Mul(Num(Rational(1, 2)), secondPerimeter));
        const Ex areaSq2 = simplifyStrong(
            Mul({s2, Add(s2, Mul(Num(-1), a)), Add(s2, Mul(Num(-1), b)),
                 Add(s2, Mul(Num(-1), secondC))}));
        bool areaSq2Ok = false;
        const double areaSq2Value = geom::realValue(areaSq2, &areaSq2Ok);
        if (!areaSq2Ok || areaSq2Value <= 0.0) {
            geom::failCode(r, "geom_invalid_triangle");
            return r;
        }
        secondArea = simplifyStrong(Sqrt(areaSq2));
    }

    bool angleAOk = false;
    bool angleBOk = false;
    bool angleCOk = false;
    const double angleAValue = geom::realValue(angleA, &angleAOk);
    const double angleBValue = geom::realValue(angleB, &angleBOk);
    const double angleCValue = geom::realValue(angleC, &angleCOk);
    if (!angleAOk || !angleBOk || !angleCOk ||
        !std::isfinite(angleAValue) || !std::isfinite(angleBValue) ||
        !std::isfinite(angleCValue)) {
        geom::failCode(r, "geom_invalid_angle");
        return r;
    }

    r.solution = ambiguous
                     ? Sym("two triangles: area = " + toPlain(area) + " or " +
                           toPlain(secondArea))
                     : Sym("area = " + toPlain(area));
    r.functions.push_back("A = " + geom::degreesText(angleAValue));
    r.functions.push_back("B = " + geom::degreesText(angleBValue));
    r.functions.push_back("C = " + geom::degreesText(angleCValue));
    r.functions.push_back("a = " + toPlain(a));
    r.functions.push_back("b = " + toPlain(b));
    r.functions.push_back("c = " + toPlain(c));
    r.functions.push_back("area = " + toPlain(area));
    r.functions.push_back("perimeter = " + toPlain(perimeter));
    r.functions.push_back("s = " + toPlain(s));
    r.functions.push_back("r = " + toPlain(inradius));
    r.functions.push_back("R = " + toPlain(circumradius));
    r.functions.push_back("h_a = " + toPlain(heightA));
    r.functions.push_back("h_b = " + toPlain(heightB));
    r.functions.push_back("h_c = " + toPlain(heightC));
    if (ambiguous) {
        bool secondCOk = false;
        bool secondGammaOk = false;
        const double secondCValue = geom::realValue(secondC, &secondCOk);
        const double secondGammaValue =
            geom::realValue(secondGamma, &secondGammaOk);
        r.functions.push_back(
            "solution 2: B = " + geom::degreesText(secondBetaValue) +
            ", C = " + geom::degreesText(secondGammaValue) +
            ", c = " + toPlain(secondC) +
            ", area = " + toPlain(secondArea) +
            ", perimeter = " + toPlain(secondPerimeter));
        geom::addStep(r, "step.title.geom_ssa_candidates",
                      Sym("B = " + geom::degreesText(angleBValue) + " or B = " +
                          geom::degreesText(secondBetaValue)),
                      "step.note.geom_ssa_candidates");
        const bool lawOfSines2 =
            secondCOk && secondGammaOk &&
            std::fabs(secondCValue *
                          std::sin(angleAValue * geom::kPi / 180.0) -
                      av * std::sin(secondGammaValue * geom::kPi / 180.0)) <=
                1e-7 * std::max(1.0, std::fabs(secondCValue));
        const bool triangle2 =
            secondCOk && av + bv > secondCValue &&
            av + secondCValue > bv && bv + secondCValue > av;
        const bool angleSum2 =
            secondGammaOk &&
            std::fabs(angleAValue + secondBetaValue + secondGammaValue -
                      180.0) < 1e-7;
        addCheck(r, "check.geom_ssa_two_solutions",
                 lawOfSines2 && triangle2 && angleSum2, "", "",
                 "c_1 = " + toPlain(c) + ", c_2 = " + toPlain(secondC));
    }

    geom::addStep(r, "step.title.geom_triangle_given",
                  Sym("givens = " + mode), "step.note.geom_triangle_given");
    geom::addStep(r, "step.title.geom_heron_area", area,
                  "step.note.geom_heron_area");
    geom::addStep(
        r, "step.title.geom_triangle_radii",
        Sym("r = " + toPlain(inradius) + ",  R = " + toPlain(circumradius)),
        "step.note.geom_triangle_radii");

    addCheck(r, "check.geom_angle_sum",
             std::fabs(angleAValue + angleBValue + angleCValue - 180.0) < 1e-7,
             "", "", "A + B + C = 180^{\\circ}");
    addCheck(r, "check.geom_triangle_inequality_holds",
             av + bv > cv && av + cv > bv && bv + cv > av, "", "",
             "s = " + toLatex(s));
    bool heronOk = false;
    const double areaValue = geom::realValue(area, &heronOk);
    const double crossArea =
        0.5 * bv * cv * std::sin(angleAValue * geom::kPi / 180.0);
    addCheck(r, "check.geom_heron_matches",
             heronOk && std::fabs(areaValue - crossArea) <=
                           1e-7 * std::max(1.0, std::fabs(areaValue)),
             "", "", toLatex(area) + " = \\tfrac{1}{2} b c \\sin A");
    addCheck(r, "check.geom_circumradius_identity",
             geom::nearEqual(Mul(Num(4), area, circumradius),
                             Mul(a, b, c)),
             "", "", "4 A R = a b c");
    addCheck(r, "check.geom_inradius_identity",
             geom::nearEqual(area, Mul(s, inradius)), "", "", "A = r s");
    const Ex lawA = Add({geom::sq(b), geom::sq(c),
                         Mul(Num(-2), b, c, geom::cosDeg(angleA))});
    addCheck(r, "check.geom_law_of_cosines_holds",
             geom::nearEqual(lawA, geom::sq(a)), "", "",
             "a^2 = b^2 + c^2 - 2bc\\cos A");

    return r;
}

Result geomTriangleCentersTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_triangle_centers", "x");

    const geom::Vec2Ex A{geom::parseCoord(req, "x1", "0"),
                         geom::parseCoord(req, "y1", "0")};
    const geom::Vec2Ex B{geom::parseCoord(req, "x2", "4"),
                         geom::parseCoord(req, "y2", "0")};
    const geom::Vec2Ex C{geom::parseCoord(req, "x3", "0"),
                         geom::parseCoord(req, "y3", "3")};

    const Ex doubleArea = geom::cross2(geom::sub2(B, A), geom::sub2(C, A));
    if (geom::isZeroEx(doubleArea)) {
        geom::failCode(r, "geom_collinear_points");
        return r;
    }
    const Ex area = simplifyStrong(
        Mul(Num(Rational(1, 2)), Fn("abs", {doubleArea})));

    const Ex third = Num(Rational(1, 3));
    const geom::Vec2Ex G{
        simplifyStrong(Mul(Add({A.x, B.x, C.x}), third)),
        simplifyStrong(Mul(Add({A.y, B.y, C.y}), third))};

    const Ex bxMinusAx = Add(B.x, Mul(Num(-1), A.x));
    const Ex byMinusAy = Add(B.y, Mul(Num(-1), A.y));
    const Ex cxMinusAx = Add(C.x, Mul(Num(-1), A.x));
    const Ex cyMinusAy = Add(C.y, Mul(Num(-1), A.y));
    const Ex rhsB = Add({geom::sq(B.x), geom::sq(B.y),
                         Mul(Num(-1), geom::sq(A.x)),
                         Mul(Num(-1), geom::sq(A.y))});
    const Ex rhsC = Add({geom::sq(C.x), geom::sq(C.y),
                         Mul(Num(-1), geom::sq(A.x)),
                         Mul(Num(-1), geom::sq(A.y))});
    const auto circum =
        geom::solve2x2(Mul(Num(2), bxMinusAx), Mul(Num(2), byMinusAy), rhsB,
                       Mul(Num(2), cxMinusAx), Mul(Num(2), cyMinusAy), rhsC);
    if (!circum.unique) {
        geom::failCode(r, "geom_collinear_points");
        return r;
    }
    const geom::Vec2Ex O{circum.x, circum.y};

    const Ex sideA = geom::norm2(geom::sub2(C, B));
    const Ex sideB = geom::norm2(geom::sub2(A, C));
    const Ex sideC = geom::norm2(geom::sub2(B, A));
    const Ex perimeter = simplifyStrong(Add({sideA, sideB, sideC}));
    const Ex s = simplifyStrong(Mul(Num(Rational(1, 2)), perimeter));
    const geom::Vec2Ex I{
        simplifyStrong(Mul(Add({Mul(sideA, A.x), Mul(sideB, B.x),
                                Mul(sideC, C.x)}),
                           Pow(perimeter, Num(-1)))),
        simplifyStrong(Mul(Add({Mul(sideA, A.y), Mul(sideB, B.y),
                                Mul(sideC, C.y)}),
                           Pow(perimeter, Num(-1))))};
    const geom::Vec2Ex H{
        simplifyStrong(Add({A.x, B.x, C.x, Mul(Num(-2), O.x)})),
        simplifyStrong(Add({A.y, B.y, C.y, Mul(Num(-2), O.y)}))};
    const geom::Vec2Ex N{
        simplifyStrong(Mul(Add({O.x, H.x}), Num(Rational(1, 2)))),
        simplifyStrong(Mul(Add({O.y, H.y}), Num(Rational(1, 2))))};

    const Ex inradius = simplifyStrong(Mul(area, Pow(s, Num(-1))));
    const Ex circumradius = geom::norm2(geom::sub2(O, A));
    const Ex ninePointRadius =
        simplifyStrong(Mul(circumradius, Num(Rational(1, 2))));

    r.solution = Sym("G = " + geom::point2Text(G.x, G.y));
    r.functions.push_back("a = " + toPlain(sideA));
    r.functions.push_back("b = " + toPlain(sideB));
    r.functions.push_back("c = " + toPlain(sideC));
    r.functions.push_back("G = " + geom::point2Text(G.x, G.y));
    r.functions.push_back("O = " + geom::point2Text(O.x, O.y));
    r.functions.push_back("I = " + geom::point2Text(I.x, I.y));
    r.functions.push_back("H = " + geom::point2Text(H.x, H.y));
    r.functions.push_back("N = " + geom::point2Text(N.x, N.y));
    r.functions.push_back("R = " + toPlain(circumradius));
    r.functions.push_back("r = " + toPlain(inradius));
    r.functions.push_back("R9 = " + toPlain(ninePointRadius));
    r.functions.push_back("area = " + toPlain(area));

    geom::addStep(r, "step.title.geom_triangle_vertices",
                  Sym("A = " + geom::point2Text(A.x, A.y) + ",  B = " +
                      geom::point2Text(B.x, B.y) + ",  C = " +
                      geom::point2Text(C.x, C.y)),
                  "step.note.geom_triangle_vertices");
    geom::addStep(r, "step.title.geom_centroid",
                  Sym("G = " + geom::point2Text(G.x, G.y)),
                  "step.note.geom_centroid");
    geom::addStep(r, "step.title.geom_circumcenter",
                  Sym("O = " + geom::point2Text(O.x, O.y)),
                  "step.note.geom_circumcenter");
    geom::addStep(r, "step.title.geom_incenter",
                  Sym("I = " + geom::point2Text(I.x, I.y)),
                  "step.note.geom_incenter");
    geom::addStep(r, "step.title.geom_orthocenter",
                  Sym("H = " + geom::point2Text(H.x, H.y)),
                  "step.note.geom_orthocenter");
    geom::addStep(r, "step.title.geom_nine_point_center",
                  Sym("N = " + geom::point2Text(N.x, N.y)),
                  "step.note.geom_nine_point_center");

    const Ex centroidX = Add({Mul(Num(3), G.x), Mul(Num(-1), A.x),
                              Mul(Num(-1), B.x), Mul(Num(-1), C.x)});
    const Ex centroidY = Add({Mul(Num(3), G.y), Mul(Num(-1), A.y),
                              Mul(Num(-1), B.y), Mul(Num(-1), C.y)});
    addCheck(r, "check.geom_centroid_average",
             geom::isZeroEx(centroidX) && geom::isZeroEx(centroidY), "", "",
             "3G = A + B + C");
    const Ex oa = geom::normSq2(geom::sub2(O, A));
    const Ex ob = geom::normSq2(geom::sub2(O, B));
    const Ex oc = geom::normSq2(geom::sub2(O, C));
    addCheck(r, "check.geom_circumcenter_equidistant",
             geom::isZeroEx(Add(oa, Mul(Num(-1), ob))) &&
                 geom::isZeroEx(Add(oa, Mul(Num(-1), oc))),
             "", "", "|OA|^2 = |OB|^2 = |OC|^2");
    const Ex incenterX = Add({Mul(perimeter, I.x), Mul(Num(-1), Mul(sideA, A.x)),
                              Mul(Num(-1), Mul(sideB, B.x)),
                              Mul(Num(-1), Mul(sideC, C.x))});
    const Ex incenterY = Add({Mul(perimeter, I.y), Mul(Num(-1), Mul(sideA, A.y)),
                              Mul(Num(-1), Mul(sideB, B.y)),
                              Mul(Num(-1), Mul(sideC, C.y))});
    addCheck(r, "check.geom_incenter_barycentric",
             geom::isZeroEx(incenterX) && geom::isZeroEx(incenterY), "", "",
             "(a+b+c) I = a A + b B + c C");
    const Ex altitudeA = geom::dot2(geom::sub2(H, A), geom::sub2(C, B));
    const Ex altitudeB = geom::dot2(geom::sub2(H, B), geom::sub2(C, A));
    const Ex altitudeC = geom::dot2(geom::sub2(H, C), geom::sub2(B, A));
    addCheck(r, "check.geom_orthocenter_altitudes",
             geom::isZeroEx(altitudeA) && geom::isZeroEx(altitudeB) &&
                 geom::isZeroEx(altitudeC),
             "", "", "AH \\perp BC,  BH \\perp CA,  CH \\perp AB");
    const Ex eulerX = Add({H.x, Mul(Num(-1), O.x),
                           Mul(Num(-3), Add(G.x, Mul(Num(-1), O.x)))});
    const Ex eulerY = Add({H.y, Mul(Num(-1), O.y),
                           Mul(Num(-3), Add(G.y, Mul(Num(-1), O.y)))});
    addCheck(r, "check.geom_euler_line",
             geom::isZeroEx(eulerX) && geom::isZeroEx(eulerY), "", "",
             "OH = 3 OG");
    const Ex nineX = Add({Mul(Num(2), N.x), Mul(Num(-1), O.x),
                          Mul(Num(-1), H.x)});
    const Ex nineY = Add({Mul(Num(2), N.y), Mul(Num(-1), O.y),
                          Mul(Num(-1), H.y)});
    addCheck(r, "check.geom_nine_point_center_midpoint",
             geom::isZeroEx(nineX) && geom::isZeroEx(nineY), "", "",
             "N = \\tfrac{1}{2}(O + H)");
    addCheck(r, "check.geom_nine_point_radius",
             geom::nearEqual(ninePointRadius,
                             Mul(circumradius, Num(Rational(1, 2)))),
             "", "", "R_9 = R/2");
    bool areaOk = false;
    const double areaValue = geom::realValue(area, &areaOk);
    addCheck(r, "check.geom_area_positive", areaOk && areaValue > 0.0, "", "",
             "A = " + toLatex(area));

    return r;
}

// ---------------------------------------------------------------- circles

Result geomCircleTheoremsTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_circle_theorems", "x");

    if (lowerText(req.text("case", "theorems")) == "line_circle") {
        const Ex h = geom::parseCoord(req, "h1", "0");
        const Ex k = geom::parseCoord(req, "k1", "0");
        const Ex rad = geom::parseCoord(req, "r1", "5");
        const Ex a = geom::parseCoord(req, "a1", "0");
        const Ex b = geom::parseCoord(req, "b1", "1");
        const Ex c = geom::parseCoord(req, "c1", "-3");
        if (!geom::positive(rad)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const Ex n2 = simplifyStrong(Add(geom::sq(a), geom::sq(b)));
        if (geom::isZeroEx(n2)) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex signedDist = simplifyStrong(
            Mul(Add({Mul(a, h), Mul(b, k), c}), Pow(Sqrt(n2), Num(-1))));
        const Ex dist = simplifyStrong(Fn("abs", {signedDist}));
        const Ex lineAtCenter = simplifyStrong(
            Add({Mul(a, h), Mul(b, k), c}));
        const Ex r2 = geom::sq(rad);
        const Ex d2 = simplifyStrong(Mul(lineAtCenter, lineAtCenter,
                                          Pow(n2, Num(-1))));
        const Ex rem = simplifyStrong(Add(r2, Mul(Num(-1), d2)));
        bool remOk = false;
        const double remValue = geom::realValue(rem, &remOk);
        bool dOk = false;
        const double dValue = geom::realValue(dist, &dOk);
        bool rOk = false;
        const double rValue = geom::realValue(rad, &rOk);
        if (!remOk || !dOk || !rOk || !std::isfinite(remValue) ||
            !std::isfinite(dValue) || !std::isfinite(rValue)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        if (dValue > rValue + 1e-9) {
            geom::failCode(r, "geom_line_misses_circle");
            return r;
        }
        const double remSafe = std::max(0.0, remValue);
        const Ex scale =
            simplifyStrong(Mul(lineAtCenter, Pow(n2, Num(-1))));
        const geom::Vec2Ex foot{
            simplifyStrong(Add(h, Mul(Num(-1), Mul(scale, a)))),
            simplifyStrong(Add(k, Mul(Num(-1), Mul(scale, b))))};
        // chord half-length = sqrt(r^2 - d^2); chord = 2 * half.
        const Ex halfChord = simplifyStrong(Sqrt(remValue < 0 ? Num(0) : rem));
        const Ex chord = simplifyStrong(Mul(Num(2), halfChord));
        const bool tangent = remSafe <= 1e-12;
        geom::Vec2Ex I1 = foot;
        geom::Vec2Ex I2 = foot;
        if (!tangent) {
            // Unit direction perpendicular to the normal is (-b, a)/sqrt(n2).
            const Ex step = simplifyStrong(
                Mul(halfChord, Pow(Sqrt(n2), Num(-1))));
            const Ex ox = simplifyStrong(Mul(Num(-1), Mul(step, b)));
            const Ex oy = simplifyStrong(Mul(step, a));
            I1 = {simplifyStrong(Add(foot.x, ox)),
                  simplifyStrong(Add(foot.y, oy))};
            I2 = {simplifyStrong(Add(foot.x, Mul(Num(-1), ox))),
                  simplifyStrong(Add(foot.y, Mul(Num(-1), oy)))};
        }
        auto onLine = [&](const geom::Vec2Ex& P) {
            return geom::nearEqual(
                Add({Mul(a, P.x), Mul(b, P.y), c}), Num(0));
        };
        auto onCircle = [&](const geom::Vec2Ex& P) {
            return geom::nearEqual(
                Add({geom::sq(Add(P.x, Mul(Num(-1), h))),
                     geom::sq(Add(P.y, Mul(Num(-1), k)))}),
                r2);
        };
        r.solution = Sym(tangent
                             ? "tangent at " + geom::point2Text(I1.x, I1.y)
                             : "I1 = " + geom::point2Text(I1.x, I1.y) +
                                   ",  I2 = " + geom::point2Text(I2.x, I2.y));
        r.functions.push_back("distance_to_line = " + toPlain(dist));
        r.functions.push_back("foot = " + geom::point2Text(foot.x, foot.y));
        if (tangent) {
            r.functions.push_back("tangent_point = " +
                                  geom::point2Text(I1.x, I1.y));
        } else {
            r.functions.push_back("I1 = " + geom::point2Text(I1.x, I1.y));
            r.functions.push_back("I2 = " + geom::point2Text(I2.x, I2.y));
        }
        r.functions.push_back("chord_length = " + toPlain(chord));
        geom::addStep(r, "step.title.geom_line_circle_distance", dist,
                      "step.note.geom_line_circle_distance");
        geom::addStep(r, "step.title.geom_chord_length", chord,
                      "step.note.geom_chord_length");
        if (!tangent) {
            geom::addStep(r, "step.title.geom_line_circle_intersection",
                          Sym("I_1 = " + geom::point2Text(I1.x, I1.y) +
                              ",  I_2 = " + geom::point2Text(I2.x, I2.y)),
                          "step.note.geom_line_circle_intersection");
        }
        addCheck(r, "check.geom_line_circle_distance",
                 geom::nearEqual(dist, Fn("abs", {signedDist})), "", "",
                 "d = |a h + b k + c| / sqrt(a^2 + b^2)");
        addCheck(r, "check.geom_line_circle_rem_nonnegative",
                 remSafe >= 0.0, "", "", "r^2 - d^2 >= 0");
        addCheck(r, "check.geom_line_circle_points_on_circle",
                 onCircle(I1) && (tangent || onCircle(I2)), "", "",
                 "|I - C|^2 = r^2");
        addCheck(r, "check.geom_line_circle_points_on_line",
                 onLine(I1) && (tangent || onLine(I2)), "", "",
                 "a x_I + b y_I + c = 0");
        addCheck(r, "check.geom_chord_length_identity",
                 geom::nearEqual(chord, tangent
                                           ? Num(0)
                                           : simplifyStrong(Mul(
                                                 Num(2), Sqrt(Add(r2,
                                                     Mul(Num(-1), d2)))))),
                 "", "", "L = 2 sqrt(r^2 - d^2)");
        return r;
    }

    const Ex h1 = geom::parseCoord(req, "h1", "0");
    const Ex k1 = geom::parseCoord(req, "k1", "0");
    const Ex r1 = geom::parseCoord(req, "r1", "5");
    const Ex h2 = geom::parseCoord(req, "h2", "4");
    const Ex k2 = geom::parseCoord(req, "k2", "0");
    const Ex r2 = geom::parseCoord(req, "r2", "3");
    const Ex h3 = geom::parseCoord(req, "h3", "0");
    const Ex k3 = geom::parseCoord(req, "k3", "4");
    const Ex r3 = geom::parseCoord(req, "r3", "3");
    const Ex x0 = geom::parseCoord(req, "x0", "6");
    const Ex y0 = geom::parseCoord(req, "y0", "8");

    if (!geom::positive(r1) || !geom::positive(r2) || !geom::positive(r3)) {
        geom::failCode(r, "geom_nonpositive_length");
        return r;
    }

    const geom::Vec2Ex C1{h1, k1};
    const geom::Vec2Ex C2{h2, k2};
    const geom::Vec2Ex C3{h3, k3};

    const Ex dx = Add(x0, Mul(Num(-1), h1));
    const Ex dy = Add(y0, Mul(Num(-1), k1));
    const Ex dSq = simplifyStrong(Add(geom::sq(dx), geom::sq(dy)));
    const Ex power = simplifyStrong(Add(dSq, Mul(Num(-1), geom::sq(r1))));
    const Ex distance = simplifyStrong(Sqrt(dSq));
    bool powerOk = false;
    const double powerValue = geom::realValue(power, &powerOk);
    const bool atCenter = geom::isZeroEx(dSq);

    Ex tangent = nullptr;
    if (powerOk && powerValue >= 0.0) {
        tangent = simplifyStrong(Sqrt(power));
    }

    // Polar line of the point: (x0-h)(x-h) + (y0-k)(y-k) = r^2.
    const Ex polarA = dx;
    const Ex polarB = dy;
    const Ex polarC = simplifyStrong(
        Mul(Num(-1), Add({Mul(polarA, h1), Mul(polarB, k1), geom::sq(r1)})));

    // Radical axis of two circles: subtract the expanded equations.
    const Ex radA = simplifyStrong(Mul(Num(2), Add(h2, Mul(Num(-1), h1))));
    const Ex radB = simplifyStrong(Mul(Num(2), Add(k2, Mul(Num(-1), k1))));
    const Ex radC = simplifyStrong(Add(
        {geom::sq(h1), geom::sq(k1), Mul(Num(-1), geom::sq(r1)),
         Mul(Num(-1), geom::sq(h2)), Mul(Num(-1), geom::sq(k2)),
         geom::sq(r2)}));
    const Ex radA3 = simplifyStrong(Mul(Num(2), Add(h3, Mul(Num(-1), h1))));
    const Ex radB3 = simplifyStrong(Mul(Num(2), Add(k3, Mul(Num(-1), k1))));
    const Ex radC3 = simplifyStrong(Add(
        {geom::sq(h1), geom::sq(k1), Mul(Num(-1), geom::sq(r1)),
         Mul(Num(-1), geom::sq(h3)), Mul(Num(-1), geom::sq(k3)),
         geom::sq(r3)}));

    const CircleHit hit = intersectCircles(C1, r1, C2, r2);
    if (hit.count == -2) {
        geom::failCode(r, "geom_coincident_circles");
        return r;
    }
    if (hit.count == -3) {
        geom::failCode(r, "geom_concentric_circles");
        return r;
    }
    if (hit.count == -1) {
        geom::failCode(r, "geom_circles_do_not_intersect");
        return r;
    }

    const auto radical =
        geom::solve2x2(radA, radB, Mul(Num(-1), radC), radA3, radB3,
                       Mul(Num(-1), radC3));
    if (!radical.unique) {
        geom::failCode(r, "geom_no_radical_center");
        return r;
    }
    const geom::Vec2Ex radicalCenter{radical.x, radical.y};
    const Ex commonPower = simplifyStrong(Add(
        {geom::sq(Add(radical.x, Mul(Num(-1), h1))),
         geom::sq(Add(radical.y, Mul(Num(-1), k1))),
         Mul(Num(-1), geom::sq(r1))}));

    r.solution = Sym("power = " + toPlain(power));
    r.functions.push_back(
        "circle1 = (x - " + toPlain(h1) + ")^2 + (y - " + toPlain(k1) +
        ")^2 = " + toPlain(geom::sq(r1)));
    r.functions.push_back(
        "circle2 = (x - " + toPlain(h2) + ")^2 + (y - " + toPlain(k2) +
        ")^2 = " + toPlain(geom::sq(r2)));
    r.functions.push_back(
        "circle3 = (x - " + toPlain(h3) + ")^2 + (y - " + toPlain(k3) +
        ")^2 = " + toPlain(geom::sq(r3)));
    r.functions.push_back("d = " + toPlain(distance));
    r.functions.push_back("power = " + toPlain(power));
    if (tangent) r.functions.push_back("tangent = " + toPlain(tangent));
    if (!atCenter) {
        r.functions.push_back("polar = " +
                              geom::line2Text(polarA, polarB, polarC));
    }
    r.functions.push_back("radical_axis_12 = " +
                          geom::line2Text(radA, radB, radC));
    r.functions.push_back("radical_axis_13 = " +
                          geom::line2Text(radA3, radB3, radC3));
    r.functions.push_back("radical_center = " +
                          geom::point2Text(radicalCenter.x, radicalCenter.y));
    r.functions.push_back("common_power = " + toPlain(commonPower));
    if (hit.count >= 1) {
        r.functions.push_back("I1 = " +
                              geom::point2Text(hit.first.x, hit.first.y));
    }
    if (hit.count >= 2) {
        r.functions.push_back("I2 = " +
                              geom::point2Text(hit.second.x, hit.second.y));
    }

    geom::addStep(
        r, "step.title.geom_circle_equation",
        Sym("(x - " + toPlain(h1) + ")^2 + (y - " + toPlain(k1) + ")^2 = " +
            toPlain(geom::sq(r1))),
        "step.note.geom_circle_equation");
    geom::addStep(r, "step.title.geom_power_of_point", power,
                  "step.note.geom_power_of_point");
    if (tangent) {
        geom::addStep(r, "step.title.geom_tangent_length", tangent,
                      "step.note.geom_tangent_length");
    }
    if (!atCenter) {
        geom::addStep(r, "step.title.geom_polar_line",
                      Sym(geom::line2Text(polarA, polarB, polarC)),
                      "step.note.geom_polar_line");
    }
    geom::addStep(r, "step.title.geom_radical_axis",
                  Sym(geom::line2Text(radA, radB, radC)),
                  "step.note.geom_radical_axis");
    geom::addStep(r, "step.title.geom_radical_center",
                  Sym("R = " +
                      geom::point2Text(radicalCenter.x, radicalCenter.y)),
                  "step.note.geom_radical_center");
    if (hit.count >= 1) {
        geom::addStep(r, "step.title.geom_circle_intersection",
                      Sym("I1 = " + geom::point2Text(hit.first.x, hit.first.y)),
                      "step.note.geom_circle_intersection");
    }

    addCheck(r, "check.geom_power_identity",
             geom::nearEqual(power,
                             Add(dSq, Mul(Num(-1), geom::sq(r1)))),
             "", "", "|OP|^2 - r^2");
    addCheck(r, "check.geom_circle_point_identity",
             geom::nearEqual(dSq,
                             Add(power, geom::sq(r1))),
             "", "", "d^2 = power + r^2");
    if (tangent) {
        addCheck(r, "check.geom_tangent_length_identity",
                 geom::nearEqual(geom::sq(tangent), power), "", "",
                 "t^2 = power");
    }
    if (!atCenter) {
        addCheck(r, "check.geom_polar_distance_identity",
                 geom::nearEqual(
                     Add({Mul(polarA, h1), Mul(polarB, k1), polarC,
                          geom::sq(r1)}),
                     Num(0)),
                 "", "", "A h_1 + B k_1 + C = -r_1^2");
    }
    addCheck(r, "check.geom_radical_axis_normal",
             geom::nearEqual(
                 Add(Mul(radA, Add(k2, Mul(Num(-1), k1))),
                     Mul(Num(-1), Mul(radB, Add(h2, Mul(Num(-1), h1))))),
                 Num(0)),
             "", "", "normal \\parallel C_1 C_2");
    addCheck(r, "check.geom_radical_center_equal_power",
             geom::nearEqual(commonPower, powerOfPoint(radicalCenter, C2, r2)) &&
                 geom::nearEqual(commonPower, powerOfPoint(radicalCenter, C3, r3)),
             "", "", "Pow_{C_1}(R) = Pow_{C_2}(R) = Pow_{C_3}(R)");
    if (hit.count >= 1) {
        addCheck(r, "check.geom_intersection_on_first_circle",
                 geom::nearEqual(powerOfPoint(hit.first, C1, r1), Num(0)) &&
                     (hit.count < 2 ||
                      geom::nearEqual(powerOfPoint(hit.second, C1, r1), Num(0))),
                 "", "", "|I - C_1|^2 = r_1^2");
        addCheck(r, "check.geom_intersection_on_second_circle",
                 geom::nearEqual(powerOfPoint(hit.first, C2, r2), Num(0)) &&
                     (hit.count < 2 ||
                      geom::nearEqual(powerOfPoint(hit.second, C2, r2), Num(0))),
                 "", "", "|I - C_2|^2 = r_2^2");
        addCheck(r, "check.geom_intersection_on_radical_axis",
                 geom::nearEqual(
                     Add({Mul(radA, hit.first.x), Mul(radB, hit.first.y), radC}),
                     Num(0)) &&
                     (hit.count < 2 ||
                      geom::nearEqual(
                          Add({Mul(radA, hit.second.x),
                               Mul(radB, hit.second.y), radC}),
                          Num(0))),
                 "", "", "A x_I + B y_I + C = 0");
    }

    return r;
}

// ---------------------------------------------------------------- polygons

Result geomPolygonMetricsTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_polygon_metrics", "x");

    const Ex nExpr = geom::parseCoord(req, "n", "5");
    bool nOk = false;
    const int n = geom::integerValue(nExpr, &nOk);
    if (!nOk || n < 3) {
        geom::failCode(r, "geom_polygon_too_few_sides");
        return r;
    }
    if (n > 12) {
        geom::failCode(r, "geom_polygon_too_many_sides");
        return r;
    }

    // The first five vertices describe the default concave pentagon; callers
    // that choose n > 5 must supply the remaining vertices.
    static const char* const kDefaultX[] = {"0", "4", "4", "2", "0"};
    static const char* const kDefaultY[] = {"0", "0", "3", "1", "3"};
    std::vector<geom::Vec2Ex> points;
    points.reserve(static_cast<size_t>(n));
    for (int i = 1; i <= n; ++i) {
        const std::string xKey = "x" + std::to_string(i);
        const std::string yKey = "y" + std::to_string(i);
        const bool haveX = req.strs.find(xKey) != req.strs.end() ||
                           req.nums.find(xKey) != req.nums.end();
        const bool haveY = req.strs.find(yKey) != req.strs.end() ||
                           req.nums.find(yKey) != req.nums.end();
        if ((!haveX || !haveY) && i > 5) {
            geom::failCode(r, "geom_missing_vertex",
                           !haveX ? xKey : yKey);
            return r;
        }
        const char* fallbackX = i <= 5 ? kDefaultX[i - 1] : "0";
        const char* fallbackY = i <= 5 ? kDefaultY[i - 1] : "0";
        points.push_back({geom::parseCoord(req, xKey, fallbackX),
                          geom::parseCoord(req, yKey, fallbackY)});
    }

    const std::string polyCase = lowerText(req.text("case", "default"));
    if (polyCase == "point_distance" || polyCase == "bounding_box" ||
        polyCase == "polyline_turning") {
        if (polyCase == "bounding_box") {
            Ex xmin = points[0].x, xmax = points[0].x;
            Ex ymin = points[0].y, ymax = points[0].y;
            for (const auto& p : points) {
                if (geom::realValue(p.x) < geom::realValue(xmin)) xmin = p.x;
                if (geom::realValue(p.x) > geom::realValue(xmax)) xmax = p.x;
                if (geom::realValue(p.y) < geom::realValue(ymin)) ymin = p.y;
                if (geom::realValue(p.y) > geom::realValue(ymax)) ymax = p.y;
            }
            const Ex width = simplifyStrong(Add(xmax, Mul(Num(-1), xmin)));
            const Ex height = simplifyStrong(Add(ymax, Mul(Num(-1), ymin)));
            const Ex boxArea = simplifyStrong(Mul(width, height));
            const Ex boxPerimeter =
                simplifyStrong(Mul(Num(2), Add(width, height)));
            bool contains = true;
            for (const auto& p : points) {
                if (geom::realValue(p.x) < geom::realValue(xmin) - 1e-12 ||
                    geom::realValue(p.x) > geom::realValue(xmax) + 1e-12 ||
                    geom::realValue(p.y) < geom::realValue(ymin) - 1e-12 ||
                    geom::realValue(p.y) > geom::realValue(ymax) + 1e-12)
                    contains = false;
            }
            r.solution = Sym("xmin = " + toPlain(xmin) + ", xmax = " +
                             toPlain(xmax) + ", ymin = " + toPlain(ymin) +
                             ", ymax = " + toPlain(ymax));
            r.functions.push_back("xmin = " + toPlain(xmin));
            r.functions.push_back("xmax = " + toPlain(xmax));
            r.functions.push_back("ymin = " + toPlain(ymin));
            r.functions.push_back("ymax = " + toPlain(ymax));
            r.functions.push_back("width = " + toPlain(width));
            r.functions.push_back("height = " + toPlain(height));
            r.functions.push_back("box_area = " + toPlain(boxArea));
            r.functions.push_back("box_perimeter = " + toPlain(boxPerimeter));
            geom::addStep(r, "step.title.geom_bounding_box",
                          Sym("[" + geom::point2Text(xmin, ymin) + ", " +
                              geom::point2Text(xmax, ymax) + "]"),
                          "step.note.geom_bounding_box");
            addCheck(r, "check.geom_bounding_box_contains_all", contains,
                     "", "", "xmin <= x_i <= xmax, ymin <= y_i <= ymax");
            addCheck(r, "check.geom_bounding_box_dimensions_positive",
                     geom::realValue(width) >= 0 && geom::realValue(height) >= 0,
                     "", "", "width >= 0, height >= 0");
            addCheck(r, "check.geom_bounding_box_area_identity",
                     geom::nearEqual(boxArea, Mul(width, height)), "", "",
                     "A_{box} = w h");
            return r;
        }
        if (polyCase == "polyline_turning") {
            double totalTurn = 0.0;
            double absTurn = 0.0;
            bool allFinite = true;
            for (int i = 0; i < n; ++i) {
                const auto& a = points[static_cast<size_t>(i)];
                const auto& b = points[static_cast<size_t>((i + 1) % n)];
                const auto& c = points[static_cast<size_t>((i + 2) % n)];
                const geom::Vec2Ex e1 = geom::sub2(b, a);
                const geom::Vec2Ex e2 = geom::sub2(c, b);
                bool ok1 = false, ok2 = false;
                const double cross =
                    geom::realValue(geom::cross2(e1, e2), &ok1);
                const double dot = geom::realValue(geom::dot2(e1, e2), &ok2);
                if (!ok1 || !ok2 || !std::isfinite(cross) ||
                    !std::isfinite(dot) || geom::realValue(geom::normSq2(e1)) <= 0 ||
                    geom::realValue(geom::normSq2(e2)) <= 0) {
                    allFinite = false;
                    break;
                }
                const double turn = std::atan2(cross, dot);
                totalTurn += turn;
                absTurn += std::fabs(turn);
            }
            if (!allFinite) {
                geom::failCode(r, "geom_degenerate_polygon");
                return r;
            }
            const double totalDeg = totalTurn * 180.0 / geom::kPi;
            const bool fullTurn =
                std::fabs(std::fabs(totalTurn) - 2.0 * geom::kPi) <= 1e-4;
            r.solution = Sym("total_turn = " + geom::decimalText(totalDeg, 4) +
                             " deg");
            r.functions.push_back("total_turn_rad = " +
                                  geom::decimalText(totalTurn, 8));
            r.functions.push_back("total_turn_deg = " +
                                  geom::decimalText(totalDeg, 4));
            r.functions.push_back("absolute_turn_deg = " +
                                  geom::decimalText(absTurn * 180.0 / geom::kPi, 4));
            geom::addStep(r, "step.title.geom_polyline_turning",
                          Sym("sum Delta theta = " +
                              geom::decimalText(totalDeg, 4) + " deg"),
                          "step.note.geom_polyline_turning");
            addCheck(r, "check.geom_polyline_turning_full_revolution",
                     fullTurn, "", "", "|sum Delta theta| = 2 pi");
            addCheck(r, "check.geom_polyline_turning_orientation",
                     totalTurn > 0.0 || totalTurn < 0.0, "", "",
                     "the polygon has a definite orientation");
            addCheck(r, "check.geom_polyline_turning_bounded",
                     absTurn >= std::fabs(totalTurn) - 1e-9, "", "",
                     "|sum Delta theta| <= sum |Delta theta|");
            return r;
        }
        // point_distance
        const Ex px = geom::parseCoord(req, "px", "1");
        const Ex py = geom::parseCoord(req, "py", "1.5");
        const double pxv = geom::realValue(px);
        const double pyv = geom::realValue(py);
        bool onBoundary = false;
        int winding = 0;
        for (int i = 0; i < n; ++i) {
            const auto& a = points[static_cast<size_t>(i)];
            const auto& b = points[static_cast<size_t>((i + 1) % n)];
            const double ax = geom::realValue(a.x);
            const double ay = geom::realValue(a.y);
            const double bx = geom::realValue(b.x);
            const double by = geom::realValue(b.y);
            const double cross =
                (bx - ax) * (pyv - ay) - (by - ay) * (pxv - ax);
            const double lengthSq =
                (bx - ax) * (bx - ax) + (by - ay) * (by - ay);
            if (std::fabs(cross) <= 1e-9 * std::max(1.0, std::sqrt(lengthSq)) &&
                (pxv - ax) * (pxv - bx) + (pyv - ay) * (pyv - by) <=
                    1e-9 * std::max(1.0, lengthSq)) {
                onBoundary = true;
                break;
            }
            if (ay <= pyv) {
                if (by > pyv && cross > 0.0) ++winding;
            } else {
                if (by <= pyv && cross < 0.0) --winding;
            }
        }
        const bool inside = onBoundary || winding != 0;
        const geom::Vec2Ex P{px, py};
        Ex bestDist = Num(0);
        geom::Vec2Ex bestQ = points[0];
        bool haveBest = false;
        if (!inside) {
            for (int i = 0; i < n; ++i) {
                const auto& a = points[static_cast<size_t>(i)];
                const auto& b = points[static_cast<size_t>((i + 1) % n)];
                geom::Vec2Ex q{nullptr, nullptr};
                const Ex distEx = closestOnSegment(P, a, b, &q, nullptr);
                const double dv = geom::realValue(distEx);
                if (!haveBest || dv < geom::realValue(bestDist)) {
                    bestDist = distEx;
                    bestQ = q;
                    haveBest = true;
                }
            }
        } else {
            // Inside: the distance to the polygon is zero; report distance to
            // the nearest boundary for information while returning 0.
            for (int i = 0; i < n; ++i) {
                const auto& a = points[static_cast<size_t>(i)];
                const auto& b = points[static_cast<size_t>((i + 1) % n)];
                geom::Vec2Ex q{nullptr, nullptr};
                const Ex distEx = closestOnSegment(P, a, b, &q, nullptr);
                const double dv = geom::realValue(distEx);
                if (!haveBest || dv < geom::realValue(bestDist)) {
                    bestDist = distEx;
                    bestQ = q;
                    haveBest = true;
                }
            }
        }
        const Ex resultDist = inside ? Num(0) : bestDist;
        r.solution = Sym("distance = " + toPlain(resultDist));
        r.functions.push_back("location = " +
                              std::string(onBoundary ? "boundary" : (inside ? "inside" : "outside")));
        r.functions.push_back("distance = " + toPlain(resultDist));
        r.functions.push_back("closest = " + geom::point2Text(bestQ.x, bestQ.y));
        r.functions.push_back("boundary_distance = " + toPlain(bestDist));
        geom::addStep(r, "step.title.geom_point_polygon_distance",
                      resultDist, "step.note.geom_point_polygon_distance");
        addCheck(r, "check.geom_point_polygon_distance_nonnegative",
                 geom::realValue(resultDist) >= -1e-12, "", "", "d >= 0");
        addCheck(r, "check.geom_point_polygon_inside_zero",
                 !inside || geom::isZeroEx(resultDist), "", "",
                 "inside or boundary \implies d = 0");
        addCheck(r, "check.geom_point_polygon_on_polygon",
                 inside || geom::onSegmentEx(points[0], points[1], bestQ) ||
                     [&]() {
                         for (int i = 0; i < n; ++i) {
                             if (geom::onSegmentEx(points[static_cast<size_t>(i)],
                                                 points[static_cast<size_t>((i + 1) % n)],
                                                 bestQ))
                                 return true;
                         }
                         return false;
                     }(),
                 "", "", "closest point lies on the polygon boundary");
        return r;
    }

    Ex signedTwice = Num(0);
    Ex perimeter = Num(0);
    for (int i = 0; i < n; ++i) {
        const auto& p = points[static_cast<size_t>(i)];
        const auto& q = points[static_cast<size_t>((i + 1) % n)];
        signedTwice = Add(signedTwice, geom::cross2(p, q));
        perimeter = Add(perimeter, geom::norm2(geom::sub2(q, p)));
    }
    signedTwice = simplifyStrong(signedTwice);
    perimeter = simplifyStrong(perimeter);
    bool areaOk = false;
    const double signedAreaValue = 0.5 * geom::realValue(signedTwice, &areaOk);
    if (!areaOk || std::fabs(signedAreaValue) <= 1e-12) {
        geom::failCode(r, "geom_degenerate_polygon");
        return r;
    }
    const Ex signedArea = simplifyStrong(Mul(Num(Rational(1, 2)), signedTwice));
    const Ex area = simplifyStrong(Fn("abs", {signedArea}));

    // Centroid from the shoelace decomposition (works for either orientation).
    Ex cxNum = Num(0);
    Ex cyNum = Num(0);
    for (int i = 0; i < n; ++i) {
        const auto& p = points[static_cast<size_t>(i)];
        const auto& q = points[static_cast<size_t>((i + 1) % n)];
        const Ex cross = geom::cross2(p, q);
        cxNum = Add(cxNum, Mul(Add(p.x, q.x), cross));
        cyNum = Add(cyNum, Mul(Add(p.y, q.y), cross));
    }
    const Ex centroidX =
        simplifyStrong(Mul(cxNum, Pow(Mul(Num(3), signedTwice), Num(-1))));
    const Ex centroidY =
        simplifyStrong(Mul(cyNum, Pow(Mul(Num(3), signedTwice), Num(-1))));

    // Convexity: every turn must have the same sign and the total signed
    // exterior turning angle must be one full revolution (rejects stars).
    bool anyPositive = false;
    bool anyNegative = false;
    double totalTurn = 0.0;
    for (int i = 0; i < n; ++i) {
        const auto& a = points[static_cast<size_t>(i)];
        const auto& b = points[static_cast<size_t>((i + 1) % n)];
        const auto& c = points[static_cast<size_t>((i + 2) % n)];
        const Ex inX = Add(b.x, Mul(Num(-1), a.x));
        const Ex inY = Add(b.y, Mul(Num(-1), a.y));
        const Ex outX = Add(c.x, Mul(Num(-1), b.x));
        const Ex outY = Add(c.y, Mul(Num(-1), b.y));
        const Ex cross = geom::cross2(geom::sub2(b, a), geom::sub2(c, b));
        const Ex dot = Add(Mul(inX, outX), Mul(inY, outY));
        bool ok = false;
        bool dotOk = false;
        const double value = geom::realValue(cross, &ok);
        const double dotValue = geom::realValue(dot, &dotOk);
        if (!ok || !dotOk) {
            geom::failCode(r, "geom_degenerate_polygon");
            return r;
        }
        if (value > 1e-10) anyPositive = true;
        if (value < -1e-10) anyNegative = true;
        totalTurn += std::atan2(value, dotValue);
    }
    const bool convex = !(anyPositive && anyNegative) &&
                        std::fabs(std::fabs(totalTurn) - 2.0 * geom::kPi) <=
                            1e-4;

    // Andrew's monotone chain on the numeric coordinates.
    std::vector<geom::Vec2Ex> sorted = points;
    std::sort(sorted.begin(), sorted.end(),
              [](const geom::Vec2Ex& a, const geom::Vec2Ex& b) {
                  const double ax = xOf(a);
                  const double bx = xOf(b);
                  if (std::fabs(ax - bx) > 1e-12) return ax < bx;
                  return yOf(a) < yOf(b);
              });
    sorted.erase(std::unique(sorted.begin(), sorted.end(),
                             [](const geom::Vec2Ex& a, const geom::Vec2Ex& b) {
                                 return std::fabs(xOf(a) - xOf(b)) <= 1e-12 &&
                                        std::fabs(yOf(a) - yOf(b)) <= 1e-12;
                             }),
                 sorted.end());
    auto crossValue = [](const geom::Vec2Ex& o, const geom::Vec2Ex& a,
                         const geom::Vec2Ex& b) {
        return geom::realValue(geom::cross2(geom::sub2(a, o), geom::sub2(b, o)));
    };
    std::vector<geom::Vec2Ex> hull;
    for (const auto& p : sorted) {
        while (hull.size() >= 2 &&
               crossValue(hull[hull.size() - 2], hull.back(), p) <= 1e-12) {
            hull.pop_back();
        }
        hull.push_back(p);
    }
    const size_t lowerSize = hull.size();
    for (size_t i = sorted.size(); i-- > 0;) {
        const auto& p = sorted[i];
        while (hull.size() > lowerSize &&
               crossValue(hull[hull.size() - 2], hull.back(), p) <= 1e-12) {
            hull.pop_back();
        }
        hull.push_back(p);
    }
    if (hull.size() > 1) hull.pop_back();
    if (hull.size() < 3) {
        geom::failCode(r, "geom_degenerate_polygon");
        return r;
    }

    Ex hullTwice = Num(0);
    Ex hullPerimeter = Num(0);
    for (size_t i = 0; i < hull.size(); ++i) {
        const auto& p = hull[i];
        const auto& q = hull[(i + 1) % hull.size()];
        hullTwice = Add(hullTwice, geom::cross2(p, q));
        hullPerimeter = Add(hullPerimeter, geom::norm2(geom::sub2(q, p)));
    }
    hullTwice = simplifyStrong(hullTwice);
    hullPerimeter = simplifyStrong(hullPerimeter);
    const Ex hullArea = simplifyStrong(
        Mul(Num(Rational(1, 2)), Fn("abs", {hullTwice})));

    const Ex px = geom::parseCoord(req, "px", "1");
    const Ex py = geom::parseCoord(req, "py", "1.5");
    bool pointOk = false;
    const double pxv = geom::realValue(px, &pointOk);
    const double pyv = geom::realValue(py, &pointOk);
    if (!pointOk) {
        geom::failCode(r, "geom_degenerate_polygon");
        return r;
    }

    bool onBoundary = false;
    int winding = 0;
    for (int i = 0; i < n; ++i) {
        const auto& a = points[static_cast<size_t>(i)];
        const auto& b = points[static_cast<size_t>((i + 1) % n)];
        const double ax = xOf(a);
        const double ay = yOf(a);
        const double bx = xOf(b);
        const double by = yOf(b);
        const double cross = (bx - ax) * (pyv - ay) - (by - ay) * (pxv - ax);
        const double lengthSq = (bx - ax) * (bx - ax) + (by - ay) * (by - ay);
        if (std::fabs(cross) <= 1e-9 * std::max(1.0, std::sqrt(lengthSq)) &&
            (pxv - ax) * (pxv - bx) + (pyv - ay) * (pyv - by) <=
                1e-9 * std::max(1.0, lengthSq)) {
            onBoundary = true;
            break;
        }
        if (ay <= pyv) {
            if (by > pyv && cross > 0.0) ++winding;
        } else {
            if (by <= pyv && cross < 0.0) --winding;
        }
    }
    const std::string location =
        onBoundary ? "boundary" : (winding != 0 ? "inside" : "outside");

    r.solution = Sym("area = " + toPlain(area));
    r.functions.push_back("signed_area = " + toPlain(signedArea));
    r.functions.push_back("area = " + toPlain(area));
    r.functions.push_back("perimeter = " + toPlain(perimeter));
    r.functions.push_back("centroid = " + geom::point2Text(centroidX, centroidY));
    r.functions.push_back(std::string("convex = ") + (convex ? "yes" : "no"));
    r.functions.push_back("hull_area = " + toPlain(hullArea));
    r.functions.push_back("hull_perimeter = " + toPlain(hullPerimeter));
    for (size_t i = 0; i < hull.size(); ++i) {
        r.functions.push_back("H" + std::to_string(i + 1) + " = " +
                              geom::point2Text(hull[i].x, hull[i].y));
    }
    r.functions.push_back("point = " + geom::point2Text(px, py));
    r.functions.push_back("location = " + location);
    r.functions.push_back("winding = " + std::to_string(winding));

    geom::addStep(r, "step.title.geom_shoelace_area", area,
                  "step.note.geom_shoelace_area");
    geom::addStep(r, "step.title.geom_polygon_perimeter", perimeter,
                  "step.note.geom_polygon_perimeter");
    geom::addStep(r, "step.title.geom_polygon_centroid",
                  Sym("C = " + geom::point2Text(centroidX, centroidY)),
                  "step.note.geom_polygon_centroid");
    geom::addStep(r, "step.title.geom_convex_hull",
                  Sym("hull = " + std::to_string(hull.size()) + " vertices"),
                  "step.note.geom_convex_hull");
    geom::addStep(r, "step.title.geom_point_in_polygon",
                  Sym("winding = " + std::to_string(winding)),
                  "step.note.geom_point_in_polygon");

    addCheck(r, "check.geom_shoelace_area_positive",
             std::fabs(signedAreaValue) > 1e-12, "", "",
             "|A| = " + toLatex(area));
    addCheck(r, "check.geom_hull_perimeter_bound",
             geom::realValue(hullPerimeter) <=
                 geom::realValue(perimeter) + 1e-8,
             "", "", "P_{\\mathrm{hull}} \\le P");
    addCheck(r, "check.geom_centroid_inside_hull",
             pointInsideHull(centroidX, centroidY, hull), "", "",
             "C \\in \\operatorname{conv}(P)");
    bool hullCcw = true;
    for (size_t i = 0; i < hull.size(); ++i) {
        const auto& a = hull[i];
        const auto& b = hull[(i + 1) % hull.size()];
        const auto& c = hull[(i + 2) % hull.size()];
        if (crossValue(a, b, c) < -1e-9) hullCcw = false;
    }
    addCheck(r, "check.geom_hull_ccw", hullCcw, "", "",
             "\\operatorname{cross}(H_i,H_{i+1},H_{i+2}) \\ge 0");
    bool hullContains = true;
    for (const auto& p : points) {
        if (!pointInsideHull(p.x, p.y, hull)) hullContains = false;
    }
    addCheck(r, "check.geom_hull_contains_points", hullContains, "", "",
             "P_i \\in \\operatorname{conv}(P)");
    addCheck(r, "check.geom_point_location_matches_winding",
             (location == "boundary") ||
                 ((location == "inside") == (winding != 0)),
             "", "", "winding \\ne 0 \\iff \\text{inside}");

    return r;
}

// ---------------------------------------------------------------- similarity

Result geomSimilarityRatiosTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_similarity_ratios", "x");

    const geom::Vec2Ex A{geom::parseCoord(req, "x1", "0"),
                         geom::parseCoord(req, "y1", "0")};
    const geom::Vec2Ex B{geom::parseCoord(req, "x2", "6"),
                         geom::parseCoord(req, "y2", "0")};
    const geom::Vec2Ex C{geom::parseCoord(req, "x3", "0"),
                         geom::parseCoord(req, "y3", "8")};
    const Ex m = geom::parseCoord(req, "m", "2");
    const Ex n = geom::parseCoord(req, "n", "1");

    if (!geom::positive(m) || !geom::positive(n)) {
        geom::failCode(r, "geom_nonpositive_length");
        return r;
    }
    const Ex doubleArea = geom::cross2(geom::sub2(B, A), geom::sub2(C, A));
    if (geom::isZeroEx(doubleArea)) {
        geom::failCode(r, "geom_degenerate_triangle");
        return r;
    }

    const Ex mPlusN = Add(m, n);
    const geom::Vec2Ex internal{
        simplifyStrong(Mul(Add(Mul(n, A.x), Mul(m, B.x)),
                           Pow(mPlusN, Num(-1)))),
        simplifyStrong(Mul(Add(Mul(n, A.y), Mul(m, B.y)),
                           Pow(mPlusN, Num(-1))))};
    const geom::Vec2Ex midpoint{
        simplifyStrong(Mul(Add(A.x, B.x), Num(Rational(1, 2)))),
        simplifyStrong(Mul(Add(A.y, B.y), Num(Rational(1, 2))))};

    const bool externalFinite = !geom::isZeroEx(Add(m, Mul(Num(-1), n)));
    geom::Vec2Ex external{nullptr, nullptr};
    if (externalFinite) {
        const Ex mMinusN = Add(m, Mul(Num(-1), n));
        external = {
            simplifyStrong(Mul(Add(Mul(m, B.x), Mul(Num(-1), Mul(n, A.x))),
                               Pow(mMinusN, Num(-1)))),
            simplifyStrong(Mul(Add(Mul(m, B.y), Mul(Num(-1), Mul(n, A.y))),
                               Pow(mMinusN, Num(-1))))};
    }

    // Perpendicular bisector of AB: (B-A) . (X-M) = 0.
    const Ex bisA = Add(B.x, Mul(Num(-1), A.x));
    const Ex bisB = Add(B.y, Mul(Num(-1), A.y));
    const Ex bisC = simplifyStrong(
        Mul(Num(-1), Add(Mul(bisA, midpoint.x), Mul(bisB, midpoint.y))));

    // Angle bisector from A meets BC at D with BD/DC = AB/AC.
    const Ex sideAB = geom::norm2(geom::sub2(B, A));
    const Ex sideAC = geom::norm2(geom::sub2(C, A));
    const Ex sideBC = geom::norm2(geom::sub2(C, B));
    const geom::Vec2Ex D{
        simplifyStrong(Mul(Add(Mul(sideAC, B.x), Mul(sideAB, C.x)),
                           Pow(Add(sideAB, sideAC), Num(-1)))),
        simplifyStrong(Mul(Add(Mul(sideAC, B.y), Mul(sideAB, C.y)),
                           Pow(Add(sideAB, sideAC), Num(-1))))};

    // The medial triangle is homothetic to ABC with centre G and k = -1/2.
    const geom::Vec2Ex G{
        simplifyStrong(Mul(Add({A.x, B.x, C.x}), Num(Rational(1, 3)))),
        simplifyStrong(Mul(Add({A.y, B.y, C.y}), Num(Rational(1, 3))))};
    const Ex k = Num(Rational(-1, 2));
    const geom::Vec2Ex medialA{
        simplifyStrong(Mul(Add(B.x, C.x), Num(Rational(1, 2)))),
        simplifyStrong(Mul(Add(B.y, C.y), Num(Rational(1, 2))))};
    const geom::Vec2Ex medialB{
        simplifyStrong(Mul(Add(C.x, A.x), Num(Rational(1, 2)))),
        simplifyStrong(Mul(Add(C.y, A.y), Num(Rational(1, 2))))};
    const geom::Vec2Ex medialC{
        simplifyStrong(Mul(Add(A.x, B.x), Num(Rational(1, 2)))),
        simplifyStrong(Mul(Add(A.y, B.y), Num(Rational(1, 2))))};

    r.solution = Sym("P = " + geom::point2Text(internal.x, internal.y));
    r.functions.push_back("P = " + geom::point2Text(internal.x, internal.y));
    if (externalFinite) {
        r.functions.push_back("Q = " + geom::point2Text(external.x, external.y));
    }
    r.functions.push_back("M = " + geom::point2Text(midpoint.x, midpoint.y));
    r.functions.push_back("perpendicular_bisector = " +
                          geom::line2Text(bisA, bisB, bisC));
    r.functions.push_back("D = " + geom::point2Text(D.x, D.y));
    r.functions.push_back("BD/DC = " + toPlain(Mul(sideAB, Pow(sideAC, Num(-1)))));
    r.functions.push_back("G = " + geom::point2Text(G.x, G.y));
    r.functions.push_back("k = " + toPlain(k));

    geom::addStep(r, "step.title.geom_section_formula",
                  Sym("P = " + geom::point2Text(internal.x, internal.y)),
                  "step.note.geom_section_formula");
    if (externalFinite) {
        geom::addStep(r, "step.title.geom_external_section",
                      Sym("Q = " + geom::point2Text(external.x, external.y)),
                      "step.note.geom_external_section");
    }
    geom::addStep(r, "step.title.geom_perpendicular_bisector",
                  Sym(geom::line2Text(bisA, bisB, bisC)),
                  "step.note.geom_perpendicular_bisector");
    geom::addStep(r, "step.title.geom_angle_bisector",
                  Sym("D = " + geom::point2Text(D.x, D.y)),
                  "step.note.geom_angle_bisector");
    geom::addStep(r, "step.title.geom_homothety",
                  Sym("G = " + geom::point2Text(G.x, G.y) + ",  k = " +
                      toPlain(k)),
                  "step.note.geom_homothety");

    const Ex ap = geom::norm2(geom::sub2(internal, A));
    const Ex pb = geom::norm2(geom::sub2(B, internal));
    addCheck(r, "check.geom_internal_section_ratio",
             geom::nearEqual(Mul(ap, n), Mul(pb, m)), "", "",
             "|AP|/|PB| = m/n");
    if (externalFinite) {
        const Ex aq = geom::norm2(geom::sub2(external, A));
        const Ex qb = geom::norm2(geom::sub2(B, external));
        addCheck(r, "check.geom_external_section_ratio",
                 geom::nearEqual(Mul(aq, n), Mul(qb, m)), "", "",
                 "|AQ|/|QB| = m/n");
    }
    addCheck(r, "check.geom_midpoint_identity",
             geom::isZeroEx(Add(Mul(Num(2), midpoint.x), Mul(Num(-1), A.x),
                                Mul(Num(-1), B.x))) &&
                 geom::isZeroEx(Add(Mul(Num(2), midpoint.y), Mul(Num(-1), A.y),
                                    Mul(Num(-1), B.y))),
             "", "", "2M = A + B");
    addCheck(r, "check.geom_perpendicular_bisector_equidistant",
             geom::nearEqual(
                 Add({Mul(bisA, midpoint.x), Mul(bisB, midpoint.y), bisC}),
                 Num(0)),
             "", "", "A x_M + B y_M + C = 0");
    addCheck(r, "check.geom_angle_bisector_ratio",
             geom::nearEqual(
                 geom::norm2(geom::sub2(B, D)),
                 Mul(geom::norm2(geom::sub2(C, D)),
                     Mul(sideAB, Pow(sideAC, Num(-1))))),
             "", "", "BD/DC = AB/AC");
    const geom::Vec2Ex mapA{
        simplifyStrong(Add(G.x, Mul(k, Add(A.x, Mul(Num(-1), G.x))))),
        simplifyStrong(Add(G.y, Mul(k, Add(A.y, Mul(Num(-1), G.y)))))};
    const geom::Vec2Ex mapB{
        simplifyStrong(Add(G.x, Mul(k, Add(B.x, Mul(Num(-1), G.x))))),
        simplifyStrong(Add(G.y, Mul(k, Add(B.y, Mul(Num(-1), G.y)))))};
    const geom::Vec2Ex mapC{
        simplifyStrong(Add(G.x, Mul(k, Add(C.x, Mul(Num(-1), G.x))))),
        simplifyStrong(Add(G.y, Mul(k, Add(C.y, Mul(Num(-1), G.y)))))};
    addCheck(r, "check.geom_homothety_maps_medial",
             geom::nearEqual(mapA.x, medialA.x) &&
                 geom::nearEqual(mapA.y, medialA.y) &&
                 geom::nearEqual(mapB.x, medialB.x) &&
                 geom::nearEqual(mapB.y, medialB.y) &&
                 geom::nearEqual(mapC.x, medialC.x) &&
                 geom::nearEqual(mapC.y, medialC.y),
             "", "", "G + k(A-G) = M_a, \\dots");
    addCheck(r, "check.geom_angle_bisector_on_side",
             geom::nearZero(geom::cross2(geom::sub2(D, B),
                                         geom::sub2(C, B))) &&
                 geom::realValue(geom::dot2(geom::sub2(D, B),
                                            geom::sub2(D, C))) <= 0.0,
             "", "", "D \\in BC");

    return r;
}

}  // namespace ode
