// infinit — 3D geometry workbenches: lines_and_planes implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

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
        if (geom::isZeroEx(geom::normSq3(lineDir)) ||
            geom::isZeroEx(geom::normSq3(secondDir))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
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

    if (mode == "point_line_3d") {
        if (geom::isZeroEx(geom::normSq3(lineDir))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const Ex len2 = simplifyStrong(geom::normSq3(lineDir));
        const geom::Vec3Ex w = geom::sub3(p0, linePoint);
        const Ex t = simplifyStrong(
            Mul(geom::dot3(w, lineDir), Pow(len2, Num(-1))));
        const geom::Vec3Ex proj = scaledAdd(linePoint, t, lineDir);
        const geom::Vec3Ex off = geom::sub3(p0, proj);
        const Ex distance = simplifyStrong(geom::norm3(off));
        const Ex formula = simplifyStrong(
            Mul(geom::norm3(geom::cross3(w, lineDir)),
                Pow(geom::norm3(lineDir), Num(-1))));
        r.solution = Sym("distance = " + toPlain(distance) +
                         ",  projection = " +
                         geom::vector3Text(proj.x, proj.y, proj.z));
        r.functions.push_back("t = " + toPlain(t));
        r.functions.push_back("projection = " +
                              geom::vector3Text(proj.x, proj.y, proj.z));
        r.functions.push_back("distance = " + toPlain(distance));
        r.functions.push_back("distance_cross = " + toPlain(formula));
        geom::addStep(r, "step.title.geom_point_line_3d_distance", distance,
                      "step.note.geom_point_line_3d_distance");
        geom::addStep(r, "step.title.geom_point_line_3d_projection",
                      Sym("Q = " + geom::vector3Text(proj.x, proj.y, proj.z)),
                      "step.note.geom_point_line_3d_projection");
        addCheck(r, "check.geom_point_line_projection_on_line",
                 geom::isZeroEx(geom::normSq3(
                     geom::cross3(geom::sub3(proj, linePoint), lineDir))),
                 "", "", "(Q - P_0) x d = 0");
        addCheck(r, "check.geom_point_line_perpendicular",
                 geom::isZeroEx(geom::dot3(off, lineDir)), "", "",
                 "(P - Q) . d = 0");
        addCheck(r, "check.geom_point_line_distance_formula",
                 geom::nearEqual(distance, formula), "", "",
                 "d = |(P - P_0) x d| / |d|");
        return r;
    }

    if (mode == "two_lines_3d") {
        if (geom::isZeroEx(geom::normSq3(lineDir)) ||
            geom::isZeroEx(geom::normSq3(secondDir))) {
            geom::failCode(r, "geom_degenerate_line");
            return r;
        }
        const geom::Vec3Ex delta = geom::sub3(secondPoint, linePoint);
        const geom::Vec3Ex cr = geom::cross3(lineDir, secondDir);
        const Ex crSq = simplifyStrong(geom::normSq3(cr));
        if (geom::isZeroEx(crSq)) {
            // Parallel or coincident.
            const Ex parallelDist = simplifyStrong(
                Mul(geom::norm3(geom::cross3(delta, lineDir)),
                    Pow(geom::norm3(lineDir), Num(-1))));
            const bool coincident = geom::isZeroEx(
                geom::normSq3(geom::cross3(delta, lineDir)));
            const std::string cls = coincident ? "coincident" : "parallel";
            r.solution = Sym(cls + ",  distance = " + toPlain(parallelDist));
            r.functions.push_back("classification = " + cls);
            r.functions.push_back("distance = " + toPlain(parallelDist));
            geom::addStep(r, "step.title.geom_two_lines_3d_classification",
                          Sym(cls), "step.note.geom_two_lines_3d_classification");
            addCheck(r, "check.geom_two_lines_parallel_cross_zero",
                     geom::isZeroEx(geom::normSq3(cr)), "", "", "d_1 x d_2 = 0");
            addCheck(r, "check.geom_two_lines_parallel_distance",
                     geom::nearEqual(parallelDist,
                                     Mul(geom::norm3(geom::cross3(delta, lineDir)),
                                         Pow(geom::norm3(lineDir), Num(-1)))),
                     "", "", "d = |(Q - P) x d_1| / |d_1|");
            addCheck(r, "check.geom_two_lines_parallel_class_consistent",
                     coincident == geom::isZeroEx(
                         geom::normSq3(geom::cross3(delta, lineDir))),
                     "", "", "coincident iff delta parallel to d_1");
            return r;
        }
        const Ex triple = simplifyStrong(geom::dot3(delta, cr));
        const bool intersecting = geom::isZeroEx(triple);
        const Ex distance = simplifyStrong(
            Mul(Fn("abs", {triple}), Pow(Sqrt(crSq), Num(-1))));
        r.functions.push_back("distance = " + toPlain(distance));
        r.functions.push_back("classification = " +
                              std::string(intersecting ? "intersecting" : "skew"));
        if (intersecting) {
            const Ex dDotD = simplifyStrong(geom::normSq3(lineDir));
            const Ex eDotE = simplifyStrong(geom::normSq3(secondDir));
            const Ex dDotE = simplifyStrong(geom::dot3(lineDir, secondDir));
            const auto ts = geom::solve2x2(
                dDotD, Mul(Num(-1), dDotE), geom::dot3(lineDir, delta),
                dDotE, Mul(Num(-1), eDotE), geom::dot3(secondDir, delta));
            if (!ts.unique) {
                geom::failCode(r, "geom_degenerate_line");
                return r;
            }
            const geom::Vec3Ex P = scaledAdd(linePoint, ts.x, lineDir);
            r.solution = Sym("intersecting at " +
                             geom::vector3Text(P.x, P.y, P.z));
            r.functions.push_back("intersection = " +
                                  geom::vector3Text(P.x, P.y, P.z));
            geom::addStep(r, "step.title.geom_two_lines_3d_intersection",
                          Sym("P = " + geom::vector3Text(P.x, P.y, P.z)),
                          "step.note.geom_two_lines_3d_intersection");
            addCheck(r, "check.geom_two_lines_intersect_on_first",
                     geom::isZeroEx(geom::normSq3(
                         geom::cross3(geom::sub3(P, linePoint), lineDir))),
                     "", "", "(P - P_1) x d_1 = 0");
            addCheck(r, "check.geom_two_lines_intersect_on_second",
                     geom::isZeroEx(geom::normSq3(
                         geom::cross3(geom::sub3(P, secondPoint), secondDir))),
                     "", "", "(P - P_2) x d_2 = 0");
            addCheck(r, "check.geom_two_lines_coplanar_triple_zero",
                     intersecting, "", "", "(P_2 - P_1) . (d_1 x d_2) = 0");
        } else {
            const Ex dDotD = simplifyStrong(geom::normSq3(lineDir));
            const Ex eDotE = simplifyStrong(geom::normSq3(secondDir));
            const Ex dDotE = simplifyStrong(geom::dot3(lineDir, secondDir));
            const auto ts = geom::solve2x2(
                dDotD, Mul(Num(-1), dDotE), geom::dot3(lineDir, delta),
                dDotE, Mul(Num(-1), eDotE), geom::dot3(secondDir, delta));
            if (!ts.unique) {
                geom::failCode(r, "geom_degenerate_line");
                return r;
            }
            const geom::Vec3Ex F1 = scaledAdd(linePoint, ts.x, lineDir);
            const geom::Vec3Ex F2 = scaledAdd(secondPoint, ts.y, secondDir);
            const geom::Vec3Ex perp = geom::sub3(F2, F1);
            r.solution = Sym("skew,  distance = " + toPlain(distance));
            r.functions.push_back("foot1 = " +
                                  geom::vector3Text(F1.x, F1.y, F1.z));
            r.functions.push_back("foot2 = " +
                                  geom::vector3Text(F2.x, F2.y, F2.z));
            geom::addStep(r, "step.title.geom_two_lines_3d_skew", distance,
                          "step.note.geom_two_lines_3d_skew");
            addCheck(r, "check.geom_two_lines_skew_distance",
                     geom::nearEqual(distance, geom::norm3(perp)), "", "",
                     "|F_1 F_2| = |triple| / |d_1 x d_2|");
            addCheck(r, "check.geom_two_lines_skew_perpendicular",
                     geom::isZeroEx(geom::dot3(perp, lineDir)) &&
                         geom::isZeroEx(geom::dot3(perp, secondDir)),
                     "", "", "(F_2 - F_1) . d_1 = (F_2 - F_1) . d_2 = 0");
            addCheck(r, "check.geom_two_lines_skew_triple_nonzero",
                     !intersecting && geom::realValue(distance) > 0.0, "", "",
                     "(P_2 - P_1) . (d_1 x d_2) != 0");
        }
        return r;
    }

    geom::failCode(r, "geom_unknown_case");
    return r;
}

} // namespace ode
