// Infinit Lab — projective and 2D geometry workbenches: voronoi implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

Ex orient2d(const Site& a, const Site& b, const Site& c) {
    return simplifyStrong(
        geom::det2(Add({b.x, Mul(Num(-1), a.x)}), Add({b.y, Mul(Num(-1), a.y)}),
             Add({c.x, Mul(Num(-1), a.x)}), Add({c.y, Mul(Num(-1), a.y)})));
}

int signOf(const Ex& e) {
    const Ex s = simplifyStrong(e);
    if (!s) return 0;
    // Rational coordinates compare exactly; the double path would collapse
    // values that differ by less than one ulp at their magnitude.
    if (s->isNum()) {
        return s->num.n > 0 ? 1 : (s->num.n < 0 ? -1 : 0);
    }
    if (geom::isZeroEx(s)) return 0;
    bool ok = false;
    const double v = geom::realValue(s, &ok);
    if (!ok || !std::isfinite(v)) return 0;
    return v > 0.0 ? 1 : -1;
}

Ex incircle(const Site& a, const Site& b, const Site& c, const Site& d) {
    const Ex adx = Add({a.x, Mul(Num(-1), d.x)});
    const Ex ady = Add({a.y, Mul(Num(-1), d.y)});
    const Ex bdx = Add({b.x, Mul(Num(-1), d.x)});
    const Ex bdy = Add({b.y, Mul(Num(-1), d.y)});
    const Ex cdx = Add({c.x, Mul(Num(-1), d.x)});
    const Ex cdy = Add({c.y, Mul(Num(-1), d.y)});
    const Ex al = Add({Mul(adx, adx), Mul(ady, ady)});
    const Ex bl = Add({Mul(bdx, bdx), Mul(bdy, bdy)});
    const Ex cl = Add({Mul(cdx, cdx), Mul(cdy, cdy)});
    std::array<std::array<Ex, 3>, 3> m{{
        {{adx, ady, al}},
        {{bdx, bdy, bl}},
        {{cdx, cdy, cl}},
    }};
    return geom::det3(m);
}

bool circumcenter(const Site& a, const Site& b, const Site& c, Vec2* out) {
    const Ex d = simplifyStrong(Add(
        {Mul(a.x, Add({b.y, Mul(Num(-1), c.y)})),
         Mul(b.x, Add({c.y, Mul(Num(-1), a.y)})),
         Mul(c.x, Add({a.y, Mul(Num(-1), b.y)}))}));
    if (geom::isZeroEx(d)) return false;
    const Ex a2 = Add({Mul(a.x, a.x), Mul(a.y, a.y)});
    const Ex b2 = Add({Mul(b.x, b.x), Mul(b.y, b.y)});
    const Ex c2 = Add({Mul(c.x, c.x), Mul(c.y, c.y)});
    const Ex ux = Add(
        {Mul(a2, Add({b.y, Mul(Num(-1), c.y)})),
         Mul(b2, Add({c.y, Mul(Num(-1), a.y)})),
         Mul(c2, Add({a.y, Mul(Num(-1), b.y)}))});
    const Ex uy = Add(
        {Mul(a2, Add({c.x, Mul(Num(-1), b.x)})),
         Mul(b2, Add({a.x, Mul(Num(-1), c.x)})),
         Mul(c2, Add({b.x, Mul(Num(-1), a.x)}))});
    const Ex scale = Pow(Mul(Num(2), d), Num(-1));
    out->x = simplifyStrong(Mul(ux, scale));
    out->y = simplifyStrong(Mul(uy, scale));
    return true;
}

std::string siteText(const std::vector<Site>& sites) {
    std::string out;
    for (size_t i = 0; i < sites.size(); ++i) {
        if (i) out += ", ";
        out += geom::point2Text(sites[i].x, sites[i].y);
    }
    return out;
}

std::string triangleText(const std::vector<Triangle>& tris) {
    std::string out;
    for (size_t i = 0; i < tris.size(); ++i) {
        if (i) out += ", ";
        out += "(" + std::to_string(tris[i].a + 1) + "," +
               std::to_string(tris[i].b + 1) + "," +
               std::to_string(tris[i].c + 1) + ")";
    }
    return out;
}

Result geomVoronoiDelaunayTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::vector<Vec2> parsed =
        parsePoints(req.listText("points", "0,0; 1,0; 1,1; 0,1"), "points");
    if (parsed.size() < 3 || parsed.size() > 40) {
        geom::failCode(r, "geom_bad_data",
                       "Delaunay needs between 3 and 40 sites");
        return r;
    }
    std::vector<Site> sites;
    for (const Vec2& p : parsed) {
        // Exact incircle determinants grow like the sixth power of the
        // denominator, so the sites are restricted to small integers to keep
        // every Rational operation inside int64.
        if (!p.x->isInt() || !p.y->isInt()) {
            geom::failCode(r, "geom_bad_data",
                           "the sites must have integer coordinates");
            return r;
        }
        bool ok = false;
        const double x = geom::realValue(p.x, &ok);
        const double y = geom::realValue(p.y, &ok);
        if (!ok || std::fabs(x) > 100.0 || std::fabs(y) > 100.0) {
            geom::failCode(r, "geom_bad_data",
                           "the sites must lie in [-100, 100]^2");
            return r;
        }
        for (const Site& s : sites) {
            if (geom::isZeroEx(Add({s.x, Mul(Num(-1), p.x)})) &&
                geom::isZeroEx(Add({s.y, Mul(Num(-1), p.y)}))) {
                geom::failCode(r, "geom_bad_data", "duplicate site");
                return r;
            }
        }
        sites.push_back({p.x, p.y});
    }
    const int n = static_cast<int>(sites.size());

    Ex minX = sites[0].x, maxX = sites[0].x, minY = sites[0].y,
       maxY = sites[0].y;
    for (const Site& s : sites) {
        if (signOf(Add({s.x, Mul(Num(-1), minX)})) < 0) minX = s.x;
        if (signOf(Add({s.x, Mul(Num(-1), maxX)})) > 0) maxX = s.x;
        if (signOf(Add({s.y, Mul(Num(-1), minY)})) < 0) minY = s.y;
        if (signOf(Add({s.y, Mul(Num(-1), maxY)})) > 0) maxY = s.y;
    }
    const Ex cx = Mul(Add({minX, maxX}), Num(Rational(1, 2)));
    const Ex cy = Mul(Add({minY, maxY}), Num(Rational(1, 2)));
    Ex span = Num(1);
    for (const Ex& e : {minX, maxX, minY, maxY}) {
        const Ex a = simplifyStrong(e);
        const Ex absA = signOf(a) < 0 ? Mul(Num(-1), a) : a;
        if (signOf(Add({absA, Mul(Num(-1), span)})) > 0) span = absA;
    }
    const Ex m = span;
    sites.push_back({Add({cx, Mul(Num(-3), m)}), Add({cy, Mul(Num(-1), m)})});
    sites.push_back({Add({cx, Mul(Num(3), m)}), Add({cy, Mul(Num(-1), m)})});
    sites.push_back({cx, Add({cy, Mul(Num(3), m)})});
    const int s0 = n, s1 = n + 1, s2 = n + 2;

    std::vector<Triangle> tris{{s0, s1, s2}};
    for (int p = 0; p < n; ++p) {
        std::vector<Triangle> bad;
        for (const Triangle& t : tris) {
            const Ex value =
                incircle(sites[static_cast<size_t>(t.a)],
                         sites[static_cast<size_t>(t.b)],
                         sites[static_cast<size_t>(t.c)],
                         sites[static_cast<size_t>(p)]);
            if (signOf(value) > 0) bad.push_back(t);
        }
        std::map<std::pair<int, int>, int> edges;
        for (const Triangle& t : bad) {
            const std::pair<int, int> e[3] = {
                {std::min(t.a, t.b), std::max(t.a, t.b)},
                {std::min(t.b, t.c), std::max(t.b, t.c)},
                {std::min(t.c, t.a), std::max(t.c, t.a)},
            };
            for (const auto& edge : e) edges[edge]++;
        }
        std::vector<Triangle> kept;
        for (const Triangle& t : tris) {
            bool isBad = false;
            for (const Triangle& b : bad) {
                if (t.a == b.a && t.b == b.b && t.c == b.c) {
                    isBad = true;
                    break;
                }
            }
            if (!isBad) kept.push_back(t);
        }
        tris.swap(kept);
        for (const auto& entry : edges) {
            if (entry.second != 1) continue;
            int a = entry.first.first;
            int b = entry.first.second;
            const Ex o = orient2d(sites[static_cast<size_t>(a)],
                                  sites[static_cast<size_t>(b)],
                                  sites[static_cast<size_t>(p)]);
            if (geom::isZeroEx(o)) continue;
            if (signOf(o) < 0) std::swap(a, b);
            tris.push_back({a, b, p});
        }
    }

    std::vector<Triangle> finite;
    for (const Triangle& t : tris) {
        if (t.a < n && t.b < n && t.c < n) finite.push_back(t);
    }
    if (finite.empty()) {
        geom::failCode(r, "geom_collinear_points", "no Delaunay triangle");
        return r;
    }
    std::sort(finite.begin(), finite.end(), [](const Triangle& x,
                                               const Triangle& y) {
        if (x.a != y.a) return x.a < y.a;
        if (x.b != y.b) return x.b < y.b;
        return x.c < y.c;
    });

    std::map<std::pair<int, int>, int> edgeCount;
    for (const Triangle& t : finite) {
        const std::pair<int, int> e[3] = {
            {std::min(t.a, t.b), std::max(t.a, t.b)},
            {std::min(t.b, t.c), std::max(t.b, t.c)},
            {std::min(t.c, t.a), std::max(t.c, t.a)},
        };
        for (const auto& edge : e) edgeCount[edge]++;
    }
    std::vector<std::pair<int, int>> hull;
    std::vector<std::pair<int, int>> delaunayEdges;
    for (const auto& entry : edgeCount) {
        delaunayEdges.push_back(entry.first);
        if (entry.second == 1) hull.push_back(entry.first);
    }
    const int h = static_cast<int>(hull.size());

    // Circumcentres, deduplicated by their exact coordinates.
    std::vector<Vec2> centres;
    std::vector<int> centreOf(finite.size(), -1);
    std::map<std::string, int> centreIndex;
    bool centresOk = true;
    for (size_t i = 0; i < finite.size(); ++i) {
        Vec2 centre{Num(0), Num(0)};
        if (!circumcenter(sites[static_cast<size_t>(finite[i].a)],
                          sites[static_cast<size_t>(finite[i].b)],
                          sites[static_cast<size_t>(finite[i].c)],
                          &centre)) {
            centresOk = false;
            break;
        }
        const std::string key = toPlain(centre.x) + "|" + toPlain(centre.y);
        const auto it = centreIndex.find(key);
        if (it == centreIndex.end()) {
            const int id = static_cast<int>(centres.size());
            centres.push_back(centre);
            centreIndex[key] = id;
            centreOf[i] = id;
        } else {
            centreOf[i] = it->second;
        }
    }

    std::map<std::pair<int, int>, std::vector<int>> edgeTriangles;
    for (size_t i = 0; i < finite.size(); ++i) {
        const Triangle& t = finite[i];
        const std::pair<int, int> e[3] = {
            {std::min(t.a, t.b), std::max(t.a, t.b)},
            {std::min(t.b, t.c), std::max(t.b, t.c)},
            {std::min(t.c, t.a), std::max(t.c, t.a)},
        };
        for (const auto& edge : e)
            edgeTriangles[edge].push_back(static_cast<int>(i));
    }
    std::set<std::pair<int, int>> voronoiEdges;
    if (centresOk) {
        for (const auto& entry : edgeTriangles) {
            if (entry.second.size() != 2) continue;
            const int u = centreOf[static_cast<size_t>(entry.second[0])];
            const int v = centreOf[static_cast<size_t>(entry.second[1])];
            if (u < 0 || v < 0 || u == v) continue;
            voronoiEdges.insert({std::min(u, v), std::max(u, v)});
        }
    }

    geom::addStep(r, "step.title.geom_delaunay_triangulation",
                  Sym("empty circumcircle: every triangle is Delaunay"),
                  "step.note.geom_delaunay_triangulation");
    geom::addStep(r, "step.title.geom_voronoi_dual",
                  Sym("Voronoi vertices are the triangle circumcentres"),
                  "step.note.geom_voronoi_dual");

    r.solution = Sym("triangles = " + std::to_string(finite.size()) +
                     ", hull = " + std::to_string(h));
    r.functions.push_back("sites = " + siteText(
                                         std::vector<Site>(sites.begin(),
                                                           sites.begin() + n)));
    r.functions.push_back("triangles = " + triangleText(finite));
    r.functions.push_back("triangle_count = " +
                          std::to_string(finite.size()));
    std::string hullText;
    for (size_t i = 0; i < hull.size(); ++i) {
        if (i) hullText += ", ";
        hullText += std::to_string(hull[i].first + 1) + "-" +
                    std::to_string(hull[i].second + 1);
    }
    r.functions.push_back("hull = " + hullText);
    r.functions.push_back("hull_count = " + std::to_string(h));
    r.functions.push_back("edge_count = " +
                          std::to_string(delaunayEdges.size()));
    if (centresOk) {
        std::string vertexText;
        for (size_t i = 0; i < centres.size(); ++i) {
            if (i) vertexText += ", ";
            vertexText += geom::point2Text(centres[i].x, centres[i].y);
        }
        r.functions.push_back("voronoi_vertices = " + vertexText);
        std::string edgeText;
        for (const auto& e : voronoiEdges) {
            if (!edgeText.empty()) edgeText += ", ";
            edgeText += std::to_string(e.first + 1) + "-" +
                        std::to_string(e.second + 1);
        }
        r.functions.push_back("voronoi_edges = " + edgeText);
    }

    bool incircleOk = true;
    bool orientationOk = true;
    bool equidistantOk = centresOk;
    for (size_t i = 0; i < finite.size(); ++i) {
        const Triangle& t = finite[i];
        const Ex o = orient2d(sites[static_cast<size_t>(t.a)],
                              sites[static_cast<size_t>(t.b)],
                              sites[static_cast<size_t>(t.c)]);
        if (signOf(o) <= 0) orientationOk = false;
        for (int p = 0; p < n; ++p) {
            if (p == t.a || p == t.b || p == t.c) continue;
            if (signOf(incircle(sites[static_cast<size_t>(t.a)],
                                sites[static_cast<size_t>(t.b)],
                                sites[static_cast<size_t>(t.c)],
                                sites[static_cast<size_t>(p)])) > 0)
                incircleOk = false;
        }
        if (centresOk) {
            const Vec2& centre = centres[static_cast<size_t>(centreOf[i])];
            auto distance = [&](int index) {
                const Ex dx = Add({centre.x,
                                   Mul(Num(-1),
                                       sites[static_cast<size_t>(index)].x)});
                const Ex dy = Add({centre.y,
                                   Mul(Num(-1),
                                       sites[static_cast<size_t>(index)].y)});
                return Add({Mul(dx, dx), Mul(dy, dy)});
            };
            const Ex d0 = distance(t.a);
            if (!geom::isZeroEx(Add({d0, Mul(Num(-1), distance(t.b))})) ||
                !geom::isZeroEx(Add({d0, Mul(Num(-1), distance(t.c))})))
                equidistantOk = false;
        }
    }
    bool coverage = true;
    for (int p = 0; p < n; ++p) {
        bool found = false;
        for (const Triangle& t : finite) {
            if (t.a == p || t.b == p || t.c == p) {
                found = true;
                break;
            }
        }
        if (!found) coverage = false;
    }

    const int expectedTriangles = 2 * n - 2 - h;
    const int expectedEdges = 3 * n - 3 - h;
    addCheck(r, "check.geom_delaunay_euler",
             static_cast<int>(finite.size()) == expectedTriangles &&
                 static_cast<int>(delaunayEdges.size()) == expectedEdges,
             "", "",
             "T = 2n - 2 - h and E = 3n - 3 - h");
    addCheck(r, "check.geom_delaunay_incircle", incircleOk, "", "",
             "no site lies inside a triangle circumcircle");
    addCheck(r, "check.geom_delaunay_orientation", orientationOk, "", "",
             "every triangle is counter-clockwise");
    addCheck(r, "check.geom_delaunay_coverage", coverage, "", "",
             "every site belongs to a triangle");
    addCheck(r, "check.geom_voronoi_equidistant", centresOk && equidistantOk,
             "", "",
             "every circumcentre is equidistant from its three sites");
    return r;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
