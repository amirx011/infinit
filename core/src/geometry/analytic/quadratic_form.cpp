// infinit — linear-algebra, conic, quadric and least-squares geometry: quadratic_form implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

// ------------------------------------------------------------- quadratic form
Result geomQuadraticFormTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_quadratic_form", "x");
    const Ex rawN = geom::parseCoord(req, "n", "2");
    bool nOk = false;
    const int n = geom::integerValue(rawN, &nOk);
    if (!nOk || (n != 2 && n != 3)) {
        geom::failCode(r, "geom_bad_dimension", toPlain(rawN));
        return r;
    }
    const std::string fallback = n == 2 ? "1 0; 0 1" : "1 0 0; 0 1 0; 0 0 1";
    const std::vector<Ex> entries = parseScalarList(req.listText("m", fallback), "m");
    if (entries.size() != static_cast<size_t>(n * n)) {
        geom::failCode(r, "geom_bad_matrix",
                       "expected " + std::to_string(n * n) + " entries");
        return r;
    }
    Mat3 q = identity3();
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) q[i][j] = entries[static_cast<size_t>(i * n + j)];
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            if (!geom::isZeroEx(Add({q[i][j], Mul(Num(-1), q[j][i])}))) {
                geom::failCode(r, "geom_not_symmetric",
                               "entry " + std::to_string(i + 1) + "," +
                                   std::to_string(j + 1));
                return r;
            }
        }

    // Definiteness from exact eigenvalue signs when the entries are rational.
    bool rational = true;
    Rational qr[3][3];
    for (int i = 0; i < n && rational; ++i)
        for (int j = 0; j < n && rational; ++j)
            rational = rationalOf(q[i][j], &qr[i][j]);
    int positive = 0, negative = 0, zero = 0;
    bool exactSigns = false;
    bool numericSigns = false;
    std::vector<double> numericEigen;
    if (rational) {
        if (n == 2) {
            // For a symmetric 2x2 the signs follow from the trace and the
            // determinant without taking a square root.
            const Rational trace = qr[0][0] + qr[1][1];
            const Rational det = qr[0][0] * qr[1][1] - qr[0][1] * qr[1][0];
            const int sTrace = ratSign(trace);
            const int sDet = ratSign(det);
            if (sDet < 0) {
                positive = 1;
                negative = 1;
            } else if (sDet > 0) {
                if (sTrace > 0) positive = 2;
                else negative = 2;
            } else {
                if (sTrace > 0) positive = 1;
                else if (sTrace < 0) negative = 1;
                zero = 2 - positive - negative;
            }
            if (sDet == 0 && sTrace != 0) zero = 1;
            exactSigns = true;
        } else {
            RM3 qm;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) qm.m[i][j] = qr[i][j];
            eigenSigns3(qm, &positive, &negative, &zero);
            exactSigns = true;
        }
    }

    // Irrational entries still have a well-defined signature.  The exact
    // rational path above cannot see it, so fall back to the numeric
    // eigenvalues and label the answer as a numeric result.  Free symbols
    // were already refused by parseScalarList, so evalReal never reads one as
    // zero here.
    if (!exactSigns) {
        if (n == 2) {
            bool aOk = false, bOk = false, cOk = false;
            const double a = geom::realValue(q[0][0], &aOk);
            const double b = geom::realValue(q[0][1], &bOk);
            const double c = geom::realValue(q[1][1], &cOk);
            if (aOk && bOk && cOk && std::isfinite(a) &&
                std::isfinite(b) && std::isfinite(c)) {
                const double tr = a + c;
                const double det = a * c - b * b;
                // A real symmetric 2x2 has a non-negative discriminant;
                // rounding can still make the computed value slightly
                // negative near a repeated eigenvalue.
                const double disc = std::max(0.0, tr * tr - 4.0 * det);
                const double root = std::sqrt(disc);
                numericEigen = {(tr - root) / 2.0, (tr + root) / 2.0};
            }
        } else {
            double m[3][3];
            bool ok = true;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) {
                    bool local = false;
                    const double value = geom::realValue(q[i][j], &local);
                    if (!local || !std::isfinite(value)) ok = false;
                    m[i][j] = value;
                }
            if (ok) numericEigen = numericEigen3d(m);
        }
        if (numericEigen.size() == static_cast<size_t>(n)) {
            double scale = 0.0;
            for (double v : numericEigen) scale = std::max(scale, std::abs(v));
            const double tol = 1e-9 * std::max(scale, 1e-300);
            positive = negative = zero = 0;
            for (double v : numericEigen) {
                if (v > tol) ++positive;
                else if (v < -tol) ++negative;
                else ++zero;
            }
            numericSigns = true;
        }
    }

    std::string definiteness = "indeterminate";
    if (exactSigns || numericSigns) {
        if (positive == n) definiteness = "positive definite";
        else if (negative == n) definiteness = "negative definite";
        else if (positive > 0 && negative > 0) definiteness = "indefinite";
        else if (positive > 0 && zero > 0)
            definiteness = "positive semidefinite";
        else if (negative > 0 && zero > 0)
            definiteness = "negative semidefinite";
        else if (zero == n) definiteness = "zero form";
    }

    // Eigenvalues: exact for 2x2; rational roots plus the exact quadratic
    // factor for 3x3; a labelled numeric fallback otherwise.
    std::vector<Ex> eigen;
    bool exactEigen = false;
    if (rational && n == 2) {
        const Rational trace = qr[0][0] + qr[1][1];
        const Rational det = qr[0][0] * qr[1][1] - qr[0][1] * qr[1][0];
        eigen = solveQuadraticExact(Rational(1), -trace, det);
        if (eigen.size() == 1) eigen.push_back(eigen[0]);
        exactEigen = eigen.size() == 2;
    } else if (rational && n == 3) {
        RM3 qm;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) qm.m[i][j] = qr[i][j];
        exactEigen = exactEigen3(qm, &eigen);
        if (!exactEigen) numericEigen = numericEigen3(qm);
    }
    // Present the eigenvalues in increasing order.
    if (exactEigen) {
        std::stable_sort(eigen.begin(), eigen.end(), [](const Ex& a, const Ex& b) {
            return geom::realValue(a) < geom::realValue(b);
        });
    }

    geom::addStep(r, "step.title.geom_quadratic_form_matrix",
                  Sym("Q = " + (n == 2
                                    ? mat2Text(q[0][0], q[0][1], q[1][0],
                                               q[1][1])
                                    : mat3Text(q))),
                  "step.note.geom_quadratic_form_matrix");
    geom::addStep(r, "step.title.geom_quadratic_form_signature",
                  Sym("signature = (" + std::to_string(positive) + ", " +
                      std::to_string(negative) + ", " +
                      std::to_string(zero) + ")"),
                  "step.note.geom_quadratic_form_signature");

    r.solution = Sym("definiteness = " + definiteness);
    r.functions.push_back("definiteness = " + definiteness);
    r.functions.push_back("signature = (" + std::to_string(positive) + ", " +
                          std::to_string(negative) + ", " +
                          std::to_string(zero) + ")");
    r.functions.push_back("rank = " + std::to_string(positive + negative));
    if (exactEigen) {
        std::vector<std::pair<Ex, std::string>> diag;
        for (int i = 0; i < n; ++i)
            diag.push_back({eigen[static_cast<size_t>(i)],
                            "y_" + std::to_string(i + 1) + "^2"});
        r.functions.push_back("diagonal = " + geom::sumTerms(diag));
        bool allRational = true;
        for (const Ex& e : eigen)
            if (!e->isNum()) allRational = false;
        for (int i = 0; i < n; ++i)
            r.functions.push_back("lambda_" + std::to_string(i + 1) + " = " +
                                  toPlain(eigen[static_cast<size_t>(i)]));
        if (allRational) {
            const Ex traceExpr = [&]() {
                Ex s = Num(0);
                for (int i = 0; i < n; ++i) s = Add(s, q[i][i]);
                return simplifyStrong(s);
            }();
            Ex sum = Num(0);
            for (const Ex& e : eigen) sum = Add(sum, e);
            addCheck(r, "check.geom_quadratic_form_trace",
                     geom::isZeroEx(Add({simplifyStrong(sum),
                                         Mul(Num(-1), traceExpr)})),
                     "", "", "sum lambda = trace Q");
        }
        // A positive-definite form is an ellipsoid x^T Q x = 1.  The Cholesky
        // factor Q = L L^T maps it to the unit ball under y = L^T x, and the
        // semi-axes are 1/sqrt(lambda_i).
        if (definiteness == "positive definite") {
            std::vector<std::vector<Ex>> L(n, std::vector<Ex>(n, Num(0)));
            bool choleskyOk = true;
            for (int j = 0; j < n && choleskyOk; ++j) {
                Ex diag = q[j][j];
                for (int k = 0; k < j; ++k)
                    diag = Add(diag, Mul(Num(-1), geom::sq(L[j][k])));
                diag = simplifyStrong(diag);
                if (!geom::positive(diag)) {
                    choleskyOk = false;
                    break;
                }
                L[j][j] = simplifyStrong(Sqrt(diag));
                for (int i = j + 1; i < n; ++i) {
                    Ex s = q[i][j];
                    for (int k = 0; k < j; ++k)
                        s = Add(s, Mul(Num(-1), Mul(L[i][k], L[j][k])));
                    L[i][j] = simplifyStrong(
                        Mul(simplifyStrong(s), Pow(L[j][j], Num(-1))));
                }
            }
            if (choleskyOk) {
                std::string ltext = "[";
                for (int i = 0; i < n; ++i) {
                    if (i) ltext += ", ";
                    ltext += "[";
                    for (int j = 0; j < n; ++j) {
                        if (j) ltext += ", ";
                        ltext += toPlain(L[i][j]);
                    }
                    ltext += "]";
                }
                ltext += "]";
                r.functions.push_back("cholesky = " + ltext);
                r.functions.push_back("ellipsoid = x^T Q x = 1");
                std::vector<Ex> semiAxis;
                for (int i = 0; i < n; ++i) {
                    const Ex axis = simplifyStrong(
                        Pow(Sqrt(eigen[static_cast<size_t>(i)]), Num(-1)));
                    semiAxis.push_back(axis);
                    r.functions.push_back("semi_axis_" +
                                          std::to_string(i + 1) + " = " +
                                          toPlain(axis));
                }
                bool cholOk = true;
                for (int i = 0; i < n; ++i)
                    for (int j = 0; j < n; ++j) {
                        Ex s = Num(0);
                        for (int k = 0; k < n; ++k)
                            s = Add(s, Mul(L[i][k], L[j][k]));
                        if (!geom::isZeroEx(Add({simplifyStrong(s),
                                                 Mul(Num(-1), q[i][j])})))
                            cholOk = false;
                    }
                addCheck(r, "check.geom_quadratic_form_cholesky", cholOk, "",
                         "", "Q = L L^T");
                bool axisOk = true;
                for (int i = 0; i < n; ++i) {
                    const Ex lambda = eigen[static_cast<size_t>(i)];
                    if (!geom::isZeroEx(Add(
                            {Mul(lambda, geom::sq(semiAxis[i])),
                             Mul(Num(-1), Num(1))})))
                        axisOk = false;
                }
                addCheck(r, "check.geom_quadratic_form_ellipsoid", axisOk, "",
                         "", "lambda_i a_i^2 = 1");
            }
        }
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_quadratic_form_numeric_eigenvalues");
        for (size_t i = 0; i < numericEigen.size(); ++i)
            r.functions.push_back("lambda_" + std::to_string(i + 1) +
                                  " ~ " + geom::decimalText(numericEigen[i], 6));
    }
    addCheck(r, "check.geom_quadratic_form_signature",
             positive + negative + zero == n, "", "",
             "the signature counts n eigenvalues");
    return r;
}

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
