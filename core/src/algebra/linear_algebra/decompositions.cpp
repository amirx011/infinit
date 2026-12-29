// infinit — linear algebra workbenches: decompositions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

Ex complexToEx(const std::complex<double>& z) {
    const double re = z.real();
    const double im = z.imag();
    if (std::fabs(im) < 1e-9) return approxEx(re);
    Ex reEx = approxEx(re);
    Ex term = Mul(approxEx(std::fabs(im)), Sym("i"));
    return simp(im >= 0.0 ? Add(reEx, term)
                          : Add(reEx, Mul(Num(-1), term)));
}

CMat multiplyComplex(const CMat& A, const CMat& B) {
    const int n = (int)A.size();
    const int m = (int)B.front().size();
    const int k = (int)B.size();
    CMat C(n, std::vector<std::complex<double>>(m, 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < m; ++j) {
            std::complex<double> sum = 0.0;
            for (int t = 0; t < k; ++t) sum += A[i][t] * B[t][j];
            C[i][j] = sum;
        }
    return C;
}

// Durand-Kerner on the exact characteristic polynomial.  The coefficients come
// from the same integer polynomial the exact path factors, so a rational root
// is found to rounding error and an irrational or complex root is found
// directly.
std::vector<std::complex<double>> charPolyRoots(const Poly& ch, bool* converged) {
    const int n = ch.deg();
    if (converged) *converged = false;
    if (n <= 0) {
        if (converged) *converged = true;
        return {};
    }
    const double lead = ch.c[n].toDouble();
    if (!std::isfinite(lead) || lead == 0.0) return {};
    std::vector<std::complex<double>> coeff(n + 1);
    double maxRoot = 0.0;
    for (int i = 0; i < n; ++i) {
        const double ci = ch.c[i].toDouble() / lead;
        if (!std::isfinite(ci)) return {};
        coeff[n - i] = std::complex<double>(ci, 0.0);
        // Fujiwara bound: |root| <= 2 max_i |c_i / c_n|^(1/(n-i)).
        maxRoot = std::max(maxRoot, std::pow(std::fabs(ci), 1.0 / (n - i)));
    }
    coeff[0] = {1.0, 0.0};
    const double radius = std::max(1.0, 2.0 * maxRoot);
    if (!std::isfinite(radius)) return {};
    // M_PI is a POSIX extension that MSVC does not define.
    const double pi = std::acos(-1.0);
    std::vector<std::complex<double>> roots(n);
    for (int k = 0; k < n; ++k)
        roots[k] = std::polar(radius, 2.0 * pi * k / n + 0.4);
    auto eval = [&](std::complex<double> z) {
        std::complex<double> sum = 0.0;
        for (const auto& c : coeff) sum = sum * z + c;
        return sum;
    };
    const double tol = 1e-12 * std::max(1.0, radius);
    bool ok = false;
    for (int iter = 0; iter < 5000; ++iter) {
        double maxDelta = 0.0;
        for (int k = 0; k < n; ++k) {
            std::complex<double> den = 1.0;
            for (int j = 0; j < n; ++j)
                if (j != k) den *= (roots[k] - roots[j]);
            if (std::abs(den) < 1e-300) continue;
            const std::complex<double> delta = eval(roots[k]) / den;
            if (!std::isfinite(delta.real()) || !std::isfinite(delta.imag()))
                return roots;
            roots[k] -= delta;
            maxDelta = std::max(maxDelta, std::abs(delta));
        }
        if (!std::isfinite(maxDelta)) return roots;
        if (maxDelta < tol) {
            ok = true;
            break;
        }
    }
    if (converged) *converged = ok;
    return roots;
}

int complexRref(CMat M, double tol, std::vector<int>& pivots, CMat& R) {
    const int rows = (int)M.size();
    const int cols = (int)M.front().size();
    pivots.clear();
    int rank = 0;
    for (int col = 0; col < cols && rank < rows; ++col) {
        int pivot = -1;
        double best = tol;
        for (int i = rank; i < rows; ++i)
            if (std::abs(M[i][col]) > best) {
                best = std::abs(M[i][col]);
                pivot = i;
            }
        if (pivot < 0) continue;
        std::swap(M[rank], M[pivot]);
        const std::complex<double> lead = M[rank][col];
        for (int j = col; j < cols; ++j) M[rank][j] /= lead;
        for (int i = 0; i < rows; ++i) {
            if (i == rank) continue;
            const std::complex<double> f = M[i][col];
            if (std::abs(f) < tol) continue;
            for (int j = col; j < cols; ++j) M[i][j] -= f * M[rank][j];
        }
        pivots.push_back(col);
        ++rank;
    }
    R = M;
    return rank;
}

bool complexInverse(CMat A, CMat& inv, double tol) {
    const int n = (int)A.size();
    CMat aug(n, std::vector<std::complex<double>>(2 * n, 0.0));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) aug[i][j] = A[i][j];
        aug[i][n + i] = 1.0;
    }
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        double best = tol;
        for (int i = col; i < n; ++i)
            if (std::abs(aug[i][col]) > best) {
                best = std::abs(aug[i][col]);
                pivot = i;
            }
        if (pivot < 0) return false;
        std::swap(aug[col], aug[pivot]);
        const std::complex<double> lead = aug[col][col];
        for (int j = 0; j < 2 * n; ++j) aug[col][j] /= lead;
        for (int i = 0; i < n; ++i) {
            if (i == col) continue;
            const std::complex<double> f = aug[i][col];
            if (std::abs(f) < tol) continue;
            for (int j = 0; j < 2 * n; ++j) aug[i][j] -= f * aug[col][j];
        }
    }
    inv.assign(n, std::vector<std::complex<double>>(n));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) inv[i][j] = aug[i][n + j];
    return true;
}

Diagonalization numericDiagonalize(const SMat& A, const Poly& ch) {
    Diagonalization out;
    const int n = (int)A.size();
    CMat C(n, std::vector<std::complex<double>>(n, 0.0));
    double matScale = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            bool ok = false;
            const double v = evalReal(A[i][j], {}, &ok);
            if (!ok || !std::isfinite(v)) {
                out.code = "linalg_numeric_required";
                return out;
            }
            C[i][j] = std::complex<double>(v, 0.0);
            matScale = std::max(matScale, std::fabs(v));
        }
    matScale = std::max(matScale, 1e-300);
    bool rootsConverged = false;
    const std::vector<std::complex<double>> roots =
        charPolyRoots(ch, &rootsConverged);
    if (!rootsConverged) {
        out.code = "linalg_eigenvalues_unavailable";
        return out;
    }
    std::vector<std::complex<double>> distinct;
    std::vector<std::complex<double>> sums;
    std::vector<int> multiplicity;
    for (const auto& root : roots) {
        bool found = false;
        for (size_t k = 0; k < distinct.size(); ++k) {
            const double tol =
                1e-6 * std::max({std::abs(root), std::abs(distinct[k]),
                                 1e-12 * matScale});
            if (std::abs(root - distinct[k]) <= tol) {
                ++multiplicity[k];
                sums[k] += root;
                distinct[k] = sums[k] / (double)multiplicity[k];
                found = true;
                break;
            }
        }
        if (!found) {
            distinct.push_back(root);
            sums.push_back(root);
            multiplicity.push_back(1);
        }
    }

    std::vector<std::vector<std::complex<double>>> columns;
    std::vector<std::complex<double>> values;
    const double rrefTol = 1e-9 * matScale;
    for (size_t k = 0; k < distinct.size(); ++k) {
        const std::complex<double> lambda = distinct[k];
        CMat B = C;
        for (int i = 0; i < n; ++i) B[i][i] -= lambda;
        std::vector<int> pivots;
        CMat R;
        const int rank = complexRref(B, rrefTol, pivots, R);
        const int nullity = n - rank;
        if (nullity < multiplicity[k]) {
            out.code = "linalg_not_diagonalizable";
            return out;
        }
        int added = 0;
        for (int freeCol = 0; freeCol < n && added < multiplicity[k];
             ++freeCol) {
            if (std::find(pivots.begin(), pivots.end(), freeCol) !=
                pivots.end())
                continue;
            std::vector<std::complex<double>> v(n, 0.0);
            v[freeCol] = 1.0;
            for (int i = 0; i < rank; ++i) v[pivots[i]] = -R[i][freeCol];
            double norm = 0.0;
            for (const auto& z : v) norm += std::norm(z);
            norm = std::sqrt(norm);
            if (norm < 1e-12) continue;
            for (auto& z : v) z /= norm;
            columns.push_back(v);
            values.push_back(lambda);
            ++added;
        }
        if (added < multiplicity[k]) {
            out.code = "linalg_not_diagonalizable";
            return out;
        }
    }
    if ((int)columns.size() != n) {
        out.code = "linalg_not_diagonalizable";
        return out;
    }

    CMat P(n, std::vector<std::complex<double>>(n, 0.0));
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) P[i][j] = columns[j][i];
    CMat D(n, std::vector<std::complex<double>>(n, 0.0));
    for (int i = 0; i < n; ++i) D[i][i] = values[i];
    CMat Pinv;
    if (!complexInverse(P, Pinv, 1e-10)) {
        out.code = "linalg_not_diagonalizable";
        return out;
    }
    const CMat AP = multiplyComplex(C, P);
    const CMat PD = multiplyComplex(P, D);
    double maxDiff = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            maxDiff = std::max(maxDiff, std::abs(AP[i][j] - PD[i][j]));
    if (!std::isfinite(maxDiff) || maxDiff > 1e-6 * matScale) {
        out.code = "linalg_not_diagonalizable";
        return out;
    }

    out.P.assign(n, std::vector<Ex>(n, Num(0)));
    out.D.assign(n, std::vector<Ex>(n, Num(0)));
    out.Pinv.assign(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            out.P[i][j] = complexToEx(P[i][j]);
            out.D[i][j] = complexToEx(D[i][j]);
            out.Pinv[i][j] = complexToEx(Pinv[i][j]);
        }
    out.eigenvalues.clear();
    out.complexEigen = false;
    for (const auto& z : values) {
        out.eigenvalues.push_back(complexToEx(z));
        if (std::fabs(z.imag()) > 1e-7 * matScale) out.complexEigen = true;
    }
    out.cP = P;
    out.cPinv = Pinv;
    out.cValues = values;
    out.numeric = true;
    out.verified = true;
    out.ok = true;
    return out;
}

Diagonalization diagonalizeMatrix(const SMat& A) {
    Diagonalization out;
    const int n = (int)A.size();
    for (const auto& row : A)
        for (const auto& e : row)
            if (hasSymbols(e)) {
                out.code = "linalg_numeric_required";
                return out;
            }

    const Ex lambda = Sym("lambda");
    SMat shifted(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            shifted[i][j] = (i == j)
                                ? simp(Add(lambda, Mul(Num(-1), A[i][j])))
                                : simp(Mul(Num(-1), A[i][j]));
    const Ex chEx = simp(determinantByCofactors(shifted));
    Poly ch;
    if (!toPoly(chEx, "lambda", ch) || ch.deg() < 1) {
        out.code = "linalg_numeric_required";
        return out;
    }
    std::vector<Factor> factors;
    // Factoring a 6x6 characteristic polynomial can overflow int64 on the way
    // to roots that are small; the numeric diagonalisation handles the matrix
    // either way, so a factorisation overflow is not an answer.
    bool factored = false;
    try {
        factored = factorPolynomial(ch, factors) && !factors.empty();
    } catch (const OverflowError&) {
        factored = false;
    }
    if (!factored) return numericDiagonalize(A, ch);

    std::vector<std::vector<Ex>> columns;
    std::vector<Ex> values;
    for (const Factor& f : factors) {
        if (f.p.deg() != 1) return numericDiagonalize(A, ch);
        const Rational root = (-f.p.c[0]) / f.p.c[1];
        SMat B(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                B[i][j] = (i == j)
                              ? simp(Add(A[i][j], Mul(Num(-1), Num(root))))
                              : A[i][j];
        const Rref g = rowReduce(B, false);
        const int rank = (int)g.pivots.size();
        const int nullity = n - rank;
        if (nullity < f.mult) {
            out.code = "linalg_not_diagonalizable";
            return out;
        }
        int added = 0;
        for (int freeCol = 0; freeCol < n && added < f.mult; ++freeCol) {
            if (std::find(g.pivots.begin(), g.pivots.end(), freeCol) !=
                g.pivots.end())
                continue;
            std::vector<Ex> v(n, Num(0));
            v[freeCol] = Num(1);
            for (int i = 0; i < rank; ++i)
                v[g.pivots[i]] = simp(Mul(Num(-1), g.m[i][freeCol]));
            columns.push_back(v);
            values.push_back(Num(root));
            ++added;
        }
        if (added < f.mult) {
            out.code = "linalg_not_diagonalizable";
            return out;
        }
    }
    if ((int)columns.size() != n) {
        out.code = "linalg_not_diagonalizable";
        return out;
    }

    out.P.assign(n, std::vector<Ex>(n, Num(0)));
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) out.P[i][j] = columns[j][i];
    out.D.assign(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i) out.D[i][i] = values[i];
    out.eigenvalues = values;

    const Inverse inv = inverseByGaussJordan(out.P, false);
    if (!inv.ok) {
        out.code = "linalg_not_diagonalizable";
        return out;
    }
    out.Pinv = inv.value;
    if (!matricesEqual(multiplyMatrices(A, out.P),
                       multiplyMatrices(out.P, out.D))) {
        out.code = "linalg_not_diagonalizable";
        return out;
    }
    out.ok = true;
    out.verified = true;
    return out;
}

std::string eigenvalueListText(const std::vector<Ex>& values) {
    std::string s;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) s += ",  ";
        s += "lambda_" + std::to_string(i + 1) + " = " + plain(values[i]);
    }
    return s;
}

Result linalgDiagonalize(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_diagonalize", "P");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if ((int)A.front().size() != (int)A.size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    const Diagonalization d = diagonalizeMatrix(A);
    if (!d.ok) {
        failCode(r, d.code);
        return r;
    }
    const int n = (int)A.size();

    const Ex lambda = Sym("lambda");
    SMat shifted(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            shifted[i][j] = (i == j)
                                ? simp(Add(lambda, Mul(Num(-1), A[i][j])))
                                : simp(Mul(Num(-1), A[i][j]));
    addStep(r, "step.title.build_the_characteristic_polynomial",
            Sym("det(lambda I - A) = " +
                plain(simp(determinantByCofactors(shifted)))),
            "step.note.the_characteristic_polynomial_is_det_lambda_i_minus_a");
    addStep(r, "step.title.find_the_eigenvalues",
            Sym(eigenvalueListText(d.eigenvalues)),
            "step.note.eigenvalues_are_the_roots_of_the_characteristic_polynomial");
    addStep(r, "step.title.find_the_eigenvectors",
            Sym("P = " + matText(d.P)),
            "step.note.eigenvectors_solve_a_minus_lambda_i_v_0");
    addStep(r, "step.title.build_the_diagonal_factorization",
            Sym("A = P D P^{-1},   D = " + matText(d.D)),
            "step.note.d_is_diagonal_with_the_eigenvalues_on_its_diagonal");

    addCheck(r, "check.matrix_equals_p_d_p_inverse",
             d.numeric ? d.verified
                       : matricesEqual(multiplyMatrices(A, d.P),
                                       multiplyMatrices(d.P, d.D)),
             "", "", "A P = P D");
    addCheck(r, "check.eigenvectors_are_independent",
             !d.Pinv.empty(), "", "", "det(P) != 0");

    r.solution = Sym("A = P D P^{-1},   P = " + matText(d.P) +
                     ",   D = " + matText(d.D));
    r.functions.push_back("P = " + matText(d.P));
    r.functions.push_back("D = " + matText(d.D));
    return r;
}

// ---------------------------------------------------------------- matrix power
Result linalgPower(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_power", "A");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if ((int)A.front().size() != (int)A.size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    int k = 0;
    try {
        k = std::stoi(req.text("power", "3"));
    } catch (...) {
        failCode(r, "linalg_bad_power");
        return r;
    }
    if (k < -12 || k > 12) {
        failCode(r, "linalg_bad_power");
        return r;
    }
    const int n = (int)A.size();
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   k = " + std::to_string(k)));

    SMat base = A;
    int exponent = k;
    if (k < 0) {
        const Inverse inv = inverseByGaussJordan(A, false);
        if (!inv.ok) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        base = inv.value;
        exponent = -k;
        if (inv.symbolic)
            r.assumptions.push_back("assumption.generic_symbolic_pivots");
        addStep(r, "step.title.invert_the_matrix",
                Sym("A^{-1} = " + matText(base)),
                "step.note.a_negative_power_uses_the_inverse");
    }

    SMat direct = identityMatrix(n);
    for (int step = 0; step < exponent; ++step) {
        direct = multiplyMatrices(direct, base);
        addStep(r, "step.title.multiply_the_matrix",
                Sym("A^" + std::to_string(step + 1) + " = " + matText(direct)),
                "step.note.repeated_multiplication_builds_the_power");
    }
    if (k < 0)
        addStep(r, "step.title.multiply_the_matrix",
                Sym("A^{-" + std::to_string(-k) + "} = " + matText(direct)),
                "step.note.a_negative_power_uses_the_inverse");

    const Diagonalization d = diagonalizeMatrix(A);
    if (d.ok) {
        std::vector<Ex> powered;
        if (d.numeric) {
            for (const auto& z : d.cValues)
                powered.push_back(complexToEx(std::pow(z, k)));
        } else {
            for (const auto& value : d.eigenvalues) {
                Ex p = Num(1);
                for (int i = 0; i < (k < 0 ? -k : k); ++i)
                    p = simp(Mul(p, value));
                if (k < 0) p = simp(Pow(p, Num(-1)));
                powered.push_back(p);
            }
        }
        SMat Dk(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i) Dk[i][i] = powered[i];
        // A numeric diagonalisation stores decimal P and P^{-1}; multiplying
        // them symbolically overflows on the decimal denominators.  The
        // displayed product comes from the complex factors instead, and the
        // exact integer product above stays the answer.
        SMat viaDiagonal;
        CMat V;
        if (d.numeric) {
            CMat Dc(n, std::vector<std::complex<double>>(n, 0.0));
            for (int i = 0; i < n; ++i)
                Dc[i][i] = std::pow(d.cValues[i], k);
            V = multiplyComplex(multiplyComplex(d.cP, Dc), d.cPinv);
            viaDiagonal.assign(n, std::vector<Ex>(n, Num(0)));
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j)
                    viaDiagonal[i][j] = approxEx(V[i][j].real());
        } else {
            viaDiagonal = multiplyMatrices(multiplyMatrices(d.P, Dk), d.Pinv);
        }
        addStep(r, "step.title.use_the_diagonalization",
                Sym("A^k = P D^k P^{-1},   D^k = " + matText(Dk)),
                "step.note.diagonalization_turns_the_power_into_a_diagonal_power");
        bool powerCheck = false;
        if (d.numeric) {
            // Complex eigenvalues make evalReal lose the imaginary part, so
            // compare the real diagonalisation in complex arithmetic.
            powerCheck = true;
            for (int i = 0; i < n && powerCheck; ++i)
                for (int j = 0; j < n && powerCheck; ++j) {
                    if (!std::isfinite(V[i][j].real()) ||
                        !std::isfinite(V[i][j].imag())) {
                        powerCheck = false;
                        break;
                    }
                    bool ok = false;
                    const double want = evalReal(direct[i][j], {}, &ok);
                    const double scale =
                        std::max({1.0, std::fabs(want),
                                  std::abs(V[i][j])});
                    if (!ok ||
                        std::fabs(V[i][j].real() - want) > 1e-6 * scale ||
                        std::fabs(V[i][j].imag()) > 1e-6 * scale)
                        powerCheck = false;
                }
        } else {
            powerCheck = matricesEqual(viaDiagonal, direct);
        }
        addCheck(r, "check.power_matches_direct_multiplication", powerCheck,
                 "", "", "P D^k P^{-1} = A^k");
    } else {
        addStep(r, "step.title.multiply_the_matrix",
                Sym("direct multiplication"),
                "step.note.direct_multiplication_is_used_when_the_matrix_is_not_diagonalizable");
    }

    r.solution = Sym("A^" + std::to_string(k) + " = " + matText(direct));
    r.functions.push_back("A^" + std::to_string(k) + " = " + matText(direct));
    return r;
}

bool containsImagUnit(const Ex& e) {
    if (!e) return false;
    if (e->isSym("i") || e->isSym("j")) return true;
    for (const Ex& a : e->args)
        if (containsImagUnit(a)) return true;
    return false;
}

// Constant complex coefficients are solved numerically.  The exact symbolic
// row reduction treats ``i`` as a free symbol and its rational expressions
// grow super-exponentially with the system size (a 5x5 system has tens of
// thousands of nested terms).  Numeric Gaussian elimination is exact to
// double precision here and keeps the diagnostic residual certificate.
Ex complexSolutionEx(const std::complex<double>& z) {
    const double mag = std::abs(z);
    const double eps = 1e-10 * std::max(1.0, mag);
    const double re = std::fabs(z.real()) <= eps ? 0.0 : z.real();
    const double im = std::fabs(z.imag()) <= eps ? 0.0 : z.imag();
    return complexToEx(std::complex<double>(re, im));
}

bool isNonIntegerNumber(const Ex& e) {
    return e && e->isNum() && !e->num.isInt();
}

// Returns true when the system has only numeric coefficients.  anyImag and
// anyNonInteger report whether it uses the imaginary unit or decimal/rational
// entries so the caller can decide between exact and numeric elimination.
bool numericComplexSystem(const SMat& A, const std::vector<Ex>& b,
                          std::vector<std::vector<std::complex<double>>>& Ac,
                          std::vector<std::complex<double>>& bc,
                          bool* anyImagOut, bool* anyNonIntegerOut) {
    bool anyImag = false;
    bool anyNonInteger = false;
    Ac.assign(A.size(), std::vector<std::complex<double>>(A.front().size()));
    for (size_t i = 0; i < A.size(); ++i) {
        for (size_t j = 0; j < A[i].size(); ++j) {
            anyImag = anyImag || containsImagUnit(A[i][j]);
            anyNonInteger = anyNonInteger || isNonIntegerNumber(A[i][j]);
            bool ok = false;
            const std::complex<double> z = evalComplex(A[i][j], {}, &ok);
            if (!ok || !std::isfinite(z.real()) || !std::isfinite(z.imag()))
                return false;
            Ac[i][j] = z;
        }
    }
    bc.assign(b.size(), std::complex<double>(0.0, 0.0));
    for (size_t i = 0; i < b.size(); ++i) {
        anyImag = anyImag || containsImagUnit(b[i]);
        anyNonInteger = anyNonInteger || isNonIntegerNumber(b[i]);
        bool ok = false;
        const std::complex<double> z = evalComplex(b[i], {}, &ok);
        if (!ok || !std::isfinite(z.real()) || !std::isfinite(z.imag()))
            return false;
        bc[i] = z;
    }
    if (anyImagOut) *anyImagOut = anyImag;
    if (anyNonIntegerOut) *anyNonIntegerOut = anyNonInteger;
    return true;
}

bool solveComplexSystemLinear(Result& r, const SMat& A,
                              const std::vector<Ex>& b,
                              bool allowReal = false) {
    std::vector<std::vector<std::complex<double>>> Ac;
    std::vector<std::complex<double>> bc;
    bool anyImag = false;
    bool anyNonInteger = false;
    if (!numericComplexSystem(A, b, Ac, bc, &anyImag, &anyNonInteger))
        return false;
    if (!anyImag) {
        const int rows = (int)A.size();
        const int cols = (int)A.front().size();
        if (!allowReal ||
            !(anyNonInteger && std::max(rows, cols) > 4))
            return false;
    }
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    CMat aug(m, std::vector<std::complex<double>>(n + 1, 0.0));
    double scale = 0.0;
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) {
            aug[i][j] = Ac[i][j];
            scale = std::max(scale, std::abs(Ac[i][j]));
        }
        aug[i][n] = bc[i];
        scale = std::max(scale, std::abs(bc[i]));
    }
    const double tol = 1e-12 * std::max(1.0, scale) * std::max(1, std::max(m, n));
    std::vector<int> pivots;
    CMat R;
    const int rank = complexRref(aug, tol, pivots, R);
    for (int p : pivots) {
        if (p == n) {
            addStep(r, "step.title.back_substitution",
                    Sym("0 = nonzero  (contradiction)"));
            failCode(r, "linear_system_inconsistent");
            return true;
        }
    }

    std::vector<int> freeCols;
    for (int c = 0; c < n; ++c)
        if (std::find(pivots.begin(), pivots.end(), c) == pivots.end())
            freeCols.push_back(c);

    std::vector<std::complex<double>> xc(n, std::complex<double>(0.0, 0.0));
    for (int i = 0; i < rank; ++i) xc[pivots[i]] = R[i][n];

    std::vector<Ex> x(n, Num(0));
    for (int i = 0; i < n; ++i) x[i] = complexSolutionEx(xc[i]);

    std::string back;
    for (int i = 0; i < rank; ++i) {
        if (!back.empty()) back += ",   ";
        back += "x_" + std::to_string(pivots[i] + 1) + " = " +
                toPlain(tidy(x[pivots[i]]));
    }
    if (back.empty()) back = "0 = 0  (every variable is free)";
    addStep(r, "step.title.back_substitution", Sym(back));

    if (!freeCols.empty()) {
        r.warnings.push_back("warning.linear_system_infinite_solutions");
        std::string freeText;
        for (size_t j = 0; j < freeCols.size(); ++j) {
            if (!freeText.empty()) freeText += ",   ";
            freeText += "x_" + std::to_string(freeCols[j] + 1) + " = t_" +
                        std::to_string(j + 1);
        }
        addStep(r, "step.title.free_variables", Sym(freeText),
                "step.note.free_variables_are_set_to_zero_for_the_particular_solution");
    }

    std::string general = "x = " + tupleText(x);
    for (size_t j = 0; j < freeCols.size(); ++j) {
        std::vector<Ex> v(n, Num(0));
        v[freeCols[j]] = Num(1);
        for (int i = 0; i < rank; ++i)
            v[pivots[i]] = complexSolutionEx(-R[i][freeCols[j]]);
        general += " + t_" + std::to_string(j + 1) + " " + vectorText(v);
    }
    r.solution = Sym(general);
    for (int i = 0; i < n; ++i)
        r.functions.push_back("x_" + std::to_string(i + 1) + " = " +
                              toPlain(tidy(x[i])));

    double worst = 0.0;
    double rhsScale = 1.0;
    for (int i = 0; i < m; ++i) {
        std::complex<double> sum(0.0, 0.0);
        for (int j = 0; j < n; ++j) sum += Ac[i][j] * xc[j];
        worst = std::max(worst, std::abs(sum - bc[i]));
        rhsScale = std::max(rhsScale, std::abs(bc[i]));
    }
    const bool satisfies = worst <= 1e-8 * (1.0 + rhsScale);
    addCheck(r, "check.linear_system_solution_satisfies_every_equation",
             satisfies, "", "", "max residual = " + numStr(worst, 3));
    addStep(r, "step.title.write_the_solution", r.solution);
    return true;
}

Result linalgSolve(const TopicRequest& req) {
    Result r;
    baseId(r, "linear_solve", "x");
    r.normalized = Sym("A x = b");

    const std::string method = req.text("method", "gauss");
    SMat A;
    std::vector<Ex> b;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, -1"), A, code, 8)) {
        failCode(r, "linear_system_bad_matrix");
        return r;
    }
    if (!parseVectorText(req.text("rhs", "5; 1"), b, code)) {
        failCode(r, "linear_system_bad_rhs");
        return r;
    }
    if (b.size() != A.size()) {
        failCode(r, "linear_system_size_mismatch");
        return r;
    }
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    if (method != "gauss" && method != "cramer") {
        failCode(r, "linalg_bad_method");
        return r;
    }

    addStep(r, "step.title.write_the_augmented_matrix",
            Sym("A = " + matText(A) + ",  b = " + vectorText(b)),
            "step.note.gaussian_elimination_keeps_the_solution_set");

    if (solveComplexSystemLinear(r, A, b, true)) return r;

    std::vector<Ex> x(n, Num(0));
    bool needGauss = true;
    std::vector<int> freeCols;

    if (method == "cramer" && m == n) {
        const Determinant d = determinantByElimination(A);
        addStep(r, "step.title.compute_the_determinant",
                Sym("det(A) = " + plain(d.value)));
        if (!isProvablyZero(d.value)) {
            needGauss = false;
            if (hasSymbols(d.value))
                r.assumptions.push_back("assumption.generic_symbolic_pivots");
            std::string rule;
            for (int i = 0; i < n; ++i) {
                SMat Ai = A;
                for (int row = 0; row < n; ++row) Ai[row][i] = b[row];
                const Ex di = determinantByElimination(Ai).value;
                x[i] = tidy(Mul(di, Pow(d.value, Num(-1))));
                addStep(r, "step.title.replace_column",
                        Sym("det(A_" + std::to_string(i + 1) + ") = " +
                            plain(di)));
                if (!rule.empty()) rule += ",   ";
                const std::string den =
                    hasSymbols(d.value) ? "(" + plain(d.value) + ")"
                                        : plain(d.value);
                rule += "x_" + std::to_string(i + 1) + " = " + plain(di) +
                        "/" + den + " = " + plain(x[i]);
            }
            addStep(r, "step.title.apply_cramers_rule", Sym(rule),
                    "step.note.cramers_rule_replaces_one_column_at_a_time");
        } else {
            // A zero determinant is not yet an answer: the system may be
            // inconsistent or underdetermined.  Row reduction decides.
            r.warnings.push_back("warning.singular_matrix");
        }
    }

    if (needGauss) {
        SMat aug(m, std::vector<Ex>(n + 1, Num(0)));
        for (int i = 0; i < m; ++i) {
            for (int j = 0; j < n; ++j) aug[i][j] = A[i][j];
            aug[i][n] = b[i];
        }
        const Rref g = rowReduce(aug, true);
        for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
        if (g.symbolic &&
            std::find(r.assumptions.begin(), r.assumptions.end(),
                      "assumption.generic_symbolic_pivots") ==
                r.assumptions.end())
            r.assumptions.push_back("assumption.generic_symbolic_pivots");

        int badRow = -1;
        for (int i = 0; i < m; ++i) {
            bool zeroCoeffs = true;
            for (int j = 0; j < n; ++j)
                if (!isProvablyZero(g.m[i][j])) zeroCoeffs = false;
            if (zeroCoeffs && !isProvablyZero(g.m[i][n])) badRow = i;
        }
        if (badRow >= 0) {
            addStep(r, "step.title.back_substitution",
                    Sym("0 = " + toPlain(simp(g.m[badRow][n])) +
                        "  (contradiction)"));
            failCode(r, "linear_system_inconsistent");
            return r;
        }

        const int rank = (int)g.pivots.size();
        freeCols.clear();
        for (int c = 0; c < n; ++c)
            if (std::find(g.pivots.begin(), g.pivots.end(), c) == g.pivots.end())
                freeCols.push_back(c);

        x.assign(n, Num(0));
        for (int i = 0; i < rank; ++i) x[g.pivots[i]] = g.m[i][n];

        std::string back;
        for (int i = 0; i < rank; ++i) {
            if (!back.empty()) back += ",   ";
            back += "x_" + std::to_string(g.pivots[i] + 1) + " = " +
                    toPlain(tidy(x[g.pivots[i]]));
        }
        if (back.empty()) back = "0 = 0  (every variable is free)";
        addStep(r, "step.title.back_substitution", Sym(back));

        if (!freeCols.empty()) {
            r.warnings.push_back("warning.linear_system_infinite_solutions");
            std::string freeText;
            for (size_t j = 0; j < freeCols.size(); ++j) {
                if (!freeText.empty()) freeText += ",   ";
                freeText += "x_" + std::to_string(freeCols[j] + 1) + " = t_" +
                            std::to_string(j + 1);
            }
            addStep(r, "step.title.free_variables", Sym(freeText),
                    "step.note.free_variables_are_set_to_zero_for_the_particular_solution");
        }

        // General solution: x_p + t_1 v_1 + ...
        std::string general = "x = " + tupleText(x);
        for (size_t j = 0; j < freeCols.size(); ++j) {
            std::vector<Ex> v(n, Num(0));
            v[freeCols[j]] = Num(1);
            for (int i = 0; i < rank; ++i)
                v[g.pivots[i]] = simp(Mul(Num(-1), g.m[i][freeCols[j]]));
            general += " + t_" + std::to_string(j + 1) + " " + vectorText(v);
        }
        r.solution = Sym(general);
    } else {
        r.solution = Sym("x = " + tupleText(x));
    }

    for (int i = 0; i < n; ++i)
        r.functions.push_back("x_" + std::to_string(i + 1) + " = " +
                              toPlain(tidy(x[i])));

    const std::vector<Ex> residual = multiplyMatrixVector(A, x);
    bool satisfies = true;
    double worst = 0.0;
    for (int i = 0; i < m; ++i) {
        const Ex diff = Add(residual[i], Mul(Num(-1), b[i]));
        if (!zeroEx(diff)) satisfies = false;
        bool ok = false;
        const double v = evalReal(diff, {}, &ok);
        if (ok && std::isfinite(v)) worst = std::max(worst, std::fabs(v));
    }
    addCheck(r, "check.linear_system_solution_satisfies_every_equation",
             satisfies, "", "", "max residual = " + numStr(worst, 3));

    addStep(r, "step.title.write_the_solution", r.solution);
    return r;
}

// ---------------------------------------------------------------- extensions
// The routines below continue the workbench through the rest of Strang's
// syllabus: orthogonal complements, graphs and incidence matrices, the DFT,
// similarity, matrix exponentials, positive definite matrices, the SVD, norms
// and conditioning, iterative eigenvalues and solvers, linear programming and
// matrix games.  Symbolic inputs stay exact where the algorithm allows it;
// every numerical routine reports its approximation and carries a residual
// certificate.
Ex approxEx(double v) {
    if (std::isnan(v)) return Sym("nan");
    if (!std::isfinite(v)) return Sym(v < 0 ? "-inf" : "inf");
    if (v == 0.0) return Num(0);
    if (std::fabs(v) >= 9.0e18) return Sym(numStr(v, 8, std::fabs(v)));
    const Rational q = Rational::fromDouble(v, 10000);
    if (q.d != 0 &&
        std::fabs(q.toDouble() - v) <= 1e-9 * std::fabs(v)) {
        return Num(q);
    }
    // Keep the value numeric (a rational under a decimal display wrapper) so
    // evalReal can still use it; a bare symbol would read as an unknown.
    return Fn("decimal", {Num(Rational::fromDouble(v)), Num(8)});
}

SMat approxMatrix(const std::vector<std::vector<double>>& A) {
    const int cols = A.empty() ? 0 : (int)A.front().size();
    SMat out(A.size(), std::vector<Ex>(cols, Num(0)));
    for (size_t i = 0; i < A.size(); ++i)
        for (int j = 0; j < cols; ++j) out[i][j] = approxEx(A[i][j]);
    return out;
}

std::string complexText(double re, double im, int digits) {
    const double mag = std::max(std::fabs(re), std::fabs(im));
    const double zeroTol = 1e-10 * mag;
    if (std::fabs(im) <= zeroTol) return numStr(re, digits, mag);
    if (std::fabs(re) <= zeroTol) return numStr(im, digits, mag) + "i";
    return numStr(re, digits, mag) + (im < 0 ? " - " : " + ") +
           numStr(std::fabs(im), digits, mag) + "i";
}

bool symmetricMatrix(const SMat& A) {
    if (A.empty() || A.size() != A.front().size()) return false;
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = i + 1; j < A.size(); ++j)
            if (!zeroEx(Add(A[i][j], Mul(Num(-1), A[j][i])))) return false;
    return true;
}

std::string trimText(const std::string& raw) {
    size_t a = 0, b = raw.size();
    while (a < b && std::isspace((unsigned char)raw[a])) ++a;
    while (b > a && std::isspace((unsigned char)raw[b - 1])) --b;
    return raw.substr(a, b - a);
}

std::vector<std::vector<Ex>> nullBasisFrom(const Rref& g, int cols) {
    const int rank = (int)g.pivots.size();
    std::vector<std::vector<Ex>> basis;
    for (int f = 0; f < cols; ++f) {
        if (std::find(g.pivots.begin(), g.pivots.end(), f) != g.pivots.end())
            continue;
        std::vector<Ex> v(cols, Num(0));
        v[f] = Num(1);
        for (int i = 0; i < rank; ++i)
            v[g.pivots[i]] = simp(Mul(Num(-1), g.m[i][f]));
        basis.push_back(std::move(v));
    }
    return basis;
}

std::string basisTupleText(const std::vector<std::vector<Ex>>& basis) {
    if (basis.empty()) return "{0}";
    std::string s = "{";
    for (size_t i = 0; i < basis.size(); ++i) {
        if (i) s += ",  ";
        s += "v_" + std::to_string(i + 1) + " = " + tupleText(basis[i]);
    }
    return s + "}";
}

bool closeMatrix(const std::vector<std::vector<double>>& A,
                 const std::vector<std::vector<double>>& B,
                 double tol) {
    if (A.size() != B.size()) return false;
    for (size_t i = 0; i < A.size(); ++i) {
        if (A[i].size() != B[i].size()) return false;
        for (size_t j = 0; j < A[i].size(); ++j)
            if (std::fabs(A[i][j] - B[i][j]) > tol) return false;
    }
    return true;
}

// Symmetric Jacobi eigenvalue iteration.  It is short, backward stable and
// needs no external library, which matters for the Android build.
bool jacobiEigen(std::vector<std::vector<double>> A,
                 std::vector<double>& values,
                 std::vector<std::vector<double>>& vectors,
                 int maxSweeps) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) return false;
    double scale = 0.0;
    for (const auto& row : A)
        for (double v : row) scale = std::max(scale, std::fabs(v));
    const double ref = std::max(1e-300, scale);
    vectors.assign(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) vectors[i][i] = 1.0;
    for (int sweep = 0; sweep < maxSweeps; ++sweep) {
        double off = 0.0;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) off += A[i][j] * A[i][j];
        if (off <= 1e-26 * ref * ref) break;
        for (int p = 0; p < n; ++p) {
            for (int q = p + 1; q < n; ++q) {
                if (std::fabs(A[p][q]) <= 1e-15 * ref) continue;
                const double theta =
                    (A[q][q] - A[p][p]) / (2.0 * A[p][q]);
                const double sign = theta >= 0.0 ? 1.0 : -1.0;
                const double t = sign /
                                 (std::fabs(theta) +
                                  std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0);
                const double s = t * c;
                for (int k = 0; k < n; ++k) {
                    const double akp = A[k][p], akq = A[k][q];
                    A[k][p] = c * akp - s * akq;
                    A[k][q] = s * akp + c * akq;
                }
                for (int k = 0; k < n; ++k) {
                    const double apk = A[p][k], aqk = A[q][k];
                    A[p][k] = c * apk - s * aqk;
                    A[q][k] = s * apk + c * aqk;
                }
                for (int k = 0; k < n; ++k) {
                    const double vkp = vectors[k][p], vkq = vectors[k][q];
                    vectors[k][p] = c * vkp - s * vkq;
                    vectors[k][q] = s * vkp + c * vkq;
                }
            }
        }
    }
    values.resize(n);
    for (int i = 0; i < n; ++i) values[i] = A[i][i];
    // Sort the pairs by descending eigenvalue so the output is deterministic.
    for (int i = 0; i < n; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j)
            if (values[j] > values[best]) best = j;
        if (best != i) {
            std::swap(values[i], values[best]);
            for (int k = 0; k < n; ++k)
                std::swap(vectors[k][i], vectors[k][best]);
        }
    }
    return true;
}

std::vector<std::vector<double>> multiplyNumeric(
    const std::vector<std::vector<double>>& A,
    const std::vector<std::vector<double>>& B) {
    if (A.empty() || B.empty()) return {};
    const int m = (int)A.size(), n = (int)B.front().size(), k = (int)B.size();
    std::vector<std::vector<double>> C(m, std::vector<double>(n, 0.0));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (int p = 0; p < k; ++p) s += A[i][p] * B[p][j];
            C[i][j] = s;
        }
    return C;
}

std::vector<std::vector<double>> transposeNumeric(
    const std::vector<std::vector<double>>& A) {
    if (A.empty()) return {};
    const int m = (int)A.size(), n = (int)A.front().size();
    std::vector<std::vector<double>> T(n, std::vector<double>(m, 0.0));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) T[j][i] = A[i][j];
    return T;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
