// Infinit Lab — projective and 2D geometry workbenches: convex_hull implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

// ---------------------------------------------------------- convex hull
Ex hullPerimeter(const std::vector<Vec2>& hull) {
    if (hull.size() < 2) return Num(0);
    Ex total = Num(0);
    for (size_t i = 0; i + 1 < hull.size(); ++i) {
        total = Add(total, geom::norm2(geom::sub2(hull[i + 1], hull[i])));
    }
    if (hull.size() >= 3) {
        total = Add(total, geom::norm2(geom::sub2(hull.front(), hull.back())));
    }
    return simplifyStrong(total);
}

bool pointInHull(const Vec2& p, const std::vector<Vec2>& hull) {
    if (hull.empty()) return false;
    if (hull.size() == 1) return samePoint(hull.front(), p);
    if (hull.size() == 2) return onSegment(hull.front(), hull.back(), p);
    for (size_t i = 0; i < hull.size(); ++i) {
        if (signOf(orient2d(hull[i], hull[(i + 1) % hull.size()], p)) < 0) {
            return false;
        }
    }
    return true;
}

HullComputation buildHull(const std::vector<Vec2>& points) {
    HullComputation out;
    for (const Vec2& p : points) {
        bool ok = true;
        const double x = geom::realValue(p.x, &ok);
        const double y = geom::realValue(p.y, &ok);
        if (!ok || !std::isfinite(x) || !std::isfinite(y)) {
            out.ok = false;
            return out;
        }
    }
    std::vector<size_t> order(points.size());
    std::iota(order.begin(), order.end(), size_t{0});
    // Lexicographic order must agree with the exact orientation signs below.
    // Sorting by double collapses coordinates that differ by less than one
    // ulp at their magnitude and can then drop a real extreme point.
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const int xCompare = signOf(
            Add({points[a].x, Mul(Num(-1), points[b].x)}));
        if (xCompare != 0) return xCompare < 0;
        const int yCompare = signOf(
            Add({points[a].y, Mul(Num(-1), points[b].y)}));
        if (yCompare != 0) return yCompare < 0;
        return a < b;
    });
    std::vector<Vec2> sorted;
    for (size_t index : order) {
        if (sorted.empty() || !samePoint(sorted.back(), points[index])) {
            sorted.push_back(points[index]);
        } else {
            out.duplicates = true;
        }
    }
    if (sorted.size() <= 1) {
        out.hull = sorted;
        return out;
    }
    std::vector<Vec2> lower;
    for (const Vec2& p : sorted) {
        while (lower.size() >= 2 &&
               signOf(orient2d(lower[lower.size() - 2], lower.back(), p)) <= 0) {
            lower.pop_back();
        }
        lower.push_back(p);
    }
    std::vector<Vec2> upper;
    for (size_t i = sorted.size(); i-- > 0;) {
        const Vec2& p = sorted[i];
        while (upper.size() >= 2 &&
               signOf(orient2d(upper[upper.size() - 2], upper.back(), p)) <= 0) {
            upper.pop_back();
        }
        upper.push_back(p);
    }
    lower.pop_back();
    upper.pop_back();
    out.hull = lower;
    out.hull.insert(out.hull.end(), upper.begin(), upper.end());
    return out;
}

Result geomConvexHullTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::vector<Vec2> points =
        parsePoints(req.listText("points", "0,0; 4,0; 4,4; 0,4; 2,2"), "points");
    if (points.size() < 3 || points.size() > 60) {
        geom::failCode(r, "geom_bad_data",
                       "the point set needs 3 to 60 points");
        return r;
    }
    const HullComputation computed = buildHull(points);
    if (!computed.ok) {
        geom::failCode(r, "geom_degenerate_polygon", "points");
        return r;
    }
    const std::vector<Vec2>& hull = computed.hull;
    const Ex hullArea = simplifyStrong(
        Mul(Num(Rational(1, 2)), polygonSignedTwice(hull)));
    const Ex hullPerim = hullPerimeter(hull);
    const bool degenerate = hull.size() < 3;

    // The bounding box is exact too: near-equal coordinates must not collapse
    // to a zero-width box, which would reject the correct hull area.
    Vec2 minP = points.front();
    Vec2 maxP = points.front();
    for (size_t i = 1; i < points.size(); ++i) {
        const Vec2& p = points[i];
        if (signOf(Add({p.x, Mul(Num(-1), minP.x)})) < 0) minP.x = p.x;
        if (signOf(Add({p.x, Mul(Num(-1), maxP.x)})) > 0) maxP.x = p.x;
        if (signOf(Add({p.y, Mul(Num(-1), minP.y)})) < 0) minP.y = p.y;
        if (signOf(Add({p.y, Mul(Num(-1), maxP.y)})) > 0) maxP.y = p.y;
    }
    const Ex bboxWidth =
        simplifyStrong(Add({maxP.x, Mul(Num(-1), minP.x)}));
    const Ex bboxHeight =
        simplifyStrong(Add({maxP.y, Mul(Num(-1), minP.y)}));
    const Ex bboxArea = simplifyStrong(Mul(bboxWidth, bboxHeight));

    bool containsInput = true;
    for (const Vec2& p : points) {
        if (!pointInHull(p, hull)) {
            containsInput = false;
            break;
        }
    }
    bool convex = true;
    if (hull.size() >= 3) {
        for (size_t i = 0; i < hull.size(); ++i) {
            if (signOf(orient2d(hull[i], hull[(i + 1) % hull.size()],
                                hull[(i + 2) % hull.size()])) < 0) {
                convex = false;
                break;
            }
        }
    }
    bool fromInput = true;
    for (const Vec2& h : hull) {
        bool found = false;
        for (const Vec2& p : points) {
            if (samePoint(h, p)) {
                found = true;
                break;
            }
        }
        if (!found) {
            fromInput = false;
            break;
        }
    }
    const bool areaOk =
        signOf(hullArea) >= 0 &&
        signOf(Add({bboxArea, Mul(Num(-1), hullArea)})) >= 0;

    geom::addStep(r, "step.title.geom_hull_sort",
                  Sym("points = " + std::to_string(points.size())),
                  "step.note.geom_hull_sort");
    geom::addStep(r, "step.title.geom_hull_chain",
                  Sym("hull = " + std::to_string(hull.size()) + " vertices"),
                  "step.note.geom_hull_chain");
    geom::addStep(r, "step.title.geom_hull_result",
                  Sym("area = " + toPlain(hullArea)),
                  "step.note.geom_hull_result");

    r.solution = Sym("area = " + toPlain(hullArea));
    r.functions.push_back("input_points = " + std::to_string(points.size()));
    r.functions.push_back("hull_vertices = " + std::to_string(hull.size()));
    r.functions.push_back("hull_area = " + toPlain(hullArea));
    r.functions.push_back("hull_perimeter = " + toPlain(hullPerim));
    for (size_t i = 0; i < hull.size(); ++i) {
        r.functions.push_back("H" + std::to_string(i + 1) + " = " +
                              geom::point2Text(hull[i].x, hull[i].y));
    }
    if (computed.duplicates) {
        r.warnings.push_back("warning.geom_hull_duplicates");
    }
    if (degenerate) {
        r.warnings.push_back(hull.size() < 2 ? "warning.geom_hull_degenerate"
                                             : "warning.geom_hull_collinear");
    }
    addCheck(r, "check.geom_hull_contains_input", containsInput, "", "",
             "P_i \\in \\operatorname{conv}(P)");
    addCheck(r, "check.geom_hull_convex", convex, "", "",
             "\\operatorname{cross}(H_i,H_{i+1},H_{i+2}) \\ge 0");
    addCheck(r, "check.geom_hull_vertices_from_input", fromInput, "", "",
             "H_i \\in \\{P_j\\}");
    addCheck(r, "check.geom_hull_area_bound", areaOk, "", "",
             "0 \\le \\operatorname{area}(H) \\le "
             "\\operatorname{area}(\\mathrm{bbox})");
    return r;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
