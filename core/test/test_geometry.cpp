// Geometry phase 0: exact 2D/3D helpers and the verified invariant.
//
// These cases are deliberately small: they pin the arithmetic primitives and
// the result bookkeeping before any workbench is built on top of them.
#include "geom_math.hpp"
#include "graph.hpp"
#include "solver.hpp"
#include "topics.hpp"

#include <climits>
#include <iostream>
#include <map>
#include <set>
#include <string>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static bool isNum(const Ex& e, long long n) {
    return e && geom::isZeroEx(Add(e, Num(-n)));
}

int main() {
    {
        const geom::Vec2Ex a{Num(3), Num(4)};
        const geom::Vec2Ex b{Num(-2), Num(5)};
        expect(isNum(geom::dot2(a, b), 14), "dot2 is 3*(-2) + 4*5 = 14");
        expect(isNum(geom::cross2(a, b), 23), "cross2 is 3*5 - 4*(-2) = 23");
        expect(isNum(geom::normSq2(a), 25), "normSq2(3,4) = 25");
        expect(isNum(geom::det2(Num(1), Num(2), Num(3), Num(4)), -2),
               "det2(1,2,3,4) = -2");
        expect(geom::isZeroEx(parseExpr("(x^2-1)-(x-1)*(x+1)")),
               "isZeroEx recognises a symbolic zero");
        expect(!geom::isZeroEx(parseExpr("x^2-1")),
               "isZeroEx rejects a non-zero expression");
    }

    {
        const geom::Vec3Ex a{Num(1), Num(0), Num(0)};
        const geom::Vec3Ex b{Num(0), Num(1), Num(0)};
        const geom::Vec3Ex c = geom::cross3(a, b);
        expect(isNum(c.x, 0) && isNum(c.y, 0) && isNum(c.z, 1),
               "cross3(i, j) = k");
        expect(isNum(geom::dot3(a, b), 0), "dot3(i, j) = 0");
        expect(isNum(geom::normSq3(geom::Vec3Ex{Num(1), Num(2), Num(2)}), 9),
               "normSq3(1,2,2) = 9");
    }

    {
        // 2x + 3y = 7, x - y = 1 -> (2, 1).
        const auto sol = geom::solve2x2(Num(2), Num(3), Num(7), Num(1), Num(-1),
                                        Num(1));
        expect(sol.unique, "solve2x2 finds a unique solution");
        expect(isNum(sol.x, 2) && isNum(sol.y, 1),
               "solve2x2 returns (2, 1)");

        // x + y = 1, 2x + 2y = 2 is singular.
        const auto singular =
            geom::solve2x2(Num(1), Num(1), Num(1), Num(2), Num(2), Num(2));
        expect(!singular.unique, "solve2x2 detects a singular system");
        expect(geom::isZeroEx(singular.det), "solve2x2 reports a zero determinant");
    }

    {
        // x + y + z = 3, x + 2y + 3z = 6, x + 4y + 9z = 14 -> (1, 1, 1).
        const std::array<std::array<Ex, 3>, 3> A{{
            {Num(1), Num(1), Num(1)},
            {Num(1), Num(2), Num(3)},
            {Num(1), Num(4), Num(9)},
        }};
        const std::array<Ex, 3> b{Num(3), Num(6), Num(14)};
        const auto sol = geom::solve3x3(A, b);
        expect(sol.unique, "solve3x3 finds a unique solution");
        expect(isNum(sol.sol.x, 1) && isNum(sol.sol.y, 1) && isNum(sol.sol.z, 1),
               "solve3x3 returns (1, 1, 1)");

        const std::array<std::array<Ex, 3>, 3> singular{{
            {Num(1), Num(2), Num(3)},
            {Num(2), Num(4), Num(6)},
            {Num(1), Num(1), Num(1)},
        }};
        const auto no = geom::solve3x3(singular, b);
        expect(!no.unique, "solve3x3 detects a singular matrix");
    }

    {
        bool overflow = false;
        try {
            const Rational huge(INT64_MAX);
            const Rational product = huge * Rational(2);
            (void)product;
        } catch (const OverflowError&) {
            overflow = true;
        }
        expect(overflow, "int64 overflow throws OverflowError");
    }

    {
        Result r;
        r.ok = true;
        r.verified = true;
        addCheck(r, "check.geometry.pass", true);
        expect(r.verified, "a passing check keeps verified true");
        addCheck(r, "check.geometry.fail", false);
        expect(!r.verified, "a failing check clears verified");
        addCheck(r, "check.geometry.pass_again", true);
        expect(!r.verified, "a later passing check cannot restore verified");
    }

    {
        Result r;
        r.ok = true;
        r.verified = true;
        Check c;
        c.nameKey = "check.geometry.direct_fail";
        c.ok = false;
        r.checks.push_back(c);
        syncVerified(r);
        expect(!r.verified, "syncVerified catches a direct failing check");

        Result refused;
        refused.ok = false;
        refused.verified = true;
        syncVerified(refused);
        expect(!refused.verified, "syncVerified clears verified when ok is false");
    }

    {
        TopicRequest req;
        req.topic = "geom_does_not_exist";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(!r.ok && !r.verified, "an unknown geom topic is refused");
        expect(r.errorCode == "unknown_topic",
               "an unknown geom topic reports unknown_topic");
    }

    {
        // x - y = 0 and x + y - 2 = 0 meet at (1, 1); Q = (3, 0) reflects to
        // (0, 3) across the first line.
        TopicRequest req;
        req.topic = "geom_line_2d";
        req.lang = "en";
        req.strs = {{"a1", "1"}, {"b1", "-1"}, {"c1", "0"},
                    {"a2", "1"}, {"b2", "1"}, {"c2", "-2"},
                    {"x0", "3"}, {"y0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok, "geom_line_2d solves two intersecting lines");
        expect(r.verified, "geom_line_2d keeps every check passing");
        expect(r.solution && toPlain(r.solution) == "(1, 1)",
               "geom_line_2d reports the intersection (1, 1)");
        expect(r.functions.size() == 5,
               "geom_line_2d reports point, distance, foot, reflection and angle");
        expect(r.steps.size() == 7, "geom_line_2d emits the full step table");
        expect(r.checks.size() == 6, "geom_line_2d verifies all six identities");
    }

    {
        // The same point sent through the numeric map must be accepted.
        TopicRequest req;
        req.topic = "geom_line_2d";
        req.lang = "en";
        req.nums = {{"a1", 1}, {"b1", -1}, {"c1", 0},
                    {"a2", 1}, {"b2", 1}, {"c2", -2},
                    {"x0", 3}, {"y0", 0}};
        const Result r = solveTopic(req);
        expect(r.ok && r.solution && toPlain(r.solution) == "(1, 1)",
               "geom_line_2d accepts numeric coordinates");
    }

    {
        TopicRequest req;
        req.topic = "geom_line_2d";
        req.lang = "en";
        req.strs = {{"a1", "1"}, {"b1", "-1"}, {"c1", "0"},
                    {"a2", "1"}, {"b2", "-1"}, {"c2", "1"},
                    {"x0", "3"}, {"y0", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && !r.verified, "parallel lines are refused");
        expect(r.errorCode == "geom_parallel_lines",
               "parallel lines report geom_parallel_lines");
    }

    {
        TopicRequest req;
        req.topic = "geom_line_2d";
        req.lang = "en";
        req.strs = {{"a1", "1"}, {"b1", "-1"}, {"c1", "0"},
                    {"a2", "2"}, {"b2", "-2"}, {"c2", "0"},
                    {"x0", "3"}, {"y0", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_coincident_lines",
               "coincident lines report geom_coincident_lines");
    }

    {
        TopicRequest req;
        req.topic = "geom_line_2d";
        req.lang = "en";
        req.strs = {{"a1", "0"}, {"b1", "0"}, {"c1", "0"},
                    {"a2", "1"}, {"b2", "1"}, {"c2", "-2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_line",
               "a zero normal is reported as a degenerate line");
    }

    {
        const std::map<std::string, std::string> values{
            {"a1", "1"}, {"b1", "-1"}, {"c1", "0"},
            {"a2", "1"}, {"b2", "1"}, {"c2", "-2"},
            {"x0", "3"}, {"y0", "0"}};
        const GeomScene2DOutput scene = buildGeomScene2D(values);
        expect(scene.ok, "geom_scene_2d builds a scene");
        std::set<std::string> roles;
        for (const auto& prim : scene.prims) roles.insert(prim.role);
        for (const char* role : {"l1", "l2", "p", "q", "f", "r", "qf", "qr"})
            expect(roles.count(role) == 1,
                   std::string("geom_scene_2d contains role ") + role);
        expect(scene.xmin < 0 && scene.xmax > 3 && scene.ymin < 0 &&
                   scene.ymax > 3,
               "geom_scene_2d bounds contain the query and the reflection");

        const GeomScene2DOutput bad = buildGeomScene2D(
            {{"a1", "sqrt("}, {"b1", "-1"}, {"c1", "0"}});
        expect(!bad.ok, "geom_scene_2d refuses an unparseable coordinate");
    }

    {
        const std::map<std::string, std::string> values{
            {"x1", "0"}, {"y1", "0"}, {"x2", "4"}, {"y2", "0"},
            {"x3", "0"}, {"y3", "3"}};
        const GeomScene2DOutput scene = buildGeomScene2D(values);
        expect(scene.ok, "the triangle-centre scene builds");
        std::set<std::string> roles;
        for (const auto& prim : scene.prims) roles.insert(prim.role);
        for (const char* role : {"tri", "circum", "euler", "v1", "v2", "v3",
                                 "g", "o", "i", "h", "n"})
            expect(roles.count(role) >= 1,
                   std::string("the centre scene contains role ") + role);
        expect(scene.xmin < 0 && scene.xmax > 4,
               "the centre scene bounds contain the triangle");
    }

    {
        const std::map<std::string, std::string> values{
            {"h1", "0"}, {"k1", "0"}, {"r1", "5"},
            {"h2", "4"}, {"k2", "0"}, {"r2", "3"},
            {"h3", "0"}, {"k3", "4"}, {"r3", "3"},
            {"x0", "6"}, {"y0", "8"}};
        const GeomScene2DOutput scene = buildGeomScene2D(values);
        expect(scene.ok, "the circle scene builds");
        std::set<std::string> roles;
        for (const auto& prim : scene.prims) roles.insert(prim.role);
        for (const char* role : {"c1", "c2", "c3", "o1", "o2", "o3", "q",
                                 "radical", "i1", "i2"})
            expect(roles.count(role) >= 1,
                   std::string("the circle scene contains role ") + role);
    }

    {
        const std::map<std::string, std::string> values{
            {"n", "4"},
            {"x1", "0"}, {"y1", "0"}, {"x2", "0"}, {"y2", "2"},
            {"x3", "2"}, {"y3", "2"}, {"x4", "2"}, {"y4", "0"},
            {"px", "5"}, {"py", "5"}};
        const GeomScene2DOutput scene = buildGeomScene2D(values);
        expect(scene.ok, "the polygon scene builds");
        std::set<std::string> roles;
        for (const auto& prim : scene.prims) roles.insert(prim.role);
        for (const char* role : {"poly", "v1", "v2", "v3", "v4", "q", "hull",
                                 "centroid"})
            expect(roles.count(role) >= 1,
                   std::string("the polygon scene contains role ") + role);

        const GeomScene2DOutput bad = buildGeomScene2D({{"n", "2"}});
        expect(!bad.ok, "the polygon scene refuses two sides");
    }

    {
        const std::map<std::string, std::string> values{
            {"x1", "0"}, {"y1", "0"}, {"x2", "6"}, {"y2", "0"},
            {"x3", "0"}, {"y3", "8"}, {"m", "2"}, {"n", "1"}};
        const GeomScene2DOutput scene = buildGeomScene2D(values);
        expect(scene.ok, "the similarity scene builds");
        std::set<std::string> roles;
        for (const auto& prim : scene.prims) roles.insert(prim.role);
        for (const char* role : {"tri", "p", "external", "mid", "bisector",
                                 "angle_bisector", "g", "medial", "v1", "v2",
                                 "v3"})
            expect(roles.count(role) >= 1,
                   std::string("the similarity scene contains role ") + role);
    }

    {
        const GeomScene2DOutput scene = buildGeomScene2D({});
        expect(scene.ok, "an empty request draws the default two lines");
        std::set<std::string> roles;
        for (const auto& prim : scene.prims) roles.insert(prim.role);
        expect(roles.count("l1") == 1 && roles.count("l2") == 1,
               "the default scene keeps the two lines");
    }

    {
        // 3-4-5 triangle: Heron's area 6, inradius 1, circumradius 5/2.
        TopicRequest req;
        req.topic = "geom_triangle_solver";
        req.lang = "en";
        req.strs = {{"givens", "sss"}, {"a", "3"}, {"b", "4"}, {"c", "5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_triangle_solver solves a 3-4-5 SSS");
        expect(r.solution && toPlain(r.solution) == "area = 6",
               "geom_triangle_solver reports Heron's area 6");
        expect(r.steps.size() == 4 && r.checks.size() == 6,
               "geom_triangle_solver emits four steps and six checks");
        expect(r.functions.size() == 14,
               "geom_triangle_solver reports every triangle element");
    }

    {
        // SAS with b = 4, c = 5 and A = 60°: a = sqrt(21), area = 5*sqrt(3).
        TopicRequest req;
        req.topic = "geom_triangle_solver";
        req.lang = "en";
        req.strs = {{"givens", "sas"}, {"b", "4"}, {"c", "5"},
                    {"alpha", "60"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_triangle_solver solves SAS");
        expect(r.solution && toPlain(r.solution) == "area = 5*sqrt(3)",
               "geom_triangle_solver reports the SAS area");
    }

    {
        TopicRequest req;
        req.topic = "geom_triangle_solver";
        req.lang = "en";
        req.strs = {{"givens", "ssa"}, {"a", "3"}, {"b", "4"},
                    {"alpha", "30"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_ambiguous_ssa",
               "SSA with two triangles reports geom_ambiguous_ssa");
    }

    {
        TopicRequest req;
        req.topic = "geom_triangle_solver";
        req.lang = "en";
        req.strs = {{"givens", "sss"}, {"a", "1"}, {"b", "1"}, {"c", "3"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_invalid_triangle",
               "a broken triangle inequality is refused");
    }

    {
        // A(0,0), B(4,0), C(0,3): G = (4/3, 1), O = (2, 3/2), H = (0, 0).
        TopicRequest req;
        req.topic = "geom_triangle_centers";
        req.lang = "en";
        req.strs = {{"x1", "0"}, {"y1", "0"}, {"x2", "4"}, {"y2", "0"},
                    {"x3", "0"}, {"y3", "3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_triangle_centers solves a triangle");
        expect(r.solution && toPlain(r.solution) == "G = (4/3, 1)",
               "geom_triangle_centers reports the centroid");
        expect(r.steps.size() == 6 && r.checks.size() == 8 &&
                   r.functions.size() == 12,
               "geom_triangle_centers emits the five centres and their data");
    }

    {
        TopicRequest req;
        req.topic = "geom_triangle_centers";
        req.lang = "en";
        req.nums = {{"x1", 0}, {"y1", 0}, {"x2", 1}, {"y2", 1},
                    {"x3", 2}, {"y3", 2}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_collinear_points",
               "collinear triangle vertices are refused");
    }

    {
        // (0,0,5), (4,0,3), (0,4,3); Q = (6,8) has power 75.
        TopicRequest req;
        req.topic = "geom_circle_theorems";
        req.lang = "en";
        req.strs = {{"h1", "0"}, {"k1", "0"}, {"r1", "5"},
                    {"h2", "4"}, {"k2", "0"}, {"r2", "3"},
                    {"h3", "0"}, {"k3", "4"}, {"r3", "3"},
                    {"x0", "6"}, {"y0", "8"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_circle_theorems solves three circles");
        expect(r.solution && toPlain(r.solution) == "power = 75",
               "geom_circle_theorems reports the power of the point");
        expect(r.steps.size() == 7 && r.checks.size() == 9 &&
                   r.functions.size() == 13,
               "geom_circle_theorems emits the theorem table");
    }

    {
        TopicRequest req;
        req.topic = "geom_circle_theorems";
        req.lang = "en";
        req.strs = {{"h1", "0"}, {"k1", "0"}, {"r1", "5"},
                    {"h2", "0"}, {"k2", "0"}, {"r2", "3"},
                    {"h3", "0"}, {"k3", "0"}, {"r3", "1"},
                    {"x0", "6"}, {"y0", "8"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_no_radical_center",
               "concentric circles have no radical centre");
    }

    {
        // The concave pentagon has shoelace area 8 and centroid (2, 13/12).
        TopicRequest req;
        req.topic = "geom_polygon_metrics";
        req.lang = "en";
        req.strs = {{"n", "5"},
                    {"x1", "0"}, {"y1", "0"}, {"x2", "4"}, {"y2", "0"},
                    {"x3", "4"}, {"y3", "3"}, {"x4", "2"}, {"y4", "1"},
                    {"x5", "0"}, {"y5", "3"}, {"px", "1"}, {"py", "1.5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_polygon_metrics solves a pentagon");
        expect(r.solution && toPlain(r.solution) == "area = 8",
               "geom_polygon_metrics reports the shoelace area");
        expect(r.steps.size() == 5 && r.checks.size() == 6 &&
                   r.functions.size() == 14,
               "geom_polygon_metrics emits area, centroid, hull and location");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_metrics";
        req.lang = "en";
        req.strs = {{"n", "2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_polygon_too_few_sides",
               "a polygon with two sides is refused");
    }

    {
        // A(0,0), B(6,0), C(0,8): the internal section point is (4, 0).
        TopicRequest req;
        req.topic = "geom_similarity_ratios";
        req.lang = "en";
        req.strs = {{"x1", "0"}, {"y1", "0"}, {"x2", "6"}, {"y2", "0"},
                    {"x3", "0"}, {"y3", "8"}, {"m", "2"}, {"n", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_similarity_ratios solves the ratios");
        expect(r.solution && toPlain(r.solution) == "P = (4, 0)",
               "geom_similarity_ratios reports the section point");
        expect(r.steps.size() == 5 && r.checks.size() == 7 &&
                   r.functions.size() == 8,
               "geom_similarity_ratios emits section, bisector and homothety");
    }

    {
        TopicRequest req;
        req.topic = "geom_similarity_ratios";
        req.lang = "en";
        req.strs = {{"m", "0"}, {"n", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_nonpositive_length",
               "a zero section ratio is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_solids_3d";
        req.lang = "en";
        req.strs = {{"solid", "prism"}, {"a", "3"}, {"b", "4"}, {"h", "5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_solids_3d solves a prism");
        expect(r.solution && toPlain(r.solution) == "prism: volume = 60",
               "geom_solids_3d reports the prism volume");
        expect(r.steps.size() == 3 && r.checks.size() == 4 &&
                   r.functions.size() == 6,
               "geom_solids_3d emits the surface and volume table");
    }

    {
        TopicRequest req;
        req.topic = "geom_solids_3d";
        req.lang = "en";
        req.strs = {{"solid", "sphere"}, {"r", "2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_solids_3d solves a sphere");
        expect(r.solution && toPlain(r.solution) == "sphere: volume = 32/3*pi",
               "geom_solids_3d reports the sphere volume");
    }

    {
        TopicRequest req;
        req.topic = "geom_solids_3d";
        req.lang = "en";
        req.strs = {{"solid", "nope"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_solid",
               "an unknown solid is refused");
    }

    {
        // u = (1,2,3), v = (4,5,6): u·v = 32, u×v = (-3,6,-3).
        TopicRequest req;
        req.topic = "geom_vectors_3d";
        req.lang = "en";
        req.strs = {{"u1", "1"}, {"u2", "2"}, {"u3", "3"},
                    {"v1", "4"}, {"v2", "5"}, {"v3", "6"},
                    {"w1", "1"}, {"w2", "0"}, {"w3", "2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_vectors_3d solves the vector algebra");
        expect(r.solution &&
                   toPlain(r.solution) == "u . v = 32,  |u x v| = 3*sqrt(6)",
               "geom_vectors_3d reports the dot and cross products");
        expect(r.steps.size() == 3 && r.checks.size() == 8 &&
                   r.functions.size() == 14,
               "geom_vectors_3d emits products, angles and projections");
    }

    {
        TopicRequest req;
        req.topic = "geom_vectors_3d";
        req.lang = "en";
        req.nums = {{"u1", 0}, {"u2", 0}, {"u3", 0}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_zero_vector",
               "a zero vector is refused");
    }

    {
        // The default plane through (0,0,0), (1,0,0) and (0,1,0) is z = 0.
        TopicRequest req;
        req.topic = "geom_line_plane_3d";
        req.lang = "en";
        req.strs = {{"case", "plane3points"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_line_plane_3d solves a plane");
        expect(r.solution &&
                   toPlain(r.solution) == "plane: 0 x + 0 y + 1 z + 0 = 0",
               "geom_line_plane_3d reports the plane equation");
        expect(r.steps.size() == 1 && r.checks.size() == 3 &&
                   r.functions.size() == 2,
               "geom_line_plane_3d emits the plane and its normal");
    }

    {
        TopicRequest req;
        req.topic = "geom_line_plane_3d";
        req.lang = "en";
        req.strs = {{"case", "skew"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_line_plane_3d solves skew lines");
        expect(r.solution && toPlain(r.solution) == "distance = 1",
               "geom_line_plane_3d reports the skew distance");
    }

    {
        TopicRequest req;
        req.topic = "geom_line_plane_3d";
        req.lang = "en";
        req.strs = {{"case", "nope"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_case",
               "an unknown line/plane case is refused");
    }

    {
        // x² + y² + z² - 2x - 4y - 6z + 10 = 0 has centre (1,2,3), R = 2.
        TopicRequest req;
        req.topic = "geom_sphere_3d";
        req.lang = "en";
        req.strs = {{"case", "from_equation"}, {"D", "-2"}, {"E", "-4"},
                    {"F", "-6"}, {"G", "10"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_sphere_3d completes the square");
        expect(r.solution && toPlain(r.solution) == "C = (1, 2, 3),  R = 2",
               "geom_sphere_3d reports the centre and radius");
        expect(r.steps.size() == 1 && r.checks.size() == 2 &&
                   r.functions.size() == 3,
               "geom_sphere_3d emits the centre, radius and equation");
    }

    {
        TopicRequest req;
        req.topic = "geom_sphere_3d";
        req.lang = "en";
        req.strs = {{"case", "from_equation"}, {"D", "0"}, {"E", "0"},
                    {"F", "0"}, {"G", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_sphere",
               "an imaginary sphere is refused");
    }

    {
        // Polar (2, 60°) is (1, sqrt(3)).
        TopicRequest req;
        req.topic = "geom_coords_convert";
        req.lang = "en";
        req.strs = {{"system", "polar"}, {"r", "2"}, {"theta", "60"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_coords_convert converts polar data");
        expect(r.solution &&
                   toPlain(r.solution) == "(x, y) = (1, 2*sin(1/3*pi))",
               "geom_coords_convert reports the Cartesian pair");
        expect(r.steps.size() == 2 && r.checks.size() == 5 &&
                   r.functions.size() == 6,
               "geom_coords_convert emits coordinates and the Jacobian");
    }

    {
        TopicRequest req;
        req.topic = "geom_coords_convert";
        req.lang = "en";
        req.strs = {{"system", "nope"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_coordinate_system",
               "an unknown coordinate system is refused");
    }

    if (failures == 0) {
        std::cout << "geometry: all checks passed\n";
        return 0;
    }
    std::cout << "geometry: " << failures << " failure(s)\n";
    return 1;
}
