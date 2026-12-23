// infinit — 3D geometry workbenches: solids implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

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
        diagonal = simplifyStrong(Sqrt(Add(geom::sq(Add(r1, r2)),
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
        if (!geom::positive(Add(Mul(Num(2), bigR), Mul(Num(-1), h)))) {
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
        if (!geom::positive(Add(Mul(Num(2), bigR), Mul(Num(-1), h)))) {
            geom::failCode(r, "geom_invalid_dimensions");
            return r;
        }
        const Ex capRadius = simplifyStrong(
            Sqrt(Mul(h, Add(Mul(Num(2), bigR), Mul(Num(-1), h)))));
        lateral = simplifyStrong(Mul(Num(2), pi, bigR, h));
        // Conical boundary has radius capRadius and slant height bigR.
        baseArea = simplifyStrong(Mul(pi, bigR, capRadius));
        surface = simplifyStrong(Add(lateral, baseArea));
        volume = simplifyStrong(Mul({Num(2), third, pi, geom::sq(bigR), h}));
        diagonal = capRadius;
        hasBase = true;
    } else if (solid == "torus") {
        if (!geom::positive(bigR) || !geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        bool rBigOk = false, rSmallOk = false;
        const double bigRv = geom::realValue(bigR, &rBigOk);
        const double smallRv = geom::realValue(radius, &rSmallOk);
        if (!rBigOk || !rSmallOk || !std::isfinite(bigRv) ||
            !std::isfinite(smallRv) || bigRv < smallRv) {
            geom::failCode(r, "geom_invalid_dimensions");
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

} // namespace ode
