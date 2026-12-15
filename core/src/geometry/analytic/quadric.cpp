// Infinit Lab — linear-algebra, conic, quadric and least-squares geometry: quadric implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

Result geomQuadricClassifyTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_quadric_classify", "x");
    const char* keys[10] = {"a", "b", "c", "d", "e",
                            "f", "g", "h", "i", "j"};
    const char* defaults[10] = {"1", "1", "1", "0", "0",
                                "0", "0", "0", "0", "-1"};
    Rational v[10];
    for (int i = 0; i < 10; ++i) {
        const Ex e = requireRational(req, keys[i], defaults[i]);
        rationalOf(e, &v[i]);
    }
    Quadric q;
    q.A.m[0][0] = v[0];
    q.A.m[1][1] = v[1];
    q.A.m[2][2] = v[2];
    q.A.m[0][1] = q.A.m[1][0] = v[3] / Rational(2);
    q.A.m[0][2] = q.A.m[2][0] = v[4] / Rational(2);
    q.A.m[1][2] = q.A.m[2][1] = v[5] / Rational(2);
    q.b[0] = v[6];
    q.b[1] = v[7];
    q.b[2] = v[8];
    q.c = v[9];

    int positive = 0, negative = 0, zero = 0;
    eigenSigns3(q.A, &positive, &negative, &zero);
    Rational rValue(0);
    const std::string type =
        quadricClass(q.A, q.b, q.c, positive, negative, zero, &rValue);

    const Rational det3 = rdet3(q.A);
    // det4 of [[A,b/2],[b^T/2,c]].
    Rational hb[3] = {q.b[0] / Rational(2), q.b[1] / Rational(2),
                      q.b[2] / Rational(2)};
    Rational det4 = Rational(0);
    // Expand along the last row.  The minor for column j < 3 is A with column
    // j replaced by hb; the last cofactor is c * det(A).
    for (int j = 0; j < 3; ++j) {
        RM3 sub = q.A;
        for (int i = 0; i < 3; ++i) sub.m[i][j] = hb[i];
        const Rational sign = (j % 2 == 0) ? Rational(-1) : Rational(1);
        det4 = det4 + sign * hb[j] * rdet3(sub);
    }
    det4 = det4 + q.c * det3;

    // Eigenvalues: exact (rational roots with multiplicity plus the exact
    // quadratic factor) whenever the cubic factors that far.
    std::vector<Ex> eigen;
    const bool exactEigen = exactEigen3(q.A, &eigen);
    bool allRational = exactEigen;
    for (const Ex& e : eigen)
        if (!e->isNum()) allRational = false;
    std::vector<double> numericEigen;
    if (!exactEigen) numericEigen = numericEigen3(q.A);

    geom::addStep(r, "step.title.geom_quadric_signs",
                  Sym("signature = (" + std::to_string(positive) + ", " +
                      std::to_string(negative) + ", " +
                      std::to_string(zero) + ")"),
                  "step.note.geom_quadric_signs");
    geom::addStep(r, "step.title.geom_quadric_invariants",
                  Sym("det(A) = " + ratText(det3) + ",  det(4x4) = " +
                      ratText(det4)),
                  "step.note.geom_quadric_invariants");

    r.solution = Sym("type = " + type);
    r.functions.push_back("type = " + type);
    r.functions.push_back("rank = " + std::to_string(3 - zero));
    r.functions.push_back("signature = (" + std::to_string(positive) + ", " +
                          std::to_string(negative) + ", " +
                          std::to_string(zero) + ")");
    r.functions.push_back("det3 = " + ratText(det3));
    r.functions.push_back("det4 = " + ratText(det4));
    if (3 - zero == 3) {
        r.functions.push_back("r = " + ratText(rValue));
        RM3 inv;
        if (rinverse3(q.A, &inv)) {
            Rational rhs[3] = {-q.b[0] / Rational(2), -q.b[1] / Rational(2),
                               -q.b[2] / Rational(2)};
            Rational centre[3];
            rmatvec(inv, rhs, centre);
            r.functions.push_back("center = (" + ratText(centre[0]) + ", " +
                                  ratText(centre[1]) + ", " +
                                  ratText(centre[2]) + ")");
        }
    }
    if (exactEigen) {
        r.functions.push_back("lambda_1 = " + toPlain(eigen[0]));
        r.functions.push_back("lambda_2 = " + toPlain(eigen[1]));
        r.functions.push_back("lambda_3 = " + toPlain(eigen[2]));
        if (3 - zero == 3) {
            r.functions.push_back(
                "canonical = " +
                geom::sumTerms({{eigen[0], "X^2"}, {eigen[1], "Y^2"},
                         {eigen[2], "Z^2"}}) +
                " = " + ratText(rValue));
        }
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_quadric_numeric_eigenvalues");
        for (size_t i = 0; i < numericEigen.size(); ++i)
            r.functions.push_back("lambda_" + std::to_string(i + 1) +
                                  " ~ " + geom::decimalText(numericEigen[i], 6));
    }

    addCheck(r, "check.geom_quadric_signature",
             positive + negative + zero == 3, "", "",
             "three eigenvalues counted with multiplicity");
    if (allRational) {
        addCheck(r, "check.geom_quadric_trace",
                 geom::isZeroEx(Add({eigen[0], eigen[1], eigen[2],
                                     Num(-(q.A.m[0][0] + q.A.m[1][1] +
                                           q.A.m[2][2]))})),
                 "", "", "sum lambda = trace A");
        addCheck(r, "check.geom_quadric_determinant",
                 geom::isZeroEx(Add({Mul(eigen[0], eigen[1], eigen[2]),
                                     Num(-det3)})),
                 "", "", "product lambda = det A");
    }
    const int rank = 3 - zero;
    auto rankAllows = [&](const std::string& t) {
        if (t == "ellipsoid" || t == "hyperboloid of one sheet" ||
            t == "hyperboloid of two sheets")
            return rank == 3;
        if (t == "elliptic cone") return rank == 2 || rank == 3;
        if (t == "elliptic paraboloid" || t == "hyperbolic paraboloid" ||
            t == "elliptic cylinder" || t == "hyperbolic cylinder" ||
            t == "line")
            return rank == 2;
        if (t == "two planes") return rank == 1 || rank == 2;
        if (t == "parabolic cylinder" || t == "one plane") return rank == 1;
        if (t == "plane" || t == "all points") return rank == 0;
        // "no solution" and "point" can occur at several ranks.
        return true;
    };
    addCheck(r, "check.geom_quadric_class", rankAllows(type), "", "",
             "the class agrees with the rank of A");
    return r;
}

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
