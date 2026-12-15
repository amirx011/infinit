// Infinit Lab — projective and 2D geometry workbenches: barycentric implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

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
            parseNumbers(req.listText("tri", "1, 1, 1"), "tri");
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
            parseNumbers(req.listText("weights", "1/3, 1/3, 1/3"), "weights");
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

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
