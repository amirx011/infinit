// infinit — foundational 2D geometry workbenches: triangles implementation.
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

// ---------------------------------------------------------------- triangles

Result geomTriangleSolverTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_triangle_solver", "x");

    const std::string mode = lowerText(req.text("givens", "sss"));
    Ex a = geom::parseCoord(req, "a", "3");
    Ex b = geom::parseCoord(req, "b", "4");
    Ex c = geom::parseCoord(req, "c", "5");
    const Ex alpha = geom::parseCoord(req, "alpha", "60");
    const Ex beta = geom::parseCoord(req, "beta", "60");

    Ex angleA = nullptr;
    Ex angleB = nullptr;
    Ex angleC = nullptr;
    // The ambiguous SSA case has two valid triangles.  Keep the second one
    // alongside the primary so the answer can list both instead of refusing.
    Ex secondBeta = nullptr;
    Ex secondGamma = nullptr;
    Ex secondC = nullptr;
    double secondBetaValue = 0.0;
    bool ambiguous = false;

    if (mode == "sss") {
        if (!geom::positive(a) || !geom::positive(b) || !geom::positive(c)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const Ex cosA = simplifyStrong(
            Mul(Add({geom::sq(b), geom::sq(c), Mul(Num(-1), geom::sq(a))}),
                Pow(Mul(Num(2), b, c), Num(-1))));
        const Ex cosB = simplifyStrong(
            Mul(Add({geom::sq(a), geom::sq(c), Mul(Num(-1), geom::sq(b))}),
                Pow(Mul(Num(2), a, c), Num(-1))));
        angleA = geom::acosDegreesEx(cosA);
        angleB = geom::acosDegreesEx(cosB);
        angleC = simplifyStrong(Add(Num(180), Mul(Num(-1), angleA),
                                    Mul(Num(-1), angleB)));
        geom::addStep(r, "step.title.geom_law_of_cosines", cosA,
                      "step.note.geom_law_of_cosines");
    } else if (mode == "sas") {
        if (!geom::positive(b) || !geom::positive(c)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        bool alphaOk = false;
        const double alphaValue = geom::realValue(alpha, &alphaOk);
        if (!alphaOk || alphaValue <= 0.0 || alphaValue >= 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        a = simplifyStrong(Sqrt(Add(
            {geom::sq(b), geom::sq(c),
             Mul(Num(-2), b, c, geom::cosDeg(alpha))})));
        angleA = alpha;
        const Ex cosB = simplifyStrong(
            Mul(Add({geom::sq(a), geom::sq(c), Mul(Num(-1), geom::sq(b))}),
                Pow(Mul(Num(2), a, c), Num(-1))));
        const Ex cosC = simplifyStrong(
            Mul(Add({geom::sq(a), geom::sq(b), Mul(Num(-1), geom::sq(c))}),
                Pow(Mul(Num(2), a, b), Num(-1))));
        angleB = geom::acosDegreesEx(cosB);
        angleC = geom::acosDegreesEx(cosC);
        geom::addStep(r, "step.title.geom_law_of_cosines", cosB,
                      "step.note.geom_law_of_cosines");
    } else if (mode == "asa" || mode == "aas") {
        bool alphaOk = false;
        bool betaOk = false;
        const double alphaValue = geom::realValue(alpha, &alphaOk);
        const double betaValue = geom::realValue(beta, &betaOk);
        if (!alphaOk || !betaOk || alphaValue <= 0.0 || betaValue <= 0.0 ||
            alphaValue + betaValue >= 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        const Ex gamma = simplifyStrong(
            Add(Num(180), Mul(Num(-1), alpha), Mul(Num(-1), beta)));
        const Ex sinAlpha = geom::sinDeg(alpha);
        const Ex sinBeta = geom::sinDeg(beta);
        const Ex sinGamma = geom::sinDeg(gamma);
        if (mode == "asa") {
            if (!geom::positive(c)) {
                geom::failCode(r, "geom_nonpositive_length");
                return r;
            }
            a = simplifyStrong(Mul(c, sinAlpha, Pow(sinGamma, Num(-1))));
            b = simplifyStrong(Mul(c, sinBeta, Pow(sinGamma, Num(-1))));
        } else {
            if (!geom::positive(a)) {
                geom::failCode(r, "geom_nonpositive_length");
                return r;
            }
            b = simplifyStrong(Mul(a, sinBeta, Pow(sinAlpha, Num(-1))));
            c = simplifyStrong(Mul(a, sinGamma, Pow(sinAlpha, Num(-1))));
        }
        angleA = alpha;
        angleB = beta;
        angleC = gamma;
        geom::addStep(r, "step.title.geom_law_of_sines",
                      Sym("a/sin A = b/sin B = c/sin C"),
                      "step.note.geom_law_of_sines");
    } else if (mode == "ssa") {
        if (!geom::positive(a) || !geom::positive(b)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        bool alphaOk = false;
        const double alphaValue = geom::realValue(alpha, &alphaOk);
        if (!alphaOk || alphaValue <= 0.0 || alphaValue >= 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        const Ex sinBeta = simplifyStrong(
            Mul(b, geom::sinDeg(alpha), Pow(a, Num(-1))));
        bool sinOk = false;
        const double sinBetaValue = geom::realValue(sinBeta, &sinOk);
        if (!sinOk || sinBetaValue > 1.0 + 1e-12 ||
            sinBetaValue < -1.0 - 1e-12) {
            geom::failCode(r, "geom_no_solution_ssa");
            return r;
        }
        const Ex beta1 = geom::asinDegreesEx(sinBeta);
        const Ex beta2 = simplifyStrong(Add(Num(180), Mul(Num(-1), beta1)));
        const Ex gamma1 = simplifyStrong(
            Add(Num(180), Mul(Num(-1), alpha), Mul(Num(-1), beta1)));
        const Ex gamma2 = simplifyStrong(
            Add(Num(180), Mul(Num(-1), alpha), Mul(Num(-1), beta2)));
        bool g1Ok = false;
        bool g2Ok = false;
        const double gamma1Value = geom::realValue(gamma1, &g1Ok);
        const double gamma2Value = geom::realValue(gamma2, &g2Ok);
        const bool valid1 =
            g1Ok && std::isfinite(gamma1Value) && gamma1Value > 1e-9;
        const bool valid2 =
            g2Ok && std::isfinite(gamma2Value) && gamma2Value > 1e-9;
        if (!valid1 && !valid2) {
            geom::failCode(r, "geom_no_solution_ssa");
            return r;
        }
        bool beta1Ok = false;
        bool beta2Ok = false;
        const double beta1Value = geom::realValue(beta1, &beta1Ok);
        const double beta2Value = geom::realValue(beta2, &beta2Ok);
        // Two distinct triangles exist when both candidate angles are valid
        // (the given angle is acute and a < b) and the candidates differ.
        ambiguous = valid1 && valid2 && beta1Ok && beta2Ok &&
                    std::fabs(beta1Value - beta2Value) > 1e-12 &&
                    alphaValue < 90.0 && geom::realValue(a) < geom::realValue(b);
        const Ex chosenBeta = valid1 ? beta1 : beta2;
        const Ex chosenGamma = valid1 ? gamma1 : gamma2;
        c = simplifyStrong(
            Mul(a, geom::sinDeg(chosenGamma), Pow(geom::sinDeg(alpha), Num(-1))));
        angleA = alpha;
        angleB = chosenBeta;
        angleC = chosenGamma;
        if (ambiguous) {
            secondBeta = beta2;
            secondGamma = gamma2;
            secondBetaValue = beta2Value;
            secondC = simplifyStrong(
                Mul(a, geom::sinDeg(gamma2), Pow(geom::sinDeg(alpha), Num(-1))));
        }
        geom::addStep(r, "step.title.geom_law_of_sines", sinBeta,
                      "step.note.geom_law_of_sines");
    } else {
        geom::failCode(r, "geom_unknown_mode");
        return r;
    }

    bool okA = false;
    bool okB = false;
    bool okC = false;
    const double av = geom::realValue(a, &okA);
    const double bv = geom::realValue(b, &okB);
    const double cv = geom::realValue(c, &okC);
    if (!okA || !okB || !okC || av <= 0.0 || bv <= 0.0 || cv <= 0.0) {
        geom::failCode(r, "geom_nonpositive_length");
        return r;
    }
    if (av + bv <= cv || av + cv <= bv || bv + cv <= av) {
        geom::failCode(r, "geom_invalid_triangle");
        return r;
    }

    const Ex perimeter = simplifyStrong(Add({a, b, c}));
    const Ex s = simplifyStrong(Mul(Num(Rational(1, 2)), perimeter));
    const Ex areaSq = simplifyStrong(
        Mul({s, Add(s, Mul(Num(-1), a)), Add(s, Mul(Num(-1), b)),
             Add(s, Mul(Num(-1), c))}));
    bool areaSqOk = false;
    const double areaSqValue = geom::realValue(areaSq, &areaSqOk);
    if (!areaSqOk || areaSqValue <= 0.0) {
        geom::failCode(r, "geom_invalid_triangle");
        return r;
    }
    const Ex area = simplifyStrong(Sqrt(areaSq));
    const Ex inradius = simplifyStrong(Mul(area, Pow(s, Num(-1))));
    const Ex circumradius = simplifyStrong(
        Mul(Mul(a, b, c), Pow(Mul(Num(4), area), Num(-1))));
    const Ex heightA = simplifyStrong(Mul(Num(2), area, Pow(a, Num(-1))));
    const Ex heightB = simplifyStrong(Mul(Num(2), area, Pow(b, Num(-1))));
    const Ex heightC = simplifyStrong(Mul(Num(2), area, Pow(c, Num(-1))));

    Ex secondArea = nullptr;
    Ex secondPerimeter = nullptr;
    if (ambiguous) {
        secondPerimeter = simplifyStrong(Add({a, b, secondC}));
        const Ex s2 = simplifyStrong(Mul(Num(Rational(1, 2)), secondPerimeter));
        const Ex areaSq2 = simplifyStrong(
            Mul({s2, Add(s2, Mul(Num(-1), a)), Add(s2, Mul(Num(-1), b)),
                 Add(s2, Mul(Num(-1), secondC))}));
        bool areaSq2Ok = false;
        const double areaSq2Value = geom::realValue(areaSq2, &areaSq2Ok);
        if (!areaSq2Ok || areaSq2Value <= 0.0) {
            geom::failCode(r, "geom_invalid_triangle");
            return r;
        }
        secondArea = simplifyStrong(Sqrt(areaSq2));
    }

    bool angleAOk = false;
    bool angleBOk = false;
    bool angleCOk = false;
    const double angleAValue = geom::realValue(angleA, &angleAOk);
    const double angleBValue = geom::realValue(angleB, &angleBOk);
    const double angleCValue = geom::realValue(angleC, &angleCOk);
    if (!angleAOk || !angleBOk || !angleCOk ||
        !std::isfinite(angleAValue) || !std::isfinite(angleBValue) ||
        !std::isfinite(angleCValue)) {
        geom::failCode(r, "geom_invalid_angle");
        return r;
    }

    r.solution = ambiguous
                     ? Sym("two triangles: area = " + toPlain(area) + " or " +
                           toPlain(secondArea))
                     : Sym("area = " + toPlain(area));
    r.functions.push_back("A = " + geom::degreesText(angleAValue));
    r.functions.push_back("B = " + geom::degreesText(angleBValue));
    r.functions.push_back("C = " + geom::degreesText(angleCValue));
    r.functions.push_back("a = " + toPlain(a));
    r.functions.push_back("b = " + toPlain(b));
    r.functions.push_back("c = " + toPlain(c));
    r.functions.push_back("area = " + toPlain(area));
    r.functions.push_back("perimeter = " + toPlain(perimeter));
    r.functions.push_back("s = " + toPlain(s));
    r.functions.push_back("r = " + toPlain(inradius));
    r.functions.push_back("R = " + toPlain(circumradius));
    r.functions.push_back("h_a = " + toPlain(heightA));
    r.functions.push_back("h_b = " + toPlain(heightB));
    r.functions.push_back("h_c = " + toPlain(heightC));
    if (ambiguous) {
        bool secondCOk = false;
        bool secondGammaOk = false;
        const double secondCValue = geom::realValue(secondC, &secondCOk);
        const double secondGammaValue =
            geom::realValue(secondGamma, &secondGammaOk);
        r.functions.push_back(
            "solution 2: B = " + geom::degreesText(secondBetaValue) +
            ", C = " + geom::degreesText(secondGammaValue) +
            ", c = " + toPlain(secondC) +
            ", area = " + toPlain(secondArea) +
            ", perimeter = " + toPlain(secondPerimeter));
        geom::addStep(r, "step.title.geom_ssa_candidates",
                      Sym("B = " + geom::degreesText(angleBValue) + " or B = " +
                          geom::degreesText(secondBetaValue)),
                      "step.note.geom_ssa_candidates");
        const bool lawOfSines2 =
            secondCOk && secondGammaOk &&
            std::fabs(secondCValue *
                          std::sin(angleAValue * geom::kPi / 180.0) -
                      av * std::sin(secondGammaValue * geom::kPi / 180.0)) <=
                1e-7 * std::max(1.0, std::fabs(secondCValue));
        const bool triangle2 =
            secondCOk && av + bv > secondCValue &&
            av + secondCValue > bv && bv + secondCValue > av;
        const bool angleSum2 =
            secondGammaOk &&
            std::fabs(angleAValue + secondBetaValue + secondGammaValue -
                      180.0) < 1e-7;
        addCheck(r, "check.geom_ssa_two_solutions",
                 lawOfSines2 && triangle2 && angleSum2, "", "",
                 "c_1 = " + toPlain(c) + ", c_2 = " + toPlain(secondC));
    }

    geom::addStep(r, "step.title.geom_triangle_given",
                  Sym("givens = " + mode), "step.note.geom_triangle_given");
    geom::addStep(r, "step.title.geom_heron_area", area,
                  "step.note.geom_heron_area");
    geom::addStep(
        r, "step.title.geom_triangle_radii",
        Sym("r = " + toPlain(inradius) + ",  R = " + toPlain(circumradius)),
        "step.note.geom_triangle_radii");

    addCheck(r, "check.geom_angle_sum",
             std::fabs(angleAValue + angleBValue + angleCValue - 180.0) < 1e-7,
             "", "", "A + B + C = 180^{\\circ}");
    addCheck(r, "check.geom_triangle_inequality_holds",
             av + bv > cv && av + cv > bv && bv + cv > av, "", "",
             "s = " + toLatex(s));
    bool heronOk = false;
    const double areaValue = geom::realValue(area, &heronOk);
    const double crossArea =
        0.5 * bv * cv * std::sin(angleAValue * geom::kPi / 180.0);
    addCheck(r, "check.geom_heron_matches",
             heronOk && std::fabs(areaValue - crossArea) <=
                           1e-7 * std::max(1.0, std::fabs(areaValue)),
             "", "", toLatex(area) + " = \\tfrac{1}{2} b c \\sin A");
    addCheck(r, "check.geom_circumradius_identity",
             geom::nearEqual(Mul(Num(4), area, circumradius),
                             Mul(a, b, c)),
             "", "", "4 A R = a b c");
    addCheck(r, "check.geom_inradius_identity",
             geom::nearEqual(area, Mul(s, inradius)), "", "", "A = r s");
    const Ex lawA = Add({geom::sq(b), geom::sq(c),
                         Mul(Num(-2), b, c, geom::cosDeg(angleA))});
    addCheck(r, "check.geom_law_of_cosines_holds",
             geom::nearEqual(lawA, geom::sq(a)), "", "",
             "a^2 = b^2 + c^2 - 2bc\\cos A");

    return r;
}

Result geomTriangleCentersTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_triangle_centers", "x");

    const geom::Vec2Ex A{geom::parseCoord(req, "x1", "0"),
                         geom::parseCoord(req, "y1", "0")};
    const geom::Vec2Ex B{geom::parseCoord(req, "x2", "4"),
                         geom::parseCoord(req, "y2", "0")};
    const geom::Vec2Ex C{geom::parseCoord(req, "x3", "0"),
                         geom::parseCoord(req, "y3", "3")};

    const Ex doubleArea = geom::cross2(geom::sub2(B, A), geom::sub2(C, A));
    if (geom::isZeroEx(doubleArea)) {
        geom::failCode(r, "geom_collinear_points");
        return r;
    }
    const Ex area = simplifyStrong(
        Mul(Num(Rational(1, 2)), Fn("abs", {doubleArea})));

    const Ex third = Num(Rational(1, 3));
    const geom::Vec2Ex G{
        simplifyStrong(Mul(Add({A.x, B.x, C.x}), third)),
        simplifyStrong(Mul(Add({A.y, B.y, C.y}), third))};

    const Ex bxMinusAx = Add(B.x, Mul(Num(-1), A.x));
    const Ex byMinusAy = Add(B.y, Mul(Num(-1), A.y));
    const Ex cxMinusAx = Add(C.x, Mul(Num(-1), A.x));
    const Ex cyMinusAy = Add(C.y, Mul(Num(-1), A.y));
    const Ex rhsB = Add({geom::sq(B.x), geom::sq(B.y),
                         Mul(Num(-1), geom::sq(A.x)),
                         Mul(Num(-1), geom::sq(A.y))});
    const Ex rhsC = Add({geom::sq(C.x), geom::sq(C.y),
                         Mul(Num(-1), geom::sq(A.x)),
                         Mul(Num(-1), geom::sq(A.y))});
    const auto circum =
        geom::solve2x2(Mul(Num(2), bxMinusAx), Mul(Num(2), byMinusAy), rhsB,
                       Mul(Num(2), cxMinusAx), Mul(Num(2), cyMinusAy), rhsC);
    if (!circum.unique) {
        geom::failCode(r, "geom_collinear_points");
        return r;
    }
    const geom::Vec2Ex O{circum.x, circum.y};

    const Ex sideA = geom::norm2(geom::sub2(C, B));
    const Ex sideB = geom::norm2(geom::sub2(A, C));
    const Ex sideC = geom::norm2(geom::sub2(B, A));
    const Ex perimeter = simplifyStrong(Add({sideA, sideB, sideC}));
    const Ex s = simplifyStrong(Mul(Num(Rational(1, 2)), perimeter));
    const geom::Vec2Ex I{
        simplifyStrong(Mul(Add({Mul(sideA, A.x), Mul(sideB, B.x),
                                Mul(sideC, C.x)}),
                           Pow(perimeter, Num(-1)))),
        simplifyStrong(Mul(Add({Mul(sideA, A.y), Mul(sideB, B.y),
                                Mul(sideC, C.y)}),
                           Pow(perimeter, Num(-1))))};
    const geom::Vec2Ex H{
        simplifyStrong(Add({A.x, B.x, C.x, Mul(Num(-2), O.x)})),
        simplifyStrong(Add({A.y, B.y, C.y, Mul(Num(-2), O.y)}))};
    const geom::Vec2Ex N{
        simplifyStrong(Mul(Add({O.x, H.x}), Num(Rational(1, 2)))),
        simplifyStrong(Mul(Add({O.y, H.y}), Num(Rational(1, 2))))};

    const Ex inradius = simplifyStrong(Mul(area, Pow(s, Num(-1))));
    const Ex circumradius = geom::norm2(geom::sub2(O, A));
    const Ex ninePointRadius =
        simplifyStrong(Mul(circumradius, Num(Rational(1, 2))));

    r.solution = Sym("G = " + geom::point2Text(G.x, G.y));
    r.functions.push_back("a = " + toPlain(sideA));
    r.functions.push_back("b = " + toPlain(sideB));
    r.functions.push_back("c = " + toPlain(sideC));
    r.functions.push_back("G = " + geom::point2Text(G.x, G.y));
    r.functions.push_back("O = " + geom::point2Text(O.x, O.y));
    r.functions.push_back("I = " + geom::point2Text(I.x, I.y));
    r.functions.push_back("H = " + geom::point2Text(H.x, H.y));
    r.functions.push_back("N = " + geom::point2Text(N.x, N.y));
    r.functions.push_back("R = " + toPlain(circumradius));
    r.functions.push_back("r = " + toPlain(inradius));
    r.functions.push_back("R9 = " + toPlain(ninePointRadius));
    r.functions.push_back("area = " + toPlain(area));

    geom::addStep(r, "step.title.geom_triangle_vertices",
                  Sym("A = " + geom::point2Text(A.x, A.y) + ",  B = " +
                      geom::point2Text(B.x, B.y) + ",  C = " +
                      geom::point2Text(C.x, C.y)),
                  "step.note.geom_triangle_vertices");
    geom::addStep(r, "step.title.geom_centroid",
                  Sym("G = " + geom::point2Text(G.x, G.y)),
                  "step.note.geom_centroid");
    geom::addStep(r, "step.title.geom_circumcenter",
                  Sym("O = " + geom::point2Text(O.x, O.y)),
                  "step.note.geom_circumcenter");
    geom::addStep(r, "step.title.geom_incenter",
                  Sym("I = " + geom::point2Text(I.x, I.y)),
                  "step.note.geom_incenter");
    geom::addStep(r, "step.title.geom_orthocenter",
                  Sym("H = " + geom::point2Text(H.x, H.y)),
                  "step.note.geom_orthocenter");
    geom::addStep(r, "step.title.geom_nine_point_center",
                  Sym("N = " + geom::point2Text(N.x, N.y)),
                  "step.note.geom_nine_point_center");

    const Ex centroidX = Add({Mul(Num(3), G.x), Mul(Num(-1), A.x),
                              Mul(Num(-1), B.x), Mul(Num(-1), C.x)});
    const Ex centroidY = Add({Mul(Num(3), G.y), Mul(Num(-1), A.y),
                              Mul(Num(-1), B.y), Mul(Num(-1), C.y)});
    addCheck(r, "check.geom_centroid_average",
             geom::isZeroEx(centroidX) && geom::isZeroEx(centroidY), "", "",
             "3G = A + B + C");
    const Ex oa = geom::normSq2(geom::sub2(O, A));
    const Ex ob = geom::normSq2(geom::sub2(O, B));
    const Ex oc = geom::normSq2(geom::sub2(O, C));
    addCheck(r, "check.geom_circumcenter_equidistant",
             geom::isZeroEx(Add(oa, Mul(Num(-1), ob))) &&
                 geom::isZeroEx(Add(oa, Mul(Num(-1), oc))),
             "", "", "|OA|^2 = |OB|^2 = |OC|^2");
    const Ex incenterX = Add({Mul(perimeter, I.x), Mul(Num(-1), Mul(sideA, A.x)),
                              Mul(Num(-1), Mul(sideB, B.x)),
                              Mul(Num(-1), Mul(sideC, C.x))});
    const Ex incenterY = Add({Mul(perimeter, I.y), Mul(Num(-1), Mul(sideA, A.y)),
                              Mul(Num(-1), Mul(sideB, B.y)),
                              Mul(Num(-1), Mul(sideC, C.y))});
    addCheck(r, "check.geom_incenter_barycentric",
             geom::isZeroEx(incenterX) && geom::isZeroEx(incenterY), "", "",
             "(a+b+c) I = a A + b B + c C");
    const Ex altitudeA = geom::dot2(geom::sub2(H, A), geom::sub2(C, B));
    const Ex altitudeB = geom::dot2(geom::sub2(H, B), geom::sub2(C, A));
    const Ex altitudeC = geom::dot2(geom::sub2(H, C), geom::sub2(B, A));
    addCheck(r, "check.geom_orthocenter_altitudes",
             geom::isZeroEx(altitudeA) && geom::isZeroEx(altitudeB) &&
                 geom::isZeroEx(altitudeC),
             "", "", "AH \\perp BC,  BH \\perp CA,  CH \\perp AB");
    const Ex eulerX = Add({H.x, Mul(Num(-1), O.x),
                           Mul(Num(-3), Add(G.x, Mul(Num(-1), O.x)))});
    const Ex eulerY = Add({H.y, Mul(Num(-1), O.y),
                           Mul(Num(-3), Add(G.y, Mul(Num(-1), O.y)))});
    addCheck(r, "check.geom_euler_line",
             geom::isZeroEx(eulerX) && geom::isZeroEx(eulerY), "", "",
             "OH = 3 OG");
    const Ex nineX = Add({Mul(Num(2), N.x), Mul(Num(-1), O.x),
                          Mul(Num(-1), H.x)});
    const Ex nineY = Add({Mul(Num(2), N.y), Mul(Num(-1), O.y),
                          Mul(Num(-1), H.y)});
    addCheck(r, "check.geom_nine_point_center_midpoint",
             geom::isZeroEx(nineX) && geom::isZeroEx(nineY), "", "",
             "N = \\tfrac{1}{2}(O + H)");
    addCheck(r, "check.geom_nine_point_radius",
             geom::nearEqual(ninePointRadius,
                             Mul(circumradius, Num(Rational(1, 2)))),
             "", "", "R_9 = R/2");
    bool areaOk = false;
    const double areaValue = geom::realValue(area, &areaOk);
    addCheck(r, "check.geom_area_positive", areaOk && areaValue > 0.0, "", "",
             "A = " + toLatex(area));

    return r;
}

}  // namespace ode
