// infinit — calculus workbench topics: matrix dynamics eigen roots and eigenspaces implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "foundation/numeric/numeric.hpp"

#include <complex>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

std::vector<Rational> normalizeVector(std::vector<Rational> v) {
    int first = -1;
    for (int i = 0; i < (int)v.size(); ++i)
        if (!v[i].isZero()) { first = i; break; }
    if (first < 0) return v;
    long long L = 1;
    bool overflow = false;
    for (const Rational& x : v) {
        const long long g = std::gcd(L, x.d);
        const long long rest = x.d / g;
        if (rest != 0 && L > 1000000LL / rest) { overflow = true; break; }
        L *= rest;
    }
    if (!overflow) {
        std::vector<long long> ints;
        long long g = 0;
        for (const Rational& x : v) {
            const long long value = x.n * (L / x.d);
            ints.push_back(value);
            g = std::gcd(g, std::llabs(value));
        }
        if (g > 0) {
            for (long long& value : ints) value /= g;
            for (int i = 0; i < (int)ints.size(); ++i) {
                if (ints[i] != 0) {
                    if (ints[i] < 0)
                        for (long long& other : ints) other = -other;
                    break;
                }
            }
            std::vector<Rational> out;
            out.reserve(ints.size());
            for (const long long value : ints) out.push_back(Rational(value));
            return out;
        }
    }
    if (v[first].isNeg())
        for (Rational& x : v) x = -x;
    const Rational lead = v[first];
    for (Rational& x : v) x = x / lead;
    return v;
}

std::vector<std::vector<Rational>> rationalNullspace(QMat B) {
    const int n = (int)B.size();
    std::vector<int> pivots;
    int row = 0;
    for (int col = 0; col < n && row < n; ++col) {
        int pivot = -1;
        for (int i = row; i < n; ++i)
            if (!B[i][col].isZero()) { pivot = i; break; }
        if (pivot < 0) continue;
        if (pivot != row) std::swap(B[pivot], B[row]);
        const Rational pv = B[row][col];
        for (int j = col; j < n; ++j) B[row][j] = B[row][j] / pv;
        for (int i = 0; i < n; ++i) {
            if (i == row || B[i][col].isZero()) continue;
            const Rational f = B[i][col];
            for (int j = col; j < n; ++j) B[i][j] = B[i][j] - f * B[row][j];
        }
        pivots.push_back(col);
        ++row;
    }
    std::vector<bool> isPivot(n, false);
    for (const int col : pivots) isPivot[col] = true;
    std::vector<std::vector<Rational>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<Rational> v(n, Rational(0));
        v[freeCol] = Rational(1);
        for (int r = 0; r < (int)pivots.size(); ++r) v[pivots[r]] = -B[r][freeCol];
        basis.push_back(normalizeVector(std::move(v)));
    }
    return basis;
}

std::string complexNumberText(const std::complex<double>& z) {
    double re = z.real();
    double im = z.imag();
    const double scale = std::max(1.0, std::max(std::fabs(re), std::fabs(im)));
    if (std::fabs(re) < 1e-9 * scale) re = 0.0;
    if (std::fabs(im) < 1e-9 * scale) im = 0.0;
    if (im == 0.0) return numStr(re);
    const std::string body =
        (std::fabs(std::fabs(im) - 1.0) < 1e-9 ? "" : numStr(std::fabs(im))) + "i";
    if (re == 0.0) return (im < 0 ? "-" : "") + body;
    return numStr(re) + (im < 0 ? " - " : " + ") + body;
}

std::vector<std::vector<std::complex<double>>> complexNullspace(
    std::vector<std::vector<std::complex<double>>> B) {
    const int n = (int)B.size();
    double scale = 1.0;
    for (const auto& row : B)
        for (const auto& value : row) scale = std::max(scale, std::abs(value));
    const double tol = 1e-7 * scale;
    std::vector<int> pivots;
    int row = 0;
    for (int col = 0; col < n && row < n; ++col) {
        int pivot = -1;
        for (int i = row; i < n; ++i)
            if (std::abs(B[i][col]) > tol) { pivot = i; break; }
        if (pivot < 0) continue;
        if (pivot != row) std::swap(B[pivot], B[row]);
        const std::complex<double> pv = B[row][col];
        for (int j = col; j < n; ++j) B[row][j] /= pv;
        for (int i = 0; i < n; ++i) {
            if (i == row || std::abs(B[i][col]) <= tol) continue;
            const std::complex<double> f = B[i][col];
            for (int j = col; j < n; ++j) B[i][j] -= f * B[row][j];
        }
        pivots.push_back(col);
        ++row;
    }
    std::vector<bool> isPivot(n, false);
    for (const int col : pivots) isPivot[col] = true;
    std::vector<std::vector<std::complex<double>>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<std::complex<double>> v(n, {0.0, 0.0});
        v[freeCol] = {1.0, 0.0};
        for (int r = 0; r < (int)pivots.size(); ++r) v[pivots[r]] = -B[r][freeCol];
        double norm = 0.0;
        for (const auto& value : v) norm = std::max(norm, std::abs(value));
        if (norm < 1e-300) continue;
        for (auto& value : v) {
            if (std::abs(value) < 1e-10 * norm) value = {0.0, 0.0};
            value /= norm;
        }
        basis.push_back(std::move(v));
    }
    return basis;
}

std::string vectorText(const std::vector<Rational>& v) {
    std::string s = "(";
    for (int i = 0; i < (int)v.size(); ++i) {
        if (i) s += ", ";
        s += rationalText(v[i]);
    }
    return s + ")";
}

std::string vectorText(const std::vector<std::complex<double>>& v) {
    std::string s = "(";
    for (int i = 0; i < (int)v.size(); ++i) {
        if (i) s += ", ";
        s += complexNumberText(v[i]);
    }
    return s + ")";
}

std::vector<Eigenspace> buildEigenspaces(const QMat& A, const std::vector<EigenRoot>& roots) {
    std::vector<Eigenspace> spaces;
    for (const EigenRoot& root : roots) {
        int found = -1;
        for (int i = 0; i < (int)spaces.size(); ++i) {
            const double scale = 1.0 + std::max(std::fabs(root.re), std::fabs(root.im));
            if (std::fabs(spaces[i].root.re - root.re) <= 1e-7 * scale &&
                std::fabs(spaces[i].root.im - root.im) <= 1e-7 * scale) {
                found = i;
                break;
            }
        }
        if (found < 0) {
            Eigenspace space;
            space.root = root;
            space.algebraic = root.mult;
            if (root.im == 0.0 && root.rational) {
                QMat B = A;
                for (int i = 0; i < (int)B.size(); ++i) B[i][i] = B[i][i] - root.q;
                space.qvectors = rationalNullspace(std::move(B));
                space.geometric = (int)space.qvectors.size();
            } else {
                std::vector<std::vector<std::complex<double>>> B(
                    A.size(), std::vector<std::complex<double>>(A.size(), {0.0, 0.0}));
                const std::complex<double> lambda(root.re, root.im);
                for (int i = 0; i < (int)A.size(); ++i)
                    for (int j = 0; j < (int)A.size(); ++j)
                        B[i][j] = {A[i][j].toDouble(), 0.0};
                for (int i = 0; i < (int)B.size(); ++i) B[i][i] -= lambda;
                space.cvectors = complexNullspace(std::move(B));
                space.geometric = (int)space.cvectors.size();
            }
            spaces.push_back(std::move(space));
        } else {
            spaces[found].algebraic += root.mult;
        }
    }
    return spaces;
}

std::complex<double> evaluateComplexPoly(const Poly& p, const std::complex<double>& z) {
    std::complex<double> value(0.0, 0.0);
    for (int i = p.deg(); i >= 0; --i) value = value * z + p.c[i].toDouble();
    return value;
}

Result matrixEigen(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "matrix_eigen", "lambda");
    QMat A;
    std::string code;
    const std::string input = req.matrixText("matrix", "4, 1; 2, 3");
    if (!parseMatrixText(input, A, code)) {
        r.errorDetail = "matrix input: " + input;
        failCode(r, code);
        return r;
    }
    const int n = (int)A.size();
    r.order = n;
    r.normalized = Sym("A = " + matrixText(A));

    const Rational trace = matrixTrace(A);
    const Rational det = matrixDeterminant(A);
    const Poly ch = characteristicPolynomial(A);
    std::vector<EigenRoot> roots = eigenvalueRoots(ch);
    sortEigenRoots(roots);
    if (roots.empty()) {
        failCode(r, "eigenvalues_not_found");
        return r;
    }
    const std::vector<Eigenspace> spaces = buildEigenspaces(A, roots);

    std::string eigenList;
    int eigenIndex = 0;
    for (const EigenRoot& root : roots) {
        for (int m = 0; m < std::max(root.mult, 1); ++m) {
            if (!eigenList.empty()) eigenList += ",  ";
            eigenList += "λ" + std::to_string(++eigenIndex) + " = " + toPretty(root.value);
        }
    }

    std::string eigenvectorLines;
    for (const Eigenspace& space : spaces) {
        if (!eigenvectorLines.empty()) eigenvectorLines += ";  ";
        eigenvectorLines += "λ = " + toPretty(space.root.value) + ":  ";
        if (!space.qvectors.empty()) {
            for (int i = 0; i < (int)space.qvectors.size(); ++i) {
                if (i) eigenvectorLines += ",  ";
                eigenvectorLines += "v" + std::to_string(i + 1) + " = " +
                                    vectorText(space.qvectors[i]);
            }
        } else {
            for (int i = 0; i < (int)space.cvectors.size(); ++i) {
                if (i) eigenvectorLines += ",  ";
                eigenvectorLines += "v" + std::to_string(i + 1) + " = " +
                                    vectorText(space.cvectors[i]);
            }
        }
    }

    bool allReal = true;
    bool anyComplex = false;
    bool anyNumeric = false;
    bool anyApproxVector = false;
    bool diagonalizable = true;
    std::string diagonalLines;
    for (const Eigenspace& space : spaces) {
        const bool realRoot = std::fabs(space.root.im) <= 1e-8 * (1.0 + std::fabs(space.root.re));
        if (!realRoot) allReal = false;
        if (space.root.cplx || !realRoot) anyComplex = true;
        if (!space.root.exact) anyNumeric = true;
        if (realRoot && space.qvectors.empty()) anyApproxVector = true;
        if (space.geometric != space.algebraic) diagonalizable = false;
        if (!diagonalLines.empty()) diagonalLines += ";  ";
        diagonalLines += "λ = " + toPretty(space.root.value) + ":  alg = " +
                         std::to_string(space.algebraic) + ", geom = " +
                         std::to_string(space.geometric);
    }
    QMat inverse;
    const bool invertible = invertMatrix(A, inverse);

    addStep(r, "step.title.read_the_matrix", Sym("A = " + matrixText(A)),
            "step.note.rows_are_separated_by_semicolons_and_entries_by_commas",
            "{\"n\":" + std::to_string(n) + "}");
    addStep(r, "step.title.compute_trace_and_determinant",
            Sym("tr(A) = " + rationalText(trace) + ",  det(A) = " + rationalText(det)),
            "step.note.trace_is_the_sum_of_the_diagonal_and_determinant_measures_volume_change");
    addStep(r, "step.title.build_the_characteristic_polynomial",
            Sym(polynomialText(ch, "λ")),
            "step.note.the_characteristic_polynomial_is_det_lambda_i_minus_a");
    addStep(r, "step.title.find_the_eigenvalues", Sym(eigenList),
            anyNumeric ? "step.note.some_eigenvalues_are_reported_numerically"
                       : (anyComplex ? "step.note.non_real_eigenvalues_come_in_conjugate_pairs"
                                     : "step.note.eigenvalues_are_the_roots_of_the_characteristic_polynomial"));
    addStep(r, "step.title.find_the_eigenvectors", Sym(eigenvectorLines),
            anyApproxVector
                ? "step.note.some_eigenvectors_are_reported_numerically"
                : "step.note.eigenvectors_solve_a_minus_lambda_i_v_0");
    addStep(r, "step.title.test_diagonalizability", Sym(diagonalLines),
            !diagonalizable
                ? "step.note.the_matrix_is_not_diagonalizable_because_an_eigenvalue_lacks_enough_eigenvectors"
                : (allReal ? "step.note.the_matrix_is_diagonalizable_over_the_reals"
                           : "step.note.the_matrix_is_diagonalizable_over_the_complex_numbers_but_not_the_reals"));
    if (invertible) {
        addStep(r, "step.title.invert_the_matrix", Sym("A^{-1} = " + matrixText(inverse)),
                "step.note.the_inverse_exists_exactly_when_the_determinant_is_nonzero");
    } else {
        addStep(r, "step.title.invert_the_matrix", Sym("det(A) = 0"),
                "step.note.a_singular_matrix_has_no_inverse");
    }

    double maxCharResidual = 0.0;
    for (const EigenRoot& root : roots) {
        const std::complex<double> lambda(root.re, root.im);
        double scale = 0.0;
        double power = 1.0;
        for (int i = 0; i <= ch.deg(); ++i) {
            scale += std::fabs(ch.c[i].toDouble()) * power;
            power *= 1.0 + std::abs(lambda);
        }
        const double residual = std::abs(evaluateComplexPoly(ch, lambda)) / std::max(1.0, scale);
        maxCharResidual = std::max(maxCharResidual, residual);
    }
    addCheck(r, "check.characteristic_polynomial_vanishes_at_each_eigenvalue",
             maxCharResidual <= 1e-7, "", "",
             "max |p(λ)| / scale = " + numStr(maxCharResidual));

    double maxEigenResidual = 0.0;
    for (const Eigenspace& space : spaces) {
        const std::complex<double> lambda(space.root.re, space.root.im);
        auto accumulate = [&](const std::vector<std::complex<double>>& v) {
            for (int i = 0; i < n; ++i) {
                std::complex<double> av(0.0, 0.0);
                for (int j = 0; j < n; ++j) av += A[i][j].toDouble() * v[j];
                const std::complex<double> term = av - lambda * v[i];
                maxEigenResidual = std::max(maxEigenResidual, std::abs(term));
            }
        };
        for (const auto& v : space.qvectors) {
            std::vector<std::complex<double>> cv;
            for (const Rational& x : v) cv.push_back({x.toDouble(), 0.0});
            accumulate(cv);
        }
        for (const auto& v : space.cvectors) accumulate(v);
    }
    double eigenScale = 1.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) eigenScale += std::fabs(A[i][j].toDouble());
    maxEigenResidual /= eigenScale;
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v", maxEigenResidual <= 1e-5, "", "",
             "max |Av - λv| / scale = " + numStr(maxEigenResidual));

    if (invertible) {
        const QMat product = multiplyMatrices(A, inverse);
        bool identity = true;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                const Rational expected = i == j ? Rational(1) : Rational(0);
                if (product[i][j] != expected) identity = false;
            }
        addCheck(r, "check.inverse_multiplies_to_the_identity", identity, "", "",
                 "max |A A^{-1} - I| = 0");
    } else {
        addCheck(r, "check.the_determinant_is_zero", det.isZero(), "", "", "det(A) = 0");
    }

    r.solution = Sym(eigenList);
    r.variable = "lambda";
    r.hasNumeric = false;
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
