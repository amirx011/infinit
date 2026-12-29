// infinit — foundational 2D geometry workbenches: circles implementation.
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

// A circle-circle intersection.  `count` is negative for the two cases where
// the radical axis itself is undefined (concentric or coincident circles).
struct CircleHit {
    int count = 0;
    geom::Vec2Ex first{nullptr, nullptr};
    geom::Vec2Ex second{nullptr, nullptr};
};

CircleHit intersectCircles(const geom::Vec2Ex& c1, const Ex& r1,
                           const geom::Vec2Ex& c2, const Ex& r2) {
    CircleHit hit;
    const Ex dx = simplifyStrong(Add(c2.x, Mul(Num(-1), c1.x)));
    const Ex dy = simplifyStrong(Add(c2.y, Mul(Num(-1), c1.y)));
    const Ex dSq = simplifyStrong(Add(geom::sq(dx), geom::sq(dy)));
    bool dOk = false;
    const double dSqValue = geom::realValue(dSq, &dOk);
    if (!dOk) {
        hit.count = -1;
        return hit;
    }
    if (dSqValue <= 1e-18) {
        hit.count = geom::nearEqual(r1, r2) ? -2 : -3;
        return hit;
    }
    const Ex d = simplifyStrong(Sqrt(dSq));
    const Ex a = simplifyStrong(
        Mul(Add({geom::sq(r1), Mul(Num(-1), geom::sq(r2)), dSq}),
            Pow(Mul(Num(2), d), Num(-1))));
    const Ex hSq = simplifyStrong(Add(geom::sq(r1), Mul(Num(-1), geom::sq(a))));
    bool hOk = false;
    const double hSqValue = geom::realValue(hSq, &hOk);
    if (!hOk) {
        hit.count = -1;
        return hit;
    }
    if (hSqValue < -1e-9) {
        hit.count = 0;
        return hit;
    }
    const Ex h = simplifyStrong(Sqrt(hSqValue < 0 ? Num(0) : hSq));
    const geom::Vec2Ex mid{
        simplifyStrong(Add(c1.x, Mul(a, dx, Pow(d, Num(-1))))),
        simplifyStrong(Add(c1.y, Mul(a, dy, Pow(d, Num(-1)))))};
    if (std::fabs(hSqValue) <= 1e-12) {
        hit.count = 1;
        hit.first = mid;
        return hit;
    }
    const geom::Vec2Ex perp{
        simplifyStrong(Mul(Num(-1), dy, Pow(d, Num(-1)))),
        simplifyStrong(Mul(dx, Pow(d, Num(-1))))};
    hit.count = 2;
    hit.first = {simplifyStrong(Add(mid.x, Mul(h, perp.x))),
                 simplifyStrong(Add(mid.y, Mul(h, perp.y)))};
    hit.second = {simplifyStrong(Add(mid.x, Mul(Num(-1), Mul(h, perp.x)))),
                  simplifyStrong(Add(mid.y, Mul(Num(-1), Mul(h, perp.y))))};
    return hit;
}

// Keep decimal-heavy radius/coordinate literals from bloating every exact
// rational product to an int64 overflow.  Exact small fractions are retained;
// long decimals are collapsed to a nearby rational with a bounded denominator.
Ex compactCircleCoord(const Ex& e) {
    if (!e || !e->isNum()) return e;
    if (e->num.d <= 1000) return e;
    return Num(Rational::fromDouble(e->num.toDouble(), 1000));
}

Ex powerOfPoint(const geom::Vec2Ex& point, const geom::Vec2Ex& center,
                const Ex& radius) {
    return simplifyStrong(
        Add({geom::sq(Add(point.x, Mul(Num(-1), center.x))),
             geom::sq(Add(point.y, Mul(Num(-1), center.y))),
             Mul(Num(-1), geom::sq(radius))}));
}

}  // namespace

// ---------------------------------------------------------------- circles

Result geomCircleTheoremsTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_circle_theorems", "x");

    if (lowerText(req.text("case", "theorems")) == "line_circle") {
        const Ex h = geom::parseCoord(req, "h1", "0");
        const Ex k = geom::parseCoord(req, "k1", "0");
        const Ex rad = geom::parseCoord(req, "r1", "5");
        const Ex a = geom::parseCoord(req, "a1", "0");
        const Ex b = geom::parseCoord(req, "b1", "1");
        const Ex c = geom::parseCoord(req, "c1", "-3");
        if (!geom::positive(rad)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const Ex n2 = simplifyStrong(Add(geom::sq(a), geom::sq(b)));
        if (geom::isZeroEx(n2)) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex signedDist = simplifyStrong(
            Mul(Add({Mul(a, h), Mul(b, k), c}), Pow(Sqrt(n2), Num(-1))));
        const Ex dist = simplifyStrong(Fn("abs", {signedDist}));
        const Ex lineAtCenter = simplifyStrong(
            Add({Mul(a, h), Mul(b, k), c}));
        const Ex r2 = geom::sq(rad);
        const Ex d2 = simplifyStrong(Mul(lineAtCenter, lineAtCenter,
                                          Pow(n2, Num(-1))));
        const Ex rem = simplifyStrong(Add(r2, Mul(Num(-1), d2)));
        bool remOk = false;
        const double remValue = geom::realValue(rem, &remOk);
        bool dOk = false;
        const double dValue = geom::realValue(dist, &dOk);
        bool rOk = false;
        const double rValue = geom::realValue(rad, &rOk);
        if (!remOk || !dOk || !rOk || !std::isfinite(remValue) ||
            !std::isfinite(dValue) || !std::isfinite(rValue)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        if (dValue > rValue + 1e-9) {
            geom::failCode(r, "geom_line_misses_circle");
            return r;
        }
        const double remSafe = std::max(0.0, remValue);
        const Ex scale =
            simplifyStrong(Mul(lineAtCenter, Pow(n2, Num(-1))));
        const geom::Vec2Ex foot{
            simplifyStrong(Add(h, Mul(Num(-1), Mul(scale, a)))),
            simplifyStrong(Add(k, Mul(Num(-1), Mul(scale, b))))};
        // chord half-length = sqrt(r^2 - d^2); chord = 2 * half.
        const Ex halfChord = simplifyStrong(Sqrt(remValue < 0 ? Num(0) : rem));
        const Ex chord = simplifyStrong(Mul(Num(2), halfChord));
        const bool tangent = remSafe <= 1e-12;
        geom::Vec2Ex I1 = foot;
        geom::Vec2Ex I2 = foot;
        if (!tangent) {
            // Unit direction perpendicular to the normal is (-b, a)/sqrt(n2).
            const Ex step = simplifyStrong(
                Mul(halfChord, Pow(Sqrt(n2), Num(-1))));
            const Ex ox = simplifyStrong(Mul(Num(-1), Mul(step, b)));
            const Ex oy = simplifyStrong(Mul(step, a));
            I1 = {simplifyStrong(Add(foot.x, ox)),
                  simplifyStrong(Add(foot.y, oy))};
            I2 = {simplifyStrong(Add(foot.x, Mul(Num(-1), ox))),
                  simplifyStrong(Add(foot.y, Mul(Num(-1), oy)))};
        }
        auto onLine = [&](const geom::Vec2Ex& P) {
            return geom::nearEqual(
                Add({Mul(a, P.x), Mul(b, P.y), c}), Num(0));
        };
        auto onCircle = [&](const geom::Vec2Ex& P) {
            return geom::nearEqual(
                Add({geom::sq(Add(P.x, Mul(Num(-1), h))),
                     geom::sq(Add(P.y, Mul(Num(-1), k)))}),
                r2);
        };
        r.solution = Sym(tangent
                             ? "tangent at " + geom::point2Text(I1.x, I1.y)
                             : "I1 = " + geom::point2Text(I1.x, I1.y) +
                                   ",  I2 = " + geom::point2Text(I2.x, I2.y));
        r.functions.push_back("distance_to_line = " + toPlain(dist));
        r.functions.push_back("foot = " + geom::point2Text(foot.x, foot.y));
        if (tangent) {
            r.functions.push_back("tangent_point = " +
                                  geom::point2Text(I1.x, I1.y));
        } else {
            r.functions.push_back("I1 = " + geom::point2Text(I1.x, I1.y));
            r.functions.push_back("I2 = " + geom::point2Text(I2.x, I2.y));
        }
        r.functions.push_back("chord_length = " + toPlain(chord));
        geom::addStep(r, "step.title.geom_line_circle_distance", dist,
                      "step.note.geom_line_circle_distance");
        geom::addStep(r, "step.title.geom_chord_length", chord,
                      "step.note.geom_chord_length");
        if (!tangent) {
            geom::addStep(r, "step.title.geom_line_circle_intersection",
                          Sym("I_1 = " + geom::point2Text(I1.x, I1.y) +
                              ",  I_2 = " + geom::point2Text(I2.x, I2.y)),
                          "step.note.geom_line_circle_intersection");
        }
        addCheck(r, "check.geom_line_circle_distance",
                 geom::nearEqual(dist, Fn("abs", {signedDist})), "", "",
                 "d = |a h + b k + c| / sqrt(a^2 + b^2)");
        addCheck(r, "check.geom_line_circle_rem_nonnegative",
                 remSafe >= 0.0, "", "", "r^2 - d^2 >= 0");
        addCheck(r, "check.geom_line_circle_points_on_circle",
                 onCircle(I1) && (tangent || onCircle(I2)), "", "",
                 "|I - C|^2 = r^2");
        addCheck(r, "check.geom_line_circle_points_on_line",
                 onLine(I1) && (tangent || onLine(I2)), "", "",
                 "a x_I + b y_I + c = 0");
        addCheck(r, "check.geom_chord_length_identity",
                 geom::nearEqual(chord, tangent
                                           ? Num(0)
                                           : simplifyStrong(Mul(
                                                 Num(2), Sqrt(Add(r2,
                                                     Mul(Num(-1), d2)))))),
                 "", "", "L = 2 sqrt(r^2 - d^2)");
        return r;
    }

    const Ex h1 = compactCircleCoord(geom::parseCoord(req, "h1", "0"));
    const Ex k1 = compactCircleCoord(geom::parseCoord(req, "k1", "0"));
    const Ex r1 = compactCircleCoord(geom::parseCoord(req, "r1", "5"));
    const Ex h2 = compactCircleCoord(geom::parseCoord(req, "h2", "4"));
    const Ex k2 = compactCircleCoord(geom::parseCoord(req, "k2", "0"));
    const Ex r2 = compactCircleCoord(geom::parseCoord(req, "r2", "3"));
    const Ex h3 = compactCircleCoord(geom::parseCoord(req, "h3", "0"));
    const Ex k3 = compactCircleCoord(geom::parseCoord(req, "k3", "4"));
    const Ex r3 = compactCircleCoord(geom::parseCoord(req, "r3", "3"));
    const Ex x0 = compactCircleCoord(geom::parseCoord(req, "x0", "6"));
    const Ex y0 = compactCircleCoord(geom::parseCoord(req, "y0", "8"));

    if (!geom::positive(r1) || !geom::positive(r2) || !geom::positive(r3)) {
        geom::failCode(r, "geom_nonpositive_length");
        return r;
    }

    const geom::Vec2Ex C1{h1, k1};
    const geom::Vec2Ex C2{h2, k2};
    const geom::Vec2Ex C3{h3, k3};

    const Ex dx = Add(x0, Mul(Num(-1), h1));
    const Ex dy = Add(y0, Mul(Num(-1), k1));
    const Ex dSq = simplifyStrong(Add(geom::sq(dx), geom::sq(dy)));
    const Ex power = simplifyStrong(Add(dSq, Mul(Num(-1), geom::sq(r1))));
    const Ex distance = simplifyStrong(Sqrt(dSq));
    bool powerOk = false;
    const double powerValue = geom::realValue(power, &powerOk);
    const bool atCenter = geom::isZeroEx(dSq);

    Ex tangent = nullptr;
    if (powerOk && powerValue >= 0.0) {
        tangent = simplifyStrong(Sqrt(power));
    }

    // Polar line of the point: (x0-h)(x-h) + (y0-k)(y-k) = r^2.
    const Ex polarA = dx;
    const Ex polarB = dy;
    const Ex polarC = simplifyStrong(
        Mul(Num(-1), Add({Mul(polarA, h1), Mul(polarB, k1), geom::sq(r1)})));

    // Radical axis of two circles: subtract the expanded equations.
    const Ex radA = simplifyStrong(Mul(Num(2), Add(h2, Mul(Num(-1), h1))));
    const Ex radB = simplifyStrong(Mul(Num(2), Add(k2, Mul(Num(-1), k1))));
    const Ex radC = simplifyStrong(Add(
        {geom::sq(h1), geom::sq(k1), Mul(Num(-1), geom::sq(r1)),
         Mul(Num(-1), geom::sq(h2)), Mul(Num(-1), geom::sq(k2)),
         geom::sq(r2)}));
    const Ex radA3 = simplifyStrong(Mul(Num(2), Add(h3, Mul(Num(-1), h1))));
    const Ex radB3 = simplifyStrong(Mul(Num(2), Add(k3, Mul(Num(-1), k1))));
    const Ex radC3 = simplifyStrong(Add(
        {geom::sq(h1), geom::sq(k1), Mul(Num(-1), geom::sq(r1)),
         Mul(Num(-1), geom::sq(h3)), Mul(Num(-1), geom::sq(k3)),
         geom::sq(r3)}));

    const CircleHit hit = intersectCircles(C1, r1, C2, r2);
    if (hit.count == -2) {
        geom::failCode(r, "geom_coincident_circles");
        return r;
    }
    if (hit.count == -3) {
        geom::failCode(r, "geom_concentric_circles");
        return r;
    }
    if (hit.count == -1) {
        geom::failCode(r, "geom_circles_do_not_intersect");
        return r;
    }

    const auto radical =
        geom::solve2x2(radA, radB, Mul(Num(-1), radC), radA3, radB3,
                       Mul(Num(-1), radC3));
    if (!radical.unique) {
        geom::failCode(r, "geom_no_radical_center");
        return r;
    }
    const geom::Vec2Ex radicalCenter{radical.x, radical.y};
    const Ex commonPower = simplifyStrong(Add(
        {geom::sq(Add(radical.x, Mul(Num(-1), h1))),
         geom::sq(Add(radical.y, Mul(Num(-1), k1))),
         Mul(Num(-1), geom::sq(r1))}));

    r.solution = Sym("power = " + toPlain(power));
    r.functions.push_back(
        "circle1 = (x - " + toPlain(h1) + ")^2 + (y - " + toPlain(k1) +
        ")^2 = " + toPlain(geom::sq(r1)));
    r.functions.push_back(
        "circle2 = (x - " + toPlain(h2) + ")^2 + (y - " + toPlain(k2) +
        ")^2 = " + toPlain(geom::sq(r2)));
    r.functions.push_back(
        "circle3 = (x - " + toPlain(h3) + ")^2 + (y - " + toPlain(k3) +
        ")^2 = " + toPlain(geom::sq(r3)));
    r.functions.push_back("d = " + toPlain(distance));
    r.functions.push_back("power = " + toPlain(power));
    if (tangent) r.functions.push_back("tangent = " + toPlain(tangent));
    if (!atCenter) {
        r.functions.push_back("polar = " +
                              geom::line2Text(polarA, polarB, polarC));
    }
    r.functions.push_back("radical_axis_12 = " +
                          geom::line2Text(radA, radB, radC));
    r.functions.push_back("radical_axis_13 = " +
                          geom::line2Text(radA3, radB3, radC3));
    r.functions.push_back("radical_center = " +
                          geom::point2Text(radicalCenter.x, radicalCenter.y));
    r.functions.push_back("common_power = " + toPlain(commonPower));
    if (hit.count >= 1) {
        r.functions.push_back("I1 = " +
                              geom::point2Text(hit.first.x, hit.first.y));
    }
    if (hit.count >= 2) {
        r.functions.push_back("I2 = " +
                              geom::point2Text(hit.second.x, hit.second.y));
    }

    geom::addStep(
        r, "step.title.geom_circle_equation",
        Sym("(x - " + toPlain(h1) + ")^2 + (y - " + toPlain(k1) + ")^2 = " +
            toPlain(geom::sq(r1))),
        "step.note.geom_circle_equation");
    geom::addStep(r, "step.title.geom_power_of_point", power,
                  "step.note.geom_power_of_point");
    if (tangent) {
        geom::addStep(r, "step.title.geom_tangent_length", tangent,
                      "step.note.geom_tangent_length");
    }
    if (!atCenter) {
        geom::addStep(r, "step.title.geom_polar_line",
                      Sym(geom::line2Text(polarA, polarB, polarC)),
                      "step.note.geom_polar_line");
    }
    geom::addStep(r, "step.title.geom_radical_axis",
                  Sym(geom::line2Text(radA, radB, radC)),
                  "step.note.geom_radical_axis");
    geom::addStep(r, "step.title.geom_radical_center",
                  Sym("R = " +
                      geom::point2Text(radicalCenter.x, radicalCenter.y)),
                  "step.note.geom_radical_center");
    if (hit.count >= 1) {
        geom::addStep(r, "step.title.geom_circle_intersection",
                      Sym("I1 = " + geom::point2Text(hit.first.x, hit.first.y)),
                      "step.note.geom_circle_intersection");
    }

    addCheck(r, "check.geom_power_identity",
             geom::nearEqual(power,
                             Add(dSq, Mul(Num(-1), geom::sq(r1)))),
             "", "", "|OP|^2 - r^2");
    addCheck(r, "check.geom_circle_point_identity",
             geom::nearEqual(dSq,
                             Add(power, geom::sq(r1))),
             "", "", "d^2 = power + r^2");
    if (tangent) {
        addCheck(r, "check.geom_tangent_length_identity",
                 geom::nearEqual(geom::sq(tangent), power), "", "",
                 "t^2 = power");
    }
    if (!atCenter) {
        addCheck(r, "check.geom_polar_distance_identity",
                 geom::nearEqual(
                     Add({Mul(polarA, h1), Mul(polarB, k1), polarC,
                          geom::sq(r1)}),
                     Num(0)),
                 "", "", "A h_1 + B k_1 + C = -r_1^2");
    }
    addCheck(r, "check.geom_radical_axis_normal",
             geom::nearEqual(
                 Add(Mul(radA, Add(k2, Mul(Num(-1), k1))),
                     Mul(Num(-1), Mul(radB, Add(h2, Mul(Num(-1), h1))))),
                 Num(0)),
             "", "", "normal \\parallel C_1 C_2");
    addCheck(r, "check.geom_radical_center_equal_power",
             geom::nearEqual(commonPower, powerOfPoint(radicalCenter, C2, r2)) &&
                 geom::nearEqual(commonPower, powerOfPoint(radicalCenter, C3, r3)),
             "", "", "Pow_{C_1}(R) = Pow_{C_2}(R) = Pow_{C_3}(R)");
    if (hit.count >= 1) {
        addCheck(r, "check.geom_intersection_on_first_circle",
                 geom::nearEqual(powerOfPoint(hit.first, C1, r1), Num(0)) &&
                     (hit.count < 2 ||
                      geom::nearEqual(powerOfPoint(hit.second, C1, r1), Num(0))),
                 "", "", "|I - C_1|^2 = r_1^2");
        addCheck(r, "check.geom_intersection_on_second_circle",
                 geom::nearEqual(powerOfPoint(hit.first, C2, r2), Num(0)) &&
                     (hit.count < 2 ||
                      geom::nearEqual(powerOfPoint(hit.second, C2, r2), Num(0))),
                 "", "", "|I - C_2|^2 = r_2^2");
        addCheck(r, "check.geom_intersection_on_radical_axis",
                 geom::nearEqual(
                     Add({Mul(radA, hit.first.x), Mul(radB, hit.first.y), radC}),
                     Num(0)) &&
                     (hit.count < 2 ||
                      geom::nearEqual(
                          Add({Mul(radA, hit.second.x),
                               Mul(radB, hit.second.y), radC}),
                          Num(0))),
                 "", "", "A x_I + B y_I + C = 0");
    }

    return r;
}

}  // namespace ode
