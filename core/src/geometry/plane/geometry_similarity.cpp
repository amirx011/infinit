// infinit — foundational 2D geometry workbenches: similarity implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "geometry/plane/internal.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace geometry_plane_detail;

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
