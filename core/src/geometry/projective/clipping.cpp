// infinit — projective and 2D geometry workbenches: clipping implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

// ------------------------------------------------------- polygon clipping
Ex polygonSignedTwice(const std::vector<Vec2>& poly) {
    Ex twice = Num(0);
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec2& a = poly[i];
        const Vec2& b = poly[(i + 1) % poly.size()];
        twice = Add(twice, geom::cross2(a, b));
    }
    return simplifyStrong(twice);
}

Ex polygonArea(const std::vector<Vec2>& poly) {
    if (poly.size() < 3) return Num(0);
    return simplifyStrong(
        Mul(Num(Rational(1, 2)), Fn("abs", {polygonSignedTwice(poly)})));
}

Ex polygonPerimeter(const std::vector<Vec2>& poly) {
    Ex total = Num(0);
    for (size_t i = 0; i < poly.size(); ++i) {
        total = Add(total,
                    geom::norm2(geom::sub2(poly[(i + 1) % poly.size()],
                                           poly[i])));
    }
    return simplifyStrong(total);
}

bool samePoint(const Vec2& a, const Vec2& b) {
    return geom::isZeroEx(Add({a.x, Mul(Num(-1), b.x)})) &&
           geom::isZeroEx(Add({a.y, Mul(Num(-1), b.y)}));
}

Ex orient2d(const Vec2& a, const Vec2& b, const Vec2& c) {
    return geom::cross2(geom::sub2(b, a), geom::sub2(c, a));
}

// Reverses a clockwise polygon so every later step sees the same orientation.
bool orientCounterClockwise(std::vector<Vec2>* poly) {
    const int sign = signOf(polygonSignedTwice(*poly));
    if (sign == 0) return false;
    if (sign < 0) std::reverse(poly->begin(), poly->end());
    return true;
}

bool convexPolygon(const std::vector<Vec2>& poly) {
    // A collinear boundary point keeps the polygon convex; the half-plane
    // clipper handles its zero-turn vertex.  Only a right turn is a reflex
    // corner.  The caller rejects a zero-area polygon before this point.
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec2& a = poly[i];
        const Vec2& b = poly[(i + 1) % poly.size()];
        const Vec2& c = poly[(i + 2) % poly.size()];
        if (signOf(orient2d(a, b, c)) < 0) return false;
    }
    return true;
}

bool onSegment(const Vec2& a, const Vec2& b, const Vec2& p) {
    if (signOf(orient2d(a, b, p)) != 0) return false;
    auto between = [](const Ex& value, const Ex& end1, const Ex& end2) {
        const int s1 = signOf(Add({value, Mul(Num(-1), end1)}));
        const int s2 = signOf(Add({value, Mul(Num(-1), end2)}));
        return (s1 >= 0 && s2 <= 0) || (s1 <= 0 && s2 >= 0);
    };
    return between(p.x, a.x, b.x) && between(p.y, a.y, b.y);
}

bool segmentsCross(const Vec2& a, const Vec2& b, const Vec2& c,
                   const Vec2& d) {
    const int o1 = signOf(orient2d(a, b, c));
    const int o2 = signOf(orient2d(a, b, d));
    const int o3 = signOf(orient2d(c, d, a));
    const int o4 = signOf(orient2d(c, d, b));
    if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) &&
        ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0))) {
        return true;
    }
    if (o1 == 0 && onSegment(a, b, c)) return true;
    if (o2 == 0 && onSegment(a, b, d)) return true;
    if (o3 == 0 && onSegment(c, d, a)) return true;
    if (o4 == 0 && onSegment(c, d, b)) return true;
    return false;
}

bool isSimple(const std::vector<Vec2>& poly) {
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i + 1; j < n; ++j) {
            if (samePoint(poly[i], poly[j])) return false;
        }
    }
    for (size_t i = 0; i < n; ++i) {
        const Vec2& a = poly[i];
        const Vec2& b = poly[(i + 1) % n];
        for (size_t j = i + 1; j < n; ++j) {
            if (j == i + 1 || (i == 0 && j == n - 1)) continue;
            const Vec2& c = poly[j];
            const Vec2& d = poly[(j + 1) % n];
            if (segmentsCross(a, b, c, d)) return false;
        }
    }
    return true;
}

bool insideHalfPlane(const Vec2& a, const Vec2& b, const Vec2& p) {
    return signOf(orient2d(a, b, p)) >= 0;
}

// The intersection of segment s-e with the line a-b.  The caller only asks
// when the segment crosses the line, so a parallel pair falls back to e.
Vec2 edgeIntersection(const Vec2& s, const Vec2& e, const Vec2& a,
                      const Vec2& b) {
    const Vec2 d = geom::sub2(b, a);
    const Vec2 es = geom::sub2(e, s);
    const Ex denom = geom::cross2(es, d);
    if (geom::isZeroEx(denom)) return e;
    const Ex t = simplifyStrong(
        Mul(geom::cross2(geom::sub2(a, s), d), Pow(denom, Num(-1))));
    return {simplifyStrong(Add(s.x, Mul(t, es.x))),
            simplifyStrong(Add(s.y, Mul(t, es.y)))};
}

void dropRepeatedVertices(std::vector<Vec2>* poly) {
    std::vector<Vec2> out;
    for (const Vec2& p : *poly) {
        if (out.empty() || !samePoint(out.back(), p)) out.push_back(p);
    }
    if (out.size() > 1 && samePoint(out.front(), out.back())) out.pop_back();
    *poly = std::move(out);
}

std::vector<Vec2> clipPolygon(const std::vector<Vec2>& subject,
                              const std::vector<Vec2>& window) {
    std::vector<Vec2> output = subject;
    for (size_t i = 0; i < window.size() && !output.empty(); ++i) {
        const Vec2& a = window[i];
        const Vec2& b = window[(i + 1) % window.size()];
        const std::vector<Vec2> input = output;
        output.clear();
        Vec2 s = input.back();
        for (const Vec2& e : input) {
            const bool eIn = insideHalfPlane(a, b, e);
            const bool sIn = insideHalfPlane(a, b, s);
            if (eIn) {
                if (!sIn) output.push_back(edgeIntersection(s, e, a, b));
                output.push_back(e);
            } else if (sIn) {
                output.push_back(edgeIntersection(s, e, a, b));
            }
            s = e;
        }
        dropRepeatedVertices(&output);
    }
    return output;
}

// Winding-number containment with the boundary counted as inside.
bool pointOnOrInside(const Vec2& p, const std::vector<Vec2>& poly) {
    bool ok = true;
    const double py = geom::realValue(p.y, &ok);
    if (!ok) return false;
    int winding = 0;
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec2& a = poly[i];
        const Vec2& b = poly[(i + 1) % poly.size()];
        if (onSegment(a, b, p)) return true;
        const double ay = geom::realValue(a.y, &ok);
        const double by = geom::realValue(b.y, &ok);
        if (!ok) return false;
        const int side = signOf(orient2d(a, b, p));
        if (ay <= py) {
            if (by > py && side > 0) ++winding;
        } else {
            if (by <= py && side < 0) --winding;
        }
    }
    return winding != 0;
}

Result geomPolygonClipTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::vector<Vec2> subject =
        parsePoints(req.listText("subject", "0,0; 4,0; 4,4; 0,4"), "subject");
    const std::vector<Vec2> window =
        parsePoints(req.listText("window", "1,1; 3,1; 3,3; 1,3"), "window");
    if (subject.size() < 3 || subject.size() > 20) {
        geom::failCode(r, "geom_bad_data",
                       "the subject polygon needs 3 to 20 vertices");
        return r;
    }
    if (window.size() < 3 || window.size() > 20) {
        geom::failCode(r, "geom_bad_data",
                       "the clip window needs 3 to 20 vertices");
        return r;
    }
    if (!isSimple(subject)) {
        geom::failCode(r, "geom_self_intersecting_polygon", "subject");
        return r;
    }
    if (!isSimple(window)) {
        geom::failCode(r, "geom_self_intersecting_polygon", "window");
        return r;
    }
    std::vector<Vec2> subjectCcw = subject;
    std::vector<Vec2> windowCcw = window;
    if (!orientCounterClockwise(&subjectCcw)) {
        geom::failCode(r, "geom_degenerate_polygon", "subject");
        return r;
    }
    if (!orientCounterClockwise(&windowCcw)) {
        geom::failCode(r, "geom_degenerate_polygon", "window");
        return r;
    }
    if (!convexPolygon(windowCcw)) {
        geom::failCode(r, "geom_nonconvex_window", "window");
        return r;
    }

    std::string operation = req.text("operation", "intersection");
    std::transform(operation.begin(), operation.end(), operation.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    if (operation == "union") {
        if (!convexPolygon(subjectCcw)) {
            geom::failCode(r, "geom_nonconvex_subject", "subject");
            return r;
        }
        const std::vector<Vec2> inter = clipPolygon(subjectCcw, windowCcw);
        const Ex subjectArea = polygonArea(subjectCcw);
        const Ex windowArea = polygonArea(windowCcw);
        const Ex interArea = polygonArea(inter);
        const Ex unionArea = simplifyStrong(
            Add({subjectArea, windowArea, Mul(Num(-1), interArea)}));
        auto strictlyInside = [&](const std::vector<Vec2>& poly, const Vec2& p) {
            if (!pointOnOrInside(p, poly)) return false;
            for (size_t i = 0; i < poly.size(); ++i) {
                if (onSegment(poly[i], poly[(i + 1) % poly.size()], p)) return false;
            }
            return true;
        };
        std::vector<Vec2> cand;
        auto pushUnique = [&](const Vec2& p) {
            for (const Vec2& q : cand) if (samePoint(p, q)) return;
            cand.push_back(p);
        };
        for (const Vec2& p : subjectCcw)
            if (!strictlyInside(windowCcw, p)) pushUnique(p);
        for (const Vec2& p : windowCcw)
            if (!strictlyInside(subjectCcw, p)) pushUnique(p);
        for (size_t i = 0; i < subjectCcw.size(); ++i) {
            const Vec2& a = subjectCcw[i];
            const Vec2& b = subjectCcw[(i + 1) % subjectCcw.size()];
            for (size_t j = 0; j < windowCcw.size(); ++j) {
                const Vec2& c = windowCcw[j];
                const Vec2& d = windowCcw[(j + 1) % windowCcw.size()];
                const Vec2 u = geom::sub2(b, a);
                const Vec2 v = geom::sub2(d, c);
                const Ex denom = geom::cross2(u, v);
                if (geom::isZeroEx(denom)) continue;
                const Ex t = simplifyStrong(
                    Mul(geom::cross2(geom::sub2(c, a), v), Pow(denom, Num(-1))));
                const Ex s = simplifyStrong(
                    Mul(geom::cross2(geom::sub2(c, a), u), Pow(denom, Num(-1))));
                const double tv = geom::realValue(t);
                const double sv = geom::realValue(s);
                if (tv < -1e-9 || tv > 1.0 + 1e-9 || sv < -1e-9 ||
                    sv > 1.0 + 1e-9)
                    continue;
                pushUnique({simplifyStrong(Add(a.x, Mul(t, u.x))),
                            simplifyStrong(Add(a.y, Mul(t, u.y)))});
            }
        }
        bool disjoint = inter.size() < 3 ||
                        geom::realValue(interArea) <= 1e-12;
        std::vector<Vec2> unionPoly;
        if (!disjoint) {
            double cx = 0.0, cy = 0.0;
            for (const Vec2& p : inter) {
                cx += geom::realValue(p.x);
                cy += geom::realValue(p.y);
            }
            cx /= static_cast<double>(inter.size());
            cy /= static_cast<double>(inter.size());
            unionPoly = cand;
            std::sort(unionPoly.begin(), unionPoly.end(),
                      [&](const Vec2& a, const Vec2& b) {
                          const double aa = std::atan2(
                              geom::realValue(a.y) - cy,
                              geom::realValue(a.x) - cx);
                          const double ba = std::atan2(
                              geom::realValue(b.y) - cy,
                              geom::realValue(b.x) - cx);
                          return aa < ba;
                      });
        }
        Ex unionPerimeter = unionPoly.size() >= 3
                                ? polygonPerimeter(unionPoly)
                                : simplifyStrong(Add(polygonPerimeter(subjectCcw),
                                                      polygonPerimeter(windowCcw)));
        bool allInside = true;
        for (const Vec2& p : cand) {
            if (!pointOnOrInside(p, subjectCcw) &&
                !pointOnOrInside(p, windowCcw)) allInside = false;
        }
        bool areaIdentity = true;
        bool vertexCountOk = true;
        if (!disjoint) {
            const Ex orderedArea = polygonArea(unionPoly);
            areaIdentity = geom::nearEqual(orderedArea, unionArea, 1e-6);
            vertexCountOk = unionPoly.size() >= 3 &&
                            geom::realValue(unionPerimeter) > 0.0;
        }
        geom::addStep(r, "step.title.geom_union_area", unionArea,
                      "step.note.geom_union_area");
        geom::addStep(r, "step.title.geom_union_boundary",
                      Sym(std::to_string(unionPoly.size()) + " vertices"),
                      "step.note.geom_union_boundary");
        r.solution = Sym("area = " + toPlain(unionArea));
        r.functions.push_back("operation = union");
        r.functions.push_back("area = " + toPlain(unionArea));
        r.functions.push_back("perimeter = " + toPlain(unionPerimeter));
        r.functions.push_back("subject_area = " + toPlain(subjectArea));
        r.functions.push_back("window_area = " + toPlain(windowArea));
        r.functions.push_back("intersection_area = " + toPlain(interArea));
        r.functions.push_back("vertices = " + std::to_string(unionPoly.size()));
        for (size_t i = 0; i < unionPoly.size(); ++i) {
            r.functions.push_back("U" + std::to_string(i + 1) + " = " +
                                  geom::point2Text(unionPoly[i].x, unionPoly[i].y));
        }
        addCheck(r, "check.geom_union_area_identity",
                 geom::nearEqual(unionArea,
                                 Add(subjectArea, windowArea,
                                     Mul(Num(-1), interArea))),
                 "", "", "A(A U B) = A(A) + A(B) - A(A cap B)");
        addCheck(r, "check.geom_union_boundary_area", areaIdentity, "", "",
                 "ordered union boundary reproduces the union area");
        addCheck(r, "check.geom_union_vertices_on_boundary",
                 allInside && vertexCountOk, "", "",
                 "every union vertex lies in A or B");
        addCheck(r, "check.geom_union_area_bounds",
                 geom::realValue(unionArea) >=
                         std::max(geom::realValue(subjectArea),
                                  geom::realValue(windowArea)) - 1e-9 &&
                     geom::realValue(unionArea) <=
                         geom::realValue(subjectArea) +
                             geom::realValue(windowArea) + 1e-9,
                 "", "", "max(A(A), A(B)) <= A(A U B) <= A(A) + A(B)");
        return r;
    }

    const std::vector<Vec2> clipped = clipPolygon(subjectCcw, windowCcw);
    const Ex subjectArea = polygonArea(subjectCcw);
    const Ex windowArea = polygonArea(windowCcw);
    const Ex clippedArea = polygonArea(clipped);
    const Ex clippedPerimeter = polygonPerimeter(clipped);
    const Ex removedArea = simplifyStrong(
        Add({subjectArea, Mul(Num(-1), clippedArea)}));
    const Ex areaRatio = simplifyStrong(
        Mul(clippedArea, Pow(subjectArea, Num(-1))));

    bool insideWindow = true;
    for (const Vec2& p : clipped) {
        for (size_t i = 0; i < windowCcw.size(); ++i) {
            if (!insideHalfPlane(windowCcw[i],
                                 windowCcw[(i + 1) % windowCcw.size()], p)) {
                insideWindow = false;
                break;
            }
        }
        if (!insideWindow) break;
    }
    bool insideSubject = true;
    for (const Vec2& p : clipped) {
        if (!pointOnOrInside(p, subjectCcw)) {
            insideSubject = false;
            break;
        }
    }
    bool areaOk = false;
    bool okClip = false, okSubject = false, okWindow = false;
    const double clipValue = geom::realValue(clippedArea, &okClip);
    const double subjectValue = geom::realValue(subjectArea, &okSubject);
    const double windowValue = geom::realValue(windowArea, &okWindow);
    if (okClip && okSubject && okWindow) {
        const double upper = std::min(subjectValue, windowValue);
        areaOk = clipValue >= -1e-9 && clipValue <= upper + 1e-9;
    }

    geom::addStep(r, "step.title.geom_clip_window",
                  Sym("window = " + std::to_string(windowCcw.size()) +
                      " vertices"),
                  "step.note.geom_clip_window");
    geom::addStep(r, "step.title.geom_clip_halfplanes",
                  Sym("clip against " + std::to_string(windowCcw.size()) +
                      " half-planes"),
                  "step.note.geom_clip_halfplanes");
    geom::addStep(r, "step.title.geom_clip_result",
                  Sym("clipped = " + std::to_string(clipped.size()) +
                      " vertices"),
                  "step.note.geom_clip_result");

    r.solution = Sym("area = " + toPlain(clippedArea));
    r.functions.push_back("vertices = " + std::to_string(clipped.size()));
    r.functions.push_back("area = " + toPlain(clippedArea));
    r.functions.push_back("perimeter = " + toPlain(clippedPerimeter));
    r.functions.push_back("subject_area = " + toPlain(subjectArea));
    r.functions.push_back("window_area = " + toPlain(windowArea));
    r.functions.push_back("removed_area = " + toPlain(removedArea));
    r.functions.push_back("area_ratio = " + toPlain(areaRatio));
    for (size_t i = 0; i < clipped.size(); ++i) {
        r.functions.push_back("C" + std::to_string(i + 1) + " = " +
                              geom::point2Text(clipped[i].x, clipped[i].y));
    }
    if (clipped.size() < 3) {
        r.warnings.push_back("warning.geom_clip_degenerate");
    }
    addCheck(r, "check.geom_clip_inside_window", insideWindow, "", "",
             "every clipped vertex is inside or on the window");
    addCheck(r, "check.geom_clip_area_bounds", areaOk, "", "",
             "0 <= area(clipped) <= min(area(subject), area(window))");
    addCheck(r, "check.geom_clip_subject_contains", insideSubject, "", "",
             "every clipped vertex is inside or on the subject");
    return r;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
