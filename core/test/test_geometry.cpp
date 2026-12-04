// Geometry phase 0: exact 2D/3D helpers and the verified invariant.
//
// These cases are deliberately small: they pin the arithmetic primitives and
// the result bookkeeping before any workbench is built on top of them.
#include "geom_math.hpp"
#include "solver.hpp"
#include "topics.hpp"

#include <climits>
#include <iostream>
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

    if (failures == 0) {
        std::cout << "geometry: all checks passed\n";
        return 0;
    }
    std::cout << "geometry: " << failures << " failure(s)\n";
    return 1;
}
