// Infinit Lab — projective, algebraic and computational geometry.
// SPDX-License-Identifier: Apache-2.0
//
// Phase 5 workbenches: the projective plane, barycentric coordinates, the
// resultant (Sylvester determinant) and its elimination role, arbitrary-degree
// Bezier curves, and the Delaunay triangulation with its Voronoi dual.
// Phase 6b adds the computational-geometry workbenches: polygon clipping, the
// exact convex hull and quadric-error mesh simplification.
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"
#include "solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace {

using Vec2 = geom::Vec2Ex;

// ---------------------------------------------------------------- parsing

std::vector<Ex> parseNumbers(const std::string& raw, const std::string& key) {
    std::vector<Ex> out;
    for (const std::string& token : geom::listTokens(raw)) {
        Ex e = simplify(parseExpr(token));
        if (!e) throw EngineError("geom_bad_data", "invalid number", key);
        geom::requireNumericEntry(e, key);
        out.push_back(e);
    }
    return out;
}

std::vector<Vec2> parsePoints(const std::string& raw, const std::string& key) {
    const std::vector<Ex> numbers = parseNumbers(raw, key);
    if (numbers.empty() || numbers.size() % 2 != 0)
        throw EngineError("geom_bad_data",
                          "a point list needs an even number of coordinates",
                          key);
    std::vector<Vec2> out;
    for (size_t i = 0; i + 1 < numbers.size(); i += 2)
        out.push_back({numbers[i], numbers[i + 1]});
    return out;
}

Vec2 parsePoint(const TopicRequest& req, const std::string& key,
                const std::string& fallback) {
    const std::vector<Ex> v = parseNumbers(req.text(key, fallback), key);
    if (v.size() != 2)
        throw EngineError("geom_bad_data", "a point needs two coordinates", key);
    return {v[0], v[1]};
}

std::array<std::array<Ex, 3>, 3> parseMatrix3(const std::string& raw,
                                              const std::string& key) {
    const std::vector<Ex> v = parseNumbers(raw, key);
    if (v.size() != 9)
        throw EngineError("geom_bad_matrix", "a 3x3 matrix needs nine entries",
                          key);
    std::array<std::array<Ex, 3>, 3> m{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m[i][j] = v[static_cast<size_t>(3 * i + j)];
    return m;
}

std::string mat3Text(const std::array<std::array<Ex, 3>, 3>& m) {
    std::string out = "[[";
    for (int i = 0; i < 3; ++i) {
        if (i) out += "], [";
        for (int j = 0; j < 3; ++j) {
            if (j) out += ", ";
            out += toPlain(m[i][j]);
        }
    }
    return out + "]]";
}

// ---------------------------------------------------------------- algebra

Ex detEx(std::vector<std::vector<Ex>> m) {
    const int n = static_cast<int>(m.size());
    if (n == 0) return Num(1);
    Ex sign = Num(1);
    Ex previous = Num(1);
    for (int k = 0; k + 1 < n; ++k) {
        if (geom::isZeroEx(m[static_cast<size_t>(k)][static_cast<size_t>(k)])) {
            int swap = -1;
            for (int i = k + 1; i < n; ++i) {
                if (!geom::isZeroEx(
                        m[static_cast<size_t>(i)][static_cast<size_t>(k)])) {
                    swap = i;
                    break;
                }
            }
            if (swap < 0) return Num(0);
            std::swap(m[static_cast<size_t>(k)], m[static_cast<size_t>(swap)]);
            sign = Mul(Num(-1), sign);
        }
        const Ex pivot = m[static_cast<size_t>(k)][static_cast<size_t>(k)];
        for (int i = k + 1; i < n; ++i) {
            for (int j = k + 1; j < n; ++j) {
                const Ex numerator = Add(
                    {Mul(m[static_cast<size_t>(i)][static_cast<size_t>(j)], pivot),
                     Mul(Num(-1),
                         Mul(m[static_cast<size_t>(i)][static_cast<size_t>(k)],
                             m[static_cast<size_t>(k)][static_cast<size_t>(j)]))});
                m[static_cast<size_t>(i)][static_cast<size_t>(j)] =
                    simplifyStrong(Mul(numerator, Pow(previous, Num(-1))));
            }
            m[static_cast<size_t>(i)][static_cast<size_t>(k)] = Num(0);
        }
        previous = pivot;
    }
    return simplifyStrong(Mul(sign, m[static_cast<size_t>(n - 1)]
                                        [static_cast<size_t>(n - 1)]));
}

std::array<std::array<Ex, 3>, 3> inverse3(
    const std::array<std::array<Ex, 3>, 3>& m, const Ex& det) {
    std::array<std::array<Ex, 3>, 3> inv{};
    const Ex scale = Pow(det, Num(-1));
    inv[0][0] = simplifyStrong(Mul(geom::det2(m[1][1], m[1][2], m[2][1], m[2][2]),
                                   scale));
    inv[0][1] = simplifyStrong(Mul(geom::det2(m[0][2], m[0][1], m[2][2], m[2][1]),
                                   scale));
    inv[0][2] = simplifyStrong(Mul(geom::det2(m[0][1], m[0][2], m[1][1], m[1][2]),
                                   scale));
    inv[1][0] = simplifyStrong(Mul(geom::det2(m[1][2], m[1][0], m[2][2], m[2][0]),
                                   scale));
    inv[1][1] = simplifyStrong(Mul(geom::det2(m[0][0], m[0][2], m[2][0], m[2][2]),
                                   scale));
    inv[1][2] = simplifyStrong(Mul(geom::det2(m[0][2], m[0][0], m[1][2], m[1][0]),
                                   scale));
    inv[2][0] = simplifyStrong(Mul(geom::det2(m[1][0], m[1][1], m[2][0], m[2][1]),
                                   scale));
    inv[2][1] = simplifyStrong(Mul(geom::det2(m[0][1], m[0][0], m[2][1], m[2][0]),
                                   scale));
    inv[2][2] = simplifyStrong(Mul(geom::det2(m[0][0], m[0][1], m[1][0], m[1][1]),
                                   scale));
    return inv;
}

// Exact Gauss-Jordan elimination.  Coefficients are rationals in practice, so
// the divisions close; a singular system is reported instead of guessed.
bool solveLinearSystem(std::vector<std::vector<Ex>> a, std::vector<Ex> b,
                       std::vector<Ex>* x) {
    const int n = static_cast<int>(a.size());
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        for (int row = col; row < n; ++row) {
            if (!geom::isZeroEx(a[static_cast<size_t>(row)]
                                 [static_cast<size_t>(col)])) {
                pivot = row;
                break;
            }
        }
        if (pivot < 0) return false;
        if (pivot != col) {
            std::swap(a[static_cast<size_t>(pivot)],
                      a[static_cast<size_t>(col)]);
            std::swap(b[static_cast<size_t>(pivot)],
                      b[static_cast<size_t>(col)]);
        }
        const Ex pv = a[static_cast<size_t>(col)][static_cast<size_t>(col)];
        for (int row = 0; row < n; ++row) {
            if (row == col) continue;
            if (geom::isZeroEx(a[static_cast<size_t>(row)]
                                [static_cast<size_t>(col)]))
                continue;
            const Ex factor = simplifyStrong(
                Mul(a[static_cast<size_t>(row)][static_cast<size_t>(col)],
                    Pow(pv, Num(-1))));
            for (int c = col; c < n; ++c) {
                a[static_cast<size_t>(row)][static_cast<size_t>(c)] =
                    simplifyStrong(Add(
                        {a[static_cast<size_t>(row)][static_cast<size_t>(c)],
                         Mul(Num(-1),
                             Mul(factor, a[static_cast<size_t>(col)]
                                          [static_cast<size_t>(c)]))}));
            }
            b[static_cast<size_t>(row)] = simplifyStrong(
                Add({b[static_cast<size_t>(row)],
                     Mul(Num(-1), Mul(factor, b[static_cast<size_t>(col)]))}));
        }
    }
    x->assign(static_cast<size_t>(n), Num(0));
    for (int i = 0; i < n; ++i) {
        (*x)[static_cast<size_t>(i)] = simplifyStrong(
            Mul(b[static_cast<size_t>(i)],
                Pow(a[static_cast<size_t>(i)][static_cast<size_t>(i)],
                    Num(-1))));
    }
    return true;
}

// The homography with h33 = 1 through four point correspondences.  Each pair
// (x, y) -> (u, v) contributes two rows of the 8x8 system.
bool homographyFromCorrespondences(const std::vector<Vec2>& src,
                                   const std::vector<Vec2>& dst,
                                   std::array<std::array<Ex, 3>, 3>* h) {
    std::vector<std::vector<Ex>> a;
    std::vector<Ex> b;
    a.reserve(8);
    b.reserve(8);
    for (size_t k = 0; k < 4; ++k) {
        const Ex x = src[k].x, y = src[k].y;
        const Ex u = dst[k].x, v = dst[k].y;
        a.push_back({x, y, Num(1), Num(0), Num(0), Num(0),
                     simplifyStrong(Mul(Num(-1), Mul(u, x))),
                     simplifyStrong(Mul(Num(-1), Mul(u, y)))});
        b.push_back(u);
        a.push_back({Num(0), Num(0), Num(0), x, y, Num(1),
                     simplifyStrong(Mul(Num(-1), Mul(v, x))),
                     simplifyStrong(Mul(Num(-1), Mul(v, y)))});
        b.push_back(v);
    }
    std::vector<Ex> sol;
    if (!solveLinearSystem(a, b, &sol) || sol.size() != 8) return false;
    *h = {{{sol[0], sol[1], sol[2]},
           {sol[3], sol[4], sol[5]},
           {sol[6], sol[7], Num(1)}}};
    return true;
}

bool matrixIsIdentity(const std::array<std::array<Ex, 3>, 3>& a,
                      const std::array<std::array<Ex, 3>, 3>& b) {
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            Ex sum = Num(0);
            for (int k = 0; k < 3; ++k)
                sum = Add({sum, Mul(a[static_cast<size_t>(i)]
                                        [static_cast<size_t>(k)],
                                    b[static_cast<size_t>(k)]
                                     [static_cast<size_t>(j)])});
            const Ex target = i == j ? Num(1) : Num(0);
            if (!geom::isZeroEx(Add({sum, Mul(Num(-1), target)})))
                return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------- projective

std::array<Ex, 3> apply3(const std::array<std::array<Ex, 3>, 3>& m,
                         const std::array<Ex, 3>& v) {
    std::array<Ex, 3> out{};
    for (int i = 0; i < 3; ++i) {
        Ex sum = Num(0);
        for (int j = 0; j < 3; ++j)
            sum = Add({sum, Mul(m[static_cast<size_t>(i)]
                                    [static_cast<size_t>(j)],
                                v[static_cast<size_t>(j)])});
        out[static_cast<size_t>(i)] = simplifyStrong(sum);
    }
    return out;
}

Ex crossRatio(const std::vector<Vec2>& p) {
    const Ex dx = Add({p[2].x, Mul(Num(-1), p[0].x)});
    const Ex dy = Add({p[2].y, Mul(Num(-1), p[0].y)});
    bool ok = false;
    const double ddx = geom::realValue(dx, &ok);
    const double ddy = geom::realValue(dy, &ok);
    const bool useX = std::fabs(ddx) >= std::fabs(ddy);
    auto t = [&](size_t i) { return useX ? p[i].x : p[i].y; };
    const Ex t31 = Add({t(2), Mul(Num(-1), t(0))});
    const Ex t32 = Add({t(2), Mul(Num(-1), t(1))});
    const Ex t41 = Add({t(3), Mul(Num(-1), t(0))});
    const Ex t42 = Add({t(3), Mul(Num(-1), t(1))});
    if (geom::isZeroEx(t32) || geom::isZeroEx(t42))
        throw EngineError("geom_bad_data", "cross ratio needs distinct points");
    return simplifyStrong(
        Mul(Mul(t31, Pow(t32, Num(-1))),
            Pow(Mul(t41, Pow(t42, Num(-1))), Num(-1))));
}

bool collinear(const std::vector<Vec2>& p) {
    if (p.size() < 3) return true;
    const Ex dx = Add({p[1].x, Mul(Num(-1), p[0].x)});
    const Ex dy = Add({p[1].y, Mul(Num(-1), p[0].y)});
    for (size_t i = 2; i < p.size(); ++i) {
        const Ex ex = Add({p[i].x, Mul(Num(-1), p[0].x)});
        const Ex ey = Add({p[i].y, Mul(Num(-1), p[0].y)});
        if (!geom::isZeroEx(geom::det2(dx, dy, ex, ey))) return false;
    }
    return true;
}

Result geomProjective2dTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::string mode = req.text("case", "homography");
    if (mode == "duality") {
        // Polarity with respect to a conic: the polar of P is C P and the
        // pole of l is C^{-1} l.  Symmetrising keeps C^T = C, which is what
        // makes polarity preserve incidence.
        auto conic = parseMatrix3(
            req.text("conic", "1, 0, 0, 0, 1, 0, 0, 0, -1"), "conic");
        for (int i = 0; i < 3; ++i) {
            for (int j = i; j < 3; ++j) {
                const Ex s = simplifyStrong(Mul(
                    Num(Rational(1, 2)),
                    Add({conic[static_cast<size_t>(i)][static_cast<size_t>(j)],
                         conic[static_cast<size_t>(j)][static_cast<size_t>(i)]})));
                conic[static_cast<size_t>(i)][static_cast<size_t>(j)] = s;
                conic[static_cast<size_t>(j)][static_cast<size_t>(i)] = s;
            }
        }
        const Ex det = simplifyStrong(geom::det3(conic));
        if (geom::isZeroEx(det)) {
            geom::failCode(r, "geom_bad_matrix", "the conic is singular");
            return r;
        }
        const auto inv = inverse3(conic, det);
        std::array<std::array<Ex, 3>, 3> adj{};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                adj[static_cast<size_t>(i)][static_cast<size_t>(j)] =
                    simplifyStrong(Mul(det, inv[static_cast<size_t>(i)]
                                               [static_cast<size_t>(j)]));
        const Vec2 point = parsePoint(req, "p", "1, 1");
        const std::vector<Ex> lineNumbers =
            parseNumbers(req.text("line", "1, 0, 0"), "line");
        if (lineNumbers.size() != 3) {
            geom::failCode(r, "geom_bad_data",
                           "a line needs three coefficients");
            return r;
        }
        const std::array<Ex, 3> ph{point.x, point.y, Num(1)};
        const std::array<Ex, 3> line{lineNumbers[0], lineNumbers[1],
                                     lineNumbers[2]};
        const std::array<Ex, 3> polar = apply3(conic, ph);
        const std::array<Ex, 3> pole = apply3(inv, line);

        geom::addStep(r, "step.title.geom_projective_duality",
                      Sym("l_P = C P,  P_l = C^{-1} l"),
                      "step.note.geom_projective_duality");

        r.solution = Sym("polar = " +
                         geom::point3Text(polar[0], polar[1], polar[2]));
        r.functions.push_back("case = duality");
        r.functions.push_back("conic = " + mat3Text(conic));
        r.functions.push_back("det_conic = " + toPlain(det));
        r.functions.push_back("dual_conic = " + mat3Text(adj));
        r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
        r.functions.push_back(
            "point_dual_line = " +
            geom::point3Text(ph[0], ph[1], ph[2]));
        r.functions.push_back(
            "line = " + geom::point3Text(line[0], line[1], line[2]));
        r.functions.push_back(
            "line_dual_point = " +
            geom::point3Text(line[0], line[1], line[2]));
        r.functions.push_back(
            "polar = " + geom::point3Text(polar[0], polar[1], polar[2]));
        r.functions.push_back(
            "pole = " + geom::point3Text(pole[0], pole[1], pole[2]));

        const Ex incidence =
            Add({Mul(polar[0], pole[0]), Mul(polar[1], pole[1]),
                 Mul(polar[2], pole[2])});
        const Ex pointLine =
            Add({Mul(line[0], ph[0]), Mul(line[1], ph[1]),
                 Mul(line[2], ph[2])});
        addCheck(r, "check.geom_duality_incidence",
                 geom::isZeroEx(Add({incidence, Mul(Num(-1), pointLine)})), "",
                 "", "(C P) . (C^{-1} l) = P . l");
        bool adjugateOk = true;
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                Ex sum = Num(0);
                for (int k = 0; k < 3; ++k)
                    sum = Add({sum,
                               Mul(adj[static_cast<size_t>(i)]
                                      [static_cast<size_t>(k)],
                                   conic[static_cast<size_t>(k)]
                                        [static_cast<size_t>(j)])});
                const Ex expected =
                    i == j ? det : Num(0);
                if (!geom::isZeroEx(Add({simplifyStrong(sum),
                                         Mul(Num(-1), expected)})))
                    adjugateOk = false;
            }
        }
        addCheck(r, "check.geom_duality_adjugate", adjugateOk, "", "",
                 "C^{*} C = det(C) I");
        addCheck(r, "check.geom_duality_pole",
                 geom::isZeroEx(Add({Mul(conic[0][0], pole[0]),
                                     Mul(conic[0][1], pole[1]),
                                     Mul(conic[0][2], pole[2]),
                                     Mul(Num(-1), line[0])})) &&
                     geom::isZeroEx(Add({Mul(conic[1][0], pole[0]),
                                         Mul(conic[1][1], pole[1]),
                                         Mul(conic[1][2], pole[2]),
                                         Mul(Num(-1), line[1])})) &&
                     geom::isZeroEx(Add({Mul(conic[2][0], pole[0]),
                                         Mul(conic[2][1], pole[1]),
                                         Mul(conic[2][2], pole[2]),
                                         Mul(Num(-1), line[2])})),
                 "", "", "C P_l = l");
        return r;
    }
    if (mode != "homography") {
        geom::failCode(r, "geom_unknown_case", mode);
        return r;
    }
    const std::string givens = req.text("givens", "matrix");
    std::array<std::array<Ex, 3>, 3> h{};
    std::vector<Vec2> givenSrc;
    std::vector<Vec2> givenDst;
    if (givens == "correspondences") {
        givenSrc = parsePoints(req.text("src", "0,0; 1,0; 1,1; 0,1"), "src");
        givenDst = parsePoints(req.text("dst", "0,0; 2,0; 3,2; 0,1"), "dst");
        if (givenSrc.size() != 4 || givenDst.size() != 4) {
            geom::failCode(r, "geom_bad_data",
                           "four source and four target points are required");
            return r;
        }
        if (!homographyFromCorrespondences(givenSrc, givenDst, &h)) {
            geom::failCode(r, "geom_degenerate_correspondence",
                           "the four correspondences do not fix a homography");
            return r;
        }
    } else if (givens == "matrix") {
        h = parseMatrix3(req.text("h", "1, 0, 0, 0, 1, 0, 1, 0, 1"), "h");
    } else {
        geom::failCode(r, "geom_bad_data",
                       "givens must be matrix or correspondences");
        return r;
    }
    const Ex det = simplifyStrong(geom::det3(h));
    if (geom::isZeroEx(det)) {
        geom::failCode(r, "geom_bad_matrix", "the homography is singular");
        return r;
    }
    const auto inv = inverse3(h, det);
    const Vec2 point = parsePoint(req, "p", "0, 1");
    const std::vector<Ex> lineNumbers =
        parseNumbers(req.text("line", "1, 0, 0"), "line");
    if (lineNumbers.size() != 3) {
        geom::failCode(r, "geom_bad_data", "a line needs three coefficients");
        return r;
    }
    const Ex la = lineNumbers[0], lb = lineNumbers[1], lc = lineNumbers[2];

    geom::addStep(r, "step.title.geom_projective_homography",
                  Sym("P' = H P, l' = H^{-T} l"),
                  "step.note.geom_projective_homography");
    geom::addStep(r, "step.title.geom_projective_cross_ratio",
                  Sym("(P1,P2;P3,P4) = ((t3-t1)/(t3-t2))/((t4-t1)/(t4-t2))"),
                  "step.note.geom_projective_cross_ratio");

    const std::array<Ex, 3> ph{point.x, point.y, Num(1)};
    const std::array<Ex, 3> imageH = apply3(h, ph);
    bool pointFinite = !geom::isZeroEx(imageH[2]);
    Ex imageX = Num(0), imageY = Num(0);
    if (pointFinite) {
        imageX = simplifyStrong(Mul(imageH[0], Pow(imageH[2], Num(-1))));
        imageY = simplifyStrong(Mul(imageH[1], Pow(imageH[2], Num(-1))));
    } else {
        r.warnings.push_back("warning.geom_point_at_infinity");
    }

    // l' = H^{-T} l: multiply the transpose of the inverse by the line.
    const std::array<Ex, 3> line{la, lb, lc};
    std::array<Ex, 3> lineImage{};
    for (int i = 0; i < 3; ++i) {
        Ex sum = Num(0);
        for (int j = 0; j < 3; ++j)
            sum = Add({sum, Mul(inv[static_cast<size_t>(j)]
                                   [static_cast<size_t>(i)],
                               line[static_cast<size_t>(j)])});
        lineImage[static_cast<size_t>(i)] = simplifyStrong(sum);
    }

    const Ex incidenceBefore =
        Add({Mul(la, point.x), Mul(lb, point.y), lc});
    const bool onLine = geom::isZeroEx(incidenceBefore);
    Ex incidenceAfter = Num(0);
    if (pointFinite)
        incidenceAfter = Add({Mul(lineImage[0], imageX),
                              Mul(lineImage[1], imageY), lineImage[2]});
    const bool incidenceOk =
        pointFinite ? geom::isZeroEx(incidenceAfter) == onLine : true;

    // Cross ratio of four collinear points, and its image under H.
    const std::vector<Vec2> points =
        parsePoints(req.text("points", "0,0; 1,0; 2,0; 4,0"), "points");
    if (points.size() != 4) {
        geom::failCode(r, "geom_bad_data",
                       "the cross ratio needs exactly four points");
        return r;
    }
    if (!collinear(points)) {
        geom::failCode(r, "geom_bad_data",
                       "the cross-ratio points must be collinear");
        return r;
    }
    const Ex ratio = crossRatio(points);
    std::vector<Vec2> images;
    bool imagesFinite = true;
    for (const Vec2& p : points) {
        const std::array<Ex, 3> q =
            apply3(h, {p.x, p.y, Num(1)});
        if (geom::isZeroEx(q[2])) {
            imagesFinite = false;
            break;
        }
        images.push_back(
            {simplifyStrong(Mul(q[0], Pow(q[2], Num(-1)))),
             simplifyStrong(Mul(q[1], Pow(q[2], Num(-1))))});
    }
    Ex ratioImage = Num(0);
    bool ratioInvariant = true;
    if (imagesFinite) {
        if (!collinear(images)) {
            ratioInvariant = false;
        } else {
            ratioImage = crossRatio(images);
            ratioInvariant =
                geom::isZeroEx(Add({ratio, Mul(Num(-1), ratioImage)}));
        }
    } else {
        r.warnings.push_back("warning.geom_point_at_infinity");
        ratioInvariant = false;
    }

    r.solution = Sym("point_image = " +
                     (pointFinite ? geom::point2Text(imageX, imageY)
                                  : std::string("at infinity")));
    r.functions.push_back("givens = " + givens);
    r.functions.push_back("H = " + mat3Text(h));
    r.functions.push_back("det = " + toPlain(det));
    r.functions.push_back("inverse = " + mat3Text(inv));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back(
        "point_h = " + geom::point3Text(ph[0], ph[1], ph[2]));
    r.functions.push_back("point_image = " +
                          (pointFinite
                               ? geom::point2Text(imageX, imageY)
                               : std::string("at infinity")));
    r.functions.push_back(
        "point_image_h = " + geom::point3Text(imageH[0], imageH[1],
                                              imageH[2]));
    r.functions.push_back("line = " + geom::line2Text(la, lb, lc));
    r.functions.push_back(
        "line_image = " + geom::line2Text(lineImage[0], lineImage[1],
                                          lineImage[2]));
    r.functions.push_back("incidence = " +
                          std::string(onLine ? "on the line" : "off the line"));
    r.functions.push_back("cross_ratio = " + toPlain(ratio));
    if (imagesFinite)
        r.functions.push_back("cross_ratio_image = " + toPlain(ratioImage));
    else
        r.functions.push_back("cross_ratio_image = at infinity");

    // An independent line check: two points of l must map onto l'.
    bool lineOk = true;
    auto onImageLine = [&](const Vec2& q) {
        const std::array<Ex, 3> hq = apply3(h, {q.x, q.y, Num(1)});
        if (geom::isZeroEx(hq[2])) return true;
        const Ex qx = Mul(hq[0], Pow(hq[2], Num(-1)));
        const Ex qy = Mul(hq[1], Pow(hq[2], Num(-1)));
        return geom::isZeroEx(Add({Mul(lineImage[0], qx),
                                   Mul(lineImage[1], qy), lineImage[2]}));
    };
    if (!geom::isZeroEx(la)) {
        lineOk = lineOk && onImageLine(
                                {Mul(Num(-1), Mul(lc, Pow(la, Num(-1)))),
                                 Num(0)});
        lineOk = lineOk && onImageLine(
                                {Mul(Add({Mul(Num(-1), lb), Mul(Num(-1), lc)}),
                                     Pow(la, Num(-1))),
                                 Num(1)});
    } else if (!geom::isZeroEx(lb)) {
        lineOk = lineOk && onImageLine(
                                {Num(0),
                                 Mul(Num(-1), Mul(lc, Pow(lb, Num(-1))))});
        lineOk = lineOk && onImageLine(
                                {Num(1),
                                 Mul(Add({Mul(Num(-1), la), Mul(Num(-1), lc)}),
                                     Pow(lb, Num(-1)))});
    } else {
        // The line at infinity has no finite points, so the two-point test is
        // vacuous; the image is still computed by H^{-T} l.
        lineOk = true;
    }

    addCheck(r, "check.geom_projective_inverse",
             matrixIsIdentity(h, inv), "", "", "H H^{-1} = I");
    addCheck(r, "check.geom_projective_incidence", incidenceOk, "", "",
             "P on l iff P' on l'");
    addCheck(r, "check.geom_projective_line", lineOk, "", "",
             "images of two points of l lie on l'");
    if (imagesFinite)
        addCheck(r, "check.geom_projective_cross_ratio", ratioInvariant, "",
                 "", "(P1,P2;P3,P4) = (P1',P2';P3',P4')");
    if (givens == "correspondences") {
        bool correspondenceOk = true;
        for (size_t k = 0; k < 4; ++k) {
            const std::array<Ex, 3> q = apply3(
                h, {givenSrc[k].x, givenSrc[k].y, Num(1)});
            const Ex dx = Add({q[0], Mul(Num(-1), Mul(givenDst[k].x, q[2]))});
            const Ex dy = Add({q[1], Mul(Num(-1), Mul(givenDst[k].y, q[2]))});
            if (!geom::isZeroEx(dx) || !geom::isZeroEx(dy)) {
                correspondenceOk = false;
                break;
            }
        }
        addCheck(r, "check.geom_projective_correspondence",
                 correspondenceOk, "", "", "H P_i ~ Q_i for i = 1..4");
    }
    return r;
}

// ---------------------------------------------------------------- barycentric

Result geomBarycentricTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const Vec2 a = parsePoint(req, "a", "0, 0");
    const Vec2 b = parsePoint(req, "b", "1, 0");
    const Vec2 c = parsePoint(req, "c", "0, 1");
    const Ex area2 = simplifyStrong(
        geom::det2(Add({b.x, Mul(Num(-1), a.x)}), Add({b.y, Mul(Num(-1), a.y)}),
             Add({c.x, Mul(Num(-1), a.x)}), Add({c.y, Mul(Num(-1), a.y)})));
    if (geom::isZeroEx(area2)) {
        geom::failCode(r, "geom_degenerate_triangle",
                       geom::point2Text(a.x, a.y));
        return r;
    }

    // Side lengths opposite A, B and C.  Trilinear coordinates are the
    // barycentric coordinates divided by these lengths.
    const Ex sideA = simplifyStrong(Sqrt(Add({geom::sq(Add({c.x, Mul(Num(-1), b.x)})),
                                              geom::sq(Add({c.y, Mul(Num(-1), b.y)}))})));
    const Ex sideB = simplifyStrong(Sqrt(Add({geom::sq(Add({a.x, Mul(Num(-1), c.x)})),
                                              geom::sq(Add({a.y, Mul(Num(-1), c.y)}))})));
    const Ex sideC = simplifyStrong(Sqrt(Add({geom::sq(Add({b.x, Mul(Num(-1), a.x)})),
                                              geom::sq(Add({b.y, Mul(Num(-1), a.y)}))})));

    const std::string mode = req.text("case", "point");
    Ex alpha = Num(0), beta = Num(0), gamma = Num(0);
    Vec2 point{Num(0), Num(0)};
    if (mode == "trilinear") {
        const std::vector<Ex> tri =
            parseNumbers(req.text("tri", "1, 1, 1"), "tri");
        if (tri.size() != 3) {
            geom::failCode(r, "geom_bad_data",
                           "three trilinear coordinates are required");
            return r;
        }
        const Ex scale = simplifyStrong(
            Add({Mul(sideA, tri[0]), Mul(sideB, tri[1]), Mul(sideC, tri[2])}));
        if (geom::isZeroEx(scale)) {
            geom::failCode(r, "geom_bad_data",
                           "the trilinear coordinates do not give a finite point");
            return r;
        }
        alpha = simplifyStrong(Mul(sideA, tri[0], Pow(scale, Num(-1))));
        beta = simplifyStrong(Mul(sideB, tri[1], Pow(scale, Num(-1))));
        gamma = simplifyStrong(Mul(sideC, tri[2], Pow(scale, Num(-1))));
        point = {simplifyStrong(Add({Mul(alpha, a.x), Mul(beta, b.x),
                                     Mul(gamma, c.x)})),
                 simplifyStrong(Add({Mul(alpha, a.y), Mul(beta, b.y),
                                     Mul(gamma, c.y)}))};
    } else if (mode == "weights") {
        const std::vector<Ex> w =
            parseNumbers(req.text("weights", "1/3, 1/3, 1/3"), "weights");
        if (w.size() != 3) {
            geom::failCode(r, "geom_bad_data",
                           "three barycentric weights are required");
            return r;
        }
        Ex sum = Add({w[0], w[1], w[2]});
        if (geom::isZeroEx(sum)) {
            geom::failCode(r, "geom_bad_data",
                           "the barycentric weights cannot all vanish");
            return r;
        }
        if (!geom::isZeroEx(Add({sum, Num(-1)}))) {
            r.warnings.push_back("warning.geom_weights_normalized");
            const Ex inv = Pow(sum, Num(-1));
            alpha = simplifyStrong(Mul(w[0], inv));
            beta = simplifyStrong(Mul(w[1], inv));
            gamma = simplifyStrong(Mul(w[2], inv));
        } else {
            alpha = w[0];
            beta = w[1];
            gamma = w[2];
        }
        point = {simplifyStrong(Add({Mul(alpha, a.x), Mul(beta, b.x),
                                     Mul(gamma, c.x)})),
                 simplifyStrong(Add({Mul(alpha, a.y), Mul(beta, b.y),
                                     Mul(gamma, c.y)}))};
    } else if (mode == "point") {
        point = parsePoint(req, "p", "1/4, 1/4");
        const geom::Solve2Result s = geom::solve2x2(
            Add({b.x, Mul(Num(-1), a.x)}), Add({c.x, Mul(Num(-1), a.x)}),
            Add({point.x, Mul(Num(-1), a.x)}),
            Add({b.y, Mul(Num(-1), a.y)}), Add({c.y, Mul(Num(-1), a.y)}),
            Add({point.y, Mul(Num(-1), a.y)}));
        if (!s.unique) {
            geom::failCode(r, "geom_degenerate_triangle",
                           geom::point2Text(a.x, a.y));
            return r;
        }
        beta = s.x;
        gamma = s.y;
        alpha = simplifyStrong(Add({Num(1), Mul(Num(-1), beta),
                                    Mul(Num(-1), gamma)}));
    } else {
        geom::failCode(r, "geom_unknown_case", mode);
        return r;
    }

    geom::addStep(r, "step.title.geom_barycentric_solve",
                  Sym("P = alpha A + beta B + gamma C, alpha + beta + gamma = 1"),
                  "step.note.geom_barycentric_solve");
    geom::addStep(r, "step.title.geom_barycentric_areas",
                  Sym("alpha = [PBC]/[ABC], beta = [PCA]/[ABC], "
                      "gamma = [PAB]/[ABC]"),
                  "step.note.geom_barycentric_areas");

    const Ex areaPbc = simplifyStrong(
        geom::det2(Add({b.x, Mul(Num(-1), point.x)}),
             Add({b.y, Mul(Num(-1), point.y)}),
             Add({c.x, Mul(Num(-1), point.x)}),
             Add({c.y, Mul(Num(-1), point.y)})));
    const Ex areaPca = simplifyStrong(
        geom::det2(Add({c.x, Mul(Num(-1), point.x)}),
             Add({c.y, Mul(Num(-1), point.y)}),
             Add({a.x, Mul(Num(-1), point.x)}),
             Add({a.y, Mul(Num(-1), point.y)})));
    const Ex areaPab = simplifyStrong(
        geom::det2(Add({a.x, Mul(Num(-1), point.x)}),
             Add({a.y, Mul(Num(-1), point.y)}),
             Add({b.x, Mul(Num(-1), point.x)}),
             Add({b.y, Mul(Num(-1), point.y)})));

    bool okA = false, okB = false, okG = false;
    const double da = geom::realValue(alpha, &okA);
    const double db = geom::realValue(beta, &okB);
    const double dg = geom::realValue(gamma, &okG);
    const double eps = 1e-9;
    std::string classification = "outside";
    if (okA && okB && okG) {
        if (da > eps && db > eps && dg > eps)
            classification = "inside";
        else if (std::fabs(da) <= eps && db >= -eps && dg >= -eps)
            classification = "on edge BC";
        else if (std::fabs(db) <= eps && da >= -eps && dg >= -eps)
            classification = "on edge CA";
        else if (std::fabs(dg) <= eps && da >= -eps && db >= -eps)
            classification = "on edge AB";
        else if (std::fabs(da) <= eps || std::fabs(db) <= eps ||
                 std::fabs(dg) <= eps)
            classification = "on an edge line";
    }

    r.solution = Sym("alpha = " + toPlain(alpha) + ", beta = " +
                     toPlain(beta) + ", gamma = " + toPlain(gamma));
    const Ex triX = simplifyStrong(Mul(alpha, Pow(sideA, Num(-1))));
    const Ex triY = simplifyStrong(Mul(beta, Pow(sideB, Num(-1))));
    const Ex triZ = simplifyStrong(Mul(gamma, Pow(sideC, Num(-1))));
    r.functions.push_back("case = " + mode);
    r.functions.push_back("side_a = " + toPlain(sideA));
    r.functions.push_back("side_b = " + toPlain(sideB));
    r.functions.push_back("side_c = " + toPlain(sideC));
    r.functions.push_back("alpha = " + toPlain(alpha));
    r.functions.push_back("beta = " + toPlain(beta));
    r.functions.push_back("gamma = " + toPlain(gamma));
    r.functions.push_back("trilinear = (" + toPlain(triX) + " : " +
                          toPlain(triY) + " : " + toPlain(triZ) + ")");
    r.functions.push_back(
        "sum = " + toPlain(simplifyStrong(Add({alpha, beta, gamma}))));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back("class = " + classification);
    r.functions.push_back("area_abc = " + toPlain(simplifyStrong(
                                                Mul(Num(Rational(1, 2)),
                                                    area2))));
    r.functions.push_back("area_pbc = " + toPlain(simplifyStrong(
                                                Mul(Num(Rational(1, 2)),
                                                    areaPbc))));
    r.functions.push_back("area_pca = " + toPlain(simplifyStrong(
                                                Mul(Num(Rational(1, 2)),
                                                    areaPca))));
    r.functions.push_back("area_pab = " + toPlain(simplifyStrong(
                                                Mul(Num(Rational(1, 2)),
                                                    areaPab))));

    addCheck(r, "check.geom_barycentric_sum",
             geom::isZeroEx(Add({alpha, beta, gamma, Num(-1)})), "", "",
             "alpha + beta + gamma = 1");
    addCheck(r, "check.geom_barycentric_reconstruct",
             geom::isZeroEx(Add({Mul(alpha, a.x), Mul(beta, b.x),
                                 Mul(gamma, c.x),
                                 Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({Mul(alpha, a.y), Mul(beta, b.y),
                                     Mul(gamma, c.y),
                                     Mul(Num(-1), point.y)})),
             "", "", "alpha A + beta B + gamma C = P");
    addCheck(r, "check.geom_barycentric_areas",
             geom::isZeroEx(Add({alpha, Mul(Num(-1), Mul(areaPbc,
                                                          Pow(area2, Num(-1))))})) &&
                 geom::isZeroEx(Add({beta, Mul(Num(-1), Mul(areaPca,
                                                           Pow(area2, Num(-1))))})) &&
                 geom::isZeroEx(Add({gamma, Mul(Num(-1), Mul(areaPab,
                                                            Pow(area2, Num(-1))))})),
             "", "", "alpha = [PBC]/[ABC], beta = [PCA]/[ABC], "
                     "gamma = [PAB]/[ABC]");
    addCheck(r, "check.geom_trilinear_relation",
             geom::isZeroEx(Add({Mul(sideA, triX), Mul(Num(-1), alpha)})) &&
                 geom::isZeroEx(Add({Mul(sideB, triY), Mul(Num(-1), beta)})) &&
                 geom::isZeroEx(Add({Mul(sideC, triZ), Mul(Num(-1), gamma)})),
             "", "", "alpha = a x, beta = b y, gamma = c z");
    addCheck(r, "check.geom_trilinear_normalized",
             geom::isZeroEx(Add({Mul(sideA, triX), Mul(sideB, triY),
                                 Mul(sideC, triZ), Num(-1)})),
             "", "", "a x + b y + c z = 1");
    return r;
}

// ---------------------------------------------------------------- resultant

std::vector<Ex> trimPoly(std::vector<Ex> p) {
    while (!p.empty() && geom::isZeroEx(p.back())) p.pop_back();
    return p;
}

std::vector<Ex> polyRemainder(const std::vector<Ex>& a,
                              const std::vector<Ex>& b) {
    std::vector<Ex> rem = a;
    const size_t db = b.size() - 1;
    while (rem.size() >= b.size() && !rem.empty()) {
        const size_t shift = rem.size() - b.size();
        const Ex factor = simplifyStrong(
            Mul(rem.back(), Pow(b.back(), Num(-1))));
        for (size_t i = 0; i <= db; ++i) {
            rem[shift + i] = simplifyStrong(
                Add({rem[shift + i],
                     Mul(Num(-1), Mul(factor, b[i]))}));
        }
        rem = trimPoly(rem);
    }
    return rem;
}

std::vector<Ex> polyGcd(std::vector<Ex> a, std::vector<Ex> b) {
    a = trimPoly(a);
    b = trimPoly(b);
    while (!b.empty()) {
        std::vector<Ex> rem = polyRemainder(a, b);
        a = b;
        b = rem;
    }
    if (a.empty()) return a;
    const Ex lead = a.back();
    for (Ex& c : a) c = simplifyStrong(Mul(c, Pow(lead, Num(-1))));
    return a;
}

bool numericPoly(const std::vector<Ex>& p) {
    for (const Ex& c : p)
        if (!c->isNum()) return false;
    return true;
}

std::vector<std::vector<Ex>> sylvesterMatrix(const std::vector<Ex>& p,
                                             const std::vector<Ex>& q) {
    const size_t m = p.size() - 1;
    const size_t n = q.size() - 1;
    std::vector<std::vector<Ex>> s(m + n,
                                   std::vector<Ex>(m + n, Num(0)));
    for (size_t row = 0; row < n; ++row) {
        for (size_t i = 0; i <= m; ++i)
            s[row][row + i] = p[m - i];
    }
    for (size_t row = 0; row < m; ++row) {
        for (size_t i = 0; i <= n; ++i)
            s[n + row][row + i] = q[n - i];
    }
    return s;
}

Ex polyToExpr(const std::vector<Ex>& p, const std::string& var) {
    Ex out = Num(0);
    for (size_t i = 0; i < p.size(); ++i)
        out = Add({out, Mul(p[i], Pow(Sym(var), Num(i)))});
    return out;
}

std::string polyText(const std::vector<Ex>& p, const std::string& var) {
    std::vector<std::pair<Ex, std::string>> terms;
    for (size_t i = 0; i < p.size(); ++i) {
        if (geom::isZeroEx(p[i])) continue;
        std::string body;
        if (i == 1)
            body = var;
        else if (i > 1)
            body = var + "^" + std::to_string(i);
        terms.push_back({p[i], body});
    }
    return geom::sumTerms(terms);
}

Result geomResultantElimTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::string mode = req.text("case", "resultant");
    if (mode == "implicitize") {
        const std::string param = req.text("param", "t");
        const std::string xText = req.text("x_expr", "t");
        const std::string yText = req.text("y_expr", "t^2");
        Ex xExpr = simplify(expand(parseExpr(xText)));
        Ex yExpr = simplify(expand(parseExpr(yText)));
        if (!xExpr || !yExpr) {
            geom::failCode(r, "geom_bad_polynomial", xText + "; " + yText);
            return r;
        }
        const Ex xSym = Sym("x");
        const Ex ySym = Sym("y");
        Ex px = simplify(expand(Add({xSym, Mul(Num(-1), xExpr)})));
        Ex py = simplify(expand(Add({ySym, Mul(Num(-1), yExpr)})));
        std::vector<Ex> cp, cq;
        if (!polyCoeffs(px, param, cp) || !polyCoeffs(py, param, cq)) {
            geom::failCode(r, "geom_bad_polynomial",
                           "the parametrisation must be polynomial in " +
                               param);
            return r;
        }
        cp = trimPoly(cp);
        cq = trimPoly(cq);
        if (cp.empty() || cq.empty()) {
            geom::failCode(r, "geom_bad_polynomial",
                           "a zero parametric component has no implicit form");
            return r;
        }
        const int m = static_cast<int>(cp.size()) - 1;
        const int n = static_cast<int>(cq.size()) - 1;
        Ex implicit = Num(0);
        if (m == 0 || n == 0) {
            // A constant component fixes a line (or a point), so the
            // resultant is the constant factor or zero.
            if (m == 0 && n == 0)
                implicit = geom::isZeroEx(cp[0]) || geom::isZeroEx(cq[0])
                               ? Num(0)
                               : Num(1);
            else if (m == 0)
                implicit = geom::isZeroEx(cp[0])
                               ? Num(0)
                               : simplifyStrong(Pow(cp[0], Num(n)));
            else
                implicit = geom::isZeroEx(cq[0])
                               ? Num(0)
                               : simplifyStrong(Pow(cq[0], Num(m)));
        } else {
            implicit = simplifyStrong(detEx(sylvesterMatrix(cp, cq)));
        }
        implicit = simplifyStrong(expand(implicit));
        geom::addStep(r, "step.title.geom_implicitize",
                      Sym("Res_t(x - x(t), y - y(t)) = F(x, y)"),
                      "step.note.geom_implicitize");
        r.solution = Sym("implicit = " + toPlain(implicit) + " = 0");
        r.functions.push_back("case = implicitize");
        r.functions.push_back("param = " + param);
        r.functions.push_back("x_expr = " + toPlain(xExpr));
        r.functions.push_back("y_expr = " + toPlain(yExpr));
        r.functions.push_back("degree_x = " + std::to_string(m));
        r.functions.push_back("degree_y = " + std::to_string(n));
        r.functions.push_back("implicit = " + toPlain(implicit));
        bool vanishes = true;
        for (const Ex& sample : {Num(0), Num(1), Num(-1), Num(2)}) {
            Ex value = substitute(implicit, "x", xExpr);
            value = substitute(value, "y", yExpr);
            value = substitute(value, param, sample);
            if (!geom::isZeroEx(simplifyStrong(expand(value)))) {
                vanishes = false;
                break;
            }
        }
        addCheck(r, "check.geom_implicitize_vanishing", vanishes, "", "",
                 "F(x(t), y(t)) = 0 for every t");
        if (geom::isZeroEx(implicit))
            r.warnings.push_back("warning.geom_implicitize_degenerate");
        return r;
    }
    if (mode != "resultant") {
        geom::failCode(r, "geom_unknown_case", mode);
        return r;
    }
    const std::string var = req.text("var", "x");
    const std::string pText = req.text("p", "x^2 - 1");
    const std::string qText = req.text("q", "x - 2");
    Ex p = simplify(expand(parseExpr(pText)));
    Ex q = simplify(expand(parseExpr(qText)));
    if (!p || !q) {
        geom::failCode(r, "geom_bad_polynomial", pText + "; " + qText);
        return r;
    }
    std::vector<Ex> cp, cq;
    if (!polyCoeffs(p, var, cp) || !polyCoeffs(q, var, cq)) {
        geom::failCode(r, "geom_bad_polynomial", pText + "; " + qText);
        return r;
    }
    cp = trimPoly(cp);
    cq = trimPoly(cq);
    const int m = static_cast<int>(cp.size()) - 1;
    const int n = static_cast<int>(cq.size()) - 1;
    if (cp.empty() || cq.empty()) {
        r.solution = Sym("resultant = 0");
        r.functions.push_back("p = " + toPlain(p));
        r.functions.push_back("q = " + toPlain(q));
        r.functions.push_back("degree_p = " + std::to_string(m));
        r.functions.push_back("degree_q = " + std::to_string(n));
        r.functions.push_back("sylvester = []");
        r.functions.push_back("resultant = 0");
        r.functions.push_back("gcd = 0");
        addCheck(r, "check.geom_resultant_zero", true, "", "",
                 "a zero polynomial gives resultant zero");
        return r;
    }

    geom::addStep(r, "step.title.geom_resultant_sylvester",
                  Sym("Res(p, q) = det(Sylvester(p, q))"),
                  "step.note.geom_resultant_sylvester");
    geom::addStep(r, "step.title.geom_resultant_elimination",
                  Sym("Res(p, q) = 0 iff p and q share a root"),
                  "step.note.geom_resultant_elimination");

    Ex resultant = Num(0);
    std::string sylvester = "[]";
    if (m == 0 || n == 0) {
        if (m == 0 && n == 0)
            resultant = geom::isZeroEx(cp[0]) || geom::isZeroEx(cq[0])
                            ? Num(0)
                            : Num(1);
        else if (m == 0)
            resultant = geom::isZeroEx(cp[0])
                            ? Num(0)
                            : simplifyStrong(Pow(cp[0], Num(n)));
        else
            resultant = geom::isZeroEx(cq[0])
                            ? Num(0)
                            : simplifyStrong(Pow(cq[0], Num(m)));
    } else {
        const auto s = sylvesterMatrix(cp, cq);
        resultant = detEx(s);
        sylvester = "[[";
        for (size_t i = 0; i < s.size(); ++i) {
            if (i) sylvester += "], [";
            for (size_t j = 0; j < s[i].size(); ++j) {
                if (j) sylvester += ", ";
                sylvester += toPlain(s[i][j]);
            }
        }
        sylvester += "]]";
    }

    const bool numeric = numericPoly(cp) && numericPoly(cq);
    std::vector<Ex> gcd;
    std::string gcdText = "1";
    std::string rootsText;
    if (numeric) {
        gcd = polyGcd(cp, cq);
        if (gcd.size() > 1) {
            gcdText = polyText(gcd, var);
            const std::vector<Ex> roots = solvePoly(
                polyToExpr(gcd, var), var,
                std::min<int>(4, static_cast<int>(gcd.size()) - 1));
            for (size_t i = 0; i < roots.size(); ++i) {
                if (i) rootsText += ", ";
                rootsText += toPlain(roots[i]);
            }
        }
    }

    r.solution = Sym("resultant = " + toPlain(resultant));
    r.functions.push_back("p = " + toPlain(p));
    r.functions.push_back("q = " + toPlain(q));
    r.functions.push_back("degree_p = " + std::to_string(m));
    r.functions.push_back("degree_q = " + std::to_string(n));
    r.functions.push_back("sylvester = " + sylvester);
    r.functions.push_back("resultant = " + toPlain(resultant));
    r.functions.push_back("gcd = " + gcdText);
    if (!rootsText.empty())
        r.functions.push_back("common_roots = " + rootsText);

    // Anti-symmetry: Res(q, p) = (-1)^{mn} Res(p, q).
    Ex swapped = Num(0);
    if (m > 0 && n > 0) {
        swapped = detEx(sylvesterMatrix(cq, cp));
    } else if (m == 0 && n == 0) {
        swapped = resultant;
    } else if (m == 0) {
        swapped = simplifyStrong(Pow(cp[0], Num(n)));
    } else {
        swapped = simplifyStrong(Pow(cq[0], Num(m)));
    }
    const Ex sign = ((m * n) % 2 == 0) ? Num(1) : Num(-1);
    addCheck(r, "check.geom_resultant_antisymmetry",
             geom::isZeroEx(Add({swapped, Mul(Num(-1), Mul(sign, resultant))})),
             "", "", "Res(q, p) = (-1)^{mn} Res(p, q)");

    if (numeric) {
        const bool zero = geom::isZeroEx(resultant);
        const bool shared = gcd.size() > 1;
        addCheck(r, "check.geom_resultant_gcd", zero == shared, "", "",
                 "Res(p, q) = 0 iff gcd(p, q) is non-constant");
    }

    // Independent product formula when the roots are available.
    if (numeric && m >= 1 && m <= 4) {
        const std::vector<Ex> roots = solvePoly(polyToExpr(cp, var), var, 4);
        if (static_cast<int>(roots.size()) == m) {
            Ex product = simplifyStrong(Pow(cp[m], Num(n)));
            for (const Ex& root : roots) {
                Ex value = Num(0);
                for (size_t i = 0; i < cq.size(); ++i)
                    value = Add({value, Mul(cq[i], Pow(root, Num(i)))});
                product = simplifyStrong(Mul(product, value));
            }
            addCheck(r, "check.geom_resultant_product",
                     geom::isZeroEx(Add({resultant, Mul(Num(-1), product)})),
                     "", "", "Res(p, q) = lead(p)^n prod q(root_i)");
        }
    }
    return r;
}

// ---------------------------------------------------------------- Bezier

long long binomial(int n, int k) {
    if (k < 0 || k > n) return 0;
    if (k > n - k) k = n - k;
    long long result = 1;
    for (int i = 1; i <= k; ++i) result = result * (n - k + i) / i;
    return result;
}

Ex bernstein(int n, int i, const Ex& t) {
    return Mul(Num(binomial(n, i)), Pow(t, Num(i)),
               Pow(Add({Num(1), Mul(Num(-1), t)}), Num(n - i)));
}

Vec2 bezierPoint(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    Vec2 out{Num(0), Num(0)};
    for (int i = 0; i <= n; ++i) {
        const Ex b = simplifyStrong(bernstein(n, i, t));
        out.x = Add({out.x, Mul(b, points[static_cast<size_t>(i)].x)});
        out.y = Add({out.y, Mul(b, points[static_cast<size_t>(i)].y)});
    }
    return {simplifyStrong(out.x), simplifyStrong(out.y)};
}

std::vector<Vec2> bezierDerivativeControl(const std::vector<Vec2>& points) {
    const int n = static_cast<int>(points.size()) - 1;
    std::vector<Vec2> out;
    for (int i = 0; i < n; ++i) {
        out.push_back({Add({points[static_cast<size_t>(i + 1)].x,
                            Mul(Num(-1), points[static_cast<size_t>(i)].x)}),
                       Add({points[static_cast<size_t>(i + 1)].y,
                            Mul(Num(-1), points[static_cast<size_t>(i)].y)})});
    }
    return out;
}

Vec2 bezierDerivative(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    const std::vector<Vec2> d = bezierDerivativeControl(points);
    Vec2 out{Num(0), Num(0)};
    for (size_t i = 0; i < d.size(); ++i) {
        const Ex b =
            simplifyStrong(bernstein(static_cast<int>(d.size()) - 1,
                                     static_cast<int>(i), t));
        out.x = Add({out.x, Mul(b, d[i].x)});
        out.y = Add({out.y, Mul(b, d[i].y)});
    }
    return {simplifyStrong(Mul(Num(n), out.x)),
            simplifyStrong(Mul(Num(n), out.y))};
}

Vec2 bezierSecondDerivative(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    if (n < 2) return {Num(0), Num(0)};
    std::vector<Vec2> d;
    for (int i = 0; i < n - 1; ++i) {
        d.push_back(
            {Add({points[static_cast<size_t>(i + 2)].x,
                  Mul(Num(-2), points[static_cast<size_t>(i + 1)].x),
                  points[static_cast<size_t>(i)].x}),
             Add({points[static_cast<size_t>(i + 2)].y,
                  Mul(Num(-2), points[static_cast<size_t>(i + 1)].y),
                  points[static_cast<size_t>(i)].y})});
    }
    Vec2 out{Num(0), Num(0)};
    for (size_t i = 0; i < d.size(); ++i) {
        const Ex b =
            simplifyStrong(bernstein(static_cast<int>(d.size()) - 1,
                                     static_cast<int>(i), t));
        out.x = Add({out.x, Mul(b, d[i].x)});
        out.y = Add({out.y, Mul(b, d[i].y)});
    }
    const Ex scale = Num(n * (n - 1));
    return {simplifyStrong(Mul(scale, out.x)),
            simplifyStrong(Mul(scale, out.y))};
}

// Signed curvature of a plane curve: kappa = (x' y'' - y' x'') / |r'|^3.
// A vanishing tangent leaves it undefined rather than dividing by zero.
Ex signedCurvature(const Vec2& d, const Vec2& dd, bool* ok) {
    const Ex speed2 = simplifyStrong(Add({geom::sq(d.x), geom::sq(d.y)}));
    if (geom::isZeroEx(speed2)) {
        *ok = false;
        return Num(0);
    }
    const Ex numerator = simplifyStrong(
        Add({Mul(d.x, dd.y), Mul(Num(-1), Mul(d.y, dd.x))}));
    const Ex denominator = simplifyStrong(Mul(Sqrt(speed2), speed2));
    *ok = true;
    return simplifyStrong(Mul(numerator, Pow(denominator, Num(-1))));
}

std::pair<std::vector<Vec2>, std::vector<Vec2>> deCasteljauSplit(
    const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    std::vector<std::vector<Vec2>> levels;
    levels.push_back(points);
    for (int level = 1; level <= n; ++level) {
        std::vector<Vec2> next;
        for (int i = 0; i <= n - level; ++i) {
            const Vec2& p = levels[static_cast<size_t>(level - 1)]
                                  [static_cast<size_t>(i)];
            const Vec2& q = levels[static_cast<size_t>(level - 1)]
                                  [static_cast<size_t>(i + 1)];
            next.push_back(
                {simplifyStrong(Add({Mul(Add({Num(1), Mul(Num(-1), t)}), p.x),
                                     Mul(t, q.x)})),
                 simplifyStrong(Add({Mul(Add({Num(1), Mul(Num(-1), t)}), p.y),
                                     Mul(t, q.y)}))});
        }
        levels.push_back(next);
    }
    std::vector<Vec2> left, right;
    for (int level = 0; level <= n; ++level)
        left.push_back(levels[static_cast<size_t>(level)][0]);
    for (int level = n; level >= 0; --level)
        right.push_back(levels[static_cast<size_t>(level)]
                              [static_cast<size_t>(n - level)]);
    return {left, right};
}

double bezierSpeed(const std::vector<Vec2>& derivative, double t) {
    bool ok = true;
    const Ex ts = Num(Rational::fromDouble(t));
    Ex dx = Num(0), dy = Num(0);
    const int n = static_cast<int>(derivative.size()) - 1;
    for (int i = 0; i <= n; ++i) {
        const Ex b = simplifyStrong(bernstein(n, i, ts));
        dx = Add({dx, Mul(b, derivative[static_cast<size_t>(i)].x)});
        dy = Add({dy, Mul(b, derivative[static_cast<size_t>(i)].y)});
    }
    const double vx = geom::realValue(dx, &ok);
    const double vy = geom::realValue(dy, &ok);
    if (!ok || !std::isfinite(vx) || !std::isfinite(vy)) return NAN;
    // The difference polygon is the derivative divided by the curve degree.
    return static_cast<double>(derivative.size()) * std::hypot(vx, vy);
}

double simpson(const std::vector<Vec2>& derivative, double a, double b,
               double eps, int depth) {
    const double c = (a + b) / 2.0;
    const double fa = bezierSpeed(derivative, a);
    const double fb = bezierSpeed(derivative, b);
    const double fc = bezierSpeed(derivative, c);
    if (!std::isfinite(fa) || !std::isfinite(fb) || !std::isfinite(fc))
        return NAN;
    const double whole = (b - a) * (fa + 4.0 * fc + fb) / 6.0;
    const double left = (c - a) * (fa + 4.0 * bezierSpeed(derivative, (a + c) / 2.0) + fc) / 6.0;
    const double right = (b - c) * (fc + 4.0 * bezierSpeed(derivative, (c + b) / 2.0) + fb) / 6.0;
    if (depth <= 0 || std::fabs(left + right - whole) <= 15.0 * eps)
        return left + right + (left + right - whole) / 15.0;
    return simpson(derivative, a, c, eps / 2.0, depth - 1) +
           simpson(derivative, c, b, eps / 2.0, depth - 1);
}

double bezierLength(const std::vector<Vec2>& points, bool* ok) {
    const std::vector<Vec2> derivative = bezierDerivativeControl(points);
    const double value = simpson(derivative, 0.0, 1.0, 1e-10, 20);
    *ok = std::isfinite(value);
    return value;
}

Result geomBezierSplineTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "t");
    const std::vector<Vec2> points =
        parsePoints(req.text("points", "0,0; 1,2; 2,2; 3,0"), "points");
    if (points.size() < 2 || points.size() > 20) {
        geom::failCode(r, "geom_bad_data",
                       "a Bezier curve needs between 2 and 20 control points");
        return r;
    }
    const Ex t = geom::parseCoord(req, "t", "1/2");
    bool okT = false;
    const double td = geom::realValue(t, &okT);
    if (!okT || !std::isfinite(td) || td < -1e-12 || td > 1.0 + 1e-12) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t));
        return r;
    }
    const int n = static_cast<int>(points.size()) - 1;

    geom::addStep(r, "step.title.geom_bezier_bernstein",
                  Sym("B(t) = sum_i C(n,i) t^i (1-t)^{n-i} P_i"),
                  "step.note.geom_bezier_bernstein");
    geom::addStep(r, "step.title.geom_bezier_subdivision",
                  Sym("de Casteljau at t"),
                  "step.note.geom_bezier_subdivision");

    const Vec2 point = bezierPoint(points, t);
    const Vec2 derivative = bezierDerivative(points, t);
    const Vec2 second = bezierSecondDerivative(points, t);
    const Vec2 startDerivative = bezierDerivative(points, Num(0));
    const Vec2 startSecond = bezierSecondDerivative(points, Num(0));
    const Vec2 endDerivative = bezierDerivative(points, Num(1));
    const Vec2 endSecond = bezierSecondDerivative(points, Num(1));
    bool curvatureOk = true, startCurvatureOk = true, endCurvatureOk = true;
    const Ex curvature = signedCurvature(derivative, second, &curvatureOk);
    const Ex startCurvature =
        signedCurvature(startDerivative, startSecond, &startCurvatureOk);
    const Ex endCurvature =
        signedCurvature(endDerivative, endSecond, &endCurvatureOk);
    const auto split = deCasteljauSplit(points, t);
    const Vec2 atZero = bezierPoint(points, Num(0));
    const Vec2 atOne = bezierPoint(points, Num(1));

    // The polynomial derivative must agree with the difference form.
    Ex curvePoly = Num(0);
    for (int i = 0; i <= n; ++i) {
        const Ex b = bernstein(n, i, Sym("t"));
        curvePoly = Add({curvePoly, Mul(b, points[static_cast<size_t>(i)].x)});
    }
    Ex curvePolyY = Num(0);
    for (int i = 0; i <= n; ++i) {
        const Ex b = bernstein(n, i, Sym("t"));
        curvePolyY = Add({curvePolyY, Mul(b, points[static_cast<size_t>(i)].y)});
    }
    const Ex dxPoly = substituteMany(diff(curvePoly, "t"), {{"t", t}});
    const Ex dyPoly = substituteMany(diff(curvePolyY, "t"), {{"t", t}});

    std::string leftText, rightText;
    auto polygonText = [](const std::vector<Vec2>& v) {
        std::string out;
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) out += ", ";
            out += geom::point2Text(v[i].x, v[i].y);
        }
        return out;
    };
    leftText = polygonText(split.first);
    rightText = polygonText(split.second);

    bool lengthOk = true;
    const double length = bezierLength(points, &lengthOk);
    const Vec2 first = points.front(), last = points.back();
    bool chordOk = false;
    const double chord = std::hypot(
        geom::realValue(Add({last.x, Mul(Num(-1), first.x)}), &chordOk),
        geom::realValue(Add({last.y, Mul(Num(-1), first.y)}), &chordOk));
    double polygon = 0.0;
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        bool ok = false;
        const double dx = geom::realValue(
            Add({points[i + 1].x, Mul(Num(-1), points[i].x)}), &ok);
        const double dy = geom::realValue(
            Add({points[i + 1].y, Mul(Num(-1), points[i].y)}), &ok);
        if (!ok) {
            polygon = NAN;
            break;
        }
        polygon += std::hypot(dx, dy);
    }

    r.solution = Sym("B(" + toPlain(t) + ") = " +
                     geom::point2Text(point.x, point.y));
    r.functions.push_back("degree = " + std::to_string(n));
    r.functions.push_back("control = " + polygonText(points));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back(
        "derivative = " + geom::point2Text(derivative.x, derivative.y));
    r.functions.push_back(
        "second_derivative = " + geom::point2Text(second.x, second.y));
    r.functions.push_back(
        "curvature = " + (curvatureOk ? toPlain(curvature)
                                      : std::string("undefined")));
    r.functions.push_back(
        "curvature_start = " + (startCurvatureOk ? toPlain(startCurvature)
                                                 : std::string("undefined")));
    r.functions.push_back(
        "curvature_end = " + (endCurvatureOk ? toPlain(endCurvature)
                                             : std::string("undefined")));
    if (!curvatureOk || !startCurvatureOk || !endCurvatureOk)
        r.warnings.push_back("warning.geom_bezier_curvature_undefined");
    r.functions.push_back("left_control = " + leftText);
    r.functions.push_back("right_control = " + rightText);
    r.functions.push_back("start = " + geom::point2Text(atZero.x, atZero.y));
    r.functions.push_back("end = " + geom::point2Text(atOne.x, atOne.y));
    if (lengthOk) {
        r.functions.push_back("arc_length ~ " + geom::decimalText(length, 6));
        r.functions.push_back("chord ~ " + geom::decimalText(chord, 6));
        r.functions.push_back("control_polygon ~ " +
                              geom::decimalText(polygon, 6));
        r.closedForm = false;
        r.warnings.push_back("warning.geom_bezier_numeric_length");
    } else {
        r.warnings.push_back("warning.geom_bezier_length_unavailable");
    }

    addCheck(r, "check.geom_bezier_endpoints",
             geom::isZeroEx(Add({atZero.x, Mul(Num(-1), first.x)})) &&
                 geom::isZeroEx(Add({atZero.y, Mul(Num(-1), first.y)})) &&
                 geom::isZeroEx(Add({atOne.x, Mul(Num(-1), last.x)})) &&
                 geom::isZeroEx(Add({atOne.y, Mul(Num(-1), last.y)})),
             "", "", "B(0) = P_0 and B(1) = P_n");
    Ex basisSum = Num(0);
    for (int i = 0; i <= n; ++i) basisSum = Add({basisSum, bernstein(n, i, t)});
    addCheck(r, "check.geom_bezier_partition",
             geom::isZeroEx(Add({basisSum, Num(-1)})), "", "",
             "sum_i B_i(t) = 1");
    addCheck(r, "check.geom_bezier_derivative",
             geom::isZeroEx(Add({derivative.x, Mul(Num(-1), dxPoly)})) &&
                 geom::isZeroEx(Add({derivative.y, Mul(Num(-1), dyPoly)})),
             "", "", "the difference form matches dB/dt");
    addCheck(r, "check.geom_bezier_subdivision",
             geom::isZeroEx(Add({split.first.back().x,
                                 Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({split.first.back().y,
                                     Mul(Num(-1), point.y)})) &&
                 geom::isZeroEx(Add({split.second.front().x,
                                     Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({split.second.front().y,
                                     Mul(Num(-1), point.y)})) &&
                 geom::isZeroEx(Add({split.first.front().x,
                                     Mul(Num(-1), first.x)})) &&
                 geom::isZeroEx(Add({split.second.back().x,
                                     Mul(Num(-1), last.x)})) &&
                 geom::isZeroEx(Add({split.second.back().y,
                                     Mul(Num(-1), last.y)})),
             "", "", "the two control polygons meet at B(t)");
    auto curvatureIdentity = [](const Ex& k, const Vec2& d, const Vec2& dd,
                                bool ok) {
        if (!ok) return true;
        const Ex speed2 = simplifyStrong(Add({geom::sq(d.x), geom::sq(d.y)}));
        const Ex numerator = simplifyStrong(
            Add({Mul(d.x, dd.y), Mul(Num(-1), Mul(d.y, dd.x))}));
        return geom::isZeroEx(Add(
            {Mul(k, Mul(Sqrt(speed2), speed2)), Mul(Num(-1), numerator)}));
    };
    addCheck(r, "check.geom_bezier_curvature",
             curvatureIdentity(curvature, derivative, second, curvatureOk) &&
                 curvatureIdentity(startCurvature, startDerivative, startSecond,
                                   startCurvatureOk) &&
                 curvatureIdentity(endCurvature, endDerivative, endSecond,
                                   endCurvatureOk),
             "", "", "kappa |B'|^3 = x' y'' - y' x''");
    if (lengthOk && std::isfinite(chord) && std::isfinite(polygon)) {
        addCheck(r, "check.geom_bezier_length",
                 length >= chord - 1e-7 && length <= polygon + 1e-7, "", "",
                 "chord <= length <= control polygon");
    }
    return r;
}

// ---------------------------------------------------------------- Voronoi

struct Site {
    Ex x, y;
};

struct Triangle {
    int a = 0, b = 0, c = 0;
};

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
        parsePoints(req.text("points", "0,0; 1,0; 1,1; 0,1"), "points");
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
        parsePoints(req.text("subject", "0,0; 4,0; 4,4; 0,4"), "subject");
    const std::vector<Vec2> window =
        parsePoints(req.text("window", "1,1; 3,1; 3,3; 1,3"), "window");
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

struct HullComputation {
    std::vector<Vec2> hull;
    bool duplicates = false;
    bool ok = true;
};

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
        parsePoints(req.text("points", "0,0; 4,0; 4,4; 0,4; 2,2"), "points");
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

// ------------------------------------------------------ mesh simplification

struct Vec3d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

using Face3 = std::array<int, 3>;

Vec3d sub3(const Vec3d& a, const Vec3d& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3d cross3(const Vec3d& a, const Vec3d& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

double dot3(const Vec3d& a, const Vec3d& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

double norm3(const Vec3d& v) { return std::sqrt(dot3(v, v)); }

struct MeshTopology {
    bool closed = true;
    bool consistent = true;
    bool degenerate = false;
    std::string code;
};

MeshTopology checkMeshTopology(const std::vector<Vec3d>& verts,
                               const std::vector<Face3>& faces,
                               double areaEps) {
    MeshTopology out;
    std::map<std::pair<int, int>, std::vector<int>> uses;
    for (const Face3& f : faces) {
        for (int k = 0; k < 3; ++k) {
            const int a = f[static_cast<size_t>(k)];
            const int b = f[static_cast<size_t>((k + 1) % 3)];
            if (a < 0 || b < 0 || a >= static_cast<int>(verts.size()) ||
                b >= static_cast<int>(verts.size()) || a == b) {
                out.closed = false;
                out.consistent = false;
                out.code = "geom_bad_data";
                return out;
            }
            if (a < b) {
                uses[{a, b}].push_back(1);
            } else {
                uses[{b, a}].push_back(-1);
            }
        }
    }
    for (const auto& entry : uses) {
        const std::vector<int>& dirs = entry.second;
        if (dirs.size() == 1) {
            out.closed = false;
            if (out.code.empty()) out.code = "geom_open_mesh";
        } else if (dirs.size() > 2) {
            out.closed = false;
            if (out.code.empty()) out.code = "geom_nonmanifold_mesh";
        } else if (dirs[0] == dirs[1]) {
            out.consistent = false;
            if (out.code.empty()) out.code = "geom_inconsistent_mesh";
        }
    }
    for (const Face3& f : faces) {
        const Vec3d a = verts[static_cast<size_t>(f[0])];
        const Vec3d b = verts[static_cast<size_t>(f[1])];
        const Vec3d c = verts[static_cast<size_t>(f[2])];
        if (0.5 * norm3(cross3(sub3(b, a), sub3(c, a))) <= areaEps) {
            out.degenerate = true;
            if (out.code.empty()) out.code = "geom_degenerate_face";
        }
    }
    return out;
}

double meshVolume(const std::vector<Vec3d>& verts,
                  const std::vector<Face3>& faces) {
    double total = 0.0;
    for (const Face3& f : faces) {
        const Vec3d a = verts[static_cast<size_t>(f[0])];
        const Vec3d b = verts[static_cast<size_t>(f[1])];
        const Vec3d c = verts[static_cast<size_t>(f[2])];
        total += dot3(a, cross3(b, c));
    }
    return total / 6.0;
}

struct Quadric {
    std::array<double, 10> q{};
};

Quadric planeQuadric(const Vec3d& a, const Vec3d& b, const Vec3d& c) {
    Quadric out;
    Vec3d n = cross3(sub3(b, a), sub3(c, a));
    const double length = norm3(n);
    if (length <= 0.0) return out;
    n.x /= length;
    n.y /= length;
    n.z /= length;
    const double d = -dot3(n, a);
    out.q = {n.x * n.x, n.x * n.y, n.x * n.z, n.x * d,
             n.y * n.y, n.y * n.z, n.y * d,
             n.z * n.z, n.z * d, d * d};
    return out;
}

void addQuadric(Quadric* a, const Quadric& b) {
    for (size_t i = 0; i < a->q.size(); ++i) a->q[i] += b.q[i];
}

double quadricError(const Quadric& q, const Vec3d& v) {
    const double x = v.x, y = v.y, z = v.z;
    const double value = q.q[0] * x * x + 2.0 * q.q[1] * x * y +
                         2.0 * q.q[2] * x * z + 2.0 * q.q[3] * x +
                         q.q[4] * y * y + 2.0 * q.q[5] * y * z +
                         2.0 * q.q[6] * y + q.q[7] * z * z +
                         2.0 * q.q[8] * z + q.q[9];
    return value > 0.0 ? value : 0.0;
}

bool optimalPosition(const Quadric& q, Vec3d* out) {
    const double m[3][3] = {{q.q[0], q.q[1], q.q[2]},
                            {q.q[1], q.q[4], q.q[5]},
                            {q.q[2], q.q[5], q.q[7]}};
    const double rhs[3] = {-q.q[3], -q.q[6], -q.q[8]};
    auto det3 = [](const double a[3][3]) {
        return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) -
               a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
               a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    };
    const double det = det3(m);
    double scale = 0.0;
    for (const auto& row : m) {
        for (double value : row) scale = std::max(scale, std::fabs(value));
    }
    if (!std::isfinite(det) || std::fabs(det) <= 1e-12 * scale * scale * scale) {
        return false;
    }
    double result[3];
    for (int col = 0; col < 3; ++col) {
        double a[3][3];
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) a[i][j] = m[i][j];
        }
        for (int i = 0; i < 3; ++i) a[i][col] = rhs[i];
        result[col] = det3(a) / det;
        if (!std::isfinite(result[col])) return false;
    }
    out->x = result[0];
    out->y = result[1];
    out->z = result[2];
    return true;
}

bool faceContains(const Face3& f, int v) {
    return f[0] == v || f[1] == v || f[2] == v;
}

bool validCollapse(int i, int j, const Vec3d& pos,
                   const std::vector<Vec3d>& verts,
                   const std::vector<Face3>& faces,
                   const std::vector<bool>& alive, double areaEps) {
    std::set<int> ni;
    std::set<int> nj;
    std::set<int> expected;
    for (size_t index = 0; index < faces.size(); ++index) {
        if (!alive[index]) continue;
        const Face3& f = faces[index];
        const bool hasI = faceContains(f, i);
        const bool hasJ = faceContains(f, j);
        if (hasI) {
            for (int v : f) {
                if (v != i) ni.insert(v);
            }
        }
        if (hasJ) {
            for (int v : f) {
                if (v != j) nj.insert(v);
            }
        }
        if (hasI && hasJ) {
            for (int v : f) {
                if (v != i && v != j) expected.insert(v);
            }
        }
    }
    ni.erase(j);
    nj.erase(i);
    if (expected.size() != 2) return false;
    std::set<int> intersection;
    std::set_intersection(ni.begin(), ni.end(), nj.begin(), nj.end(),
                          std::inserter(intersection, intersection.begin()));
    if (intersection != expected) return false;

    std::set<std::array<int, 3>> triples;
    for (size_t index = 0; index < faces.size(); ++index) {
        if (!alive[index]) continue;
        const Face3& f = faces[index];
        const bool hasI = faceContains(f, i);
        const bool hasJ = faceContains(f, j);
        if (!hasI && !hasJ) continue;
        if (hasI && hasJ) continue;
        Vec3d oldPoints[3];
        Vec3d newPoints[3];
        Face3 next{};
        for (int k = 0; k < 3; ++k) {
            const int v = f[static_cast<size_t>(k)];
            oldPoints[k] = verts[static_cast<size_t>(v)];
            if (v == i || v == j) {
                newPoints[k] = pos;
                next[static_cast<size_t>(k)] = i;
            } else {
                newPoints[k] = verts[static_cast<size_t>(v)];
                next[static_cast<size_t>(k)] = v;
            }
        }
        const Vec3d oldNormal =
            cross3(sub3(oldPoints[1], oldPoints[0]),
                   sub3(oldPoints[2], oldPoints[0]));
        const Vec3d newNormal =
            cross3(sub3(newPoints[1], newPoints[0]),
                   sub3(newPoints[2], newPoints[0]));
        const double newLength = norm3(newNormal);
        if (newLength <= 2.0 * areaEps) return false;
        if (dot3(oldNormal, newNormal) <=
            1e-12 * norm3(oldNormal) * newLength) {
            return false;
        }
        std::array<int, 3> sorted = next;
        std::sort(sorted.begin(), sorted.end());
        if (!triples.insert(sorted).second) return false;
    }
    return true;
}

Result geomMeshSimplifyTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::vector<Ex> vertexNumbers =
        parseNumbers(req.text("vertices", "-1,-1,-1; 1,-1,-1; 1,1,-1; "
                                          "-1,1,-1; -1,-1,1; 1,-1,1; "
                                          "1,1,1; -1,1,1"),
                     "vertices");
    if (vertexNumbers.size() < 12 || vertexNumbers.size() % 3 != 0 ||
        vertexNumbers.size() > 600) {
        geom::failCode(r, "geom_bad_data",
                       "the vertex list needs 4 to 200 points of three "
                       "coordinates each");
        return r;
    }
    const std::vector<Ex> faceNumbers =
        parseNumbers(req.text("faces", "1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; "
                                       "1,6,5; 4,7,3; 4,8,7; 1,5,8; 1,8,4; "
                                       "2,3,7; 2,7,6"),
                     "faces");
    if (faceNumbers.size() < 12 || faceNumbers.size() % 3 != 0 ||
        faceNumbers.size() > 1200) {
        geom::failCode(r, "geom_bad_data",
                       "the face list needs 4 to 400 triangles of three "
                       "vertex indices each");
        return r;
    }
    std::vector<Vec3d> verts;
    verts.reserve(vertexNumbers.size() / 3);
    for (size_t i = 0; i + 2 < vertexNumbers.size(); i += 3) {
        bool ok = true;
        Vec3d v;
        v.x = geom::realValue(vertexNumbers[i], &ok);
        v.y = geom::realValue(vertexNumbers[i + 1], &ok);
        v.z = geom::realValue(vertexNumbers[i + 2], &ok);
        if (!ok || !std::isfinite(v.x) || !std::isfinite(v.y) ||
            !std::isfinite(v.z)) {
            geom::failCode(r, "geom_bad_data", "vertices");
            return r;
        }
        verts.push_back(v);
    }
    std::vector<Face3> faces;
    faces.reserve(faceNumbers.size() / 3);
    for (size_t i = 0; i + 2 < faceNumbers.size(); i += 3) {
        bool ok = true;
        const int a = geom::integerValue(faceNumbers[i], &ok) - 1;
        const int b = geom::integerValue(faceNumbers[i + 1], &ok) - 1;
        const int c = geom::integerValue(faceNumbers[i + 2], &ok) - 1;
        if (!ok || a < 0 || b < 0 || c < 0 ||
            a >= static_cast<int>(verts.size()) ||
            b >= static_cast<int>(verts.size()) ||
            c >= static_cast<int>(verts.size()) || a == b || b == c ||
            a == c) {
            geom::failCode(r, "geom_bad_data", "faces");
            return r;
        }
        faces.push_back({a, b, c});
    }
    bool targetOk = true;
    const int target =
        geom::integerValue(geom::parseCoord(req, "target", "8"), &targetOk);
    if (!targetOk || target < 4 ||
        target >= static_cast<int>(faces.size())) {
        geom::failCode(r, "geom_bad_data",
                       "the target must be a whole number between 4 and one "
                       "less than the face count");
        return r;
    }

    double minX = verts[0].x, maxX = verts[0].x;
    double minY = verts[0].y, maxY = verts[0].y;
    double minZ = verts[0].z, maxZ = verts[0].z;
    for (const Vec3d& v : verts) {
        minX = std::min(minX, v.x);
        maxX = std::max(maxX, v.x);
        minY = std::min(minY, v.y);
        maxY = std::max(maxY, v.y);
        minZ = std::min(minZ, v.z);
        maxZ = std::max(maxZ, v.z);
    }
    const double diagonal = std::sqrt((maxX - minX) * (maxX - minX) +
                                      (maxY - minY) * (maxY - minY) +
                                      (maxZ - minZ) * (maxZ - minZ));
    const double areaEps = 1e-12 * std::max(1.0, diagonal * diagonal);
    const double volumeEps =
        1e-12 * std::max(1.0, diagonal * diagonal * diagonal);
    const MeshTopology inputTopology =
        checkMeshTopology(verts, faces, areaEps);
    if (!inputTopology.closed || !inputTopology.consistent ||
        inputTopology.degenerate) {
        geom::failCode(r, inputTopology.code.empty() ? "geom_bad_data"
                                                     : inputTopology.code);
        return r;
    }

    std::vector<Quadric> quadrics(verts.size());
    for (const Face3& f : faces) {
        const Quadric q =
            planeQuadric(verts[static_cast<size_t>(f[0])],
                         verts[static_cast<size_t>(f[1])],
                         verts[static_cast<size_t>(f[2])]);
        for (int v : f) addQuadric(&quadrics[static_cast<size_t>(v)], q);
    }
    const double volumeBefore = meshVolume(verts, faces);
    auto inBounds = [&](const Vec3d& v) {
        return v.x >= minX && v.x <= maxX && v.y >= minY && v.y <= maxY &&
               v.z >= minZ && v.z <= maxZ;
    };
    // The unconstrained quadric optimum can sit outside the input box; the
    // workbench promises every simplified vertex stays inside it, so clamp
    // before the position is scored and used.
    auto clampToBounds = [&](Vec3d v) {
        v.x = std::clamp(v.x, minX, maxX);
        v.y = std::clamp(v.y, minY, maxY);
        v.z = std::clamp(v.z, minZ, maxZ);
        return v;
    };

    std::vector<bool> alive(faces.size(), true);
    int aliveFaces = static_cast<int>(faces.size());
    int collapses = 0;
    double maxError = 0.0;
    while (aliveFaces > target) {
        std::set<std::pair<int, int>> edges;
        for (size_t index = 0; index < faces.size(); ++index) {
            if (!alive[index]) continue;
            for (int k = 0; k < 3; ++k) {
                const int a = faces[index][static_cast<size_t>(k)];
                const int b = faces[index][static_cast<size_t>((k + 1) % 3)];
                edges.insert({std::min(a, b), std::max(a, b)});
            }
        }
        double bestCost = std::numeric_limits<double>::infinity();
        int bestI = -1;
        int bestJ = -1;
        Vec3d bestPos;
        for (const auto& edge : edges) {
            const int i = edge.first;
            const int j = edge.second;
            Quadric combined = quadrics[static_cast<size_t>(i)];
            addQuadric(&combined, quadrics[static_cast<size_t>(j)]);
            std::vector<Vec3d> candidates;
            Vec3d optimal;
            if (optimalPosition(combined, &optimal)) {
                const Vec3d clamped = clampToBounds(optimal);
                if (inBounds(clamped)) candidates.push_back(clamped);
            }
            const Vec3d& a = verts[static_cast<size_t>(i)];
            const Vec3d& b = verts[static_cast<size_t>(j)];
            candidates.push_back({(a.x + b.x) / 2.0, (a.y + b.y) / 2.0,
                                  (a.z + b.z) / 2.0});
            candidates.push_back(a);
            candidates.push_back(b);
            double cost = std::numeric_limits<double>::infinity();
            Vec3d position;
            for (const Vec3d& candidate : candidates) {
                const double value = quadricError(combined, candidate);
                if (value < cost) {
                    cost = value;
                    position = candidate;
                }
            }
            if (!std::isfinite(cost)) continue;
            if (!validCollapse(i, j, position, verts, faces, alive,
                               areaEps)) {
                continue;
            }
            if (cost < bestCost) {
                bestCost = cost;
                bestI = i;
                bestJ = j;
                bestPos = position;
            }
        }
        if (bestI < 0) break;
        verts[static_cast<size_t>(bestI)] = bestPos;
        for (size_t index = 0; index < faces.size(); ++index) {
            if (!alive[index]) continue;
            bool hadDrop = false;
            for (int k = 0; k < 3; ++k) {
                if (faces[index][static_cast<size_t>(k)] == bestJ) {
                    faces[index][static_cast<size_t>(k)] = bestI;
                    hadDrop = true;
                }
            }
            if (hadDrop && (faces[index][0] == faces[index][1] ||
                            faces[index][1] == faces[index][2] ||
                            faces[index][0] == faces[index][2])) {
                alive[index] = false;
                --aliveFaces;
            }
        }
        addQuadric(&quadrics[static_cast<size_t>(bestI)],
                   quadrics[static_cast<size_t>(bestJ)]);
        ++collapses;
        maxError = std::max(maxError, bestCost);
    }

    std::vector<int> remap(verts.size(), -1);
    std::vector<Vec3d> outVerts;
    std::vector<Face3> outFaces;
    for (size_t index = 0; index < faces.size(); ++index) {
        if (!alive[index]) continue;
        Face3 face{};
        for (int k = 0; k < 3; ++k) {
            const int v = faces[index][static_cast<size_t>(k)];
            if (remap[static_cast<size_t>(v)] < 0) {
                remap[static_cast<size_t>(v)] =
                    static_cast<int>(outVerts.size());
                outVerts.push_back(verts[static_cast<size_t>(v)]);
            }
            face[static_cast<size_t>(k)] = remap[static_cast<size_t>(v)];
        }
        outFaces.push_back(face);
    }
    const double volumeAfter = meshVolume(outVerts, outFaces);
    const MeshTopology outputTopology =
        checkMeshTopology(outVerts, outFaces, areaEps);
    const bool volumeSignOk =
        (std::fabs(volumeBefore) <= volumeEps &&
         std::fabs(volumeAfter) <= volumeEps) ||
        (volumeBefore > 0.0 && volumeAfter > 0.0) ||
        (volumeBefore < 0.0 && volumeAfter < 0.0);
    bool boundsOk = true;
    for (const Vec3d& v : outVerts) {
        if (!inBounds(v)) {
            boundsOk = false;
            break;
        }
    }

    geom::addStep(r, "step.title.geom_mesh_validate",
                  Sym("faces = " + std::to_string(faces.size())),
                  "step.note.geom_mesh_validate");
    geom::addStep(r, "step.title.geom_mesh_quadrics",
                  Sym("quadrics = " + std::to_string(verts.size())),
                  "step.note.geom_mesh_quadrics");
    geom::addStep(r, "step.title.geom_mesh_collapse",
                  Sym("collapses = " + std::to_string(collapses)),
                  "step.note.geom_mesh_collapse");
    geom::addStep(r, "step.title.geom_mesh_result",
                  Sym("faces = " + std::to_string(outFaces.size())),
                  "step.note.geom_mesh_result");

    r.closedForm = false;
    r.solution = Sym("faces = " + std::to_string(outFaces.size()));
    r.functions.push_back("faces_before = " + std::to_string(faces.size()));
    r.functions.push_back("faces_after = " +
                          std::to_string(outFaces.size()));
    r.functions.push_back("vertices_before = " +
                          std::to_string(verts.size()));
    r.functions.push_back("vertices_after = " +
                          std::to_string(outVerts.size()));
    r.functions.push_back("target_faces = " + std::to_string(target));
    r.functions.push_back("collapses = " + std::to_string(collapses));
    r.functions.push_back("volume_before ~ " +
                          geom::decimalText(volumeBefore, 8));
    r.functions.push_back("volume_after ~ " +
                          geom::decimalText(volumeAfter, 8));
    r.functions.push_back("volume_change ~ " +
                          geom::decimalText(volumeAfter - volumeBefore, 8));
    r.functions.push_back("max_collapse_error ~ " +
                          geom::decimalText(maxError, 8));
    for (size_t i = 0; i < outVerts.size(); ++i) {
        const Vec3d& v = outVerts[i];
        r.functions.push_back(
            "V" + std::to_string(i + 1) + " ~ (" +
            geom::decimalText(v.x, 6) + ", " + geom::decimalText(v.y, 6) +
            ", " + geom::decimalText(v.z, 6) + ")");
    }
    for (size_t i = 0; i < outFaces.size(); ++i) {
        const Face3& f = outFaces[i];
        r.functions.push_back("F" + std::to_string(i + 1) + " = (" +
                              std::to_string(f[0] + 1) + ", " +
                              std::to_string(f[1] + 1) + ", " +
                              std::to_string(f[2] + 1) + ")");
    }
    r.warnings.push_back("warning.geom_mesh_numeric");
    if (outFaces.size() > static_cast<size_t>(target)) {
        r.warnings.push_back("warning.geom_mesh_target_unreached");
    }
    if (collapses == 0) {
        r.warnings.push_back("warning.geom_mesh_unchanged");
    }
    addCheck(r, "check.geom_mesh_closed", outputTopology.closed, "", "",
             "\\text{every edge belongs to exactly two triangles}");
    addCheck(r, "check.geom_mesh_consistent", outputTopology.consistent, "", "",
             "\\text{shared edges run in opposite directions}");
    addCheck(r, "check.geom_mesh_no_degenerate_faces",
             !outputTopology.degenerate, "", "",
             "\\operatorname{area}(F_i) > 0");
    addCheck(r, "check.geom_mesh_volume_sign", volumeSignOk, "", "",
             "\\operatorname{sign}(V_{\\mathrm{after}}) = "
             "\\operatorname{sign}(V_{\\mathrm{before}})");
    addCheck(r, "check.geom_mesh_bounds", boundsOk, "", "",
             "V_i \\in \\mathrm{bbox}(M)");
    addCheck(r, "check.geom_mesh_reduced", collapses > 0, "", "",
             "\\#F_{\\mathrm{after}} < \\#F_{\\mathrm{before}}");
    if (outFaces.size() <= static_cast<size_t>(target)) {
        addCheck(r, "check.geom_mesh_target", true, "", "",
                 "\\#F_{\\mathrm{after}} \\le \\mathrm{target}");
    }
    return r;
}

}  // namespace

Result geomProjective2dTopic(const TopicRequest& req) {
    return geomProjective2dTopicImpl(req);
}
Result geomBarycentricTopic(const TopicRequest& req) {
    return geomBarycentricTopicImpl(req);
}
Result geomResultantElimTopic(const TopicRequest& req) {
    return geomResultantElimTopicImpl(req);
}
Result geomBezierSplineTopic(const TopicRequest& req) {
    return geomBezierSplineTopicImpl(req);
}
Result geomVoronoiDelaunayTopic(const TopicRequest& req) {
    return geomVoronoiDelaunayTopicImpl(req);
}
Result geomPolygonClipTopic(const TopicRequest& req) {
    return geomPolygonClipTopicImpl(req);
}
Result geomConvexHullTopic(const TopicRequest& req) {
    return geomConvexHullTopicImpl(req);
}
Result geomMeshSimplifyTopic(const TopicRequest& req) {
    return geomMeshSimplifyTopicImpl(req);
}

}  // namespace ode
