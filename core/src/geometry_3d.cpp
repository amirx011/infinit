// Infinit Lab — solid geometry, 3D vectors, lines and planes, spheres, and
// coordinate-system conversions.
//
// The algorithms and the mandatory identities follow the Phase 1 reference
// table: SymPy's exact geometry model is the differential-test oracle; the
// analytic derivations follow Fuller & Tarwater; the plane/sphere formulas use
// cofactor expansion on det3 and the exact 3x3 Cramer solver in geom_math.hpp.
// Every reported number is either exact or a labelled decimal of an exact
// expression, and every result carries machine-checked identities.
// SPDX-License-Identifier: Apache-2.0
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace ode {
namespace {

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return text;
}

// ---------------------------------------------------------------- 4x4 exact

Ex det4(const std::array<std::array<Ex, 4>, 4>& m) {
    Ex sum = Num(0);
    for (int c = 0; c < 4; ++c) {
        std::array<std::array<Ex, 3>, 3> minor{};
        for (int row = 1; row < 4; ++row) {
            int col = 0;
            for (int k = 0; k < 4; ++k) {
                if (k == c) continue;
                minor[static_cast<size_t>(row - 1)][static_cast<size_t>(col++)] =
                    m[static_cast<size_t>(row)][static_cast<size_t>(k)];
            }
        }
        Ex term = Mul(m[0][static_cast<size_t>(c)], geom::det3(minor));
        if (c % 2 != 0) term = Mul(Num(-1), term);
        sum = Add(sum, term);
    }
    return simplifyStrong(sum);
}

// Solves the 4x4 linear system A x = b by Cramer's rule.
bool solve4x4(const std::array<std::array<Ex, 4>, 4>& A,
              const std::array<Ex, 4>& b, std::array<Ex, 4>* out) {
    const Ex det = det4(A);
    if (geom::isZeroEx(det)) return false;
    const Ex invDet = Pow(det, Num(-1));
    for (int col = 0; col < 4; ++col) {
        auto M = A;
        for (int row = 0; row < 4; ++row) {
            M[static_cast<size_t>(row)][static_cast<size_t>(col)] =
                b[static_cast<size_t>(row)];
        }
        (*out)[static_cast<size_t>(col)] =
            simplifyStrong(Mul(det4(M), invDet));
    }
    return true;
}

// ---------------------------------------------------------------- helpers

Ex angleBetween(const geom::Vec3Ex& u, const geom::Vec3Ex& v) {
    const Ex cosine = Mul(
        geom::dot3(u, v),
        Pow(Mul(geom::norm3(u), geom::norm3(v)), Num(-1)));
    return geom::acosDegreesEx(cosine);
}

Ex planeValue(const geom::Vec3Ex& n, const Ex& d, const geom::Vec3Ex& p) {
    return simplifyStrong(Add({Mul(n.x, p.x), Mul(n.y, p.y),
                               Mul(n.z, p.z), d}));
}

geom::Vec3Ex scaledAdd(const geom::Vec3Ex& base, const Ex& k,
                       const geom::Vec3Ex& direction) {
    return {simplifyStrong(Add(base.x, Mul(k, direction.x))),
            simplifyStrong(Add(base.y, Mul(k, direction.y))),
            simplifyStrong(Add(base.z, Mul(k, direction.z)))};
}

// A plane through three points, plus the (n, d) of n . X + d = 0.
bool planeFromPoints(const geom::Vec3Ex& p1, const geom::Vec3Ex& p2,
                     const geom::Vec3Ex& p3, geom::Vec3Ex* n, Ex* d) {
    *n = geom::cross3(geom::sub3(p2, p1), geom::sub3(p3, p1));
    if (geom::isZeroEx(geom::normSq3(*n))) return false;
    *d = simplifyStrong(Mul(Num(-1), geom::dot3(*n, p1)));
    return true;
}

}  // namespace

// ---------------------------------------------------------------- solids

Result geomSolids3dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_solids_3d", "x");

    const std::string solid = lowerText(req.text("solid", "prism"));
    const Ex a = geom::parseCoord(req, "a", "3");
    const Ex b = geom::parseCoord(req, "b", "4");
    const Ex h = geom::parseCoord(req, "h", "5");
    const Ex radius = geom::parseCoord(req, "r", "2");
    const Ex r1 = geom::parseCoord(req, "r1", "3");
    const Ex r2 = geom::parseCoord(req, "r2", "1");
    const Ex bigR = geom::parseCoord(req, "R", "5");

    Ex surface = nullptr;
    Ex lateral = nullptr;
    Ex volume = nullptr;
    Ex baseArea = nullptr;
    Ex diagonal = nullptr;
    Ex slant = nullptr;
    bool hasBase = false;
    bool prismLike = false;
    bool pyramidLike = false;
    bool platonic = false;
    bool volumeSurfaceRelation = false;
    int vertices = 0;
    int edges = 0;
    int faces = 0;

    const Ex pi = Sym("pi");
    const Ex half = Num(Rational(1, 2));
    const Ex third = Num(Rational(1, 3));

    if (solid == "prism") {
        if (!geom::positive(a) || !geom::positive(b) || !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        baseArea = simplifyStrong(Mul(a, b));
        lateral = simplifyStrong(Mul(Num(2), h, Add(a, b)));
        surface = simplifyStrong(Add(lateral, Mul(Num(2), baseArea)));
        volume = simplifyStrong(Mul(baseArea, h));
        diagonal = simplifyStrong(Sqrt(Add({geom::sq(a), geom::sq(b),
                                            geom::sq(h)})));
        hasBase = true;
        prismLike = true;
    } else if (solid == "pyramid") {
        if (!geom::positive(a) || !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        baseArea = simplifyStrong(geom::sq(a));
        slant = simplifyStrong(Sqrt(Add(geom::sq(h),
                                        geom::sq(Mul(half, a)))));
        lateral = simplifyStrong(Mul(Num(2), a, slant));
        surface = simplifyStrong(Add(baseArea, lateral));
        volume = simplifyStrong(Mul(baseArea, h, third));
        diagonal = simplifyStrong(Sqrt(Add(geom::sq(h),
                                           Mul(half, geom::sq(a)))));
        hasBase = true;
        pyramidLike = true;
    } else if (solid == "frustum") {
        if (!geom::positive(r1) || !geom::positive(r2) ||
            !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        slant = simplifyStrong(Sqrt(Add(geom::sq(h),
                                        geom::sq(Add(r1, Mul(Num(-1), r2))))));
        lateral = simplifyStrong(Mul(pi, Add(r1, r2), slant));
        baseArea = simplifyStrong(Mul(pi, Add(geom::sq(r1), geom::sq(r2))));
        surface = simplifyStrong(Add(lateral, baseArea));
        volume = simplifyStrong(Mul(pi, h,
                                    Add({geom::sq(r1), Mul(r1, r2),
                                         geom::sq(r2)}),
                                    third));
        diagonal = simplifyStrong(Sqrt(Add(geom::sq(Add(r1, Mul(Num(-1), r2))),
                                           geom::sq(h))));
        hasBase = true;
    } else if (solid == "cylinder") {
        if (!geom::positive(radius) || !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        baseArea = simplifyStrong(Mul(pi, geom::sq(radius)));
        lateral = simplifyStrong(Mul(Num(2), pi, radius, h));
        surface = simplifyStrong(Add(lateral, Mul(Num(2), baseArea)));
        volume = simplifyStrong(Mul(baseArea, h));
        diagonal = simplifyStrong(Sqrt(Add(geom::sq(Mul(Num(2), radius)),
                                           geom::sq(h))));
        hasBase = true;
        prismLike = true;
    } else if (solid == "cone") {
        if (!geom::positive(radius) || !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        baseArea = simplifyStrong(Mul(pi, geom::sq(radius)));
        slant = simplifyStrong(Sqrt(Add(geom::sq(radius), geom::sq(h))));
        lateral = simplifyStrong(Mul(pi, radius, slant));
        surface = simplifyStrong(Add(lateral, baseArea));
        volume = simplifyStrong(Mul(baseArea, h, third));
        hasBase = true;
        pyramidLike = true;
    } else if (solid == "sphere") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        surface = simplifyStrong(Mul(Num(4), pi, geom::sq(radius)));
        volume = simplifyStrong(Mul({Num(4), third, pi,
                                     geom::sq(radius), radius}));
        diagonal = simplifyStrong(Mul(Num(2), radius));
        baseArea = simplifyStrong(Mul(pi, geom::sq(radius)));
        volumeSurfaceRelation = true;
    } else if (solid == "spherical_cap") {
        if (!geom::positive(bigR) || !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        if (geom::realValue(Add(Mul(Num(2), bigR), Mul(Num(-1), h))) <= 0.0) {
            geom::failCode(r, "geom_invalid_dimensions");
            return r;
        }
        const Ex capRadius = simplifyStrong(
            Sqrt(Mul(h, Add(Mul(Num(2), bigR), Mul(Num(-1), h)))));
        lateral = simplifyStrong(Mul(Num(2), pi, bigR, h));
        baseArea = simplifyStrong(Mul(pi, geom::sq(capRadius)));
        surface = simplifyStrong(Add(lateral, baseArea));
        volume = simplifyStrong(Mul(pi, geom::sq(h),
                                    Add(Mul(Num(3), bigR), Mul(Num(-1), h)),
                                    third));
        diagonal = capRadius;
        hasBase = true;
    } else if (solid == "spherical_sector") {
        if (!geom::positive(bigR) || !geom::positive(h)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        if (geom::realValue(Add(Mul(Num(2), bigR), Mul(Num(-1), h))) <= 0.0) {
            geom::failCode(r, "geom_invalid_dimensions");
            return r;
        }
        const Ex capRadius = simplifyStrong(
            Sqrt(Mul(h, Add(Mul(Num(2), bigR), Mul(Num(-1), h)))));
        lateral = simplifyStrong(Mul(Num(2), pi, bigR, h));
        baseArea = simplifyStrong(Mul(pi, geom::sq(capRadius)));
        surface = simplifyStrong(Add(lateral, baseArea));
        volume = simplifyStrong(Mul({Num(2), third, pi, geom::sq(bigR), h}));
        diagonal = capRadius;
        hasBase = true;
    } else if (solid == "torus") {
        if (!geom::positive(bigR) || !geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        surface = simplifyStrong(Mul(Num(4), geom::sq(pi), bigR, radius));
        volume = simplifyStrong(Mul(Num(2), geom::sq(pi), bigR,
                                    geom::sq(radius)));
        diagonal = simplifyStrong(Add(bigR, radius));
        volumeSurfaceRelation = true;
    } else if (solid == "tetrahedron" || solid == "cube" ||
               solid == "octahedron" || solid == "dodecahedron" ||
               solid == "icosahedron") {
        if (!geom::positive(a)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        platonic = true;
        if (solid == "tetrahedron") {
            surface = simplifyStrong(Mul(Sqrt(Num(3)), geom::sq(a)));
            volume = simplifyStrong(Mul(geom::sq(a), a,
                                        Pow(Mul(Num(6), Sqrt(Num(2))),
                                            Num(-1))));
            vertices = 4;
            edges = 6;
            faces = 4;
        } else if (solid == "cube") {
            surface = simplifyStrong(Mul(Num(6), geom::sq(a)));
            volume = simplifyStrong(Mul(geom::sq(a), a));
            diagonal = simplifyStrong(Mul(a, Sqrt(Num(3))));
            vertices = 8;
            edges = 12;
            faces = 6;
        } else if (solid == "octahedron") {
            surface = simplifyStrong(Mul(Num(2), Sqrt(Num(3)), geom::sq(a)));
            volume = simplifyStrong(Mul(Sqrt(Num(2)), geom::sq(a), a,
                                        Pow(Num(3), Num(-1))));
            diagonal = simplifyStrong(Mul(a, Sqrt(Num(2))));
            vertices = 6;
            edges = 12;
            faces = 8;
        } else if (solid == "dodecahedron") {
            const Ex root = Sqrt(Add(Num(25), Mul(Num(10), Sqrt(Num(5)))));
            surface = simplifyStrong(Mul(Num(3), root, geom::sq(a)));
            volume = simplifyStrong(Mul(Add(Num(15), Mul(Num(7), Sqrt(Num(5)))),
                                       geom::sq(a), a,
                                       Num(Rational(1, 4))));
            vertices = 20;
            edges = 30;
            faces = 12;
        } else {
            surface = simplifyStrong(Mul(Num(5), Sqrt(Num(3)), geom::sq(a)));
            volume = simplifyStrong(
                Mul({Num(5), Add(Num(3), Sqrt(Num(5))), geom::sq(a), a,
                     Num(Rational(1, 12))}));
            vertices = 12;
            edges = 30;
            faces = 20;
        }
    } else {
        geom::failCode(r, "geom_unknown_solid");
        return r;
    }

    if (!geom::positive(volume) || !geom::positive(surface)) {
        geom::failCode(r, "geom_invalid_dimensions");
        return r;
    }

    r.solution = Sym(solid + ": volume = " + toPlain(volume));
    r.functions.push_back("solid = " + solid);
    r.functions.push_back("surface_area = " + toPlain(surface));
    if (lateral) r.functions.push_back("lateral_area = " + toPlain(lateral));
    if (baseArea) r.functions.push_back("base_area = " + toPlain(baseArea));
    r.functions.push_back("volume = " + toPlain(volume));
    if (diagonal) r.functions.push_back("diagonal = " + toPlain(diagonal));
    if (slant) r.functions.push_back("slant_height = " + toPlain(slant));
    if (platonic) {
        r.functions.push_back("vertices = " + std::to_string(vertices));
        r.functions.push_back("edges = " + std::to_string(edges));
        r.functions.push_back("faces = " + std::to_string(faces));
    }

    geom::addStep(r, "step.title.geom_solid_formulas",
                  Sym(solid + ": S = " + toPlain(surface) +
                      ",  V = " + toPlain(volume)),
                  "step.note.geom_solid_formulas");
    if (lateral) {
        geom::addStep(r, "step.title.geom_solid_lateral_area", lateral,
                      "step.note.geom_solid_lateral_area");
    }
    geom::addStep(r, "step.title.geom_solid_volume", volume,
                  "step.note.geom_solid_volume");

    addCheck(r, "check.geom_volume_positive", geom::positive(volume), "", "",
             "V = " + toLatex(volume));
    addCheck(r, "check.geom_surface_positive", geom::positive(surface), "", "",
             "S = " + toLatex(surface));
    if (hasBase && lateral) {
        const double surfaceValue = geom::realValue(surface);
        const double lateralValue = geom::realValue(lateral);
        addCheck(r, "check.geom_lateral_not_above_surface",
                 lateralValue <= surfaceValue + 1e-9, "", "",
                 "S_{\\mathrm{lat}} \\le S");
    }
    if (prismLike) {
        addCheck(r, "check.geom_prism_volume_identity",
                 geom::nearEqual(volume, Mul(baseArea, h)), "", "",
                 "V = B h");
    }
    if (pyramidLike) {
        addCheck(r, "check.geom_pyramid_volume_identity",
                 geom::nearEqual(volume, Mul(baseArea, h, third)), "", "",
                 "V = \\tfrac{1}{3} B h");
    }
    if (platonic) {
        addCheck(r, "check.geom_platonic_euler",
                 vertices - edges + faces == 2, "", "",
                 "V - E + F = 2");
    }
    if (volumeSurfaceRelation) {
        // Sphere: V = (r/3) S because 4/3 pi r^3 = (r/3) 4 pi r^2.
        // Torus:  V = (r/2) S because 2 pi^2 R r^2 = (r/2) 4 pi^2 R r.
        const Ex factor =
            solid == "sphere" ? Num(Rational(1, 3)) : Num(Rational(1, 2));
        addCheck(r, solid == "sphere"
                        ? "check.geom_sphere_volume_surface_relation"
                        : "check.geom_torus_volume_surface_relation",
                 geom::nearEqual(volume, Mul(radius, surface, factor)), "", "",
                 solid == "sphere" ? "V = rS/3" : "V = rS/2");
    }

    return r;
}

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

// ---------------------------------------------------------------- lines and planes

Result geomLinePlane3dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_line_plane_3d", "x");

    const std::string mode = lowerText(req.text("case", "plane3points"));

    const geom::Vec3Ex p1{geom::parseCoord(req, "x1", "0"),
                          geom::parseCoord(req, "y1", "0"),
                          geom::parseCoord(req, "z1", "0")};
    const geom::Vec3Ex p2{geom::parseCoord(req, "x2", "1"),
                          geom::parseCoord(req, "y2", "0"),
                          geom::parseCoord(req, "z2", "0")};
    const geom::Vec3Ex p3{geom::parseCoord(req, "x3", "0"),
                          geom::parseCoord(req, "y3", "1"),
                          geom::parseCoord(req, "z3", "0")};
    const geom::Vec3Ex p0{geom::parseCoord(req, "x0", "0"),
                          geom::parseCoord(req, "y0", "0"),
                          geom::parseCoord(req, "z0", "0")};
    const geom::Vec3Ex normal{geom::parseCoord(req, "nx", "0"),
                              geom::parseCoord(req, "ny", "0"),
                              geom::parseCoord(req, "nz", "1")};
    const geom::Vec3Ex linePoint{geom::parseCoord(req, "lx", "0"),
                                 geom::parseCoord(req, "ly", "0"),
                                 geom::parseCoord(req, "lz", "0")};
    const geom::Vec3Ex lineDir{geom::parseCoord(req, "dx", "0"),
                               geom::parseCoord(req, "dy", "0"),
                               geom::parseCoord(req, "dz", "1")};
    // The default pair of lines meets at (0, 0, 1) so the plane-from-two-lines
    // case is valid; the skew case offsets the second line to make it genuine.
    const geom::Vec3Ex secondPoint{
        geom::parseCoord(req, "mx", mode == "skew" ? "1" : "0"),
        geom::parseCoord(req, "my", "1"),
        geom::parseCoord(req, "mz", "1")};
    const geom::Vec3Ex secondDir{geom::parseCoord(req, "ex", "0"),
                                 geom::parseCoord(req, "ey", "1"),
                                 geom::parseCoord(req, "ez", "0")};
    // Plane 1 passes through P1 with normal n; plane 2 passes through P2 with
    // normal (ex, ey, ez).  The constants follow from the point-normal form, so
    // the caller never has to send two redundant offsets.
    const Ex planeD = simplifyStrong(Mul(Num(-1), geom::dot3(normal, p1)));
    const geom::Vec3Ex secondNormal = secondDir;
    const Ex secondPlaneD =
        simplifyStrong(Mul(Num(-1), geom::dot3(secondNormal, p2)));

    if (mode == "plane3points") {
        geom::Vec3Ex n{nullptr, nullptr, nullptr};
        Ex d = nullptr;
        if (!planeFromPoints(p1, p2, p3, &n, &d)) {
            geom::failCode(r, "geom_collinear_points");
            return r;
        }
        r.solution = Sym("plane: " + geom::plane3Text(n.x, n.y, n.z, d));
        r.functions.push_back("plane = " + geom::plane3Text(n.x, n.y, n.z, d));
        r.functions.push_back("normal = " + geom::vector3Text(n.x, n.y, n.z));
        geom::addStep(r, "step.title.geom_plane_from_points",
                      Sym(geom::plane3Text(n.x, n.y, n.z, d)),
                      "step.note.geom_plane_from_points");
        addCheck(r, "check.geom_plane_contains_p1",
                 geom::isZeroEx(planeValue(n, d, p1)), "", "",
                 "n . P_1 + d = 0");
        addCheck(r, "check.geom_plane_contains_p2",
                 geom::isZeroEx(planeValue(n, d, p2)), "", "",
                 "n . P_2 + d = 0");
        addCheck(r, "check.geom_plane_contains_p3",
                 geom::isZeroEx(planeValue(n, d, p3)), "", "",
                 "n . P_3 + d = 0");
        return r;
    }

    if (mode == "plane_normal") {
        if (geom::isZeroEx(geom::normSq3(normal))) {
            geom::failCode(r, "geom_degenerate_plane");
            return r;
        }
        const Ex d = simplifyStrong(Mul(Num(-1), geom::dot3(normal, p0)));
        r.solution = Sym("plane: " + geom::plane3Text(normal.x, normal.y,
                                                     normal.z, d));
        r.functions.push_back("plane = " + geom::plane3Text(normal.x, normal.y,
                                                            normal.z, d));
        r.functions.push_back("normal = " +
                              geom::vector3Text(normal.x, normal.y, normal.z));
        geom::addStep(r, "step.title.geom_plane_from_normal",
                      Sym(geom::plane3Text(normal.x, normal.y, normal.z, d)),
                      "step.note.geom_plane_from_normal");
        addCheck(r, "check.geom_plane_contains_point",
                 geom::isZeroEx(planeValue(normal, d, p0)), "", "",
                 "n . P_0 + d = 0");
        addCheck(r, "check.geom_plane_normal_nonzero",
                 !geom::isZeroEx(geom::normSq3(normal)), "", "",
                 "|n| > 0");
        return r;
    }

    if (mode == "plane2lines") {
        geom::Vec3Ex n = geom::cross3(lineDir, secondDir);
        if (geom::isZeroEx(geom::normSq3(n))) {
            geom::failCode(r, "geom_parallel_lines");
            return r;
        }
        const Ex d = simplifyStrong(Mul(Num(-1), geom::dot3(n, linePoint)));
        if (!geom::isZeroEx(planeValue(n, d, secondPoint))) {
            geom::failCode(r, "geom_skew_lines");
            return r;
        }
        r.solution = Sym("plane: " + geom::plane3Text(n.x, n.y, n.z, d));
        r.functions.push_back("plane = " + geom::plane3Text(n.x, n.y, n.z, d));
        r.functions.push_back("normal = " + geom::vector3Text(n.x, n.y, n.z));
        geom::addStep(r, "step.title.geom_plane_from_lines",
                      Sym(geom::plane3Text(n.x, n.y, n.z, d)),
                      "step.note.geom_plane_from_lines");
        addCheck(r, "check.geom_plane_contains_first_line",
                 geom::isZeroEx(geom::dot3(n, lineDir)), "", "",
                 "n . d_1 = 0");
        addCheck(r, "check.geom_plane_contains_second_line",
                 geom::isZeroEx(geom::dot3(n, secondDir)), "", "",
                 "n . d_2 = 0");
        addCheck(r, "check.geom_plane_contains_line_points",
                 geom::isZeroEx(planeValue(n, d, linePoint)) &&
                     geom::isZeroEx(planeValue(n, d, secondPoint)),
                 "", "", "n . P + d = 0");
        return r;
    }

    if (mode == "line_plane") {
        if (geom::isZeroEx(geom::normSq3(normal))) {
            geom::failCode(r, "geom_degenerate_plane");
            return r;
        }
        if (geom::isZeroEx(geom::normSq3(lineDir))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex d = simplifyStrong(Mul(Num(-1), geom::dot3(normal, p0)));
        const Ex denominator = geom::dot3(normal, lineDir);
        if (geom::isZeroEx(denominator)) {
            geom::failCode(r, "geom_line_parallel_plane");
            return r;
        }
        const Ex t = simplifyStrong(
            Mul(Add(geom::dot3(normal, linePoint), d),
                Pow(Mul(Num(-1), denominator), Num(-1))));
        const geom::Vec3Ex hit = scaledAdd(linePoint, t, lineDir);
        r.solution = Sym("P = " + geom::vector3Text(hit.x, hit.y, hit.z));
        r.functions.push_back("plane = " + geom::plane3Text(normal.x, normal.y,
                                                            normal.z, d));
        r.functions.push_back("t = " + toPlain(t));
        r.functions.push_back("intersection = " +
                              geom::vector3Text(hit.x, hit.y, hit.z));
        geom::addStep(r, "step.title.geom_line_plane_intersection",
                      Sym("P = " + geom::vector3Text(hit.x, hit.y, hit.z)),
                      "step.note.geom_line_plane_intersection");
        addCheck(r, "check.geom_intersection_on_plane",
                 geom::isZeroEx(planeValue(normal, d, hit)), "", "",
                 "n . P + d = 0");
        addCheck(r, "check.geom_intersection_on_line",
                 geom::isZeroEx(geom::normSq3(geom::cross3(
                     geom::sub3(hit, linePoint), lineDir))),
                 "", "", "P - P_0 \\parallel d");
        return r;
    }

    if (mode == "plane_plane") {
        if (geom::isZeroEx(geom::normSq3(normal)) ||
            geom::isZeroEx(geom::normSq3(secondNormal))) {
            geom::failCode(r, "geom_degenerate_plane");
            return r;
        }
        const geom::Vec3Ex direction = geom::cross3(normal, secondNormal);
        if (geom::isZeroEx(geom::normSq3(direction))) {
            geom::failCode(r, "geom_parallel_planes");
            return r;
        }
        const std::array<std::array<Ex, 3>, 3> A{{
            {normal.x, normal.y, normal.z},
            {secondNormal.x, secondNormal.y, secondNormal.z},
            {direction.x, direction.y, direction.z},
        }};
        const std::array<Ex, 3> b{simplifyStrong(Mul(Num(-1), planeD)),
                                  simplifyStrong(Mul(Num(-1), secondPlaneD)),
                                  Num(0)};
        const auto sol = geom::solve3x3(A, b);
        if (!sol.unique) {
            geom::failCode(r, "geom_parallel_planes");
            return r;
        }
        const Ex angle = angleBetween(normal, secondNormal);
        r.solution = Sym("line: " + geom::vector3Text(sol.sol.x, sol.sol.y,
                                                      sol.sol.z) +
                         " + t " + geom::vector3Text(direction.x,
                                                     direction.y,
                                                     direction.z));
        r.functions.push_back("plane1 = " + geom::plane3Text(normal.x, normal.y,
                                                             normal.z, planeD));
        r.functions.push_back("plane2 = " + geom::plane3Text(
                                  secondNormal.x, secondNormal.y,
                                  secondNormal.z, secondPlaneD));
        r.functions.push_back("direction = " +
                              geom::vector3Text(direction.x, direction.y,
                                                direction.z));
        r.functions.push_back("point = " + geom::vector3Text(
                                  sol.sol.x, sol.sol.y, sol.sol.z));
        r.functions.push_back("dihedral = " +
                              geom::degreesText(geom::realValue(angle)));
        geom::addStep(r, "step.title.geom_plane_plane_line",
                      Sym("P = " + geom::vector3Text(sol.sol.x, sol.sol.y,
                                                     sol.sol.z) +
                          ",  d = " + geom::vector3Text(direction.x,
                                                        direction.y,
                                                        direction.z)),
                      "step.note.geom_plane_plane_line");
        geom::addStep(r, "step.title.geom_dihedral_angle", angle,
                      "step.note.geom_dihedral_angle");
        addCheck(r, "check.geom_intersection_on_first_plane",
                 geom::isZeroEx(planeValue(normal, planeD, sol.sol)), "", "",
                 "n_1 . P + d_1 = 0");
        addCheck(r, "check.geom_intersection_on_second_plane",
                 geom::isZeroEx(planeValue(secondNormal, secondPlaneD, sol.sol)),
                 "", "", "n_2 . P + d_2 = 0");
        addCheck(r, "check.geom_line_orthogonal_normals",
                 geom::isZeroEx(geom::dot3(direction, normal)) &&
                     geom::isZeroEx(geom::dot3(direction, secondNormal)),
                 "", "", "d \\perp n_1, n_2");
        return r;
    }

    if (mode == "skew") {
        if (geom::isZeroEx(geom::normSq3(lineDir)) ||
            geom::isZeroEx(geom::normSq3(secondDir))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const geom::Vec3Ex normal = geom::cross3(lineDir, secondDir);
        if (geom::isZeroEx(geom::normSq3(normal))) {
            geom::failCode(r, "geom_parallel_lines");
            return r;
        }
        const geom::Vec3Ex delta = geom::sub3(secondPoint, linePoint);
        const Ex distance = simplifyStrong(
            Mul(Fn("abs", {geom::dot3(delta, normal)}),
                Pow(geom::norm3(normal), Num(-1))));
        const Ex dDotD = geom::dot3(lineDir, lineDir);
        const Ex eDotE = geom::dot3(secondDir, secondDir);
        const Ex dDotE = geom::dot3(lineDir, secondDir);
        const auto ts = geom::solve2x2(
            dDotD, Mul(Num(-1), dDotE), geom::dot3(lineDir, delta),
            dDotE, Mul(Num(-1), eDotE), geom::dot3(secondDir, delta));
        if (!ts.unique) {
            geom::failCode(r, "geom_parallel_lines");
            return r;
        }
        const geom::Vec3Ex foot1 = scaledAdd(linePoint, ts.x, lineDir);
        const geom::Vec3Ex foot2 = scaledAdd(secondPoint, ts.y, secondDir);
        const geom::Vec3Ex perpendicular = geom::sub3(foot2, foot1);
        r.solution = Sym("distance = " + toPlain(distance));
        r.functions.push_back("line1 = " + geom::vector3Text(
                                  linePoint.x, linePoint.y, linePoint.z) +
                              " + t " + geom::vector3Text(
                                  lineDir.x, lineDir.y, lineDir.z));
        r.functions.push_back("line2 = " + geom::vector3Text(
                                  secondPoint.x, secondPoint.y, secondPoint.z) +
                              " + s " + geom::vector3Text(
                                  secondDir.x, secondDir.y, secondDir.z));
        r.functions.push_back("distance = " + toPlain(distance));
        r.functions.push_back("foot1 = " + geom::vector3Text(
                                  foot1.x, foot1.y, foot1.z));
        r.functions.push_back("foot2 = " + geom::vector3Text(
                                  foot2.x, foot2.y, foot2.z));
        r.functions.push_back("common_perpendicular = " + geom::vector3Text(
                                  perpendicular.x, perpendicular.y,
                                  perpendicular.z));
        geom::addStep(r, "step.title.geom_skew_distance", distance,
                      "step.note.geom_skew_distance");
        geom::addStep(r, "step.title.geom_common_perpendicular",
                      Sym("F_1 = " + geom::vector3Text(foot1.x, foot1.y,
                                                       foot1.z) +
                          ",  F_2 = " + geom::vector3Text(foot2.x, foot2.y,
                                                         foot2.z)),
                      "step.note.geom_common_perpendicular");
        addCheck(r, "check.geom_common_perpendicular_orthogonal_first",
                 geom::isZeroEx(geom::dot3(perpendicular, lineDir)), "", "",
                 "(F_2 - F_1) . d_1 = 0");
        addCheck(r, "check.geom_common_perpendicular_orthogonal_second",
                 geom::isZeroEx(geom::dot3(perpendicular, secondDir)), "", "",
                 "(F_2 - F_1) . d_2 = 0");
        addCheck(r, "check.geom_skew_distance_matches_segment",
                 geom::nearEqual(distance, geom::norm3(perpendicular)), "", "",
                 "|F_1 F_2| = distance");
        return r;
    }

    geom::failCode(r, "geom_unknown_case");
    return r;
}

// ---------------------------------------------------------------- spheres

Result geomSphere3dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_sphere_3d", "x");

    const std::string mode = lowerText(req.text("case", "from_equation"));

    const geom::Vec3Ex center{geom::parseCoord(req, "cx", "0"),
                              geom::parseCoord(req, "cy", "0"),
                              geom::parseCoord(req, "cz", "0")};
    const Ex radius = geom::parseCoord(req, "r", "5");
    const geom::Vec3Ex point{geom::parseCoord(req, "x0", "3"),
                             geom::parseCoord(req, "y0", "4"),
                             geom::parseCoord(req, "z0", "0")};
    const geom::Vec3Ex normal{geom::parseCoord(req, "nx", "0"),
                              geom::parseCoord(req, "ny", "0"),
                              geom::parseCoord(req, "nz", "1")};
    const Ex planeD = geom::parseCoord(req, "plane_d", "0");
    const geom::Vec3Ex secondCenter{geom::parseCoord(req, "cx2", "4"),
                                    geom::parseCoord(req, "cy2", "0"),
                                    geom::parseCoord(req, "cz2", "0")};
    const Ex secondRadius = geom::parseCoord(req, "r2", "3");

    if (mode == "from_equation") {
        const Ex D = geom::parseCoord(req, "D", "-2");
        const Ex E = geom::parseCoord(req, "E", "-4");
        const Ex F = geom::parseCoord(req, "F", "-6");
        const Ex G = geom::parseCoord(req, "G", "10");
        const Ex cx = simplifyStrong(Mul(Num(Rational(-1, 2)), D));
        const Ex cy = simplifyStrong(Mul(Num(Rational(-1, 2)), E));
        const Ex cz = simplifyStrong(Mul(Num(Rational(-1, 2)), F));
        const Ex radiusSq = simplifyStrong(
            Add({geom::sq(cx), geom::sq(cy), geom::sq(cz),
                 Mul(Num(-1), G)}));
        if (geom::realValue(radiusSq) <= 0.0) {
            geom::failCode(r, "geom_degenerate_sphere");
            return r;
        }
        const Ex rad = simplifyStrong(Sqrt(radiusSq));
        r.solution = Sym("C = " + geom::vector3Text(cx, cy, cz) +
                         ",  R = " + toPlain(rad));
        r.functions.push_back("center = " + geom::vector3Text(cx, cy, cz));
        r.functions.push_back("radius = " + toPlain(rad));
        r.functions.push_back("equation = (x - " + toPlain(cx) +
                              ")^2 + (y - " + toPlain(cy) + ")^2 + (z - " +
                              toPlain(cz) + ")^2 = " + toPlain(radiusSq));
        geom::addStep(r, "step.title.geom_complete_square",
                      Sym("C = " + geom::vector3Text(cx, cy, cz) +
                          ",  R = " + toPlain(rad)),
                      "step.note.geom_complete_square");
        addCheck(r, "check.geom_center_from_coefficients",
                 geom::nearEqual(Add(Mul(Num(2), cx), D), Num(0)) &&
                     geom::nearEqual(Add(Mul(Num(2), cy), E), Num(0)) &&
                     geom::nearEqual(Add(Mul(Num(2), cz), F), Num(0)),
                 "", "", "2C = (-D, -E, -F)");
        addCheck(r, "check.geom_radius_from_coefficients",
                 geom::nearEqual(radiusSq,
                                 Add({geom::sq(cx), geom::sq(cy),
                                      geom::sq(cz), Mul(Num(-1), G)})),
                 "", "", "R^2 = |C|^2 - G");
        return r;
    }

    if (mode == "through4") {
        std::array<geom::Vec3Ex, 4> points{};
        for (int i = 1; i <= 4; ++i) {
            const std::string suffix = std::to_string(i);
            points[static_cast<size_t>(i - 1)] = {
                geom::parseCoord(req, "px" + suffix, i == 2 ? "2" : "0"),
                geom::parseCoord(req, "py" + suffix, i == 3 ? "2" : "0"),
                geom::parseCoord(req, "pz" + suffix, i == 4 ? "2" : "0")};
        }
        std::array<std::array<Ex, 4>, 4> A{};
        std::array<Ex, 4> b{};
        for (int i = 0; i < 4; ++i) {
            const auto& p = points[static_cast<size_t>(i)];
            A[static_cast<size_t>(i)] = {p.x, p.y, p.z, Num(1)};
            b[static_cast<size_t>(i)] = simplifyStrong(Mul(Num(-1),
                                                           geom::normSq3(p)));
        }
        std::array<Ex, 4> coeff{};
        if (!solve4x4(A, b, &coeff)) {
            geom::failCode(r, "geom_coplanar_points");
            return r;
        }
        const Ex cx = simplifyStrong(Mul(Num(Rational(-1, 2)), coeff[0]));
        const Ex cy = simplifyStrong(Mul(Num(Rational(-1, 2)), coeff[1]));
        const Ex cz = simplifyStrong(Mul(Num(Rational(-1, 2)), coeff[2]));
        const Ex radiusSq = simplifyStrong(
            Add({geom::sq(cx), geom::sq(cy), geom::sq(cz),
                 Mul(Num(-1), coeff[3])}));
        if (geom::realValue(radiusSq) <= 0.0) {
            geom::failCode(r, "geom_degenerate_sphere");
            return r;
        }
        const Ex rad = simplifyStrong(Sqrt(radiusSq));
        r.solution = Sym("C = " + geom::vector3Text(cx, cy, cz) +
                         ",  R = " + toPlain(rad));
        r.functions.push_back("center = " + geom::vector3Text(cx, cy, cz));
        r.functions.push_back("radius = " + toPlain(rad));
        for (int i = 0; i < 4; ++i) {
            r.functions.push_back("P" + std::to_string(i + 1) + " = " +
                                  geom::vector3Text(
                                      points[static_cast<size_t>(i)].x,
                                      points[static_cast<size_t>(i)].y,
                                      points[static_cast<size_t>(i)].z));
        }
        geom::addStep(r, "step.title.geom_sphere_through_points",
                      Sym("C = " + geom::vector3Text(cx, cy, cz) +
                          ",  R = " + toPlain(rad)),
                      "step.note.geom_sphere_through_points");
        bool allOnSphere = true;
        for (int i = 0; i < 4; ++i) {
            const auto& p = points[static_cast<size_t>(i)];
            const Ex lhs = geom::normSq3(
                geom::sub3(p, geom::Vec3Ex{cx, cy, cz}));
            if (!geom::nearEqual(lhs, radiusSq)) allOnSphere = false;
        }
        addCheck(r, "check.geom_sphere_contains_points", allOnSphere, "", "",
                 "|P_i - C|^2 = R^2");
        addCheck(r, "check.geom_sphere_points_non_coplanar",
                 !geom::isZeroEx(det4(A)), "", "",
                 "det \\ne 0");
        return r;
    }

    if (mode == "tangent_plane") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const geom::Vec3Ex radial = geom::sub3(point, center);
        if (!geom::nearEqual(geom::normSq3(radial), geom::sq(radius))) {
            geom::failCode(r, "geom_point_not_on_sphere");
            return r;
        }
        const Ex d = simplifyStrong(Mul(Num(-1), geom::dot3(radial, point)));
        r.solution = Sym("plane: " + geom::plane3Text(radial.x, radial.y,
                                                     radial.z, d));
        r.functions.push_back("plane = " + geom::plane3Text(radial.x, radial.y,
                                                            radial.z, d));
        r.functions.push_back("normal = " +
                              geom::vector3Text(radial.x, radial.y, radial.z));
        r.functions.push_back("point = " + geom::vector3Text(point.x, point.y,
                                                             point.z));
        geom::addStep(r, "step.title.geom_tangent_plane",
                      Sym(geom::plane3Text(radial.x, radial.y, radial.z, d)),
                      "step.note.geom_tangent_plane");
        addCheck(r, "check.geom_tangent_plane_contains_point",
                 geom::isZeroEx(planeValue(radial, d, point)), "", "",
                 "n . P + d = 0");
        addCheck(r, "check.geom_tangent_normal_radial",
                 geom::isZeroEx(geom::normSq3(
                     geom::cross3(radial, geom::sub3(point, center)))),
                 "", "", "n \\parallel (P - C)");
        addCheck(r, "check.geom_tangent_point_on_sphere",
                 geom::nearEqual(geom::normSq3(radial), geom::sq(radius)), "",
                 "", "|P - C| = R");
        return r;
    }

    if (mode == "plane_circle") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const Ex normalSq = geom::normSq3(normal);
        if (geom::isZeroEx(normalSq)) {
            geom::failCode(r, "geom_degenerate_plane");
            return r;
        }
        const Ex signedValue = geom::dot3(normal, center);
        const Ex distance = simplifyStrong(
            Mul(Fn("abs", {Add(signedValue, planeD)}),
                Pow(geom::norm3(normal), Num(-1))));
        if (geom::realValue(distance) > geom::realValue(radius) + 1e-9) {
            geom::failCode(r, "geom_plane_misses_sphere");
            return r;
        }
        const Ex scale = simplifyStrong(
            Mul(Add(signedValue, planeD), Pow(normalSq, Num(-1))));
        const geom::Vec3Ex circleCenter =
            geom::sub3(center, geom::scale3(scale, normal));
        const Ex circleRadiusSq = simplifyStrong(
            Add(geom::sq(radius), Mul(Num(-1), geom::sq(distance))));
        const Ex circleRadius = simplifyStrong(Sqrt(circleRadiusSq));
        r.solution = Sym("C' = " + geom::vector3Text(
                             circleCenter.x, circleCenter.y, circleCenter.z) +
                         ",  r = " + toPlain(circleRadius));
        r.functions.push_back("circle_center = " + geom::vector3Text(
                                  circleCenter.x, circleCenter.y,
                                  circleCenter.z));
        r.functions.push_back("circle_radius = " + toPlain(circleRadius));
        r.functions.push_back("distance_to_plane = " + toPlain(distance));
        geom::addStep(r, "step.title.geom_plane_sphere_circle",
                      Sym("C' = " + geom::vector3Text(
                              circleCenter.x, circleCenter.y,
                              circleCenter.z) +
                          ",  r = " + toPlain(circleRadius)),
                      "step.note.geom_plane_sphere_circle");
        addCheck(r, "check.geom_circle_center_on_plane",
                 geom::isZeroEx(planeValue(normal, planeD, circleCenter)), "",
                 "", "n . C' + d = 0");
        addCheck(r, "check.geom_circle_radius_relation",
                 geom::nearEqual(Add(geom::normSq3(geom::sub3(circleCenter,
                                                              center)),
                                     circleRadiusSq),
                                 geom::sq(radius)),
                 "", "", "|C C'|^2 + r^2 = R^2");
        addCheck(r, "check.geom_circle_center_on_normal",
                 geom::isZeroEx(geom::normSq3(geom::cross3(
                     geom::sub3(circleCenter, center), normal))),
                 "", "", "C' - C \\parallel n");
        return r;
    }

    if (mode == "sphere_circle") {
        if (!geom::positive(radius) || !geom::positive(secondRadius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const geom::Vec3Ex delta = geom::sub3(secondCenter, center);
        const Ex distanceSq = geom::normSq3(delta);
        if (geom::isZeroEx(distanceSq)) {
            geom::failCode(r, "geom_concentric_spheres");
            return r;
        }
        const Ex distance = simplifyStrong(Sqrt(distanceSq));
        const double dValue = geom::realValue(distance);
        const double r1Value = geom::realValue(radius);
        const double r2Value = geom::realValue(secondRadius);
        if (dValue > r1Value + r2Value + 1e-9 ||
            dValue < std::fabs(r1Value - r2Value) - 1e-9) {
            geom::failCode(r, "geom_spheres_do_not_intersect");
            return r;
        }
        const Ex along = simplifyStrong(
            Mul(Add({distanceSq, geom::sq(radius),
                     Mul(Num(-1), geom::sq(secondRadius))}),
                Pow(Mul(Num(2), distance), Num(-1))));
        const Ex scale = simplifyStrong(Mul(along, Pow(distance, Num(-1))));
        const geom::Vec3Ex circleCenter =
            geom::add3(center, geom::scale3(scale, delta));
        const Ex circleRadiusSq = simplifyStrong(
            Add(geom::sq(radius), Mul(Num(-1), geom::sq(along))));
        if (geom::realValue(circleRadiusSq) < -1e-9) {
            geom::failCode(r, "geom_spheres_do_not_intersect");
            return r;
        }
        const Ex circleRadius = simplifyStrong(
            Sqrt(geom::realValue(circleRadiusSq) < 0.0 ? Num(0)
                                                       : circleRadiusSq));
        r.solution = Sym("C' = " + geom::vector3Text(
                             circleCenter.x, circleCenter.y, circleCenter.z) +
                         ",  r = " + toPlain(circleRadius));
        r.functions.push_back("center1 = " + geom::vector3Text(
                                  center.x, center.y, center.z));
        r.functions.push_back("center2 = " + geom::vector3Text(
                                  secondCenter.x, secondCenter.y,
                                  secondCenter.z));
        r.functions.push_back("distance = " + toPlain(distance));
        r.functions.push_back("circle_center = " + geom::vector3Text(
                                  circleCenter.x, circleCenter.y,
                                  circleCenter.z));
        r.functions.push_back("circle_radius = " + toPlain(circleRadius));
        geom::addStep(r, "step.title.geom_sphere_sphere_circle",
                      Sym("C' = " + geom::vector3Text(
                              circleCenter.x, circleCenter.y,
                              circleCenter.z) +
                          ",  r = " + toPlain(circleRadius)),
                      "step.note.geom_sphere_sphere_circle");
        addCheck(r, "check.geom_circle_center_on_axis",
                 geom::isZeroEx(geom::normSq3(geom::cross3(
                     geom::sub3(circleCenter, center), delta))),
                 "", "", "C' - C_1 \\parallel C_1 C_2");
        addCheck(r, "check.geom_circle_center_first_distance",
                 geom::nearEqual(Add(geom::normSq3(geom::sub3(circleCenter,
                                                              center)),
                                     circleRadiusSq),
                                 geom::sq(radius)),
                 "", "", "|C_1 C'|^2 + r^2 = R_1^2");
        addCheck(r, "check.geom_circle_center_second_distance",
                 geom::nearEqual(Add(geom::normSq3(geom::sub3(circleCenter,
                                                              secondCenter)),
                                     circleRadiusSq),
                                 geom::sq(secondRadius)),
                 "", "", "|C_2 C'|^2 + r^2 = R_2^2");
        return r;
    }

    geom::failCode(r, "geom_unknown_case");
    return r;
}

// ---------------------------------------------------------------- coordinates

Result geomCoordsConvertTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_coords_convert", "x");

    const std::string system = lowerText(req.text("system", "polar"));
    const Ex radius = geom::parseCoord(req, "r", "2");
    const Ex theta = geom::parseCoord(req, "theta", "60");
    const Ex z = geom::parseCoord(req, "z", "3");
    const Ex rho = geom::parseCoord(req, "rho", "2");
    const Ex phi = geom::parseCoord(req, "phi", "60");

    const Ex cosTheta = geom::cosDeg(theta);
    const Ex sinTheta = geom::sinDeg(theta);
    const Ex cosPhi = geom::cosDeg(phi);
    const Ex sinPhi = geom::sinDeg(phi);

    Ex x = nullptr;
    Ex y = nullptr;
    Ex zOut = nullptr;
    Ex jacobian = nullptr;
    std::string jacobianText;
    std::string differential;

    if (system == "polar") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        x = simplifyStrong(Mul(radius, cosTheta));
        y = simplifyStrong(Mul(radius, sinTheta));
        zOut = Num(0);
        jacobian = radius;
        jacobianText = "r";
        differential = "dA = r dr dtheta";
        r.solution = Sym("(x, y) = (" + toPlain(x) + ", " + toPlain(y) + ")");
        r.functions.push_back("x = " + toPlain(x));
        r.functions.push_back("y = " + toPlain(y));
        r.functions.push_back("r = " + toPlain(radius));
        r.functions.push_back("theta = " + toPlain(theta) + " deg");
    } else if (system == "cylindrical") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        x = simplifyStrong(Mul(radius, cosTheta));
        y = simplifyStrong(Mul(radius, sinTheta));
        zOut = z;
        jacobian = radius;
        jacobianText = "r";
        differential = "dV = r dr dtheta dz";
        r.solution = Sym("(x, y, z) = (" + toPlain(x) + ", " + toPlain(y) +
                         ", " + toPlain(z) + ")");
        r.functions.push_back("x = " + toPlain(x));
        r.functions.push_back("y = " + toPlain(y));
        r.functions.push_back("z = " + toPlain(z));
        r.functions.push_back("r = " + toPlain(radius));
        r.functions.push_back("theta = " + toPlain(theta) + " deg");
    } else if (system == "spherical") {
        if (!geom::positive(rho)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        if (geom::realValue(phi) < 0.0 || geom::realValue(phi) > 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        x = simplifyStrong(Mul(rho, sinPhi, cosTheta));
        y = simplifyStrong(Mul(rho, sinPhi, sinTheta));
        zOut = simplifyStrong(Mul(rho, cosPhi));
        jacobian = simplifyStrong(Mul(geom::sq(rho), sinPhi));
        jacobianText = "rho^2 sin(phi)";
        differential = "dV = rho^2 sin(phi) drho dtheta dphi";
        r.solution = Sym("(x, y, z) = (" + toPlain(x) + ", " + toPlain(y) +
                         ", " + toPlain(zOut) + ")");
        r.functions.push_back("x = " + toPlain(x));
        r.functions.push_back("y = " + toPlain(y));
        r.functions.push_back("z = " + toPlain(zOut));
        r.functions.push_back("rho = " + toPlain(rho));
        r.functions.push_back("theta = " + toPlain(theta) + " deg");
        r.functions.push_back("phi = " + toPlain(phi) + " deg");
    } else {
        geom::failCode(r, "geom_unknown_coordinate_system");
        return r;
    }

    // Differentiate the coordinate map itself.  The symbolic variables stand
    // for the radian coordinates, so the determinant is the true area/volume
    // element; the numeric values are substituted afterwards.
    Ex jacobianDet = nullptr;
    {
        const Ex Rs = Sym("r");
        const Ex Th = Sym("theta");
        const Ex Ph = Sym("phi");
        const Ex Zs = Sym("z");
        Ex mapX = nullptr, mapY = nullptr, mapZ = Num(0);
        const char* varNames[3] = {"r", "theta", "phi"};
        int dim = 2;
        if (system == "polar") {
            mapX = Mul(Rs, Fn("cos", {Th}));
            mapY = Mul(Rs, Fn("sin", {Th}));
        } else if (system == "cylindrical") {
            mapX = Mul(Rs, Fn("cos", {Th}));
            mapY = Mul(Rs, Fn("sin", {Th}));
            mapZ = Zs;
            varNames[2] = "z";
            dim = 3;
        } else {
            mapX = Mul(Rs, Fn("sin", {Ph}), Fn("cos", {Th}));
            mapY = Mul(Rs, Fn("sin", {Ph}), Fn("sin", {Th}));
            mapZ = Mul(Rs, Fn("cos", {Ph}));
            dim = 3;
        }
        Ex J[3][3] = {{Num(0), Num(0), Num(0)},
                      {Num(0), Num(0), Num(0)},
                      {Num(0), Num(0), Num(0)}};
        const Ex rows[3] = {mapX, mapY, mapZ};
        for (int i = 0; i < dim; ++i) {
            for (int j = 0; j < dim; ++j) {
                J[i][j] = simplifyStrong(diff(rows[i], varNames[j]));
            }
        }
        const std::map<std::string, Ex> values = {
            {"r", radius},
            {"theta", geom::radians(theta)},
            {"phi", geom::radians(phi)},
            {"z", z}};
        auto subst = [&](const Ex& e) {
            return simplifyStrong(substituteMany(e, values));
        };
        auto rowText = [&](int i) {
            std::string out = "[";
            for (int j = 0; j < dim; ++j) {
                if (j) out += ", ";
                out += toPlain(subst(J[i][j]));
            }
            return out + "]";
        };
        r.functions.push_back("jacobian_matrix = [" + rowText(0) + ", " +
                              rowText(1) +
                              (dim == 3 ? ", " + rowText(2) : "") + "]");
        if (dim == 2) {
            jacobianDet = simplifyStrong(Add(
                {Mul(subst(J[0][0]), subst(J[1][1])),
                 Mul(Num(-1), Mul(subst(J[0][1]), subst(J[1][0])))}));
        } else {
            std::array<std::array<Ex, 3>, 3> M{};
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) M[i][j] = subst(J[i][j]);
            jacobianDet = simplifyStrong(geom::det3(M));
        }
        r.functions.push_back("jacobian_det = " + toPlain(jacobianDet));
    }

    r.functions.push_back("jacobian = " + jacobianText);
    r.functions.push_back(differential);
    bool detOk = false, jacOk = false;
    const double detValue =
        jacobianDet != nullptr ? geom::realValue(jacobianDet, &detOk) : 0.0;
    const double jacValue = geom::realValue(jacobian, &jacOk);
    // The sign is the orientation of the coordinate ordering; the volume
    // element is the magnitude of the determinant.
    addCheck(r, "check.geom_jacobian_determinant",
             detOk && jacOk &&
                 std::fabs(std::fabs(detValue) - std::fabs(jacValue)) <=
                     1e-9 * std::max(1.0, std::fabs(jacValue)),
             "", "", "|det J| = " + jacobianText);

    // Round trip: rebuild the original radius and azimuth from (x, y, z).
    bool okX = false;
    bool okY = false;
    bool okZ = false;
    const double xv = geom::realValue(x, &okX);
    const double yv = geom::realValue(y, &okY);
    const double zv = geom::realValue(zOut, &okZ);
    const double thetaValue = geom::realValue(theta);
    const double thetaBack = geom::atan2Degrees(yv, xv);
    const double cosBack = std::cos(thetaBack * geom::kPi / 180.0);
    const double sinBack = std::sin(thetaBack * geom::kPi / 180.0);
    const double cosOriginal = std::cos(thetaValue * geom::kPi / 180.0);
    const double sinOriginal = std::sin(thetaValue * geom::kPi / 180.0);
    const bool azimuthRoundTrip =
        std::fabs(cosBack - cosOriginal) <= 1e-7 &&
        std::fabs(sinBack - sinOriginal) <= 1e-7;

    geom::addStep(r, "step.title.geom_coordinate_conversion",
                  Sym("(" + toPlain(x) + ", " + toPlain(y) +
                      (system == "polar" ? "" : ", " + toPlain(zOut)) + ")"),
                  "step.note.geom_coordinate_conversion");
    geom::addStep(r, "step.title.geom_jacobian",
                  Sym(jacobianText + ",  " + differential),
                  "step.note.geom_jacobian");

    if (system == "polar") {
        const Ex radiusBack = simplifyStrong(
            Sqrt(Add(geom::sq(x), geom::sq(y))));
        addCheck(r, "check.geom_polar_radius_round_trip",
                 geom::nearEqual(radiusBack, radius), "", "",
                 "sqrt(x^2 + y^2) = r");
        addCheck(r, "check.geom_azimuth_round_trip", azimuthRoundTrip, "", "",
                 "atan2(y, x) = theta");
        addCheck(r, "check.geom_jacobian_positive", geom::positive(jacobian),
                 "", "", "|J| = r > 0");
        addCheck(r, "check.geom_cartesian_identity",
                 geom::nearEqual(Add(geom::sq(x), geom::sq(y)),
                                 geom::sq(radius)),
                 "", "", "x^2 + y^2 = r^2");
    } else if (system == "cylindrical") {
        const Ex radiusBack = simplifyStrong(
            Sqrt(Add(geom::sq(x), geom::sq(y))));
        addCheck(r, "check.geom_polar_radius_round_trip",
                 geom::nearEqual(radiusBack, radius), "", "",
                 "sqrt(x^2 + y^2) = r");
        addCheck(r, "check.geom_azimuth_round_trip", azimuthRoundTrip, "", "",
                 "atan2(y, x) = theta");
        addCheck(r, "check.geom_height_round_trip",
                 geom::nearEqual(zOut, z), "", "", "z' = z");
        addCheck(r, "check.geom_jacobian_positive", geom::positive(jacobian),
                 "", "", "|J| = r > 0");
    } else {
        const Ex radiusBack = simplifyStrong(
            Sqrt(Add({geom::sq(x), geom::sq(y), geom::sq(zOut)})));
        addCheck(r, "check.geom_radial_round_trip",
                 geom::nearEqual(radiusBack, rho), "", "",
                 "sqrt(x^2 + y^2 + z^2) = rho");
        addCheck(r, "check.geom_azimuth_round_trip", azimuthRoundTrip, "", "",
                 "atan2(y, x) = theta");
        addCheck(r, "check.geom_polar_angle_round_trip",
                 geom::nearEqual(zOut, Mul(rho, cosPhi)), "", "",
                 "z = rho cos(phi)");
        addCheck(r, "check.geom_jacobian_positive", geom::positive(jacobian),
                 "", "", "|J| = rho^2 sin(phi) > 0");
    }
    addCheck(r, "check.geom_coordinate_components_finite",
             okX && okY && okZ && std::isfinite(xv) && std::isfinite(yv) &&
                 std::isfinite(zv),
             "", "", "x, y, z \\in \\mathbb{R}");

    return r;
}

}  // namespace ode
