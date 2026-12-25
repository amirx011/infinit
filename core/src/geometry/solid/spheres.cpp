// infinit — 3D geometry workbenches: spheres implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

// ---------------------------------------------------------------- spheres
Result geomSphere3dTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_sphere_3d", "x");

    const std::string mode = lowerText(req.text("case", "from_equation"));

    if (mode == "line_sphere") {
        const geom::Vec3Ex center{geom::parseCoord(req, "cx", "0"),
                                  geom::parseCoord(req, "cy", "0"),
                                  geom::parseCoord(req, "cz", "0")};
        const Ex radius = geom::parseCoord(req, "r", "5");
        const geom::Vec3Ex p0{geom::parseCoord(req, "x0", "-6"),
                              geom::parseCoord(req, "y0", "0"),
                              geom::parseCoord(req, "z0", "0")};
        const geom::Vec3Ex dir{geom::parseCoord(req, "dx", "1"),
                               geom::parseCoord(req, "dy", "0"),
                               geom::parseCoord(req, "dz", "0")};
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        const Ex a = simplifyStrong(geom::normSq3(dir));
        if (geom::isZeroEx(a)) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const geom::Vec3Ex w = geom::sub3(p0, center);
        const Ex b = simplifyStrong(Mul(Num(2), geom::dot3(dir, w)));
        const Ex c = simplifyStrong(
            Add(geom::normSq3(w), Mul(Num(-1), geom::sq(radius))));
        const Ex disc = simplifyStrong(
            Add(geom::sq(b), Mul(Num(-4), Mul(a, c))));
        bool ok = false;
        const double discValue = geom::realValue(disc, &ok);
        if (!ok || !std::isfinite(discValue)) {
            geom::failCode(r, "geom_bad_data");
            return r;
        }
        if (discValue < -1e-9) {
            geom::failCode(r, "geom_line_misses_sphere");
            return r;
        }
        const double discSafe = std::max(0.0, discValue);
        const Ex root = simplifyStrong(Sqrt(geom::realValue(disc) < 0 ? Num(0) : disc));
        const Ex twoA = simplifyStrong(Mul(Num(2), a));
        const Ex t1 = simplifyStrong(
            Mul(Add(Mul(Num(-1), b), Mul(Num(-1), root)), Pow(twoA, Num(-1))));
        const Ex t2 = simplifyStrong(
            Mul(Add(Mul(Num(-1), b), root), Pow(twoA, Num(-1))));
        const bool tangent = discSafe <= 1e-12;
        const geom::Vec3Ex I1 = scaledAdd(p0, t1, dir);
        const geom::Vec3Ex I2 = scaledAdd(p0, t2, dir);
        auto onSphere = [&](const geom::Vec3Ex& p) {
            return geom::nearEqual(geom::normSq3(geom::sub3(p, center)),
                                   geom::sq(radius));
        };
        auto onLine = [&](const geom::Vec3Ex& p) {
            return geom::isZeroEx(geom::normSq3(
                geom::cross3(geom::sub3(p, p0), dir)));
        };
        r.solution = Sym(
            tangent ? "tangent at " + geom::vector3Text(I1.x, I1.y, I1.z)
                    : "I1 = " + geom::vector3Text(I1.x, I1.y, I1.z) +
                          ",  I2 = " + geom::vector3Text(I2.x, I2.y, I2.z));
        r.functions.push_back("a = " + toPlain(a));
        r.functions.push_back("b = " + toPlain(b));
        r.functions.push_back("c = " + toPlain(c));
        r.functions.push_back("discriminant = " + toPlain(disc));
        r.functions.push_back("t1 = " + toPlain(t1));
        if (!tangent) r.functions.push_back("t2 = " + toPlain(t2));
        if (!tangent) {
            r.functions.push_back("I1 = " + geom::vector3Text(I1.x, I1.y, I1.z));
            r.functions.push_back("I2 = " + geom::vector3Text(I2.x, I2.y, I2.z));
        } else {
            r.functions.push_back("tangent_point = " +
                                  geom::vector3Text(I1.x, I1.y, I1.z));
        }
        geom::addStep(r, "step.title.geom_line_sphere_quadratic",
                      Sym("a t^2 + b t + c = 0"),
                      "step.note.geom_line_sphere_quadratic");
        geom::addStep(r, "step.title.geom_line_sphere_intersection",
                      Sym("I_1 = " + geom::vector3Text(I1.x, I1.y, I1.z)),
                      "step.note.geom_line_sphere_intersection");
        addCheck(r, "check.geom_line_sphere_discriminant_nonnegative",
                 discSafe >= 0.0, "", "", "D = b^2 - 4ac >= 0");
        addCheck(r, "check.geom_line_sphere_points_on_sphere",
                 onSphere(I1) && (tangent || onSphere(I2)), "", "",
                 "|I - C|^2 = R^2");
        addCheck(r, "check.geom_line_sphere_points_on_line",
                 onLine(I1) && (tangent || onLine(I2)), "", "",
                 "(I - P_0) x d = 0");
        addCheck(r, "check.geom_line_sphere_quadratic_roots",
                 geom::nearEqual(Add({Mul(a, geom::sq(t1)),
                                      Mul(b, t1), c}),
                                 Num(0)) &&
                     (tangent ||
                      geom::nearEqual(Add({Mul(a, geom::sq(t2)),
                                           Mul(b, t2), c}),
                                      Num(0))),
                 "", "", "a t_i^2 + b t_i + c = 0");
        return r;
    }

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
        if (!geom::positive(radiusSq)) {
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
        if (!geom::positive(radiusSq)) {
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
        bool rSqOk = false, rValOk = false;
        const double rSqVal = geom::realValue(circleRadiusSq, &rSqOk);
        const double rVal = geom::realValue(radius, &rValOk);
        if (!rSqOk || !rValOk || !std::isfinite(rSqVal) ||
            !std::isfinite(rVal) ||
            rSqVal < -1e-7 * std::max(1.0, rVal * rVal)) {
            geom::failCode(r, "geom_plane_misses_sphere");
            return r;
        }
        const Ex circleRadius = simplifyStrong(
            Sqrt(rSqVal < 0.0 ? Num(0) : circleRadiusSq));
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

} // namespace ode
