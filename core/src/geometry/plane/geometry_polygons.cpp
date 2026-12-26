// infinit — foundational 2D geometry workbenches: polygons implementation.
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

double xOf(const geom::Vec2Ex& p) { return geom::realValue(p.x); }
double yOf(const geom::Vec2Ex& p) { return geom::realValue(p.y); }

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

}  // namespace ode
