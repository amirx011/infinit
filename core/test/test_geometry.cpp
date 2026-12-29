// Geometry phase 0: exact 2D/3D helpers and the verified invariant.
//
// These cases are deliberately small: they pin the arithmetic primitives and
// the result bookkeeping before any workbench is built on top of them.
#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "visualization/plotting/graph.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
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

static bool hasFn(const Result& r, const std::string& entry) {
    return std::find(r.functions.begin(), r.functions.end(), entry) !=
           r.functions.end();
}

static bool hasFnContaining(const Result& r, const std::string& prefix) {
    for (const auto& entry : r.functions) {
        if (entry.rfind(prefix, 0) == 0) return true;
    }
    return false;
}

static bool hasWarning(const Result& r, const std::string& code) {
    return std::find(r.warnings.begin(), r.warnings.end(), code) !=
           r.warnings.end();
}

static bool hasCheck(const Result& r, const std::string& key) {
    for (const auto& c : r.checks) {
        if (c.nameKey == key) return true;
    }
    return false;
}

static double tildeValue(const Result& r, const std::string& prefix) {
    for (const auto& entry : r.functions) {
        if (entry.rfind(prefix, 0) != 0) continue;
        const auto pos = entry.find('~');
        if (pos == std::string::npos) return std::nan("");
        try {
            return std::stod(entry.substr(pos + 1));
        } catch (...) {
            return std::nan("");
        }
    }
    return std::nan("");
}


static std::string fnText(const Result& r, const std::string& key) {
    const std::string eq = key + " = ";
    const std::string tilde = key + " ~ ";
    for (const auto& entry : r.functions) {
        if (entry.rfind(eq, 0) == 0) return entry.substr(eq.size());
        if (entry.rfind(tilde, 0) == 0) return entry.substr(tilde.size());
    }
    return "";
}

static bool evalNumericText(const std::string& text, double* out) {
    if (text.empty()) return false;
    try {
        Ex e = parseExpr(text);
        if (!e) return false;
        bool ok = false;
        const double value = geom::realValue(e, &ok);
        if (!ok || !std::isfinite(value)) return false;
        *out = value;
        return true;
    } catch (...) {
        return false;
    }
}

static bool hasVerticalAsymptoteAtOrigin(const Result& r) {
    for (const auto& entry : r.functions) {
        if (entry.rfind("asymptote_", 0) != 0) continue;
        const auto sep = entry.find(" ~ ");
        if (sep == std::string::npos) continue;
        const std::string line = entry.substr(sep + 3);
        const auto xp = line.find(" x + ");
        if (xp == std::string::npos) continue;
        const std::string rest = line.substr(xp + 5);
        const auto yp = rest.find(" y + ");
        if (yp == std::string::npos) continue;
        const std::string rest2 = rest.substr(yp + 5);
        const auto ep = rest2.rfind(" = 0");
        if (ep == std::string::npos) continue;
        try {
            const double a = std::stod(line.substr(0, xp));
            const double b = std::stod(rest.substr(0, yp));
            const double c = std::stod(rest2.substr(0, ep));
            if (std::fabs(a) > 1e-12 &&
                std::fabs(b) <= 1e-9 * std::max(1.0, std::fabs(a)) &&
                std::fabs(c) <= 1e-9 * std::max(1.0, std::fabs(a)))
                return true;
        } catch (...) {
        }
    }
    return false;
}

static std::vector<double> asymptoticAngles(const Result& r) {
    std::vector<double> out;
    for (const auto& entry : r.functions) {
        if (entry.rfind("asymptotic_", 0) != 0) continue;
        const auto sep = entry.find(" = ");
        if (sep == std::string::npos) continue;
        std::string text = entry.substr(sep + 3);
        if (text.size() > 4 && text.compare(text.size() - 4, 4, " deg") == 0)
            text.resize(text.size() - 4);
        try {
            out.push_back(std::stod(text));
        } catch (...) {
        }
    }
    return out;
}

static bool hasNaNEntry(const Result& r) {
    if (r.solution && toPlain(r.solution).find("nan") != std::string::npos)
        return true;
    for (const auto& entry : r.functions)
        if (entry.find("nan") != std::string::npos) return true;
    return false;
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
        int circles = 0;
        for (const auto& prim : scene.prims) {
            roles.insert(prim.role);
            if (prim.kind == GeomPrim2D::Kind::Circle) {
                ++circles;
                expect(prim.r > 0.0, "a circle primitive carries a radius");
            }
        }
        expect(circles == 3, "each input circle is one circle primitive");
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
        expect(r.ok && r.verified,
               "SSA with two triangles answers instead of refusing");
        expect(toPlain(r.solution).find("two triangles") != std::string::npos,
               "the answer names both triangles");
        expect(hasFnContaining(r, "solution 2: B ="),
               "the second triangle is listed with its own angle");
        expect(r.functions.size() == 15,
               "the second solution adds one row");
        expect(hasCheck(r, "check.geom_ssa_two_solutions"),
               "both candidates pass the SSA certificate");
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
        expect(!r.ok && r.errorCode == "geom_concentric_circles",
               "concentric circles are rejected before the radical centre");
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
        expect(r.steps.size() == 2 && r.checks.size() == 6 &&
                   r.functions.size() == 8,
               "geom_coords_convert emits coordinates and the Jacobian");
        expect(hasFn(r, "jacobian_matrix = [[1/2, -2*sin(1/3*pi)], "
                        "[sin(1/3*pi), 1]]"),
               "the polar Jacobian is differentiated exactly");
        expect(hasFnContaining(r, "jacobian_det = ") &&
                   hasCheck(r, "check.geom_jacobian_determinant"),
               "the Jacobian determinant equals r in magnitude");
    }

    {
        TopicRequest req;
        req.topic = "geom_coords_convert";
        req.lang = "en";
        req.strs = {{"system", "spherical"}, {"rho", "2"},
                    {"theta", "60"}, {"phi", "60"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the spherical conversion verifies");
        expect(hasFn(r, "jacobian = rho^2 sin(phi)") &&
                   hasFn(r, "dV = rho^2 sin(phi) drho dtheta dphi"),
               "the spherical volume element is exact");
        expect(hasFn(r, "jacobian_matrix = "
                        "[[1/2*sin(1/3*pi), -2*sin(1/3*pi)^2, 1/2], "
                        "[sin(1/3*pi)^2, sin(1/3*pi), sin(1/3*pi)], "
                        "[1/2, 0, -2*sin(1/3*pi)]]"),
               "the spherical Jacobian is differentiated exactly");
        expect(hasCheck(r, "check.geom_jacobian_determinant") &&
                   hasCheck(r, "check.geom_radial_round_trip"),
               "the determinant magnitude and the radius round-trip hold");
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

    // ---------------------------------------------------------- Phase 2
    {
        // The unit circle has constant signed curvature 1 and an exact frame.
        TopicRequest req;
        req.topic = "geom_curve_2d_diff";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "geom_curve_2d_diff verifies the circle");
        expect(r.solution && toPlain(r.solution) == "kappa = 1",
               "the circle has kappa = 1");
        expect(r.checks.size() == 5 && r.functions.size() == 8,
               "geom_curve_2d_diff emits the frame, curvature and profile");
        expect(hasFn(r, "kappa(t) = 1") && hasFn(r, "rho = 1"),
               "the curvature profile and radius are reported");
    }

    {
        TopicRequest req;
        req.topic = "geom_curve_2d_diff";
        req.lang = "en";
        req.strs = {{"form", "explicit"}, {"y", "x^2"}, {"var", "x"},
                    {"at", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabola curvature verifies");
        expect(r.solution && toPlain(r.solution) == "kappa = 2/5^(3/2)",
               "y = x^2 has kappa(1) = 2/5^(3/2)");
        expect(hasFn(r, "kappa(x) = 2/(4*x^2 + 1)^(3/2)"),
               "the curvature profile uses the explicit variable");
    }

    {
        TopicRequest req;
        req.topic = "geom_curve_2d_diff";
        req.lang = "en";
        req.strs = {{"form", "polar"}, {"r", "1+cos(t)"}, {"at", "pi/2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the cardioid curvature verifies");
        expect(r.solution && toPlain(r.solution) == "kappa = 3/2^(3/2)",
               "the cardioid has kappa(pi/2) = 3/2^(3/2)");
    }

    {
        TopicRequest req;
        req.topic = "geom_curve_2d_diff";
        req.lang = "en";
        req.strs = {{"form", "nope"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_curve_form",
               "an unknown curve form is refused");
    }

    {
        // The helix (cos t, sin t, t) is the canonical kappa = tau = 1/2 case.
        TopicRequest req;
        req.topic = "geom_frenet_3d";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the Frenet frame of the helix verifies");
        expect(r.solution && toPlain(r.solution) == "kappa = 1/2",
               "the helix has kappa = 1/2");
        expect(hasFn(r, "tau = 1/2") && hasFn(r, "tau(t) = 1/2"),
               "the helix has tau = 1/2");
        expect(r.checks.size() == 5, "all five Frenet identities are checked");
        expect(hasCheck(r, "check.geom_frenet_equation"),
               "the Frenet equation is machine-checked");
    }

    {
        TopicRequest req;
        req.topic = "geom_frenet_3d";
        req.lang = "en";
        req.strs = {{"x", "t"}, {"y", "2*t"}, {"z", "3*t"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "a straight line is a valid answer");
        expect(r.solution && toPlain(r.solution) == "kappa = 0",
               "a straight line has kappa = 0");
        expect(hasWarning(r, "warning.geom_straight_line_frame_undefined"),
               "the missing Frenet frame is labelled");
    }

    {
        TopicRequest req;
        req.topic = "geom_frenet_3d";
        req.lang = "en";
        req.strs = {{"x", "cos(t)"}, {"y", "sin(t)"}, {"z", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the planar circle verifies");
        expect(hasFn(r, "tau = 0"), "a planar curve has zero torsion");
    }

    {
        // The evolute of a circle collapses to its centre; the involute is exact.
        TopicRequest req;
        req.topic = "geom_osculating_evolute";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the osculating circle verifies");
        expect(r.solution && toPlain(r.solution) == "C = (0, 0)",
               "the circle centre is the origin");
        expect(hasFn(r, "s(t) = t") && hasFn(r, "E(t) = (0, 0)"),
               "the arc length and evolute are exact");
        expect(r.checks.size() == 3 && r.steps.size() == 3,
               "the centre, evolute and involute are all reported");
    }

    {
        TopicRequest req;
        req.topic = "geom_osculating_evolute";
        req.lang = "en";
        req.strs = {{"form", "explicit"}, {"y", "0"}, {"var", "x"},
                    {"at", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_zero_curvature",
               "a flat curve has no osculating circle");
    }

    {
        TopicRequest req;
        req.topic = "geom_arc_reparam";
        req.lang = "en";
        req.strs = {{"x", "cos(t)"}, {"y", "sin(t)"}, {"z", "0"},
                    {"t0", "0"}, {"t1", "2*pi"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the circle arc length verifies");
        expect(r.solution && toPlain(r.solution) == "s(t) = t",
               "the unit circle is already arc-length parametrized");
        expect(hasFn(r, "t(s) = s"), "the inverse reparametrization is exact");
        expect(r.checks.size() == 2, "the speed derivative and quadrature agree");
    }

    {
        TopicRequest req;
        req.topic = "geom_arc_reparam";
        req.lang = "en";
        req.strs = {{"x", "cos(t)"}, {"y", "sin(t)"}, {"z", "t"},
                    {"t0", "0"}, {"t1", "2*pi"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the helix arc length verifies");
        expect(r.solution && toPlain(r.solution) == "s(t) = t*sqrt(2)",
               "the helix has s = sqrt(2) t");
    }

    {
        // y = t^2 closes with asinh; the inverse is not affine and is labelled.
        TopicRequest req;
        req.topic = "geom_arc_reparam";
        req.lang = "en";
        req.strs = {{"x", "t"}, {"y", "t^2"}, {"z", "0"},
                    {"t0", "0"}, {"t1", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabola arc length verifies");
        expect(hasWarning(r, "warning.geom_arc_inversion_numeric"),
               "a non-affine arc length is not inverted silently");
        expect(r.checks.size() == 2, "the numeric quadrature matches");
    }

    {
        TopicRequest req;
        req.topic = "geom_isoclines";
        req.lang = "en";
        req.strs = {{"f", "x^2+y^2"}, {"m", "0,1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the isoclines of a radial field verify");
        expect(hasFn(r, "isocline(0) = x^2 + y^2 = 0") &&
                   hasFn(r, "isocline(1) = x^2 + y^2 - 1 = 0"),
               "both isocline equations are exact");
        expect(hasCheck(r, "check.geom_isocline_slope"),
               "a numeric witness confirms the slope on the isocline");
    }

    {
        TopicRequest req;
        req.topic = "geom_isoclines";
        req.lang = "en";
        req.strs = {{"p", "0"}, {"q", "y"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_field",
               "a vertical field with p = 0 is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the centre phase portrait verifies");
        expect(r.solution && toPlain(r.solution) == "type = center",
               "A = [[0, 1], [-1, 0]] is a centre");
        expect(hasFn(r, "lambda = 0 +/- i 1"),
               "the complex pair is reported exactly");
        expect(r.checks.size() == 2, "trace and determinant identities hold");
    }

    {
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "0"}, {"d", "-1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the saddle verifies");
        expect(r.solution && toPlain(r.solution) == "type = saddle",
               "A = diag(1, -1) is a saddle");
        expect(hasFn(r, "stable_subspace = span(v_2)") &&
                   hasFn(r, "unstable_subspace = span(v_1)"),
               "the stable and unstable eigenlines are identified");
        expect(r.checks.size() == 4, "both eigenvectors are verified");
    }

    {
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        req.strs = {{"a", "-1"}, {"b", "1"}, {"c", "0"}, {"d", "-2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the stable node verifies");
        expect(r.solution && toPlain(r.solution) == "type = stable_node",
               "A = [[-1, 1], [0, -2]] is a stable node");
        expect(hasFn(r, "lambda_1 = -1") && hasFn(r, "lambda_2 = -2"),
               "the distinct real eigenvalues are exact");
    }

    {
        // Nonlinear field with the equilibrium (1, 1): f = x - xy, g = y - xy.
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        req.strs = {{"f", "x - x*y"},
                    {"g", "y - x*y"},
                    {"x0", "1"},
                    {"y0", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the nonlinear saddle verifies");
        expect(r.solution && toPlain(r.solution) == "type = saddle",
               "the Lotka-Volterra equilibrium is a saddle");
        expect(hasFn(r, "jacobian = [[0, -1], [-1, 0]]"),
               "the Jacobian is exact at the equilibrium");
        expect(hasFn(r, "equilibrium = (1, 1)"),
               "the equilibrium is reported");
        expect(r.checks.size() == 6,
               "the nonlinear checks add the equilibrium and Jacobian");
        expect(hasCheck(r, "check.geom_phase_equilibrium") &&
                   hasCheck(r, "check.geom_phase_jacobian"),
               "the equilibrium and Jacobian checks are present");
    }

    {
        // (0, 1) is not a zero of both components, so the workbench refuses it.
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        req.strs = {{"f", "x - x*y"},
                    {"g", "y - x*y"},
                    {"x0", "0"},
                    {"y0", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_not_equilibrium",
               "a non-equilibrium point is refused");
    }

    // ---------------------------------------------------------- Phase 3
    {
        TopicRequest req;
        req.topic = "geom_transform_2d";
        req.lang = "en";
        req.strs = {{"kind", "rotate"}, {"angle", "90"},
                    {"px", "1"}, {"py", "2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the 90-degree rotation verifies");
        expect(hasFn(r, "matrix = [[0, -1], [1, 0]]"),
               "the rotation matrix is exact");
        expect(hasFn(r, "det = 1") && hasFn(r, "orientation = direct"),
               "the rotation has determinant one");
        expect(hasFn(r, "image_point = (-2, 1)"),
               "(1, 2) rotates to (-2, 1)");
        expect(hasFn(r, "inverse = [[0, 1], [-1, 0]]"),
               "the inverse rotation is exact");
        expect(hasCheck(r, "check.geom_transform_inverse") &&
                   hasCheck(r, "check.geom_transform_fixed"),
               "the inverse and fixed point are verified");
    }

    {
        // A singular shear keeps the warnings honest.
        TopicRequest req;
        req.topic = "geom_transform_2d";
        req.lang = "en";
        req.strs = {{"kind", "matrix"}, {"a", "1"}, {"b", "2"},
                    {"c", "2"}, {"d", "4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "a singular transform still reports");
        expect(hasFn(r, "det = 0") && hasFn(r, "inverse = none"),
               "a singular transform has no inverse");
        expect(hasWarning(r, "warning.geom_singular_transform"),
               "the singular transform is labelled");
        expect(!hasCheck(r, "check.geom_transform_inverse"),
               "there is no inverse check for a singular matrix");
    }

    {
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "axis_angle"}, {"axis", "z"},
                    {"angle", "90"}, {"px", "1"}, {"py", "2"}, {"pz", "3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the 3D axis rotation verifies");
        expect(hasFn(r, "matrix = [[0, -1, 0], [1, 0, 0], [0, 0, 1]]"),
               "the z-axis rotation matrix is exact");
        expect(hasFn(r, "image_point = (-2, 1, 3)"),
               "the 3D image is correct");
        expect(hasCheck(r, "check.geom_transform3_orthogonal") &&
                   hasCheck(r, "check.geom_transform3_quaternion"),
               "the rotation is orthogonal and its quaternion is unit");
        expect(hasFn(r, "quaternion = (0.707107, 0, 0, 0.707107)"),
               "the quaternion is reported numerically");
    }

    {
        // A 3x4 row-major matrix carries the translation in its last column.
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "matrix"},
                    {"m", "1 0 0 5; 0 1 0 6; 0 0 1 7"},
                    {"px", "1"}, {"py", "2"}, {"pz", "3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the affine 3D matrix verifies");
        expect(hasFn(r, "image_origin = (5, 6, 7)") &&
                   hasFn(r, "image_point = (6, 8, 10)"),
               "the translation column is read correctly");
    }

    {
        // A diagonal scale has singular values (4, 3, 2).
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "scale"}, {"sx", "2"}, {"sy", "3"},
                    {"sz", "4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the scaled transform verifies");
        expect(hasFn(r, "singular_values = (4, 3, 2)") &&
                   hasFn(r, "svd_condition = 2"),
               "the singular values are the axis stretches");
        expect(hasCheck(r, "check.geom_transform3_svd"),
               "the SVD reconstructs the linear part");
        expect(hasWarning(r, "warning.geom_transform_numeric_svd"),
               "the numeric SVD is labelled");
    }

    {
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "matrix"},
                    {"m", "a 0 0 0; 0 1 0 0; 0 0 1 0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a symbolic transform entry is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "1"},
                    {"d", "-2"}, {"e", "0"}, {"f", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the circle verifies");
        expect(r.solution && toPlain(r.solution) == "type = circle",
               "x^2 + y^2 - 2x = 0 is a circle");
        expect(hasFn(r, "discriminant = -4") && hasFn(r, "center = (1, 0)"),
               "the discriminant and centre are exact");
        expect(hasFn(r, "canonical = X^2 + Y^2 - 1 = 0"),
               "the canonical form is translated and clean");
        expect(hasCheck(r, "check.geom_conic_center"),
               "the centre is verified by the vanishing gradient");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "-1"},
                    {"d", "0"}, {"e", "0"}, {"f", "-1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the hyperbola verifies");
        expect(r.solution && toPlain(r.solution) == "type = hyperbola",
               "x^2 - y^2 = 1 is a hyperbola");
        expect(hasFn(r, "canonical = X^2 - Y^2 - 1 = 0"),
               "the hyperbola canonical form is exact");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "0"}, {"b", "0"}, {"c", "1"},
                    {"d", "-1"}, {"e", "0"}, {"f", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabola verifies");
        expect(r.solution && toPlain(r.solution) == "type = parabola",
               "y^2 - x = 0 is a parabola");
    }

    {
        // x^2/4 + y^2 = 1: the foci sit at +-sqrt(3) on the major axis.
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the ellipse verifies");
        expect(r.solution && toPlain(r.solution) == "type = ellipse",
               "x^2/4 + y^2 = 1 is an ellipse");
        expect(hasFnContaining(r, "focus_1 ~ ") &&
                   hasFnContaining(r, "focus_2 ~ "),
               "both foci are reported");
        expect(hasFnContaining(r, "directrix_1 ~ ") &&
                   hasFnContaining(r, "directrix_2 ~ "),
               "both directrices are reported");
        expect(hasCheck(r, "check.geom_conic_eccentricity"),
               "the eccentricity lies in [0, 1)");
        expect(hasWarning(r, "warning.geom_conic_numeric_elements"),
               "the numeric presentation elements carry their warning");
    }

    {
        // x^2 - y^2 = 1: foci at +-sqrt(2), asymptotes y = +-x.
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "-1"},
                    {"d", "0"}, {"e", "0"}, {"f", "-1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the hyperbola verifies");
        expect(hasFnContaining(r, "focus_1 ~ ") &&
                   hasFnContaining(r, "asymptote_1 ~ ") &&
                   hasFnContaining(r, "asymptote_2 ~ "),
               "the foci and both asymptotes are reported");
        expect(hasCheck(r, "check.geom_conic_asymptote") &&
                   hasCheck(r, "check.geom_conic_eccentricity"),
               "the asymptotes and the e > 1 invariant hold");
    }

    {
        // y^2 = x: focus (1/4, 0) and directrix x = -1/4.
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "0"}, {"b", "0"}, {"c", "1"},
                    {"d", "-1"}, {"e", "0"}, {"f", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabola verifies");
        expect(hasFnContaining(r, "focus_1 ~ ") &&
                   hasFnContaining(r, "directrix_1 ~ "),
               "the parabola focus and directrix are reported");
        expect(hasCheck(r, "check.geom_conic_eccentricity"),
               "the parabola has e = 1");
    }

    {
        // (x - 1)^2 = 0 is a double line, not a parabola.
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "0"},
                    {"d", "-2"}, {"e", "0"}, {"f", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the degenerate conic verifies");
        expect(r.solution && toPlain(r.solution) == "type = one line",
               "(x - 1)^2 = 0 is one line");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_classify";
        req.lang = "en";
        req.strs = {{"a", "sqrt(2)"}, {"b", "0"}, {"c", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_nonrational_coefficient",
               "an irrational conic coefficient is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadric_classify";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the unit sphere verifies");
        expect(r.solution && toPlain(r.solution) == "type = ellipsoid",
               "x^2 + y^2 + z^2 = 1 is an ellipsoid");
        expect(hasFn(r, "signature = (3, 0, 0)") && hasFn(r, "r = 1"),
               "the signature and reduced constant are exact");
        expect(hasFn(r, "lambda_1 = 1") && hasFn(r, "lambda_2 = 1") &&
                   hasFn(r, "lambda_3 = 1"),
               "the repeated eigenvalue is listed with multiplicity");
        expect(hasFn(r, "canonical = X^2 + Y^2 + Z^2 = 1"),
               "the canonical ellipsoid is clean");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadric_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "1"}, {"c", "-1"}, {"j", "-1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the one-sheet hyperboloid verifies");
        expect(r.solution &&
                   toPlain(r.solution) == "type = hyperboloid of one sheet",
               "x^2 + y^2 - z^2 = 1 is a one-sheet hyperboloid");
        expect(hasFn(r, "signature = (2, 1, 0)"),
               "the indefinite signature is exact");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadric_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "1"}, {"c", "-1"}, {"j", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the cone verifies");
        expect(r.solution && toPlain(r.solution) == "type = elliptic cone",
               "x^2 + y^2 - z^2 = 0 is an elliptic cone");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadric_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "0"},
                    {"i", "-1"}, {"j", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabolic cylinder verifies");
        expect(r.solution &&
                   toPlain(r.solution) == "type = parabolic cylinder",
               "x^2 - z = 0 is a parabolic cylinder");
        expect(hasCheck(r, "check.geom_quadric_class"),
               "the class agrees with the rank");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadric_classify";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "0"},
                    {"j", "-1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the pair of planes verifies");
        expect(r.solution && toPlain(r.solution) == "type = two planes",
               "x^2 - 1 = 0 is a pair of planes");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadric_classify";
        req.lang = "en";
        req.strs = {{"a", "sqrt(2)"}, {"b", "1"}, {"c", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_nonrational_coefficient",
               "an irrational quadric coefficient is refused");
    }

    {
        // Every real class in Eberly's table, with one representative each.
        struct Case {
            const char* expected;
            std::map<std::string, std::string> params;
        };
        const std::vector<Case> cases = {
            {"ellipsoid", {}},
            {"hyperboloid of one sheet",
             {{"a", "1"}, {"b", "1"}, {"c", "-1"}, {"j", "-1"}}},
            {"hyperboloid of two sheets",
             {{"a", "1"}, {"b", "1"}, {"c", "-1"}, {"j", "1"}}},
            {"no solution",
             {{"a", "1"}, {"b", "1"}, {"c", "1"}, {"j", "1"}}},
            {"point", {{"a", "1"}, {"b", "1"}, {"c", "1"}, {"j", "0"}}},
            {"elliptic cone",
             {{"a", "1"}, {"b", "1"}, {"c", "-1"}, {"j", "0"}}},
            {"elliptic paraboloid",
             {{"a", "1"}, {"b", "1"}, {"c", "0"}, {"i", "-1"}, {"j", "0"}}},
            {"hyperbolic paraboloid",
             {{"a", "1"}, {"b", "-1"}, {"c", "0"}, {"i", "-1"},
              {"j", "0"}}},
            {"hyperbolic cylinder",
             {{"a", "1"}, {"b", "-1"}, {"c", "0"}, {"j", "-1"}}},
            {"elliptic cylinder",
             {{"a", "1"}, {"b", "1"}, {"c", "0"}, {"j", "-1"}}},
            {"two planes", {{"a", "1"}, {"b", "0"}, {"c", "0"},
                            {"j", "-1"}}},
            {"line", {{"a", "1"}, {"b", "1"}, {"c", "0"}, {"j", "0"}}},
            {"parabolic cylinder",
             {{"a", "1"}, {"b", "0"}, {"c", "0"}, {"i", "-1"},
              {"j", "0"}}},
            {"one plane", {{"a", "1"}, {"b", "0"}, {"c", "0"},
                           {"j", "0"}}},
            {"plane", {{"a", "0"}, {"b", "0"}, {"c", "0"}, {"i", "-1"},
                       {"j", "0"}}},
            {"all points",
             {{"a", "0"}, {"b", "0"}, {"c", "0"}, {"d", "0"}, {"e", "0"},
              {"f", "0"}, {"g", "0"}, {"h", "0"}, {"i", "0"},
              {"j", "0"}}},
        };
        for (const Case& c : cases) {
            TopicRequest req;
            req.topic = "geom_quadric_classify";
            req.lang = "en";
            req.strs = c.params;
            const Result r = solveTopic(req);
            const std::string expected = std::string("type = ") + c.expected;
            expect(r.ok && r.verified && r.solution &&
                       toPlain(r.solution) == expected,
                   std::string("quadric class: ") + c.expected);
        }
    }

    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "2"}, {"m", "1 2; 2 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the indefinite form verifies");
        expect(r.solution && toPlain(r.solution) == "definiteness = indefinite",
               "[[1,2],[2,1]] is indefinite");
        expect(hasFn(r, "signature = (1, 1, 0)") &&
                   hasFn(r, "lambda_1 = -1") && hasFn(r, "lambda_2 = 3"),
               "the eigenvalues are exact and sorted");
        expect(hasCheck(r, "check.geom_quadratic_form_trace"),
               "the trace identity holds");
        expect(!hasFnContaining(r, "cholesky ="),
               "an indefinite form has no ellipsoid factor");
    }

    {
        // Irrational entries cannot use the exact rational sign path, but the
        // numeric eigenvalues still decide the inertia.
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "2"}, {"m", "1 sqrt(2); sqrt(2) 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && !r.closedForm,
               "the irrational form is a labelled numeric result");
        expect(r.solution &&
                   toPlain(r.solution) == "definiteness = indefinite",
               "[[1,sqrt2],[sqrt2,1]] is indefinite");
        expect(hasFn(r, "signature = (1, 1, 0)") && hasFn(r, "rank = 2"),
               "the irrational form has signature (1,1,0) and rank two");
        expect(hasWarning(r, "warning.geom_quadratic_form_numeric_eigenvalues"),
               "the numeric eigenvalues are labelled");
    }

    {
        // A free symbol must not be read as zero by the numeric evaluator.
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "2"}, {"m", "a 0; 0 1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a symbolic matrix entry is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "2"}, {"m", "4 0; 0 9"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the diagonal ellipsoid verifies");
        expect(hasFn(r, "cholesky = [[2, 0], [0, 3]]") &&
                   hasFn(r, "ellipsoid = x^T Q x = 1"),
               "the Cholesky factor of diag(4,9) is diag(2,3)");
        expect(hasFn(r, "semi_axis_1 = 1/2") &&
                   hasFn(r, "semi_axis_2 = 1/3"),
               "the semi-axes are 1/sqrt(lambda)");
        expect(hasCheck(r, "check.geom_quadratic_form_cholesky") &&
                   hasCheck(r, "check.geom_quadratic_form_ellipsoid"),
               "Q = L L^T and lambda_i a_i^2 = 1");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "3"}, {"m", "1 0 0; 0 2 0; 0 0 3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the positive-definite 3x3 verifies");
        expect(r.solution &&
                   toPlain(r.solution) == "definiteness = positive definite",
               "diag(1,2,3) is positive definite");
        expect(hasFn(r, "diagonal = y_1^2 + 2 y_2^2 + 3 y_3^2"),
               "the diagonal form is exact");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "2"}, {"m", "1 2; 0 1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_not_symmetric",
               "a non-symmetric matrix is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "4"}, {"m", "1 0 0 0; 0 1 0 0; 0 0 1 0; 0 0 0 1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_dimension",
               "only dimensions two and three are supported");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"xs", "0, 1, 2, 3"}, {"ys", "1, 3, 2, 5"},
                    {"degree", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the linear least-squares fit verifies");
        expect(hasFn(r, "c_0 = 11/10") && hasFn(r, "c_1 = 11/10"),
               "the normal equations give the exact line");
        expect(hasFn(r, "sse = 27/10"), "the residual sum of squares is exact");
        expect(hasCheck(r, "check.geom_fit_normal_equations") &&
                   hasCheck(r, "check.geom_fit_orthogonal_residual") &&
                   hasCheck(r, "check.geom_fit_sse"),
               "all three least-squares checks are present");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"kind", "line"}, {"xs", "0, 1, 2, 3"},
                    {"ys", "1, 3, 2, 5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the line fit verifies");
        expect(hasFn(r, "kind = line") && hasFn(r, "slope = 11/10") &&
                   hasFn(r, "intercept = 11/10"),
               "the line fit reports its slope and intercept");
        expect(hasCheck(r, "check.geom_fit_line_residual"),
               "the line residual has zero sum and first moment");
    }

    {
        // The four points of the unit circle are fitted exactly.
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"kind", "circle"}, {"xs", "0, 1, 0, -1"},
                    {"ys", "1, 0, -1, 0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the Kasa circle fit verifies");
        expect(hasFn(r, "center = (0, 0)") && hasFn(r, "radius = 1") &&
                   hasFn(r, "sse = 0"),
               "the unit circle is recovered exactly");
        expect(hasCheck(r, "check.geom_fit_circle_center"),
               "the centre is (-D/2, -E/2)");
    }

    {
        // Collinear data make the total-least-squares residual vanish.
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"kind", "tls"}, {"xs", "0, 1, 2"},
                    {"ys", "0, 1, 2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the total-least-squares fit verifies");
        expect(hasFn(r, "line = 2 x + -2 y + 0 = 0") &&
                   hasFn(r, "tls_residual = 0"),
               "the TLS line is y = x with zero residual");
        expect(hasCheck(r, "check.geom_fit_tls_eigen") &&
                   hasCheck(r, "check.geom_fit_tls_centroid"),
               "the normal is the small eigenvector and passes the centroid");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"kind", "plane"}, {"xs", "0, 1, 0, 1"},
                    {"ys", "0, 0, 1, 1"}, {"zs", "1, 2, 2, 3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the plane fit verifies");
        expect(hasFn(r, "a = 1") && hasFn(r, "b = 1") &&
                   hasFn(r, "c = 1") && hasFn(r, "sse = 0"),
               "z = 1 + x + y is recovered exactly");
        expect(hasCheck(r, "check.geom_fit_normal_equations"),
               "the plane normal equations hold");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"kind", "bogus"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_fit_kind",
               "an unknown fit kind is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"xs", "-1, 0, 1, 2"}, {"ys", "2, 1, 2, 5"},
                    {"degree", "2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the exact quadratic fit verifies");
        expect(hasFn(r, "p(x) = (1) x^0 + (0) x^1 + (1) x^2") &&
                   hasFn(r, "sse = 0"),
               "the data lie exactly on y = x^2 + 1");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"xs", "0, 1, 2"}, {"ys", "1, 2, 3"},
                    {"degree", "3"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_underdetermined",
               "too few points for the degree are refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"xs", "0, 1, 2"}, {"ys", "1, 2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "mismatched data lengths are refused");
    }

    // ---------------------------------------------------------- Phase 4
    {
        TopicRequest req;
        req.topic = "geom_surface_tangent";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the sphere tangent plane verifies");
        expect(hasFn(r, "r = (1, 0, 0)") &&
                   hasFn(r, "normal = (1, 0, 0)"),
               "the equator point and normal are exact");
        expect(hasFn(r, "plane = x = 1"),
               "the tangent plane at the equator is x = 1");
        expect(hasCheck(r, "check.geom_surface_tangent_normal") &&
                   hasCheck(r, "check.geom_surface_unit_normal"),
               "the normal is orthogonal to both tangents and is unit");
    }

    {
        // The implicit unit sphere: grad F = (2, 0, 0) at (1, 0, 0).
        TopicRequest req;
        req.topic = "geom_surface_tangent";
        req.lang = "en";
        req.strs = {{"form", "implicit"}, {"f", "x^2 + y^2 + z^2 - 1"},
                    {"x0", "1"}, {"y0", "0"}, {"z0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the implicit sphere tangent verifies");
        expect(hasFn(r, "gradient = (2, 0, 0)") &&
                   hasFn(r, "unit_normal = (1, 0, 0)") &&
                   hasFn(r, "plane = 2 x = 2"),
               "the gradient gives the normal and tangent plane");
        expect(hasCheck(r, "check.geom_surface_on_level") &&
                   hasCheck(r, "check.geom_surface_tangent_normal") &&
                   hasCheck(r, "check.geom_surface_plane"),
               "the point is on the level set and the plane is tangent");
    }

    {
        // z = x^2 + y^2 as F = z - x^2 - y^2 = 0 at (1, 1, 2).
        TopicRequest req;
        req.topic = "geom_surface_tangent";
        req.lang = "en";
        req.strs = {{"form", "implicit"}, {"f", "z - x^2 - y^2"},
                    {"x0", "1"}, {"y0", "1"}, {"z0", "2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the implicit paraboloid tangent verifies");
        expect(hasFn(r, "normal = (-2, -2, 1)") &&
                   hasFn(r, "plane = -2 x - 2 y + z = -2"),
               "the implicit paraboloid tangent plane is exact");
        expect(hasCheck(r, "check.geom_surface_tangent_normal"),
               "the two tangent directions are orthogonal to the gradient");
    }

    {
        TopicRequest req;
        req.topic = "geom_surface_tangent";
        req.lang = "en";
        req.strs = {{"form", "implicit"}, {"f", "x^2 + y^2 + z^2 - 1"},
                    {"x0", "2"}, {"y0", "0"}, {"z0", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_point_not_on_surface",
               "a point off the level set is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_first_fundamental";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the sphere first form verifies");
        expect(hasFn(r, "E = 1") && hasFn(r, "F = 0") &&
                   hasFn(r, "G = 1") && hasFn(r, "W = 1"),
               "the equator metric is the Euclidean one");
        expect(hasFn(r, "line_element = du^2 + dv^2") &&
                   hasFn(r, "area_element = 1 du dv"),
               "the line and area elements are exact");
        expect(hasCheck(r, "check.geom_surface_first_positive") &&
                   hasCheck(r, "check.geom_surface_first_determinant") &&
                   hasCheck(r, "check.geom_metric_positive_definite"),
               "the first form is positive definite");
    }

    {
        TopicRequest req;
        req.topic = "geom_second_fundamental";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the sphere second form verifies");
        expect(hasFn(r, "e = -1") && hasFn(r, "f = 0") &&
                   hasFn(r, "g = -1"),
               "the equator second form is -I");
        expect(hasFn(r, "weingarten = [[-1, 0], [0, -1]]"),
               "the shape operator is -I at the equator");
        expect(hasCheck(r, "check.geom_surface_mixed_partial"),
               "the mixed partials agree");
    }

    {
        TopicRequest req;
        req.topic = "geom_surface_curvature";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the sphere curvature is exact");
        expect(r.solution && toPlain(r.solution) == "type = elliptic",
               "the unit sphere is elliptic");
        expect(hasFn(r, "K = 1") && hasFn(r, "H = -1"),
               "the sphere has K = 1 and H = -1");
        expect(hasFn(r, "principal_1 = -1") &&
                   hasFn(r, "principal_2 = -1") &&
                   hasFn(r, "umbilic = yes"),
               "the sphere is umbilic with both principal curvatures -1");
        expect(hasCheck(r, "check.geom_surface_gauss") &&
                   hasCheck(r, "check.geom_surface_mean"),
               "the Gauss and mean curvature identities hold");
        expect(hasFnContaining(r, "principal_direction_1 = ") &&
                   hasCheck(r, "check.geom_surface_principal_direction"),
               "the umbilic principal directions solve S v = k v");
        expect(hasCheck(r, "check.geom_surface_lines_of_curvature") &&
                   hasCheck(r, "check.geom_surface_euler"),
               "the umbilic lines of curvature and Euler formula verify");
        expect(hasFn(r, "Dupin indicatrix: k1 x^2 + k2 y^2 = \u00b11 "
                        "with k1 = -1, k2 = -1 (ellipse)") &&
                   hasFn(r, "Meusnier: k_n = kappa cos(phi)"),
               "the sphere prints its Dupin indicatrix and Meusnier card");
        expect(std::any_of(r.steps.begin(), r.steps.end(), [](const auto& s) {
                   return s.titleKey ==
                          "step.title.geom_surface_lines_of_curvature";
               }),
               "the curvature-line equation is a visible step");
    }

    {
        // z = u^2 - v^2 at (1, 0): K = -4/25.
        TopicRequest req;
        req.topic = "geom_surface_curvature";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "u^2 - v^2"},
                    {"u0", "1"}, {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the saddle curvature is exact");
        expect(r.solution && toPlain(r.solution) == "type = hyperbolic",
               "the saddle is hyperbolic");
        expect(hasFn(r, "K = -4/25"),
               "the saddle has K = -4/25");
        expect(hasFn(r, "principal_1 = -2/5*sqrt(5)") &&
                   hasFn(r, "principal_2 = 2/25*sqrt(5)"),
               "the principal curvatures are exact surds");
        expect(hasFn(r, "principal_direction_1 = (0, -12/25*sqrt(5))") &&
                   hasFn(r, "principal_direction_2 = (12/25*sqrt(5), 0)"),
               "the saddle principal directions are exact");
        expect(hasCheck(r, "check.geom_surface_principal_direction") &&
                   hasCheck(r, "check.geom_surface_lines_of_curvature") &&
                   hasCheck(r, "check.geom_surface_euler"),
               "the saddle principal directions satisfy S v = k v and the "
               "curvature-line/Euler checks");
        expect(hasFn(r, "Dupin indicatrix: k1 x^2 + k2 y^2 = \u00b11 "
                        "with k1 = -2/5*sqrt(5), k2 = 2/25*sqrt(5) "
                        "(hyperbola)"),
               "the saddle indicatrix is a hyperbola");
    }

    {
        // A cylinder is parabolic: one principal curvature is zero.
        TopicRequest req;
        req.topic = "geom_surface_curvature";
        req.lang = "en";
        req.strs = {{"form", "parametric"}, {"x", "cos(u)"},
                    {"y", "sin(u)"}, {"z", "v"}, {"u0", "0"},
                    {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the cylinder curvature verifies");
        expect(r.solution && toPlain(r.solution) == "type = parabolic",
               "the cylinder is parabolic");
        expect(hasFn(r, "K = 0") && hasFn(r, "principal_1 = -1") &&
                   hasFn(r, "principal_2 = 0"),
               "the cylinder has one vanishing principal curvature");
        expect(hasCheck(r, "check.geom_surface_lines_of_curvature") &&
                   hasCheck(r, "check.geom_surface_euler") &&
                   hasFn(r, "Dupin indicatrix: k1 x^2 + k2 y^2 = \u00b11 "
                            "with k1 = -1, k2 = 0 (parallel lines)"),
               "the parabolic cylinder keeps the curvature checks and prints "
               "parallel lines");
    }

    {
        TopicRequest req;
        req.topic = "geom_surface_curvature";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "0"},
                    {"u0", "0"}, {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the plane curvature verifies");
        expect(r.solution && toPlain(r.solution) == "type = planar",
               "z = 0 is planar");
        expect(hasFn(r, "K = 0") && hasFn(r, "H = 0"),
               "the plane has zero curvature");
    }

    {
        // Torus exit gate: K > 0 outside, K = 0 on the top circle and K < 0
        // on the inner equator.  R = 2, r = 1 gives K = cos(u)/(2 + cos(u)).
        struct TorusCase {
            const char* u0;
            const char* type;
            const char* K;
            const char* H;
        };
        const TorusCase cases[] = {
            {"0", "elliptic", "K = 1/3", "H = 2/3"},
            {"pi/2", "parabolic", "K = 0", "H = 1/2"},
            {"pi", "hyperbolic", "K = -1", "H = 0"},
        };
        for (const TorusCase& c : cases) {
            TopicRequest req;
            req.topic = "geom_surface_curvature";
            req.lang = "en";
            req.strs = {{"form", "parametric"},
                        {"x", "(2+cos(u))*cos(v)"},
                        {"y", "(2+cos(u))*sin(v)"},
                        {"z", "sin(u)"},
                        {"u0", c.u0},
                        {"v0", "0"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified,
                   std::string("the torus verifies at u = ") + c.u0);
            expect(r.solution &&
                       toPlain(r.solution) ==
                           std::string("type = ") + c.type,
                   std::string("the torus is ") + c.type + " at u = " + c.u0);
            expect(hasFn(r, c.K) && hasFn(r, c.H),
                   std::string("the torus curvature is exact at u = ") +
                       c.u0);
        }
    }

    {
        // On the saddle the asymptotic directions are 45 and 135 degrees.
        TopicRequest req;
        req.topic = "geom_surface_curves";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "u^2 - v^2"},
                    {"u0", "1"}, {"v0", "0"}, {"theta", "30"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the normal section is exact");
        expect(r.steps.size() == 2,
               "the normal section shows its parametrization and derivatives");
        expect(hasFn(r, "principal_1 = -2/5*sqrt(5)") &&
                   hasFn(r, "principal_2 = 2/25*sqrt(5)"),
               "the principal curvatures match the curvature workbench");
        expect(hasFn(r, "asymptotic_1 = 135 deg") &&
                   hasFn(r, "asymptotic_2 = 45 deg"),
               "the asymptotic directions are 45 and 135 degrees");
        expect(hasCheck(r, "check.geom_surface_asymptotic"),
               "the asymptotic directions have zero normal curvature");
    }

    {
        TopicRequest req;
        req.topic = "geom_christoffel";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the sphere Christoffel symbols verify");
        expect(hasFn(r, "Gamma^u_vv = -cos(u)*sin(u)") &&
                   hasFn(r, "Gamma^v_uv = cos(u)/sin(u)"),
               "the sphere symbols are exact");
        expect(hasCheck(r, "check.geom_christoffel_symmetry") &&
                   hasCheck(r, "check.geom_christoffel_metric"),
               "the symbols are symmetric and metric compatible");
        expect(hasFn(r, "K_intrinsic = 1") &&
                   hasFn(r, "K_extrinsic = 1") &&
                   hasCheck(r, "check.geom_theorema_egregium"),
               "the intrinsic and extrinsic curvatures agree");
    }

    {
        TopicRequest req;
        req.topic = "geom_christoffel";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "u^2 + v^2"},
                    {"u0", "1"}, {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the paraboloid symbols verify");
        expect(hasFn(r, "Gamma^u_uu = 4*u/(4*u^2 + 4*v^2 + 1)"),
               "the paraboloid symbol is exact");
    }

    {
        TopicRequest req;
        req.topic = "geom_geodesics";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && !r.closedForm,
               "the geodesic path is numeric and labelled");
        expect(hasFn(r, "geodesic_u = u'' + (-cos(u)*sin(u)) v'^2 = 0"),
               "the u equation is exact");
        expect(hasWarning(r, "warning.geom_geodesic_path_numeric"),
               "the numeric path carries its warning");
        expect(hasCheck(r, "check.geom_geodesic_initial") &&
                   hasCheck(r, "check.geom_geodesic_speed") &&
                   hasCheck(r, "check.geom_geodesic_constant_speed"),
               "the initial state and constant speed are verified");
        expect(hasCheck(r, "check.geom_geodesic_closed_form") &&
                   hasCheck(r, "check.geom_geodesic_step_error") &&
                   hasFnContaining(r, "closed_form = Clairaut: G(u) v' = 0"),
               "the sphere path matches the Clairaut closed form and the "
               "refined step");
    }

    {
        // On the flat cylinder the geodesic is a straight line in (u, v).
        TopicRequest req;
        req.topic = "geom_geodesics";
        req.lang = "en";
        req.strs = {{"form", "parametric"}, {"x", "cos(u)"},
                    {"y", "sin(u)"}, {"z", "v"}, {"u0", "0"},
                    {"v0", "0"}, {"theta", "45"}, {"steps", "80"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the cylinder geodesic verifies");
        expect(hasFn(r, "geodesic_u = u'' = 0") &&
                   hasFn(r, "geodesic_v = v'' = 0"),
               "the cylinder geodesic equations are trivial");
        expect(hasCheck(r, "check.geom_geodesic_speed") &&
                   hasCheck(r, "check.geom_geodesic_closed_form") &&
                   hasCheck(r, "check.geom_geodesic_step_error") &&
                   hasFnContaining(r, "closed_form = u = 0 + 0.707107 t"),
               "the cylinder geodesic matches its straight-line closed form");
    }

    {
        TopicRequest req;
        req.topic = "geom_surface_tangent";
        req.lang = "en";
        req.strs = {{"form", "parametric"}, {"x", "0"}, {"y", "0"},
                    {"z", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_singular_surface",
               "a constant map is refused as singular");
    }

    {
        // A graph chart generally has F != 0, so the Euler-Lagrange
        // comparison has to be lowered with the metric.
        TopicRequest req;
        req.topic = "geom_geodesics";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "u^2 + v^2"},
                    {"u0", "1"}, {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasCheck(r, "check.geom_geodesic_equations"),
               "the paraboloid geodesic equations match Euler-Lagrange");
    }

    {
        TopicRequest req;
        req.topic = "geom_surface_tangent";
        req.lang = "en";
        req.strs = {{"form", "bogus"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_surface_form",
               "an unknown surface form is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_geodesics";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "u^2 + v^2"},
                    {"steps", "2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_parameter",
               "too few integration steps are refused");
    }

    // ------------------------------------------------- global surface theory
    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && !r.closedForm,
               "the Gauss-Bonnet integral is numeric and labelled");
        expect(hasWarning(r, "warning.geom_gauss_bonnet_numeric"),
               "the Gauss-Bonnet integral carries its warning");
        expect(hasCheck(r, "check.geom_gauss_bonnet") && r.verified,
               "the unit sphere has total curvature 4 pi");
        const double total = tildeValue(r, "total_curvature ~ ");
        expect(std::fabs(total - 4.0 * 3.14159265358979323846) < 1e-4,
               "the sphere total curvature is 4 pi");
    }

    {
        // The torus has Euler characteristic 0, so its total curvature is 0.
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "gauss_bonnet"}, {"form", "parametric"},
                    {"x", "(2+cos(u))*cos(v)"},
                    {"y", "(2+cos(u))*sin(v)"}, {"z", "sin(u)"},
                    {"u1", "0"}, {"u2", "2*pi"}, {"v1", "0"},
                    {"v2", "2*pi"}, {"chi", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the torus Gauss-Bonnet check passes");
        expect(std::fabs(tildeValue(r, "total_curvature ~ ")) < 1e-4,
               "the torus total curvature is zero");
    }

    {
        // A latitude circle on the unit sphere: the holonomy equals the
        // enclosed solid angle 2 pi (1 - cos(pi/3)) = pi.
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "parallel_transport"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && !r.closedForm,
               "the transported vector is numeric and verified");
        expect(hasCheck(r, "check.geom_transport_norm") &&
                   hasCheck(r, "check.geom_transport_holonomy"),
               "transport preserves length and a unique holonomy");
        const double holonomy = tildeValue(r, "holonomy ~ ");
        expect(std::fabs(std::fabs(holonomy) - 180.0) < 1e-2,
               "the pi/3 latitude has a half-turn holonomy");
    }

    {
        // The catenoid is minimal; its mean curvature only vanishes after
        // using cosh^2 - sinh^2 = 1, so the certificate is numeric.
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "minimal_surface"}, {"form", "parametric"},
                    {"x", "cosh(v)*cos(u)"}, {"y", "cosh(v)*sin(u)"},
                    {"z", "v"}, {"u1", "0"}, {"u2", "2*pi"},
                    {"v1", "-1"}, {"v2", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the catenoid minimality verifies");
        expect(hasFn(r, "minimal = yes"), "the catenoid is minimal");
        expect(hasWarning(r, "warning.geom_minimal_numeric"),
               "the catenoid certificate is numeric");
        expect(hasCheck(r, "check.geom_minimal_definition"),
               "the mean-curvature definition holds");
    }

    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "minimal_surface"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the sphere minimality is exact");
        expect(hasFn(r, "minimal = no") && hasFn(r, "H = -1"),
               "the unit sphere is not minimal");
    }

    {
        // Scherk's graph is minimal; the paraboloid is not.
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "minimal_surface"}, {"form", "graph"},
                    {"f", "log(cos(u)/cos(v))"}, {"u1", "-0.5"},
                    {"u2", "0.5"}, {"v1", "-0.5"}, {"v2", "0.5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "Scherk's graph verifies");
        expect(hasFn(r, "minimal = yes") &&
                   hasCheck(r, "check.geom_minimal_equation"),
               "Scherk's graph is minimal and satisfies the PDE");
    }

    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "minimal_surface"}, {"form", "graph"},
                    {"f", "x^2 + y^2"}, {"u1", "-1"}, {"u2", "1"},
                    {"v1", "-1"}, {"v2", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the paraboloid minimality verifies");
        expect(hasFn(r, "minimal = no"),
               "the paraboloid is not minimal");
    }

    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "parallel_transport"}, {"curve_u", "u"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_curve_parameter",
               "a curve may only use t");
    }

    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "parallel_transport"}, {"curve_u", "sin("}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_expression",
               "a malformed curve is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "bogus"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_unknown_case",
               "an unknown global-surface case is refused");
    }

    // ---------------------------------------------------------- Phase 5
    {
        // The default homography fixes the point (0, 1) on x = 0 and keeps the
        // cross ratio of four collinear points.
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the default homography verifies exactly");
        expect(hasFn(r, "det = 1") && hasFn(r, "point_image = (0, 1)"),
               "the default image point is exact");
        expect(hasFn(r, "cross_ratio = 3/2") &&
                   hasFn(r, "cross_ratio_image = 3/2"),
               "the cross ratio is invariant");
        expect(hasCheck(r, "check.geom_projective_inverse") &&
                   hasCheck(r, "check.geom_projective_incidence") &&
                   hasCheck(r, "check.geom_projective_line") &&
                   hasCheck(r, "check.geom_projective_cross_ratio"),
               "the projective checks all pass");
    }

    {
        // A scaling-plus-translation homography sends (1, 1) to (3, 3).
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"h", "2, 0, 1, 0, 2, 1, 0, 0, 1"},
                    {"p", "1, 1"},
                    {"line", "1, -1, 0"},
                    {"points", "0,0; 1,0; 2,0; 3,0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the affine homography verifies");
        expect(hasFn(r, "point_image = (3, 3)") &&
                   hasFn(r, "line_image = 1/2 x + -1/2 y + 0 = 0"),
               "the point and line images are exact");
        expect(hasFn(r, "cross_ratio = 4/3") &&
                   hasFn(r, "cross_ratio_image = 4/3"),
               "the cross ratio is invariant under an affine map");
    }

    {
        // Recover H = [[2,0,1],[0,3,2],[1/2,1/4,1]] from four correspondences.
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"givens", "correspondences"},
                    {"src", "0,0; 1,0; 0,1; 1,1"},
                    {"dst", "1,2; 2,4/3; 4/5,4; 12/7,20/7"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the four-point homography verifies exactly");
        expect(hasFn(r, "givens = correspondences") &&
                   hasFn(r, "H = [[2, 0, 1], [0, 3, 2], [1/2, 1/4, 1]]") &&
                   hasFn(r, "det = 7/2"),
               "the recovered homography is the original matrix");
        expect(hasCheck(r, "check.geom_projective_correspondence") &&
                   hasCheck(r, "check.geom_projective_inverse"),
               "the recovered homography maps all four points");
    }

    {
        // Repeated source points cannot fix a homography.
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"givens", "correspondences"},
                    {"src", "0,0; 0,0; 1,1; 0,1"},
                    {"dst", "0,0; 1,0; 1,1; 0,1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_correspondence",
               "a degenerate correspondence set is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"h", "1, 0, 0, 0, 1, 0, 0, 0, 0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_matrix",
               "a singular homography is refused");
    }

    {
        // The bottom row sends (0, 1, 1) to (0, 1, 0): the image is at
        // infinity, which is reported as a warning, not a failure.
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"h", "1, 0, 0, 0, 1, 0, 0, 1, -1"}, {"p", "0, 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the point at infinity still verifies");
        expect(hasFn(r, "point_image = at infinity") &&
                   hasWarning(r, "warning.geom_point_at_infinity"),
               "the infinite image is labelled");
    }

    {
        // Polarity for the unit circle: (1, 1) has polar x + y - 1 = 0,
        // and the line x = 0 has the pole (1, 0, 0) at infinity.
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"case", "duality"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the default polarity verifies exactly");
        expect(hasFn(r, "case = duality") &&
                   hasFn(r, "polar = (1, 1, -1)") &&
                   hasFn(r, "pole = (1, 0, 0)") &&
                   hasFn(r, "dual_conic = [[-1, 0, 0], [0, -1, 0], [0, 0, 1]]"),
               "the polar, pole and dual conic are exact");
        expect(hasCheck(r, "check.geom_duality_incidence") &&
                   hasCheck(r, "check.geom_duality_adjugate") &&
                   hasCheck(r, "check.geom_duality_pole"),
               "the duality checks all pass");
    }

    {
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"case", "duality"}, {"p", "1, 1"},
                    {"line", "1, 0, -1"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "pole = (1, 0, 1)"),
               "a finite pole is recovered");
    }

    {
        TopicRequest req;
        req.topic = "geom_projective_2d";
        req.lang = "en";
        req.strs = {{"case", "duality"},
                    {"conic", "1, 0, 0, 0, 1, 0, 0, 0, 0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_matrix",
               "a singular conic is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the default barycentric point verifies");
        expect(hasFn(r, "alpha = 1/2") && hasFn(r, "beta = 1/4") &&
                   hasFn(r, "gamma = 1/4") && hasFn(r, "class = inside"),
               "the coordinates and the inside class are exact");
        expect(hasFn(r, "area_abc = 1/2") && hasFn(r, "area_pab = 1/8"),
               "the area ratios are exact");
        expect(hasCheck(r, "check.geom_barycentric_sum") &&
                   hasCheck(r, "check.geom_barycentric_reconstruct") &&
                   hasCheck(r, "check.geom_barycentric_areas") &&
                   hasCheck(r, "check.geom_trilinear_relation") &&
                   hasCheck(r, "check.geom_trilinear_normalized"),
               "the barycentric and trilinear checks all pass");
        expect(hasFn(r, "side_a = sqrt(2)") &&
                   hasFn(r, "trilinear = (1/4*sqrt(2) : 1/4 : 1/4)"),
               "the trilinears divide the weights by the side lengths");
    }

    {
        // Equal trilinears 1 : 1 : 1 give the incenter of the right
        // isosceles triangle, at distance 1/(sqrt(2) + 2) from both legs.
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        req.strs = {{"case", "trilinear"}, {"tri", "1:1:1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && hasFn(r, "case = trilinear"),
               "the trilinear branch verifies");
        expect(hasFn(r, "point = (1/(sqrt(2) + 2), 1/(sqrt(2) + 2))"),
               "1 : 1 : 1 is the incenter");
        expect(hasCheck(r, "check.geom_trilinear_relation") &&
                   hasCheck(r, "check.geom_trilinear_normalized"),
               "the trilinear identities hold");
    }

    {
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        req.strs = {{"p", "2, 2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the outside point verifies");
        expect(hasFn(r, "alpha = -3") && hasFn(r, "class = outside"),
               "an outside point has a negative weight");
    }

    {
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        req.strs = {{"p", "1/2, 0"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "class = on edge AB") &&
                   hasFn(r, "gamma = 0"),
               "a point on AB has gamma = 0");
    }

    {
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        req.strs = {{"case", "weights"}, {"weights", "2, 3, 5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the weight branch verifies");
        expect(hasFn(r, "alpha = 1/5") && hasFn(r, "beta = 3/10") &&
                   hasFn(r, "gamma = 1/2"),
               "unnormalised weights are normalised exactly");
        expect(hasWarning(r, "warning.geom_weights_normalized"),
               "the normalisation is reported");
    }

    {
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        req.strs = {{"a", "0, 0"}, {"b", "1, 1"}, {"c", "2, 2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_triangle",
               "a collinear triangle is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_barycentric";
        req.lang = "en";
        req.strs = {{"case", "weights"}, {"weights", "0, 0, 0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "all-zero weights are refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the default resultant verifies exactly");
        expect(hasFn(r, "resultant = 3") && hasFn(r, "gcd = 1"),
               "Res(x^2 - 1, x - 2) = 3 and the gcd is trivial");
        expect(hasCheck(r, "check.geom_resultant_antisymmetry") &&
                   hasCheck(r, "check.geom_resultant_gcd") &&
                   hasCheck(r, "check.geom_resultant_product"),
               "the resultant identities all hold");
    }

    {
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"p", "x^2 - 1"}, {"q", "x - 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "resultant = 0") &&
                   hasFn(r, "common_roots = 1"),
               "a shared root gives a zero resultant");
    }

    {
        // Eliminating x from x^2 + y and x + 1 leaves y + 1.
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"p", "x^2 + y"}, {"q", "x + 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the symbolic elimination verifies");
        expect(hasFn(r, "resultant = y + 1"),
               "the eliminated polynomial is y + 1");
    }

    {
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"p", "x^3 - 1"}, {"q", "x^2 - 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "resultant = 0") &&
                   hasFn(r, "gcd = -1 + x"),
               "cubic versus quadratic share the factor x - 1");
    }

    {
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"p", "x^2 + 1"}, {"q", "x^2 - 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "resultant = 4"),
               "Res(x^2 + 1, x^2 - 1) = 4");
    }

    {
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"p", "0"}, {"q", "x - 1"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "resultant = 0") &&
                   hasCheck(r, "check.geom_resultant_zero"),
               "the zero polynomial gives a zero resultant");
    }

    {
        // The parabola (t, t^2) has implicit form y - x^2 = 0.
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"case", "implicitize"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && hasFn(r, "case = implicitize"),
               "the default implicitization verifies");
        expect(hasFn(r, "implicit = -x^2 + y") &&
                   hasCheck(r, "check.geom_implicitize_vanishing"),
               "the parabola is y = x^2");
    }

    {
        // The semicubical parabola (t^2, t^3) has implicit form y^2 = x^3.
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"case", "implicitize"}, {"x_expr", "t^2"},
                    {"y_expr", "t^3"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "implicit = x^3 - y^2"),
               "the cusp has implicit form x^3 - y^2 = 0");
    }

    {
        TopicRequest req;
        req.topic = "geom_resultant_elim";
        req.lang = "en";
        req.strs = {{"case", "implicitize"}, {"x_expr", "sin(t)"},
                    {"y_expr", "t^2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_polynomial",
               "a non-polynomial parametrisation is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && !r.closedForm,
               "the Bezier curve verifies with a numeric length");
        expect(hasFn(r, "degree = 3") && hasFn(r, "point = (3/2, 3/2)") &&
                   hasFn(r, "derivative = (3, 0)") &&
                   hasFn(r, "second_derivative = (0, -12)"),
               "the arbitrary-degree point and derivatives are exact");
        expect(hasFn(r, "start = (0, 0)") && hasFn(r, "end = (3, 0)"),
               "the endpoints interpolate the control polygon");
        expect(hasFn(r, "curvature = -4/3") &&
                   hasFn(r, "curvature_start = -4/75*sqrt(5)") &&
                   hasFn(r, "curvature_end = -4/75*sqrt(5)"),
               "the curvature is exact at the midpoint and both endpoints");
        expect(hasCheck(r, "check.geom_bezier_endpoints") &&
                   hasCheck(r, "check.geom_bezier_partition") &&
                   hasCheck(r, "check.geom_bezier_derivative") &&
                   hasCheck(r, "check.geom_bezier_subdivision") &&
                   hasCheck(r, "check.geom_bezier_curvature") &&
                   hasCheck(r, "check.geom_bezier_length"),
               "the Bezier checks all pass");
        expect(hasWarning(r, "warning.geom_bezier_numeric_length"),
               "the numeric length is labelled");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 3,4"}, {"t", "1/2"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "degree = 1") &&
                   hasFn(r, "arc_length ~ 5") && hasFn(r, "chord ~ 5"),
               "a degree-one Bezier has length equal to its chord");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,0; 2,0; 3,0"}, {"t", "1/2"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "arc_length ~ 3"),
               "a collinear Bezier has the straight length");
    }

    {
        // A repeated control point kills the tangent at the start, so the
        // endpoint curvature is reported as undefined instead of dividing by
        // zero.
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 0,0; 1,1"}, {"t", "1/2"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "curvature_start = undefined") &&
                   hasFn(r, "curvature_end = 0"),
               "a vanishing endpoint tangent leaves the curvature undefined");
        expect(hasWarning(r, "warning.geom_bezier_curvature_undefined"),
               "the undefined curvature is labelled");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 3,4"}, {"t", "2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_parameter",
               "a parameter outside [0, 1] is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a single control point is refused");
    }

    {
        // A quadratic B-spline with one interior knot.  The basis is exact at
        // t = 1/4 and the extra basis samples feed the app chart.
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 2,2; 4,0"},
                    {"degree", "1"},
                    {"knots", "0,0,1/2,1,1"},
                    {"t", "1/4"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "point = (1, 1)") &&
                   hasFn(r, "basis = 1/2, 1/2, 0") &&
                   hasFn(r, "segment_control = (0, 0), (2, 2)") &&
                   hasFn(r, "elevated_control = (0, 0), (1, 1), (2, 2)"),
               "a linear B-spline evaluates piecewise linearly");
        expect(hasCheck(r, "check.geom_bspline_partition") &&
                   hasCheck(r, "check.geom_bspline_basis") &&
                   hasCheck(r, "check.geom_bspline_elevation"),
               "the spline identities hold exactly");
        expect(hasFnContaining(r, "basis_grid = 0, "),
               "the basis functions are sampled for the chart");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 2,2; 4,0"},
                    {"degree", "2"},
                    {"weights", "1,2,1"},
                    {"t", "1/2"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "point = (2, 4/3)") &&
                   hasFn(r, "weights = 1, 2, 1") &&
                   hasFn(r, "elevated_weights = 1, 5/3, 5/3, 1") &&
                   hasFn(r, "curvature = -1"),
               "a rational quadratic NURBS stays exact");
        expect(hasCheck(r, "check.geom_bspline_basis") &&
                   hasCheck(r, "check.geom_bspline_elevation"),
               "the NURBS basis and elevation are verified");
    }

    {
        // Clamped knots make the degree-three spline the original Bezier.
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,2; 2,2; 3,0"}, {"degree", "3"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "point = (3/2, 3/2)") &&
                   hasFn(r, "basis = 1/8, 3/8, 3/8, 1/8") &&
                   hasFn(r, "curvature = -4/3"),
               "clamped knots reproduce the cubic Bezier");
        expect(hasFnContaining(r, "elevated_control = (0, 0), (3/4, 3/2)"),
               "the cubic segment is elevated to a quartic");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,2; 2,2; 3,0"},
                    {"degree", "2"},
                    {"knots", "0,0,0,1/2,1,1,1"},
                    {"t", "1/3"},
                    {"insert", "1/4"}};
        const Result r = solveTopic(req);
        expect(r.ok && hasFn(r, "point = (10/9, 16/9)") &&
                   hasFn(r, "inserted_knots = 0, 0, 0, 1/4, 1/2, 1, 1, 1") &&
                   hasFn(r,
                         "inserted_control = (0, 0), (1/2, 1), (5/4, 2), "
                         "(2, 2), (3, 0)"),
               "Bohm insertion adds one control point");
        expect(hasCheck(r, "check.geom_bspline_insertion"),
               "the inserted curve is the same curve");
    }

    {
        TopicRequest req;
        req.topic = "geom_bezier_spline";
        req.lang = "en";
        req.strs = {{"points", "0,0; 2,0"}, {"degree", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok &&
                   hasFn(r, "elevated_control = (0, 0), (1, 0), (2, 0)"),
               "degree elevation of a line splits it at the midpoint");
    }

    {
        // Invalid spline inputs are coded failures, never wrong figures.
        auto fails = [](const std::map<std::string, std::string>& strings,
                        const std::string& code) {
            TopicRequest req;
            req.topic = "geom_bezier_spline";
            req.lang = "en";
            req.strs = strings;
            const Result r = solveTopic(req);
            return !r.ok && r.errorCode == code;
        };
        expect(fails({{"points", "0,0; 1,1"}, {"degree", "0"}},
                     "geom_bad_data"),
               "a zero degree is refused");
        expect(fails({{"points", "0,0; 1,1"}, {"degree", "3"}},
                     "geom_bad_data"),
               "a degree above n is refused");
        expect(fails({{"points", "0,0; 1,1; 2,0"},
                      {"degree", "2"},
                      {"knots", "0,0,0,1,1"}},
                     "geom_bad_data"),
               "a knot vector of the wrong size is refused");
        expect(fails({{"points", "0,0; 1,1; 2,0"},
                      {"degree", "2"},
                      {"knots", "0,0,0,1,1/2,1"}},
                     "geom_bad_data"),
               "a decreasing knot vector is refused");
        expect(fails({{"points", "0,0; 1,1; 2,0"},
                      {"degree", "2"},
                      {"weights", "1,-1,1"}},
                     "geom_bad_data"),
               "a negative NURBS weight is refused");
        expect(fails({{"points", "0,0; 1,1; 2,0"},
                      {"degree", "2"},
                      {"knots", ""}},
                     "geom_bad_data"),
               "an explicit empty knot vector is refused");
        expect(fails({{"points", "0,0; 1,1; 2,0; 3,1"},
                      {"degree", "2"},
                      {"knots", "0,0,0,1/2,1,1,1"},
                      {"t", "2"}},
                     "geom_bad_parameter"),
               "a parameter outside the knot domain is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_voronoi_delaunay";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the unit-square Delaunay triangulation verifies");
        expect(hasFn(r, "triangle_count = 2") && hasFn(r, "hull_count = 4") &&
                   hasFn(r, "voronoi_vertices = (1/2, 1/2)"),
               "the square splits into two triangles about (1/2, 1/2)");
        expect(hasCheck(r, "check.geom_delaunay_euler") &&
                   hasCheck(r, "check.geom_delaunay_incircle") &&
                   hasCheck(r, "check.geom_delaunay_orientation") &&
                   hasCheck(r, "check.geom_delaunay_coverage") &&
                   hasCheck(r, "check.geom_voronoi_equidistant"),
               "the Delaunay and Voronoi checks all pass");
    }

    {
        TopicRequest req;
        req.topic = "geom_voronoi_delaunay";
        req.lang = "en";
        req.strs = {{"points", "0,0; 4,0; 4,4; 0,4; 2,2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the centre point verifies");
        expect(hasFn(r, "triangle_count = 4") &&
                   hasFn(r, "voronoi_vertices = (2, 0), (4, 2), (2, 4), (0, 2)"),
               "the centre site gives four triangles and four circumcentres");
    }

    {
        TopicRequest req;
        req.topic = "geom_voronoi_delaunay";
        req.lang = "en";
        req.strs = {{"points", "0,0; 2,0; 4,0; 0,2; 2,2; 4,2; 0,4; 2,4; 4,4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the 3x3 grid verifies");
        expect(hasFn(r, "triangle_count = 8") && hasFn(r, "hull_count = 8"),
               "the 3x3 grid has eight triangles and a square hull");
    }

    {
        TopicRequest req;
        req.topic = "geom_voronoi_delaunay";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,0; 2,0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_collinear_points",
               "collinear sites are refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_voronoi_delaunay";
        req.lang = "en";
        req.strs = {{"points", "0,0; 0,0; 1,1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a duplicate site is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_voronoi_delaunay";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1/2,0; 1,1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "non-integer sites are refused to keep the exact arithmetic safe");
    }

    // ------------------------------------------------- implicit 3D surfaces
    {
        const auto mesh = buildImplicit3DMesh("x^2 + y^2 + z^2 - 4", "x", "y", "z", -3, 3,
                                              -3, 3, -3, 3, 24);
        expect(mesh.ok, "the implicit sphere meshes");
        expect(mesh.nx == 24 && mesh.ny == 24 && mesh.nz == 24,
               "the implicit mesh reports its grid");
        expect(mesh.vertices.size() % 3 == 0 && mesh.normals.size() == mesh.vertices.size(),
               "the implicit mesh keeps one normal per vertex");
        expect(!mesh.indices.empty() && mesh.indices.size() % 3 == 0,
               "the implicit mesh has whole triangles");
        expect(!mesh.capped, "the default sphere stays below the triangle cap");
        double maxRadius = 0;
        double maxNormal = 0;
        bool insideBox = true;
        bool validIndex = true;
        for (size_t i = 0; i < mesh.vertices.size() / 3; ++i) {
            const double x = mesh.vertices[3 * i];
            const double y = mesh.vertices[3 * i + 1];
            const double z = mesh.vertices[3 * i + 2];
            maxRadius = std::max(maxRadius, std::fabs(std::sqrt(x * x + y * y + z * z) - 2));
            if (x < -3 - 1e-9 || x > 3 + 1e-9 || y < -3 - 1e-9 || y > 3 + 1e-9 ||
                z < -3 - 1e-9 || z > 3 + 1e-9) {
                insideBox = false;
            }
            const double nx = mesh.normals[3 * i];
            const double ny = mesh.normals[3 * i + 1];
            const double nz = mesh.normals[3 * i + 2];
            maxNormal = std::max(
                maxNormal, std::fabs(std::sqrt(nx * nx + ny * ny + nz * nz) - 1));
        }
        for (int index : mesh.indices) {
            if (index < 0 || index >= (int)(mesh.vertices.size() / 3)) validIndex = false;
        }
        expect(maxRadius < 0.05, "every implicit vertex lies on the sphere");
        expect(maxNormal < 1e-9, "every implicit normal is a unit vector");
        expect(insideBox, "the implicit mesh stays inside the requested box");
        expect(validIndex, "every implicit index names a vertex");
    }

    {
        const auto mesh = buildImplicit3DMesh("z", "x", "y", "z", -2, 2, -2, 2, -2, 2, 12);
        expect(mesh.ok && mesh.indices.size() / 3 == 288,
               "the implicit plane gives two triangles per grid square");
        bool onPlane = true;
        for (size_t i = 0; i < mesh.vertices.size() / 3; ++i) {
            if (std::fabs(mesh.vertices[3 * i + 2]) > 1e-12) onPlane = false;
        }
        expect(onPlane, "the implicit plane lies at z = 0");
    }

    {
        const auto mesh = buildImplicit3DMesh("x^2 + y^2 + z^2 + 1", "x", "y", "z", -2, 2,
                                              -2, 2, -2, 2, 12);
        expect(!mesh.ok && mesh.error == "plot.empty_mesh",
               "a surface that misses the box is reported honestly");
    }

    {
        const auto mesh = buildImplicit3DMesh("sin(x) + q", "x", "y", "z", -2, 2, -2, 2,
                                              -2, 2, 12);
        expect(!mesh.ok && mesh.error == "plot.unsupported_form",
               "an unknown symbol is refused");
    }

    {
        const auto mesh = buildImplicit3DMesh("x", "x", "y", "z", 1, 1, -2, 2, -2, 2, 12);
        expect(!mesh.ok && mesh.error == "plot.empty_window",
               "an empty implicit window is refused");
    }

    {
        const auto mesh = buildImplicit3DMesh("x^2 + y^2 + z^2 - 4", "x", "y", "z", -3, 3,
                                              -3, 3, -3, 3, 48, 1000);
        expect(mesh.ok && mesh.capped && mesh.indices.size() / 3 == 1000,
               "the triangle cap stops a dense implicit mesh");
    }

    // ------------------------------------------------- 3D curves and surfaces
    {
        const auto curve = buildCurve3D("cos(t)", "sin(t)", "t", "t", 0,
                                        6.283185307179586, 64);
        expect(curve.ok && curve.curves.size() == 1, "the helix curve samples");
        const auto& series = curve.curves[0];
        expect(series.ts.size() == 64 && series.xs.size() == 64 &&
                   series.ys.size() == 64 && series.zs.size() == 64,
               "the curve keeps one t and one xyz triple per sample");
        double maxRadius = 0;
        double maxZ = 0;
        for (size_t i = 0; i < series.xs.size(); ++i) {
            const double x = series.xs[i];
            const double y = series.ys[i];
            const double z = series.zs[i];
            maxRadius = std::max(maxRadius, std::fabs(std::sqrt(x * x + y * y) - 1));
            maxZ = std::max(maxZ, std::fabs(z - series.ts[i]));
        }
        expect(maxRadius < 1e-9, "the helix stays on the unit cylinder");
        expect(maxZ < 1e-9, "the helix height equals its parameter");
        expect(curve.zmin < 0 && curve.zmax > 6.2,
               "the curve bounds cover the sampled height");
    }

    {
        const auto curve = buildCurve3D("1/t", "t", "0", "t", -1, 1, 33);
        expect(curve.ok, "a curve with a pole still samples its finite points");
        bool sawNaN = false;
        bool sawFinite = false;
        for (double x : curve.curves[0].xs) {
            if (std::isnan(x)) sawNaN = true;
            else sawFinite = true;
        }
        expect(sawNaN && sawFinite,
               "the pole becomes a NaN break instead of a false line");
    }

    {
        const auto curve = buildCurve3D("q", "t", "0", "t", 0, 1, 16);
        expect(!curve.ok && curve.error == "plot.unsupported_form",
               "an unknown curve symbol is refused");
    }

    {
        const auto curve = buildCurve3D("t", "t", "t", "t", 1, 1, 16);
        expect(!curve.ok && curve.error == "plot.empty_window",
               "an empty curve interval is refused");
    }

    {
        const auto curve = buildCurve3D("sqrt(-1-t^2)", "t", "0", "t", 0, 1, 16);
        expect(!curve.ok && curve.error == "plot.empty_curve",
               "a curve with no finite point is reported honestly");
    }

    {
        const auto mesh = buildParamSurface3D(
            "sin(u)*cos(v)", "sin(u)*sin(v)", "cos(u)", "u", "v", 0,
            3.141592653589793, 0, 6.283185307179586, 16, 24);
        expect(mesh.ok, "the parametric sphere meshes");
        expect(mesh.nu == 16 && mesh.nv == 24, "the surface reports its grid");
        expect(mesh.vertices.size() == (size_t)(17 * 25 * 3) &&
                   mesh.normals.size() == mesh.vertices.size(),
               "the surface keeps one normal per grid vertex");
        expect(!mesh.indices.empty() && mesh.indices.size() % 3 == 0,
               "the surface has whole triangles");
        expect(!mesh.uClosed && mesh.vClosed,
               "the sphere is open in u and closed in v");
        double maxRadius = 0;
        double maxNormal = 0;
        double minRadial = 1;
        for (size_t i = 0; i < mesh.vertices.size() / 3; ++i) {
            const double x = mesh.vertices[3 * i];
            const double y = mesh.vertices[3 * i + 1];
            const double z = mesh.vertices[3 * i + 2];
            const double nx = mesh.normals[3 * i];
            const double ny = mesh.normals[3 * i + 1];
            const double nz = mesh.normals[3 * i + 2];
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
            const double radius = std::sqrt(x * x + y * y + z * z);
            maxRadius = std::max(maxRadius, std::fabs(radius - 1));
            maxNormal = std::max(
                maxNormal, std::fabs(std::sqrt(nx * nx + ny * ny + nz * nz) - 1));
            if (radius > 1e-9) {
                minRadial = std::min(minRadial, (x * nx + y * ny + z * nz) / radius);
            }
        }
        expect(maxRadius < 1e-9, "every sphere vertex lies on the unit sphere");
        expect(maxNormal < 1e-9, "every surface normal is a unit vector");
        expect(minRadial > 0.98, "the surface normals point outward");
    }

    {
        // The curvature arrays are numeric finite differences: on the unit
        // sphere K = 1 and H = -1 up to the grid error.
        const auto mesh = buildParamSurface3D(
            "sin(u)*cos(v)", "sin(u)*sin(v)", "cos(u)", "u", "v", 0,
            3.141592653589793, 0, 6.283185307179586, 32, 32, true);
        expect(mesh.ok && mesh.curvatureNumeric,
               "the curvature arrays are requested");
        expect(mesh.gaussianCurvature.size() == mesh.vertices.size() / 3 &&
                   mesh.meanCurvature.size() == mesh.gaussianCurvature.size(),
               "there is one K and one H per grid vertex");
        double maxK = 0, maxH = 0;
        int counted = 0;
        for (size_t i = 0; i < mesh.gaussianCurvature.size(); ++i) {
            const double K = mesh.gaussianCurvature[i];
            const double H = mesh.meanCurvature[i];
            if (!std::isfinite(K) || !std::isfinite(H)) continue;
            maxK = std::max(maxK, std::fabs(K - 1.0));
            maxH = std::max(maxH, std::fabs(H + 1.0));
            ++counted;
        }
        expect(counted > 800, "the interior grid carries curvature");
        expect(maxK < 1e-2 && maxH < 1e-2,
               "the sphere heat map matches K = 1 and H = -1");
    }

    {
        // The torus changes sign: K > 0 outside, K = 0 on the top circle and
        // K < 0 on the inner equator.
        const auto mesh = buildParamSurface3D(
            "(2+cos(u))*cos(v)", "(2+cos(u))*sin(v)", "sin(u)", "u", "v", 0,
            6.283185307179586, 0, 6.283185307179586, 32, 32, true);
        expect(mesh.ok && mesh.curvatureNumeric,
               "the torus curvature is requested");
        double minK = 1e9, maxK = -1e9, closestToZero = 1e9;
        for (const double K : mesh.gaussianCurvature) {
            if (!std::isfinite(K)) continue;
            minK = std::min(minK, K);
            maxK = std::max(maxK, K);
            closestToZero = std::min(closestToZero, std::fabs(K));
        }
        expect(minK < -0.9 && maxK > 0.3,
               "the torus has both negative and positive curvature");
        expect(closestToZero < 1e-9,
               "the top circle has zero Gaussian curvature");
    }

    {
        const auto mesh = buildParamSurface3D("u", "v", "0", "u", "v", 0, 1, 0, 1, 4,
                                              4);
        expect(mesh.ok && mesh.indices.size() / 3 == 32,
               "a 4x4 parametric patch gives two triangles per cell");
        bool onPlane = true;
        bool up = true;
        for (size_t i = 0; i < mesh.vertices.size() / 3; ++i) {
            if (std::fabs(mesh.vertices[3 * i + 2]) > 1e-12) onPlane = false;
            if (std::fabs(mesh.normals[3 * i + 2] - 1) > 1e-12) up = false;
        }
        expect(onPlane, "the parametric plane lies at z = 0");
        expect(up, "the parametric plane normal is +z");
        expect(!mesh.uClosed && !mesh.vClosed, "an open patch reports itself open");
    }

    {
        const auto mesh = buildParamSurface3D("sin(u) + q", "v", "0", "u", "v", 0, 1,
                                              0, 1, 8, 8);
        expect(!mesh.ok && mesh.error == "plot.unsupported_form",
               "an unknown surface symbol is refused");
    }

    {
        const auto mesh = buildParamSurface3D("sqrt(-1-u^2)", "v", "0", "u", "v", 0, 1,
                                              0, 1, 8, 8);
        expect(!mesh.ok && mesh.error == "plot.empty_mesh",
               "a surface with no finite quad is reported honestly");
    }

    {
        const auto mesh = buildParamSurface3D("u", "v", "0", "u", "v", 1, 1, 0, 1, 8,
                                              8);
        expect(!mesh.ok && mesh.error == "plot.empty_window",
               "an empty surface window is refused");
    }

    // ------------------------------------------------- polygon clipping
    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the default clip is exact and verified");
        expect(r.solution && toPlain(r.solution) == "area = 4",
               "the window clips the square to area 4");
        expect(hasFn(r, "vertices = 4") && hasFn(r, "perimeter = 8") &&
                   hasFn(r, "subject_area = 16") &&
                   hasFn(r, "window_area = 4") &&
                   hasFn(r, "removed_area = 12") &&
                   hasFn(r, "area_ratio = 1/4"),
               "the default areas and ratio are exact");
        expect(hasFn(r, "C1 = (1, 3)") && hasFn(r, "C4 = (3, 3)"),
               "the clipped square is reported counter-clockwise");
        expect(hasCheck(r, "check.geom_clip_inside_window") &&
                   hasCheck(r, "check.geom_clip_area_bounds") &&
                   hasCheck(r, "check.geom_clip_subject_contains"),
               "the clip checks are reported");
        expect(!hasWarning(r, "warning.geom_clip_degenerate"),
               "a full intersection is not degenerate");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 1,0; 1,1; 0,1"},
                    {"window", "2,2; 4,2; 4,4; 2,4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified &&
                   hasWarning(r, "warning.geom_clip_degenerate"),
               "a disjoint clip is a verified empty result");
        expect(r.solution && toPlain(r.solution) == "area = 0" &&
                   hasFn(r, "vertices = 0"),
               "a disjoint clip has zero area and no vertices");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 4,0; 2,4"},
                    {"window", "1,1; 3,1; 3,3; 1,3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the triangle clip verifies");
        expect(r.solution && toPlain(r.solution) == "area = 7/2",
               "the clipped triangle has area 7/2");
        expect(hasFn(r, "vertices = 6") &&
                   hasFn(r, "perimeter = sqrt(5) + 5"),
               "the clipped triangle has six vertices and its perimeter");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 4,0; 4,1; 1,1; 1,4; 0,4"},
                    {"window", "0,0; 3,0; 3,3; 0,3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the concave subject verifies");
        expect(r.solution && toPlain(r.solution) == "area = 5" &&
                   hasFn(r, "vertices = 6"),
               "the clipped L-shape has area 5 and six vertices");
    }

    {
        // A clockwise window and subject are normalized to the same result.
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,4; 4,4; 4,0; 0,0"},
                    {"window", "3,3; 3,1; 1,1; 1,3"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "clockwise input verifies");
        expect(r.solution && toPlain(r.solution) == "area = 4" &&
                   hasFn(r, "C1 = (1, 3)"),
               "clockwise input is normalized before clipping");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 3/2,0; 0,3/2"},
                    {"window", "0,0; 1,0; 1,1; 0,1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the rational clip verifies");
        expect(r.solution && toPlain(r.solution) == "area = 7/8",
               "the rational clip has area 7/8");
        expect(hasFn(r, "area_ratio = 7/9") &&
                   hasFn(r, "perimeter = (sqrt(2) + 6)/2"),
               "the rational ratio and perimeter are exact");
    }

    {
        // A free symbol has no value; the numeric evaluator would read it as
        // zero and certify a degenerate clip.
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; a,0; 0,1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a symbolic clip coordinate is refused");
    }

    {
        // A collinear boundary point keeps a convex window convex.
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 4,0; 4,4; 0,4"},
                    {"window", "0,0; 2,0; 4,0; 4,4; 0,4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "a collinear window point is accepted");
        expect(r.solution && toPlain(r.solution) == "area = 16",
               "the collinear window clips to the full square");
    }

    {
        // Parenthesised points and exact function entries survive the list
        // tokenizer; this used to split sqrt(2) into sqrt and 2.
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "(0,0); (sqrt(2),0); (0,sqrt(2))"},
                    {"window", "(0,0); (1,0); (1,1); (0,1)"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "parenthesised irrational points parse and verify");
        expect(r.solution &&
                   toPlain(r.solution).find("sqrt(2)") != std::string::npos,
               "the clipped area is exact in sqrt(2)");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"window", "0,0; 4,0; 4,4; 2,1; 0,4"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_nonconvex_window",
               "a non-convex window is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 4,4; 4,0; 0,4"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_self_intersecting_polygon",
               "a self-intersecting subject is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 1,0; 2,0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_polygon",
               "a zero-area subject is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 1,0; 1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an odd coordinate list is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"subject", "0,0; 1,0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a two-vertex subject is refused");
    }

    // ------------------------------------------------- convex hull
    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the default hull is exact and verified");
        expect(r.solution && toPlain(r.solution) == "area = 16",
               "the square with a centre has hull area 16");
        expect(hasFn(r, "input_points = 5") &&
                   hasFn(r, "hull_vertices = 4") &&
                   hasFn(r, "hull_area = 16") &&
                   hasFn(r, "hull_perimeter = 16"),
               "the default hull counts and metrics are exact");
        expect(hasFn(r, "H1 = (0, 0)") && hasFn(r, "H2 = (4, 0)") &&
                   hasFn(r, "H3 = (4, 4)") && hasFn(r, "H4 = (0, 4)"),
               "the default hull is reported counter-clockwise");
        expect(hasCheck(r, "check.geom_hull_contains_input") &&
                   hasCheck(r, "check.geom_hull_convex") &&
                   hasCheck(r, "check.geom_hull_vertices_from_input") &&
                   hasCheck(r, "check.geom_hull_area_bound"),
               "the hull checks are reported");
        expect(r.warnings.empty(), "a full hull has no warning");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,0; 2,0; 3,0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "a collinear hull verifies");
        expect(r.solution && toPlain(r.solution) == "area = 0" &&
                   hasFn(r, "hull_vertices = 2") &&
                   hasFn(r, "hull_perimeter = 3"),
               "collinear points give the endpoint segment");
        expect(hasWarning(r, "warning.geom_hull_collinear"),
               "a collinear hull warns");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "1,1; 1,1; 1,1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "a single-point hull verifies");
        expect(hasFn(r, "hull_vertices = 1") &&
                   hasFn(r, "hull_perimeter = 0"),
               "identical points give one hull vertex");
        expect(hasWarning(r, "warning.geom_hull_degenerate") &&
                   hasWarning(r, "warning.geom_hull_duplicates"),
               "identical points warn about duplicates and degeneracy");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "0,0; 4,0; 4,4; 0,4; 2,2; 4,0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && hasWarning(r, "warning.geom_hull_duplicates"),
               "a repeated point is reported");
        expect(hasFn(r, "hull_vertices = 4") && hasFn(r, "hull_area = 16"),
               "duplicates do not change the hull");
    }

    {
        // Coordinates one part in 1e8 apart must not collapse in the sort or
        // in the bounding-box area.
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "100000000+1/100000000,0; "
                               "100000000,1; 100000000,-1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && hasFn(r, "hull_area = 1/100000000"),
               "a narrow hull keeps its exact area");
        expect(hasCheck(r, "check.geom_hull_area_bound"),
               "the exact area bound accepts the narrow hull");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "20000000000000001/200000000,0; "
                               "100000000000000003/1000000000,0; "
                               "99999999999999999/1000000000,0; "
                               "49999999999999997/500000000,0; "
                               "25000000000000001/250000000,0; "
                               "100000000,0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && hasFn(r, "hull_vertices = 2"),
               "near-equal collinear points keep both endpoints");
        expect(hasFn(r, "hull_perimeter = 11/1000000000"),
               "the near-equal collinear hull has an exact perimeter");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "0,0; sqrt(2),0; 0,sqrt(2)"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm &&
                   hasFn(r, "hull_area = 1"),
               "an exact sqrt(2) hull is accepted");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "0,0; pi,0; 0,pi"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.closedForm,
               "the symbolic hull is exact");
        expect(r.solution && toPlain(r.solution) == "area = 1/2*pi^2",
               "the symbolic hull has area pi^2/2");
        expect(hasFn(r, "hull_perimeter = pi*(sqrt(2) + 2)"),
               "the symbolic hull perimeter is exact");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "two points are refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", "0,0; 1,0; 1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an odd coordinate list is refused");
    }

    // ------------------------------------------------- mesh simplification
    const std::string cubeVerts =
        "-1,-1,-1; 1,-1,-1; 1,1,-1; -1,1,-1; -1,-1,1; 1,-1,1; 1,1,1; -1,1,1";
    const std::string cubeFaces =
        "1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; 4,7,3; 4,8,7; 1,5,8; "
        "1,8,4; 2,3,7; 2,7,6";

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && !r.closedForm,
               "the default simplification is a verified numeric result");
        expect(hasFn(r, "faces_before = 12") &&
                   hasFn(r, "faces_after = 8") &&
                   hasFn(r, "vertices_before = 8") &&
                   hasFn(r, "vertices_after = 6") &&
                   hasFn(r, "target_faces = 8") &&
                   hasFn(r, "collapses = 2"),
               "the cube reaches the target face count");
        expect(tildeValue(r, "volume_before") > 0.0 &&
                   tildeValue(r, "volume_after") > 0.0,
               "the simplified mesh keeps a positive volume");
        expect(hasFnContaining(r, "V1 ~ (") && hasFnContaining(r, "F1 = ("),
               "the simplified vertices and faces are reported");
        expect(hasWarning(r, "warning.geom_mesh_numeric"),
               "the mesh result is labelled numeric");
        expect(hasCheck(r, "check.geom_mesh_closed") &&
                   hasCheck(r, "check.geom_mesh_consistent") &&
                   hasCheck(r, "check.geom_mesh_no_degenerate_faces") &&
                   hasCheck(r, "check.geom_mesh_volume_sign") &&
                   hasCheck(r, "check.geom_mesh_bounds") &&
                   hasCheck(r, "check.geom_mesh_reduced") &&
                   hasCheck(r, "check.geom_mesh_target"),
               "the mesh checks are reported");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"vertices", cubeVerts},
                    {"faces", cubeFaces},
                    {"target", "10"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "a one-collapse target verifies");
        expect(hasFn(r, "faces_after = 10") && hasFn(r, "collapses = 1"),
               "target 10 removes exactly one edge");
    }

    {
        // A free quadric optimum can fall outside the box; the output must
        // still honour the advertised bound.
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {
            {"vertices", "-1.05,-0.95,-0.95; 0.95,-1,-0.95; 1,1.05,-0.95; "
                         "-1.05,1.05,-1.05; -1,-1,1.05; 0.95,-1.05,1.05; "
                         "1,1.05,1.05; -1,1,1.05"},
            {"faces", cubeFaces},
            {"target", "5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the perturbed cube simplifies");
        bool inside = true;
        for (const std::string& entry : r.functions) {
            if (entry.rfind("V", 0) != 0 || entry.find(" ~ (") == std::string::npos)
                continue;
            const auto open = entry.find('(');
            const auto close = entry.find(')');
            std::istringstream in(
                entry.substr(open + 1, close - open - 1));
            std::string part;
            while (std::getline(in, part, ',')) {
                const double value = std::stod(part);
                if (value < -1.05 - 1e-6 || value > 1.05 + 1e-6)
                    inside = false;
            }
        }
        expect(inside, "every simplified vertex stays inside the input box");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {
            {"vertices", "1,0,0; -1,0,0; 0,1,0; 0,-1,0; 0,0,1; 0,0,-1"},
            {"faces", "1,3,5; 3,2,5; 2,4,5; 4,1,5; 3,1,6; 2,3,6; 4,2,6; "
                      "1,4,6"},
            {"target", "6"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the octahedron simplifies");
        expect(hasFn(r, "faces_before = 8") &&
                   hasFn(r, "faces_after = 6"),
               "the octahedron loses one edge");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"faces", "1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; "
                              "4,7,3; 4,8,7; 1,5,8; 1,8,4; 2,3,7"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_open_mesh",
               "an open mesh is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"faces", "3,1,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; "
                              "4,7,3; 4,8,7; 1,5,8; 1,8,4; 2,3,7; 2,7,6"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_inconsistent_mesh",
               "an inconsistently oriented mesh is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"faces", cubeFaces + "; 1,2,3"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_nonmanifold_mesh",
               "a non-manifold edge is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"target", "2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a target below four is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"target", "12"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a target at the face count is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"target", "7/2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a fractional target is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"faces", "1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; "
                              "4,7,3; 4,8,7; 1,5,8; 1,8,4; 2,3,7; 2,7,9"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an out-of-range face index is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"vertices", "0,0,0; 1,0,0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a short vertex list is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_mesh_simplify";
        req.lang = "en";
        req.strs = {{"faces", "1,2,3"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "a short face list is refused");
    }

    // ------------------------------------------------- conic properties
    {
        // x^2/4 + y^2 = 1: e = sqrt(3)/2, two foci and two directrices.
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the ellipse properties verify");
        expect(r.steps.size() >= 5,
               "the elements state the class, axes, foci, directrices and metric");
        expect(r.hasNumeric && std::fabs(r.numericValue - std::sqrt(3.0) / 2.0) <
                                  1e-8,
               "the eccentricity is sqrt(3)/2");
        expect(hasFn(r, "eccentricity = 0.866025") &&
                   hasFn(r, "latus rectum = 1"),
               "the eccentricity and latus rectum are reported");
        expect(hasFnContaining(r, "focus_1 ~ (-1.73205, 0)"),
               "the left focus sits at -sqrt(3)");
        expect(hasCheck(r, "check.geom_conic_props_focus_directrix") &&
                   hasCheck(r, "check.geom_conic_props_latus_rectum"),
               "the focus-directrix and latus-rectum certificates hold");
        expect(hasWarning(r, "warning.geom_conic_props_numeric"),
               "the irrational elements are labelled numeric");
        expect(!r.closedForm, "the metric elements are numeric, not closed form");
    }

    {
        // y^2 = 4x: focus (1, 0), directrix x = -1, latus rectum 4.
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "0"}, {"b", "0"}, {"c", "1"},
                    {"d", "-4"}, {"e", "0"}, {"f", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabola properties verify");
        expect(hasFn(r, "focus_1 ~ (1, 0)"), "the focus is (1, 0)");
        expect(hasFn(r, "eccentricity = 1") && hasFn(r, "latus rectum = 4"),
               "the parabola has e = 1 and latus rectum 4");
        expect(hasCheck(r, "check.geom_conic_props_focus_directrix"),
               "the parabola is the focus-directrix locus");
    }

    {
        // x^2/4 + y^2 = 1 at P = (2, 0): the polar is the tangent x = 2.
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"},
                    {"task", "polar"}, {"px", "2"}, {"py", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.closedForm && r.verified, "the tangent polar verifies");
        expect(r.solution && toPlain(r.solution) == "polar: 2 x - 4 = 0",
               "the polar of (2, 0) is x = 2");
        expect(hasCheck(r, "check.geom_conic_props_polar_tangent") &&
                   hasCheck(r, "check.geom_conic_props_polar_incidence"),
               "the gradient and the incidence identity certify the tangent");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"},
                    {"task", "polar"}, {"px", "3"}, {"py", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the off-conic polar verifies");
        expect(r.solution && toPlain(r.solution) == "polar: 3 x - 4 = 0",
               "the polar of (3, 0) is the chord 3x = 4");
        expect(hasFn(r, "F(P) = 5"), "the point is outside the ellipse");
    }

    {
        // Tangents from (3, 0) touch at (4/3, +-sqrt(5)/3).
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"},
                    {"task", "tangents"}, {"px", "3"}, {"py", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the tangents verify");
        expect(r.solution && toPlain(r.solution) == "2 tangent(s) from (3, 0)",
               "two tangents leave (3, 0)");
        expect(hasFnContaining(r, "tangent_1 = ") &&
                   hasFnContaining(r, "tangent_2 = "),
               "both tangent lines are reported");
        expect(hasCheck(r, "check.geom_conic_props_tangent_contact") &&
                   hasCheck(r, "check.geom_conic_props_tangent_incidence") &&
                   hasCheck(r, "check.geom_conic_props_tangent_discriminant"),
               "the contact points and the double intersections certify both "
               "tangents");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"},
                    {"task", "tangents"}, {"px", "0"}, {"py", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_no_real_tangents",
               "the centre of an ellipse has no real tangents");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"},
                    {"task", "reflection"}, {"px", "2"}, {"py", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the reflection property verifies at (2, 0)");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "reflection at (2, 0): the ray leaves toward focus_2",
               "the ray from focus_1 reflects toward focus_2");
        expect(hasCheck(r, "check.geom_conic_props_reflection") &&
                   hasCheck(r, "check.geom_conic_props_reflection_angle"),
               "the outgoing direction and the angle with the normal are checked");
    }

    {
        // y^2 = 4x at (1, 2): the reflected ray is parallel to the axis.
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "0"}, {"b", "0"}, {"c", "1"},
                    {"d", "-4"}, {"e", "0"}, {"f", "0"},
                    {"task", "reflection"}, {"px", "1"}, {"py", "2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabola reflection verifies");
        expect(r.solution && toPlain(r.solution) ==
                                 "reflection at (1, 2): the ray leaves parallel "
                                 "to the axis",
               "a parabolic mirror sends the focal ray along the axis");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "4"},
                    {"d", "0"}, {"e", "0"}, {"f", "-4"},
                    {"task", "reflection"}, {"px", "0"}, {"py", "0"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_point_off_conic",
               "the reflection property is only stated on the conic");
    }

    {
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"task", "bogus"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an unknown conic task is refused");
    }

    {
        // x^2 + y^2 + 1 = 0 has no real points.
        TopicRequest req;
        req.topic = "geom_conic_properties";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "1"},
                    {"d", "0"}, {"e", "0"}, {"f", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_degenerate_conic",
               "an imaginary conic has no properties");
    }

    // ------------------------------------------------------ Riemann metric
    {
        // The unit-sphere metric diag(1, sin^2 u): K = 1 and R = 2.
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the sphere metric verifies");
        expect(r.steps.size() == 6,
               "the full answer states the metric, its inverse, the symbols, "
               "the Riemann tensor, the Ricci tensor and the geodesics");
        expect(r.closedForm, "the metric workbench is exact symbolic");
        expect(hasFn(r, "K = 1"), "the Gaussian curvature is one");
        expect(hasFn(r, "Gamma^u_vv = -cos(u)*sin(u)") &&
                   hasFn(r, "Gamma^v_uv = cos(u)/sin(u)"),
               "the two non-zero sphere symbols are exact");
        expect(hasCheck(r, "check.geom_riemann_symmetry") &&
                   hasCheck(r, "check.geom_riemann_compatibility") &&
                   hasCheck(r, "check.geom_riemann_brioschi") &&
                   hasCheck(r, "check.geom_riemann_scalar_trace") &&
                   hasCheck(r, "check.geom_riemann_geodesic_euler"),
               "all five independent certificates hold");
        expect(r.hasNumeric && std::fabs(r.numericValue - 1.0) < 1e-12,
               "the curvature at (1, 1/2) is one");
        expect(hasFn(r, "R_at_point = 2") && hasFn(r, "K_at_point = 1"),
               "the scalar and Gaussian curvatures are reported at the point");
    }

    {
        // The flat polar chart dr = dr, r dtheta: K = 0.
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"guu", "1"}, {"guv", "0"}, {"gvv", "u^2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the flat polar metric verifies");
        expect(hasFn(r, "K = 0") && hasFn(r, "R_uvuv = 0"),
               "the polar plane is flat");
        expect(hasFn(r, "Gamma^u_vv = -u") && hasFn(r, "Gamma^v_uv = 1/u"),
               "the polar symbols are the familiar ones");
    }

    {
        // The Poincare half-plane metric (du^2 + dv^2)/v^2: K = -1, R = -2.
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"guu", "1/v^2"}, {"guv", "0"}, {"gvv", "1/v^2"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the hyperbolic metric verifies");
        expect(hasFn(r, "K = -1") && hasFn(r, "R_scalar = -2"),
               "the half-plane has constant negative curvature");
        expect(hasFn(r, "Ricci_uu = -1/v^2") && hasFn(r, "Ricci_vv = -1/v^2"),
               "the Ricci tensor is minus the metric");
    }

    {
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"task", "christoffel"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.steps.size() == 3,
               "the Christoffel task states the metric, its inverse and the "
               "symbols");
        expect(hasFn(r, "Gamma^u_vv = -cos(u)*sin(u)"),
               "the symbols are printed");
        expect(!hasFn(r, "K = 1"), "the curvature is left to the curvature task");
    }

    {
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"task", "geodesic"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified && r.steps.size() == 3,
               "the geodesic task keeps three steps");
        expect(hasFn(r, "geodesic_u = u'' + (-cos(u)*sin(u)) v'^2 = 0") &&
                   hasFn(r, "geodesic_v = v'' + (2*cos(u)/sin(u)) u' v' = 0"),
               "the two geodesic equations are exact");
        expect(hasCheck(r, "check.geom_riemann_geodesic_euler"),
               "the Euler-Lagrange certificate holds");
    }

    {
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"guu", "1"}, {"guv", "u"}, {"gvv", "1"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_singular_metric",
               "a vanishing Gram determinant at the point is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"guu", "x^2"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_expression",
               "a foreign variable in the metric is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_riemann_metric";
        req.lang = "en";
        req.strs = {{"task", "zap"}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an unknown metric task is refused");
    }

    {
        // An explicitly empty list is invalid input, not a request for the
        // workbench's demo points.
        TopicRequest req;
        req.topic = "geom_convex_hull";
        req.lang = "en";
        req.strs = {{"points", ""}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an empty point list is refused");
    }

    {
        TopicRequest req;
        req.topic = "geom_polygon_clip";
        req.lang = "en";
        req.strs = {{"window", ""}};
        const Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "geom_bad_data",
               "an empty clip window is refused");
    }

    // ------------------------------------------------------- GEO-LA-001
    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "3"}, {"m", "1 0 0; 0 0 0; 0 0 0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "rank-one 3x3 form verifies");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "definiteness = positive semidefinite",
               "diag(1,0,0) is positive semidefinite, not indeterminate");
        expect(hasFn(r, "signature = (1, 0, 2)") && hasFn(r, "rank = 1") &&
                   hasFn(r, "diagonal = y_3^2"),
               "diag(1,0,0) has signature (1,0,2), rank 1 and diagonal y_3^2");
        expect(hasCheck(r, "check.geom_quadratic_form_trace") &&
                   hasCheck(r, "check.geom_quadratic_form_signature") &&
                   r.checks.size() == 2,
               "diag(1,0,0) records trace and signature checks");
    }
    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "3"}, {"m", "0 0 0; 0 0 0; 0 0 0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "zero 3x3 form verifies");
        expect(r.solution &&
                   toPlain(r.solution) == "definiteness = zero form",
               "the zero 3x3 form is classified as zero");
        expect(hasFn(r, "signature = (0, 0, 3)") && hasFn(r, "rank = 0"),
               "the zero 3x3 form has signature (0,0,3) and rank 0");
    }
    {
        TopicRequest req;
        req.topic = "geom_quadratic_form";
        req.lang = "en";
        req.strs = {{"n", "3"}, {"m", "-1 0 0; 0 0 0; 0 0 0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "negative semidefinite 3x3 form verifies");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "definiteness = negative semidefinite",
               "diag(-1,0,0) is negative semidefinite");
        expect(hasFn(r, "signature = (0, 1, 2)") && hasFn(r, "rank = 1"),
               "diag(-1,0,0) has signature (0,1,2) and rank 1");
    }

    // ------------------------------------------------------- GEO-LA-002
    {
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "scale"}, {"sx", "1"}, {"sy", "1"},
                    {"sz", "1e-6"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "tiny 3D scale verifies");
        expect(hasFn(r, "det = 1/1000000"),
               "det of diag(1, 1, 1e-6) is exact");
        expect(hasCheck(r, "check.geom_transform3_svd") &&
                   hasCheck(r, "check.geom_transform3_columns") &&
                   hasCheck(r, "check.geom_transform3_point") &&
                   r.checks.size() == 4,
               "the invertible tiny scale records all four checks");
        expect(hasWarning(r, "warning.geom_transform_numeric_quaternion") &&
                   hasWarning(r, "warning.geom_transform_numeric_svd"),
               "numeric quaternion and SVD warnings are both present");
    }
    {
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "scale"}, {"sx", "1"}, {"sy", "2"},
                    {"sz", "1e-5"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "anisotropic tiny 3D scale verifies");
        expect(hasFn(r, "det = 1/50000"),
               "det of diag(1, 2, 1e-5) is exact");
        expect(r.checks.size() == 4,
               "the anisotropic scale records all four checks");
    }
    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"xs", "0, 1e-5, 2e-5"},
                    {"ys", "1e-5, 2e-5, 3e-5"}, {"degree", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "tiny-scale least-squares fit verifies");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "p(x) = (1/100000) x^0 + (1) x^1",
               "the tiny-scale line is y = 1e-5 + x");
        expect(hasFn(r, "c_0 = 1/100000") && hasFn(r, "c_1 = 1") &&
                   hasFn(r, "sse = 0"),
               "the tiny-scale coefficients and zero SSE are exact");
        expect(hasCheck(r, "check.geom_fit_normal_equations") &&
                   hasCheck(r, "check.geom_fit_orthogonal_residual") &&
                   hasCheck(r, "check.geom_fit_sse") &&
                   r.checks.size() == 3,
               "the tiny-scale fit records all three checks");
    }
    {
        TopicRequest req;
        req.topic = "geom_least_squares_fit";
        req.lang = "en";
        req.strs = {{"xs", "0, 1, 2, 3"}, {"ys", "0, 0, 1, 1"},
                    {"degree", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "least-squares line fit verifies");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "p(x) = (-1/10) x^0 + (2/5) x^1",
               "the fitted line has slope 2/5 and intercept -1/10");
        expect(hasFn(r, "c_0 = -1/10") && hasFn(r, "c_1 = 2/5") &&
                   hasFn(r, "sse = 1/5"),
               "coefficients and residual sum of squares are exact");
    }


    // ------------------------------------------------ Phase F regressions
    // TEST_GEOM_TRANSFORM2D_FIXED_POINTS
    {
        TopicRequest req;
        req.topic = "geom_transform_2d";
        req.lang = "en";
        req.strs = {{"kind", "matrix"}, {"a", "1"}, {"b", "1"},
                    {"c", "0"}, {"d", "1"}, {"tx", "1"}, {"ty", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "shear with translation along e1 verifies");
        expect(hasFn(r, "fixed_point = infinitely many"),
               "a consistent shear has infinitely many fixed points");
    }
    {
        TopicRequest req;
        req.topic = "geom_transform_2d";
        req.lang = "en";
        req.strs = {{"kind", "matrix"}, {"a", "1"}, {"b", "1"},
                    {"c", "0"}, {"d", "1"}, {"tx", "0"}, {"ty", "1"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "shear with transverse translation verifies");
        expect(hasFn(r, "fixed_point = none"),
               "a shear with inconsistent translation has no fixed point");
    }

    // TEST_GEOM_QUADRIC_DET4_TRANSLATION_INVARIANT
    {
        TopicRequest shifted;
        shifted.topic = "geom_quadric_classify";
        shifted.lang = "en";
        shifted.strs = {{"a", "1"}, {"b", "1"}, {"c", "1"},
                        {"h", "-2"}, {"j", "0"}};
        const Result rs = solveTopic(shifted);
        expect(rs.ok && rs.verified, "the shifted sphere verifies");
        expect(hasFn(rs, "det4 = -1"),
               "x^2 + (y - 1)^2 + z^2 - 1 = 0 has det4 = -1");
        TopicRequest base;
        base.topic = "geom_quadric_classify";
        base.lang = "en";
        base.strs = {{"a", "1"}, {"b", "1"}, {"c", "1"}, {"j", "-1"}};
        const Result rb = solveTopic(base);
        expect(rb.ok && rb.verified, "the unshifted sphere verifies");
        expect(hasFn(rs, "det4 = -1") && hasFn(rb, "det4 = -1"),
               "det4 is invariant under translating the quadric");
    }

    // TEST_GEOM_COORDS_SPHERICAL_RHO_AND_POLES
    {
        TopicRequest req;
        req.topic = "geom_coords_convert";
        req.lang = "en";
        req.strs = {{"system", "spherical"}, {"rho", "5"},
                    {"theta", "60"}, {"phi", "45"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified,
               "spherical conversion binds rho without an r parameter");
        double det = 0.0;
        expect(evalNumericText(fnText(r, "jacobian_det"), &det) &&
                   std::fabs(std::fabs(det) -
                             25.0 * std::sin(3.14159265358979323846 / 4.0)) <
                       1e-6,
               "|jacobian_det| = 25*sin(45 deg)");
        expect(hasCheck(r, "check.geom_jacobian_determinant") &&
                   hasFn(r, "jacobian = rho^2 sin(phi)"),
               "the spherical Jacobian is rho^2 sin(phi)");
    }
    {
        TopicRequest req;
        req.topic = "geom_coords_convert";
        req.lang = "en";
        req.strs = {{"system", "spherical"}, {"rho", "3"},
                    {"theta", "60"}, {"phi", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified,
               "spherical conversion at the north pole verifies");
        expect(hasFn(r, "x = 0") && hasFn(r, "y = 0") && hasFn(r, "z = 3"),
               "the pole maps to (0, 0, rho)");
    }

    // TEST_GEOM_SOLIDS_SPHERICAL_SECTOR_AND_FRUSTUM_AND_TORUS
    {
        TopicRequest sector;
        sector.topic = "geom_solids_3d";
        sector.lang = "en";
        sector.strs = {{"solid", "spherical_sector"},
                       {"R", "5"}, {"h", "1"}};
        const Result r = solveTopic(sector);
        expect(r.ok && r.verified, "the spherical sector verifies");
        expect(hasFn(r, "surface_area = 25*pi") &&
                   hasFn(r, "lateral_area = 10*pi") &&
                   hasFn(r, "base_area = 15*pi"),
               "the spherical sector uses pi*R*capRadius");
    }
    {
        TopicRequest frustum;
        frustum.topic = "geom_solids_3d";
        frustum.lang = "en";
        frustum.strs = {{"solid", "frustum"}, {"r1", "3"},
                        {"r2", "1"}, {"h", "3"}};
        const Result r = solveTopic(frustum);
        expect(r.ok && r.verified, "the frustum verifies");
        expect(hasFn(r, "diagonal = 5"),
               "the frustum diagonal is sqrt((3+1)^2 + 3^2) = 5");
    }
    {
        TopicRequest torus;
        torus.topic = "geom_solids_3d";
        torus.lang = "en";
        torus.strs = {{"solid", "torus"}, {"R", "1"}, {"r", "5"}};
        const Result r = solveTopic(torus);
        expect(!r.ok && r.errorCode == "geom_invalid_dimensions",
               "a torus requires R >= r");
    }

    // TEST_GEOM_CONIC_NEGATED_HYPERBOLA_ASYMPTOTE_CIRCLE_REFLECTION
    {
        TopicRequest hyp;
        hyp.topic = "geom_conic_properties";
        hyp.lang = "en";
        hyp.strs = {{"a", "1"}, {"b", "0"}, {"c", "-1"},
                    {"d", "0"}, {"e", "0"}, {"f", "1"}};
        const Result r = solveTopic(hyp);
        expect(r.ok && r.verified,
               "x^2 - y^2 + 1 = 0 has conic properties");
        expect(hasFnContaining(r, "focus_1 ~ "),
               "the hyperbola with positive constant keeps its foci");
    }
    {
        TopicRequest circle;
        circle.topic = "geom_conic_properties";
        circle.lang = "en";
        circle.strs = {{"a", "-1"}, {"b", "0"}, {"c", "-1"},
                       {"d", "0"}, {"e", "0"}, {"f", "1"}};
        const Result r = solveTopic(circle);
        expect(r.ok && r.verified,
               "-x^2 - y^2 + 1 = 0 is a verified circle");
    }
    {
        TopicRequest ellipse;
        ellipse.topic = "geom_conic_properties";
        ellipse.lang = "en";
        ellipse.strs = {{"a", "-1"}, {"b", "0"}, {"c", "-4"},
                        {"d", "0"}, {"e", "0"}, {"f", "4"}};
        const Result r = solveTopic(ellipse);
        expect(r.ok && r.verified,
               "-x^2 - 4y^2 + 4 = 0 is a verified ellipse");
        expect(hasFn(r, "semi-axes = (2, 1)"),
               "the negated ellipse keeps major axis 2 and minor axis 1");
    }
    {
        TopicRequest hyperbola;
        hyperbola.topic = "geom_conic_classify";
        hyperbola.lang = "en";
        hyperbola.strs = {{"a", "1"}, {"b", "1"}, {"c", "0"},
                          {"d", "0"}, {"e", "0"}, {"f", "-1"}};
        const Result r = solveTopic(hyperbola);
        expect(r.ok && r.verified,
               "x^2 + xy - 1 = 0 classifies and verifies");
        expect(r.solution && toPlain(r.solution) == "type = hyperbola",
               "x^2 + xy - 1 = 0 is a hyperbola");
        expect(hasVerticalAsymptoteAtOrigin(r),
               "the asymptotes include the vertical line x = 0");
    }
    {
        TopicRequest reflection;
        reflection.topic = "geom_conic_properties";
        reflection.lang = "en";
        reflection.strs = {{"a", "1"}, {"b", "0"}, {"c", "1"},
                           {"d", "0"}, {"e", "0"}, {"f", "-4"},
                           {"task", "reflection"}, {"px", "2"}, {"py", "0"}};
        const Result r = solveTopic(reflection);
        expect(r.ok && r.verified, "circle reflection verifies");
        expect(hasFn(r, "reflected = (-1, 0)"),
               "reflection at (2, 0) on x^2 + y^2 = 4 goes toward the centre");
    }

    // TEST_GEOM_SURFACE_IMPLICIT_FX_ZERO_AND_ASYMPTOTIC_90DEG
    {
        const char* points[2][3] = {{"0", "0", "1"}, {"0", "1", "0"}};
        for (int i = 0; i < 2; ++i) {
            TopicRequest req;
            req.topic = "geom_surface_tangent";
            req.lang = "en";
            req.strs = {{"form", "implicit"},
                        {"f", "x^2+y^2+z^2-1"},
                        {"x0", points[i][0]}, {"y0", points[i][1]},
                        {"z0", points[i][2]}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified,
                   "implicit sphere tangency verifies with F_x = 0");
            expect(hasCheck(r, "check.geom_surface_tangent_normal"),
                   "the implicit tangency normal check passes");
        }
    }
    {
        TopicRequest req;
        req.topic = "geom_surface_curves";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "x*y"},
                    {"u0", "0"}, {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the hyperbolic paraboloid direction verifies");
        const std::vector<double> angles = asymptoticAngles(r);
        bool has0 = false, has90 = false;
        for (double a : angles) {
            if (std::fabs(a) < 1e-6) has0 = true;
            if (std::fabs(a - 90.0) < 1e-6) has90 = true;
        }
        expect(has0 && has90,
               "the saddle emits both 0 deg and 90 deg asymptotic directions");
    }
    {
        TopicRequest req;
        req.topic = "geom_surface_curves";
        req.lang = "en";
        req.strs = {{"form", "graph"}, {"f", "x^2"},
                    {"u0", "0"}, {"v0", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the parabolic cylinder direction verifies");
        const std::vector<double> angles = asymptoticAngles(r);
        bool has90 = false;
        for (double a : angles)
            if (std::fabs(a - 90.0) < 1e-6) has90 = true;
        expect(has90,
               "x^2 emits the 90 deg asymptotic direction rather than none");
    }
    {
        TopicRequest req;
        req.topic = "geom_global_surface";
        req.lang = "en";
        req.strs = {{"case", "gauss_bonnet"}, {"form", "parametric"},
                    {"x", "2*sin(u)*cos(v)"},
                    {"y", "3*sin(u)*sin(v)"},
                    {"z", "cos(u)"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "Gauss-Bonnet on the ellipsoid verifies");
        double total = 0.0;
        expect(evalNumericText(fnText(r, "total_curvature"), &total) &&
                   std::fabs(total - 4.0 * 3.14159265358979323846) < 1e-4,
               "the ellipsoid total curvature is 4*pi");
        expect(hasCheck(r, "check.geom_gauss_bonnet"),
               "the Gauss-Bonnet check is recorded");
    }

    // TEST_GEOM_ISOCLINES_PHASE_SINGULAR_AND_POLYGON_STAR
    {
        TopicRequest req;
        req.topic = "geom_isoclines";
        req.lang = "en";
        req.strs = {{"f", "y^2 - 1"}, {"m", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the multi-root isocline verifies");
        expect(hasFn(r, "isocline(0) = y^2 - 1 = 0"),
               "the multi-root isocline equation is exact");
        expect(hasCheck(r, "check.geom_isocline_slope"),
               "the slope witness evaluates a nonzero root of y^2 - 1");
    }
    {
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        req.strs = {{"a", "1"}, {"b", "0"}, {"c", "0"}, {"d", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "diag(1, 0) phase geometry verifies");
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(sol == "type = unstable_line_of_equilibria",
               "diag(1, 0) is a line of equilibria");
        expect(sol != "type = unstable_node" &&
                   sol != "type = unstable_degenerate_node",
               "diag(1, 0) is not classified as an unstable node");
        expect(hasFn(r, "unstable_subspace = span(v_1)") &&
                   hasFn(r, "stable_subspace = none"),
               "diag(1, 0) has only the unstable eigenline");
    }
    {
        TopicRequest req;
        req.topic = "geom_phase_geometry";
        req.lang = "en";
        req.strs = {{"a", "0"}, {"b", "0"}, {"c", "0"}, {"d", "0"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the zero matrix phase geometry verifies");
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(sol == "type = degenerate_zero",
               "the zero matrix is degenerate_zero");
        expect(sol != "type = unstable_node" &&
                   sol != "type = unstable_degenerate_node",
               "the zero matrix is not classified as an unstable node");
    }
    {
        TopicRequest req;
        req.topic = "geom_polygon_metrics";
        req.lang = "en";
        req.strs = {{"n", "5"},
                    {"x1", "0"}, {"y1", "1"},
                    {"x2", "sin(4*pi/5)"}, {"y2", "cos(4*pi/5)"},
                    {"x3", "sin(8*pi/5)"}, {"y3", "cos(8*pi/5)"},
                    {"x4", "sin(2*pi/5)"}, {"y4", "cos(2*pi/5)"},
                    {"x5", "sin(6*pi/5)"}, {"y5", "cos(6*pi/5)"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the regular pentagram verifies");
        expect(hasFn(r, "convex = no"),
               "the pentagram turns by 4*pi and is not convex");
    }
    {
        TopicRequest exact;
        exact.topic = "geom_sphere_3d";
        exact.lang = "en";
        exact.strs = {{"case", "plane_circle"}, {"r", "5"},
                      {"nx", "0"}, {"ny", "0"}, {"nz", "1"},
                      {"plane_d", "-5"}};
        const Result re = solveTopic(exact);
        expect(re.ok && re.verified && !hasNaNEntry(re),
               "an exact tangent plane produces a finite tangent circle");
        expect(hasFn(re, "circle_radius = 0"),
               "the exact tangent circle has radius zero");
        TopicRequest perturbed = exact;
        perturbed.strs.erase("plane_d");
        perturbed.nums["plane_d"] = -5.0000000005;
        const Result rp = solveTopic(perturbed);
        expect(rp.ok && rp.verified && !hasNaNEntry(rp),
               "a slightly outside tangent plane clamps noise without NaN");
    }
    {
        TopicRequest req;
        req.topic = "geom_transform_3d";
        req.lang = "en";
        req.strs = {{"kind", "scale"}, {"sx", "1e10"},
                    {"sy", "2e10"}, {"sz", "3e10"}};
        const Result r = solveTopic(req);
        expect(r.ok && r.verified, "the huge scale transform verifies");
        expect(hasCheck(r, "check.geom_transform3_svd"),
               "the scale-relative SVD check passes at 1e10");
        for (const auto& c : r.checks) {
            if (c.nameKey == "check.geom_transform3_svd")
                expect(c.ok, "the recorded SVD check is true");
        }
    }

    // Phase 2 geometry workbenches: 2D line/circle/polygon, union, 3D solids,
    // lines/spheres, quaternions and the complex plane.
    {
        auto allChecksOk = [](const Result& r) {
            if (r.checks.empty()) return false;
            for (const auto& c : r.checks)
                if (!c.ok) return false;
            return true;
        };
        auto geometryCase = [&](const std::string& topic,
                                std::map<std::string, std::string> strs) {
            TopicRequest req;
            req.topic = topic;
            req.lang = "en";
            req.strs = std::move(strs);
            return solveTopic(req);
        };

        const Result mid = geometryCase(
            "geom_line_2d", {{"case", "distance_midpoint"},
                             {"x1", "0"}, {"y1", "0"},
                             {"x2", "4"}, {"y2", "0"}});
        expect(mid.ok && mid.verified && allChecksOk(mid) &&
                   hasCheck(mid, "check.geom_distance_squared_identity") &&
                   hasCheck(mid, "check.geom_midpoint_equidistant") &&
                   hasFn(mid, "distance = 4") && hasFn(mid, "midpoint = (2, 0)"),
               "line distance and midpoint case verifies");

        const Result between = geometryCase(
            "geom_line_2d", {{"case", "betweenness"},
                             {"x1", "0"}, {"y1", "0"},
                             {"x2", "4"}, {"y2", "0"},
                             {"x3", "2"}, {"y3", "0"}});
        expect(between.ok && between.verified && allChecksOk(between) &&
                   hasCheck(between, "check.geom_betweenness_collinear") &&
                   hasCheck(between, "check.geom_betweenness_additivity"),
               "line betweenness case verifies");

        const Result perp = geometryCase(
            "geom_line_2d", {{"case", "parallel_perpendicular"},
                             {"a1", "1"}, {"b1", "0"}, {"c1", "0"},
                             {"a2", "0"}, {"b2", "1"}, {"c2", "0"}});
        expect(perp.ok && perp.verified && allChecksOk(perp) &&
                   hasFn(perp, "relation = perpendicular"),
               "line perpendicular/parallel relation case verifies");

        const Result pseg = geometryCase(
            "geom_line_2d", {{"case", "point_segment_distance"},
                             {"x0", "2"}, {"y0", "3"},
                             {"x1", "0"}, {"y1", "0"},
                             {"x2", "4"}, {"y2", "0"}});
        expect(pseg.ok && pseg.verified && allChecksOk(pseg) &&
                   hasFn(pseg, "distance = 3") && hasFn(pseg, "closest = (2, 0)"),
               "point-segment distance case verifies");

        const Result pld = geometryCase(
            "geom_line_2d", {{"case", "parallel_line_distance"},
                             {"a1", "1"}, {"b1", "0"}, {"c1", "-2"},
                             {"a2", "2"}, {"b2", "0"}, {"c2", "-6"}});
        expect(pld.ok && pld.verified && allChecksOk(pld) &&
                   hasFn(pld, "distance = 1"),
               "parallel line distance case verifies");

        const Result segx = geometryCase(
            "geom_line_2d", {{"case", "segment_intersection"},
                             {"x1", "0"}, {"y1", "0"},
                             {"x2", "4"}, {"y2", "4"},
                             {"x3", "0"}, {"y3", "4"},
                             {"x4", "4"}, {"y4", "0"}});
        expect(segx.ok && segx.verified && allChecksOk(segx) &&
                   hasFn(segx, "intersection = (2, 2)"),
               "segment intersection case verifies");

        const Result lc = geometryCase(
            "geom_circle_theorems", {{"case", "line_circle"},
                                     {"h1", "0"}, {"k1", "0"}, {"r1", "5"},
                                     {"a1", "0"}, {"b1", "1"}, {"c1", "-3"}});
        expect(lc.ok && lc.verified && allChecksOk(lc) &&
                   hasCheck(lc, "check.geom_chord_length_identity"),
               "line-circle intersection case verifies");

        const Result bbox = geometryCase(
            "geom_polygon_metrics", {{"case", "bounding_box"}, {"n", "3"},
                                     {"x1", "0"}, {"y1", "0"},
                                     {"x2", "4"}, {"y2", "0"},
                                     {"x3", "1"}, {"y3", "3"}});
        expect(bbox.ok && bbox.verified && allChecksOk(bbox) &&
                   hasFn(bbox, "box_area = 12") &&
                   hasCheck(bbox, "check.geom_bounding_box_contains_all"),
               "bounding box case verifies");

        const Result turning = geometryCase(
            "geom_polygon_metrics", {{"case", "polyline_turning"}, {"n", "4"},
                                     {"x1", "0"}, {"y1", "0"},
                                     {"x2", "2"}, {"y2", "0"},
                                     {"x3", "2"}, {"y3", "2"},
                                     {"x4", "0"}, {"y4", "2"}});
        expect(turning.ok && turning.verified && allChecksOk(turning) &&
                   hasCheck(turning, "check.geom_polyline_turning_full_revolution"),
               "polyline turning case verifies");

        const Result inside = geometryCase(
            "geom_polygon_metrics", {{"case", "point_distance"}, {"n", "4"},
                                     {"x1", "0"}, {"y1", "0"},
                                     {"x2", "2"}, {"y2", "0"},
                                     {"x3", "2"}, {"y3", "2"},
                                     {"x4", "0"}, {"y4", "2"},
                                     {"px", "1"}, {"py", "1"}});
        expect(inside.ok && inside.verified && allChecksOk(inside) &&
                   hasFn(inside, "distance = 0"),
               "point-in-polygon distance is zero");

        const Result outside = geometryCase(
            "geom_polygon_metrics", {{"case", "point_distance"}, {"n", "4"},
                                     {"x1", "0"}, {"y1", "0"},
                                     {"x2", "2"}, {"y2", "0"},
                                     {"x3", "2"}, {"y3", "2"},
                                     {"x4", "0"}, {"y4", "2"},
                                     {"px", "5"}, {"py", "1"}});
        expect(outside.ok && outside.verified && allChecksOk(outside) &&
                   hasFn(outside, "distance = 3"),
               "point-outside-polygon distance verifies");

        const Result uni = geometryCase(
            "geom_polygon_clip", {{"operation", "union"},
                                  {"subject", "0,0; 2,0; 2,2; 0,2"},
                                  {"window", "1,0; 3,0; 3,2; 1,2"}});
        expect(uni.ok && uni.verified && allChecksOk(uni) &&
                   hasFn(uni, "area = 6") &&
                   hasCheck(uni, "check.geom_union_area_identity"),
               "polygon union area and checks verify");

        const Result tet = geometryCase(
            "geom_solids_3d", {{"solid", "tetrahedron_vertices"},
                               {"p1", "(0,0,0)"}, {"p2", "(2,0,0)"},
                               {"p3", "(0,3,0)"}, {"p4", "(0,0,4)"}});
        expect(tet.ok && tet.verified && allChecksOk(tet) &&
                   hasFn(tet, "volume = 4") && hasFn(tet, "surface_area = 12") == false,
               "tetrahedron vertices case verifies");
        double surf = 0.0;
        expect(evalNumericText(fnText(tet, "surface_area"), &surf) &&
                   std::fabs(surf - 13.0 - std::sqrt(61.0)) < 1e-9,
               "tetrahedron surface area matches its faces sum");
        expect(tet.checks.size() >= 7 &&
                   std::all_of(tet.checks.begin(), tet.checks.end(),
                               [](const Check& c) { return c.ok; }),
               "tetrahedron checks all pass");

        const Result ls = geometryCase(
            "geom_sphere_3d", {{"case", "line_sphere"},
                               {"cx", "0"}, {"cy", "0"}, {"cz", "0"},
                               {"r", "5"},
                               {"x0", "-6"}, {"y0", "0"}, {"z0", "0"},
                               {"dx", "1"}, {"dy", "0"}, {"dz", "0"}});
        expect(ls.ok && ls.verified && allChecksOk(ls) &&
                   hasFn(ls, "I1 = (-5, 0, 0)") &&
                   hasFn(ls, "I2 = (5, 0, 0)"),
               "line-sphere intersections verify");

        const Result pl3 = geometryCase(
            "geom_line_plane_3d", {{"case", "point_line_3d"},
                                   {"x0", "0"}, {"y0", "2"}, {"z0", "0"},
                                   {"lx", "0"}, {"ly", "0"}, {"lz", "0"},
                                   {"dx", "1"}, {"dy", "0"}, {"dz", "0"}});
        expect(pl3.ok && pl3.verified && allChecksOk(pl3) &&
                   hasFn(pl3, "distance = 2") &&
                   hasFn(pl3, "projection = (0, 0, 0)"),
               "point-line 3D distance and projection verify");

        const Result twoIntersect = geometryCase(
            "geom_line_plane_3d", {{"case", "two_lines_3d"},
                                   {"lx", "0"}, {"ly", "0"}, {"lz", "0"},
                                   {"dx", "1"}, {"dy", "0"}, {"dz", "0"},
                                   {"mx", "0"}, {"my", "1"}, {"mz", "0"},
                                   {"ex", "0"}, {"ey", "1"}, {"ez", "0"}});
        expect(twoIntersect.ok && twoIntersect.verified &&
                   allChecksOk(twoIntersect) &&
                   hasFn(twoIntersect, "classification = intersecting") &&
                   hasFn(twoIntersect, "intersection = (0, 0, 0)"),
               "intersecting 3D lines verify");

        const Result skew = geometryCase(
            "geom_line_plane_3d", {{"case", "two_lines_3d"},
                                   {"lx", "0"}, {"ly", "0"}, {"lz", "0"},
                                   {"dx", "1"}, {"dy", "0"}, {"dz", "0"},
                                   {"mx", "0"}, {"my", "1"}, {"mz", "1"},
                                   {"ex", "0"}, {"ey", "1"}, {"ez", "0"}});
        expect(skew.ok && skew.verified && allChecksOk(skew) &&
                   hasFn(skew, "classification = skew") &&
                   hasFn(skew, "distance = 1"),
               "skew 3D lines distance verifies");

        const Result so3 = geometryCase(
            "geom_transform_3d", {{"kind", "so3"},
                                  {"q", "0,0,0,1"},
                                  {"v", "1,0,0"}});
        expect(so3.ok && so3.verified && allChecksOk(so3) &&
                   hasCheck(so3, "check.geom_so3_orthogonal") &&
                   hasCheck(so3, "check.geom_so3_matrix_matches"),
               "SO(3) quaternion rotation verifies");

        const Result slerp = geometryCase(
            "geom_transform_3d", {{"kind", "slerp"},
                                  {"q1", "1,0,0,0"},
                                  {"q2", "0,0,0,1"},
                                  {"t", "1/2"}});
        expect(slerp.ok && slerp.verified && allChecksOk(slerp) &&
                   hasCheck(slerp, "check.geom_slerp_unit_norm"),
               "quaternion SLERP verifies");

        const Result rot = geometryCase(
            "geom_transform_3d", {{"kind", "rotation_between"},
                                  {"u", "1,0,0"},
                                  {"v", "0,1,0"}});
        expect(rot.ok && rot.verified && allChecksOk(rot) &&
                   hasCheck(rot, "check.geom_rotation_between_maps"),
               "quaternion rotation-between-vectors verifies");

        const Result mob = geometryCase(
            "geom_complex_plane", {{"case", "mobius"},
                                   {"a", "1"}, {"b", "0"},
                                   {"c", "0"}, {"d", "1"},
                                   {"z1", "0"}, {"z2", "1"},
                                   {"z3", "i"}, {"z4", "1+i"}});
        expect(mob.ok && mob.verified && allChecksOk(mob) &&
                   hasCheck(mob, "check.geom_mobius_cross_ratio_invariant"),
               "Möbius transformation case verifies");

        const Result inv = geometryCase(
            "geom_complex_plane", {{"case", "inversion"},
                                   {"z", "1+i"}, {"c", "0"}, {"R", "1"}});
        expect(inv.ok && inv.verified && allChecksOk(inv) &&
                   hasCheck(inv, "check.geom_inversion_involution") &&
                   hasCheck(inv, "check.geom_inversion_distance_product"),
               "complex inversion case verifies");

        const Result stereo = geometryCase(
            "geom_complex_plane", {{"case", "stereographic"},
                                   {"X", "3/5"}, {"Y", "4/5"}, {"Z", "0"}});
        expect(stereo.ok && stereo.verified && allChecksOk(stereo) &&
                   hasCheck(stereo, "check.geom_stereographic_unit_sphere") &&
                   hasCheck(stereo, "check.geom_stereographic_round_trip"),
               "stereographic projection case verifies");

        const Result conf = geometryCase(
            "geom_complex_plane", {{"case", "conformal"},
                                   {"f", "z^2"}, {"z0", "1+i"},
                                   {"v1", "1"}, {"v2", "i"}});
        expect(conf.ok && conf.verified && allChecksOk(conf) &&
                   hasCheck(conf, "check.geom_conformal_angle_preserved"),
               "conformal angle preservation case verifies");
    }

    // D1 shared parsing regressions (BUG-17)
    {
        TopicRequest req;
        req.strs["x"] = "   ";
        req.nums["x"] = 2.5;
        const Ex trimmed = geom::parseCoord(req, "x", "7");
        expect(geom::isZeroEx(Add({trimmed, Num(Rational(-5, 2))})),
               "parseCoord trims blank text and uses the numeric field");
        TopicRequest blank;
        blank.strs["x"] = " \t ";
        const Ex fallback = geom::parseCoord(blank, "x", "7");
        expect(geom::isZeroEx(Add({fallback, Num(-7)})),
               "parseCoord falls back when blank text has no number");
        TopicRequest explicitReq;
        explicitReq.strs["x"] = " 4 ";
        explicitReq.nums["x"] = 9;
        const Ex chosen = geom::parseCoord(explicitReq, "x", "7");
        expect(geom::isZeroEx(Add({chosen, Num(-4)})),
               "parseCoord trims and prefers non-blank text");
    }
    {
        const std::vector<std::string> exprs =
            geom::listTokens("1 + sqrt(2), 2 - sqrt(3)");
        expect(exprs.size() == 2 && exprs[0] == "1 + sqrt(2)" &&
                   exprs[1] == "2 - sqrt(3)",
               "listTokens keeps internal spaces in expressions");
        const std::vector<std::string> matrix =
            geom::listTokens("1 0; 0 1");
        expect(matrix.size() == 4 && matrix[0] == "1" &&
                   matrix[1] == "0" && matrix[2] == "0" &&
                   matrix[3] == "1",
               "listTokens preserves whitespace matrix syntax with semicolons");
        const std::vector<std::string> bracketed =
            geom::listTokens("[1, 2; 3, 4]");
        expect(bracketed.size() == 4 && bracketed[0] == "1" &&
                   bracketed[1] == "2" && bracketed[2] == "3" &&
                   bracketed[3] == "4",
               "listTokens splits bracketed explicit separators");
    }

    // Core regression fixes: complex formatting, Möbius overflow, default
    // line construction, decimal circle radii, tetrahedron circumsphere and
    // quaternion interpolation endpoints.
    {
        auto allChecksOk = [](const Result& r) {
            if (r.checks.empty()) return false;
            for (const auto& c : r.checks)
                if (!c.ok) return false;
            return true;
        };
        {
            TopicRequest req;
            req.topic = "geom_complex_plane";
            req.lang = "en";
            req.strs = {{"case", "stereographic"}, {"z", "1/2 - 1/20*i"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified && allChecksOk(r),
                   "stereographic projection on a unit-fraction complex point verifies");
            expect(r.solution &&
                       toPlain(r.solution).find("1/20*i") != std::string::npos,
                   "the imaginary unit fraction keeps its denominator");
        }
        {
            TopicRequest req;
            req.topic = "geom_complex_plane";
            req.lang = "en";
            req.strs = {
                {"case", "mobius"},
                {"a", "0.59999999999999998+0.20000000000000001*i"},
                {"b", "-0.29999999999999999+0.45000000000000001*i"},
                {"c", "0.20000000000000001-0.5*i"},
                {"d", "0.90000000000000002+0.10000000000000001*i"},
                {"z1", "0.40000000000000002+0.29999999999999999*i"},
                {"z2", "-0.20000000000000001+0.69999999999999996*i"},
                {"z3", "1.1000000000000001-0.29999999999999999*i"},
                {"z4", "0.5-0.80000000000000004*i"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified && allChecksOk(r) &&
                       hasCheck(r, "check.geom_mobius_cross_ratio_invariant"),
                   "Möbius transformation with high-precision decimals verifies");
        }
        {
            TopicRequest req;
            req.topic = "geom_line_2d";
            req.lang = "en";
            req.strs = {{"a1", "4"}, {"b1", "4"}, {"c1", "0"},
                        {"x0", "1"}, {"y0", "-2"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified && allChecksOk(r),
                   "geom_line_2d with a1 = b1 builds a non-degenerate second line");
            expect(hasFn(r, "P = (-1/4, 1/4)"),
                   "the default second line crosses the first at (-1/4, 1/4)");
        }
        {
            TopicRequest req;
            req.topic = "geom_circle_theorems";
            req.lang = "en";
            req.strs = {{"h1", "2"}, {"h2", "4"}, {"k1", "-2"}, {"k2", "-3"},
                        {"r1", "2.118034"}, {"r2", "2.118034"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified && allChecksOk(r),
                   "geom_circle_theorems handles decimal radii without overflow");
        }
        {
            TopicRequest req;
            req.topic = "geom_solids_3d";
            req.lang = "en";
            req.strs = {{"solid", "tetrahedron_vertices"},
                        {"p1", "0,-2,-2"}, {"p2", "2,-3/2,-2"},
                        {"p3", "0,0,-7/4"}, {"p4", "1/5,-17/10,1/2"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified && allChecksOk(r) &&
                       hasCheck(r, "check.geom_tetrahedron_circumsphere"),
                   "a rational tetrahedron has a non-degenerate circumsphere");
            expect(hasFn(r, "volume = 79/48"),
                   "the tetrahedron volume is reported");
        }
        {
            TopicRequest req;
            req.topic = "geom_transform_3d";
            req.lang = "en";
            req.strs = {
                {"kind", "slerp"},
                {"q1", "0.816561131153608,0.333280622043517,"
                       "-0.333280622043517,0.333280622043517"},
                {"q2", "0.796034655262035,0.276899757220479,"
                       "0.276899757220479,-0.461499595367465"},
                {"t", "11/20"}};
            const Result r = solveTopic(req);
            expect(r.ok && r.verified && allChecksOk(r) &&
                       hasCheck(r, "check.geom_slerp_endpoints"),
                   "quaternion SLERP verifies its endpoint contract");
        }
    }

    if (failures == 0) {
        std::cout << "geometry: all checks passed\n";
        return 0;
    }
    std::cout << "geometry: " << failures << " failure(s)\n";
    return 1;
}
