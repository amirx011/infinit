// Infinit Lab — 3D geometry workbenches: vectors implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

// ---------------------------------------------------------------- vectors
Result geomVectors3dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_vectors_3d", "x");

    const geom::Vec3Ex u{geom::parseCoord(req, "u1", "1"),
                         geom::parseCoord(req, "u2", "2"),
                         geom::parseCoord(req, "u3", "3")};
    const geom::Vec3Ex v{geom::parseCoord(req, "v1", "4"),
                         geom::parseCoord(req, "v2", "5"),
                         geom::parseCoord(req, "v3", "6")};
    const geom::Vec3Ex w{geom::parseCoord(req, "w1", "1"),
                         geom::parseCoord(req, "w2", "0"),
                         geom::parseCoord(req, "w3", "2")};

    const Ex uNormSq = geom::normSq3(u);
    const Ex vNormSq = geom::normSq3(v);
    if (geom::isZeroEx(uNormSq) || geom::isZeroEx(vNormSq)) {
        geom::failCode(r, "geom_zero_vector");
        return r;
    }
    const Ex uNorm = geom::norm3(u);
    const Ex vNorm = geom::norm3(v);

    const Ex dot = geom::dot3(u, v);
    const geom::Vec3Ex cross = geom::cross3(u, v);
    const Ex crossNorm = geom::norm3(cross);
    const Ex angle = angleBetween(u, v);
    const Ex scalarTriple = geom::dot3(u, geom::cross3(v, w));
    const geom::Vec3Ex vectorTriple = geom::cross3(u, geom::cross3(v, w));
    const Ex cosU = Mul(u.x, Pow(uNorm, Num(-1)));
    const Ex cosV = Mul(u.y, Pow(uNorm, Num(-1)));
    const Ex cosW = Mul(u.z, Pow(uNorm, Num(-1)));
    const Ex projectionScale = Mul(dot, Pow(vNormSq, Num(-1)));
    const geom::Vec3Ex projection = geom::scale3(projectionScale, v);
    const geom::Vec3Ex rejection = geom::sub3(u, projection);

    // Scalar triple product as a determinant of the three row vectors.
    const std::array<std::array<Ex, 3>, 3> tripleMatrix{{
        {u.x, u.y, u.z},
        {v.x, v.y, v.z},
        {w.x, w.y, w.z},
    }};
    const Ex tripleDet = geom::det3(tripleMatrix);

    r.solution = Sym("u . v = " + toPlain(dot) +
                     ",  |u x v| = " + toPlain(crossNorm));
    r.functions.push_back("dot = " + toPlain(dot));
    r.functions.push_back("cross = " + geom::vector3Text(cross.x, cross.y, cross.z));
    r.functions.push_back("|u| = " + toPlain(uNorm));
    r.functions.push_back("|v| = " + toPlain(vNorm));
    r.functions.push_back("|u x v| = " + toPlain(crossNorm));
    r.functions.push_back("angle = " + geom::degreesText(geom::realValue(angle)));
    r.functions.push_back("cos_alpha = " + toPlain(cosU));
    r.functions.push_back("cos_beta = " + toPlain(cosV));
    r.functions.push_back("cos_gamma = " + toPlain(cosW));
    r.functions.push_back("scalar_triple = " + toPlain(scalarTriple));
    r.functions.push_back("volume_parallelepiped = " + toPlain(Fn("abs", {scalarTriple})));
    r.functions.push_back("vector_triple = " +
                          geom::vector3Text(vectorTriple.x, vectorTriple.y,
                                            vectorTriple.z));
    r.functions.push_back("projection = " +
                          geom::vector3Text(projection.x, projection.y,
                                            projection.z));
    r.functions.push_back("rejection = " +
                          geom::vector3Text(rejection.x, rejection.y,
                                            rejection.z));

    geom::addStep(r, "step.title.geom_vector_products",
                  Sym("u . v = " + toPlain(dot) + ",  u x v = " +
                      geom::vector3Text(cross.x, cross.y, cross.z)),
                  "step.note.geom_vector_products");
    geom::addStep(r, "step.title.geom_vector_triple_product",
                  Sym("[" + geom::vector3Text(u.x, u.y, u.z) + ", " +
                      geom::vector3Text(v.x, v.y, v.z) + ", " +
                      geom::vector3Text(w.x, w.y, w.z) + "] = " +
                      toPlain(scalarTriple)),
                  "step.note.geom_vector_triple_product");
    geom::addStep(r, "step.title.geom_vector_projection",
                  Sym("proj_v u = " +
                      geom::vector3Text(projection.x, projection.y,
                                        projection.z)),
                  "step.note.geom_vector_projection");

    addCheck(r, "check.geom_cross_orthogonal_u",
             geom::isZeroEx(geom::dot3(u, cross)), "", "",
             "u . (u x v) = 0");
    addCheck(r, "check.geom_cross_orthogonal_v",
             geom::isZeroEx(geom::dot3(v, cross)), "", "",
             "v . (u x v) = 0");
    addCheck(r, "check.geom_projection_recomposition",
             geom::isZeroEx(geom::normSq3(
                 geom::sub3(u, geom::add3(projection, rejection)))),
             "", "", "proj + rej = u");
    addCheck(r, "check.geom_projection_orthogonal",
             geom::isZeroEx(geom::dot3(rejection, v)), "", "",
             "rej . v = 0");
    addCheck(r, "check.geom_triple_product_determinant",
             geom::isZeroEx(Add(scalarTriple, Mul(Num(-1), tripleDet))), "", "",
             "[u,v,w] = det(u,v,w)");
    addCheck(r, "check.geom_vector_triple_identity",
             geom::isZeroEx(geom::normSq3(geom::sub3(
                 vectorTriple,
                 geom::sub3(geom::scale3(geom::dot3(u, w), v),
                            geom::scale3(geom::dot3(u, v), w))))),
             "", "", "u x (v x w) = v(u.w) - w(u.v)");
    addCheck(r, "check.geom_direction_cosines_unit",
             geom::nearEqual(Add({geom::sq(cosU), geom::sq(cosV),
                                  geom::sq(cosW)}),
                             Num(1)),
             "", "", "cos^2 a + cos^2 b + cos^2 g = 1");
    addCheck(r, "check.geom_angle_range",
             geom::realValue(angle) >= 0.0 && geom::realValue(angle) <= 180.0,
             "", "", "0 \\le \\theta \\le \\pi");

    return r;
}

} // namespace ode
