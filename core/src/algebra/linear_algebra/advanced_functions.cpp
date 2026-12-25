// infinit — advanced linear algebra: regularization, matrix equations and functions.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_adv {

namespace {

CMat multiplyQuad(const CMat& A, const CMat& X, const CMat& B) {
    return multiplyC(multiplyC(A, X), B);
}

} // namespace

bool tikhonovSolve(const CMat& A, const CVec& b, double lambda, CVec& x,
                   std::string* code) {
    if (!std::isfinite(lambda) || lambda < 0.0) {
        if (code) *code = "linalg_entry_invalid";
        return false;
    }
    if (A.empty() || A.front().empty() || (int)b.size() != (int)A.size()) {
        if (code) *code = "linalg_dimension_mismatch";
        return false;
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    for (const C& z : b)
        if (!detail::finiteC(z)) {
            if (code) *code = "linalg_numeric_required";
            return false;
        }
    const ComplexSvd svd = complexSvd(A);
    if (!svd.ok) {
        if (code) *code = svd.code;
        return false;
    }
    const int m = (int)A.size(), n = (int)A.front().size();
    const int k = std::min(m, n);
    x.assign(n, C(0.0, 0.0));
    const double lam2 = lambda * lambda;
    for (int i = 0; i < k; ++i) {
        const double s = svd.sv[i].real();
        const double denom = s * s + lam2;
        if (denom <= 0.0 || !std::isfinite(denom)) continue;
        C dot(0.0, 0.0);
        for (int r = 0; r < m; ++r) dot += std::conj(svd.U[r][i]) * b[r];
        const C coeff = C(s / denom, 0.0) * dot;
        for (int j = 0; j < n; ++j) x[j] += coeff * svd.V[j][i];
    }
    if (!detail::finiteV(x)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool tsvdSolve(const CMat& A, const CVec& b, double relTol, CVec& x, int& rank,
               std::string* code) {
    if (!std::isfinite(relTol) || relTol < 0.0) {
        if (code) *code = "linalg_entry_invalid";
        return false;
    }
    if (A.empty() || A.front().empty() || (int)b.size() != (int)A.size()) {
        if (code) *code = "linalg_dimension_mismatch";
        return false;
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    for (const C& z : b)
        if (!detail::finiteC(z)) {
            if (code) *code = "linalg_numeric_required";
            return false;
        }
    const ComplexSvd svd = complexSvd(A);
    if (!svd.ok) {
        if (code) *code = svd.code;
        return false;
    }
    const int m = (int)A.size(), n = (int)A.front().size();
    const int k = std::min(m, n);
    x.assign(n, C(0.0, 0.0));
    rank = 0;
    if (svd.sv.empty() || svd.sv[0].real() <= 0.0) {
        if (code) code->clear();
        return true;
    }
    const double maxSv = svd.sv[0].real();
    const double effTol = relTol > 0.0
                              ? relTol
                              : 64.0 * detail::kEps * std::max(m, n);
    const double cut = effTol * maxSv;
    for (int i = 0; i < k; ++i) {
        const double s = svd.sv[i].real();
        if (s <= cut || s <= 0.0) continue;
        C dot(0.0, 0.0);
        for (int r = 0; r < m; ++r) dot += std::conj(svd.U[r][i]) * b[r];
        const C coeff = dot / C(s, 0.0);
        for (int j = 0; j < n; ++j) x[j] += coeff * svd.V[j][i];
        ++rank;
    }
    if (!detail::finiteV(x)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool solveSylvester(const CMat& A, const CMat& B, const CMat& Rhs, CMat& X,
                    std::string* code) {
    const int m = (int)A.size();
    const int n = (int)B.size();
    if (m == 0 || n == 0 || (int)A.front().size() != m ||
        (int)B.front().size() != n || (int)Rhs.size() != m ||
        (int)Rhs.front().size() != n) {
        if (code) *code = "linalg_dimension_mismatch";
        return false;
    }
    if (!allFinite(A) || !allFinite(B) || !allFinite(Rhs)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    CMat Qa, Ta, Qb, Tb;
    std::string scode;
    if (!complexSchur(A, Qa, Ta, &scode)) {
        if (code) *code = scode;
        return false;
    }
    if (!complexSchur(B, Qb, Tb, &scode)) {
        if (code) *code = scode;
        return false;
    }
    const CMat Cp = multiplyQuad(adjoint(Qa), Rhs, Qb);
    CMat Y(m, std::vector<C>(n, C(0.0, 0.0)));
    const double scale = std::max({1e-300, maxAbs(Ta), maxAbs(Tb)});
    const double denTol = detail::scaledTol(scale, std::max(m, n), 256.0);
    for (int j = 0; j < n; ++j) {
        for (int i = m - 1; i >= 0; --i) {
            C rhs = Cp[i][j];
            for (int k = i + 1; k < m; ++k) rhs -= Ta[i][k] * Y[k][j];
            for (int l = 0; l < j; ++l) rhs -= Y[i][l] * Tb[l][j];
            const C den = Ta[i][i] + Tb[j][j];
            if (!detail::finiteC(den) || std::abs(den) <= denTol) {
                if (code) *code = "linalg_sylvester_singular";
                return false;
            }
            Y[i][j] = rhs / den;
            if (!detail::finiteC(Y[i][j])) {
                if (code) *code = "linalg_sylvester_singular";
                return false;
            }
        }
    }
    X = multiplyQuad(Qa, Y, adjoint(Qb));
    if (!allFinite(X)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool solveDiscreteLyapunov(const CMat& A, const CMat& Q, CMat& X,
                           std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n || (int)Q.size() != n ||
        (int)Q.front().size() != n) {
        if (code) *code = "linalg_dimension_mismatch";
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    for (const auto& row : Q) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A) || !allFinite(Q)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    if (!isHermitian(Q)) {
        if (code) *code = "linalg_not_hermitian";
        return false;
    }
    // Row-major vectorization: vec(A X A^H) = (A ⊗ conj(A)) vec(X).
    const int d = n * n;
    CMat K(d, std::vector<C>(d, C(0.0, 0.0)));
    CMat B(d, std::vector<C>(1, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            const int row = i * n + j;
            B[row][0] = -Q[i][j];
            for (int k = 0; k < n; ++k) {
                for (int l = 0; l < n; ++l) {
                    const int col = k * n + l;
                    K[row][col] = A[i][k] * std::conj(A[j][l]);
                    if (i == k && j == l) K[row][col] -= C(1.0, 0.0);
                }
            }
        }
    }
    CMat sol;
    double gres = 0.0;
    if (!detail::gaussJordanSolve(K, B, sol, &gres)) {
        if (code) *code = "linalg_lyapunov_singular";
        return false;
    }
    if ((int)sol.size() != d || sol.empty() || sol.front().empty()) {
        if (code) *code = "linalg_lyapunov_singular";
        return false;
    }
    X.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) X[i][j] = sol[i * n + j][0];
    // The unique solution for Hermitian Q is Hermitian; remove rounding
    // asymmetry before reporting the certificate.
    for (int i = 0; i < n; ++i) {
        for (int j = i; j < n; ++j) {
            const C avg = (X[i][j] + std::conj(X[j][i])) * 0.5;
            X[i][j] = avg;
            X[j][i] = std::conj(avg);
        }
    }
    if (!allFinite(X)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool solveRiccatiCare(const CMat& A, const CMat& B, const CMat& Q,
                      const CMat& R, CMat& X, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n || (int)B.size() != n ||
        (int)B.front().size() != n || (int)Q.size() != n ||
        (int)Q.front().size() != n || (int)R.size() != n ||
        (int)R.front().size() != n) {
        if (code) *code = "linalg_dimension_mismatch";
        return false;
    }
    if (!allFinite(A) || !allFinite(B) || !allFinite(Q) || !allFinite(R)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    if (!isHermitian(R) || !isHermitian(Q)) {
        if (code) *code = "linalg_not_hermitian";
        return false;
    }
    CMat Rinv;
    double invRes = 0.0;
    if (!detail::complexInverseGj(R, Rinv, &invRes)) {
        if (code) *code = "linalg_singular_matrix";
        return false;
    }
    const CMat G = multiplyQuad(B, Rinv, adjoint(B));
    const CMat H = [&] {
        CMat M(2 * n, std::vector<C>(2 * n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                M[i][j] = A[i][j];
                M[i][n + j] = -G[i][j];
                M[n + i][j] = -Q[i][j];
                M[n + i][n + j] = -std::conj(A[j][i]);
            }
        return M;
    }();
    CMat Qh, T;
    std::string scode;
    if (!complexSchur(H, Qh, T, &scode)) {
        if (code) *code = scode;
        return false;
    }
    CVec vals;
    CMat vecs;
    if (!detail::triangularEigenvectors(T, Qh, vals, vecs)) {
        if (code) *code = "linalg_riccati_not_converged";
        return false;
    }
    const int dim = 2 * n;
    const double eigScale = std::max(1e-300, [&] {
        double s = 0.0;
        for (const C& z : vals) s = std::max(s, std::abs(z));
        return s;
    }());
    const double stableTol = 64.0 * detail::kEps * eigScale * dim;
    std::vector<int> stable;
    for (int i = 0; i < dim; ++i)
        if (vals[i].real() < -stableTol) stable.push_back(i);
    if ((int)stable.size() != n) {
        if (code) *code = "linalg_riccati_no_stable_subspace";
        return false;
    }
    CMat Z1(n, std::vector<C>(n, C(0.0, 0.0)));
    CMat Z2(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int col = 0; col < n; ++col) {
        const int src = stable[col];
        for (int i = 0; i < n; ++i) {
            Z1[i][col] = vecs[i][src];
            Z2[i][col] = vecs[n + i][src];
        }
    }
    CMat Z1inv;
    double zres = 0.0;
    if (!detail::complexInverseGj(Z1, Z1inv, &zres)) {
        if (code) *code = "linalg_riccati_no_stable_subspace";
        return false;
    }
    X = multiplyC(Z2, Z1inv);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            const C avg = (X[i][j] + std::conj(X[j][i])) * 0.5;
            X[i][j] = avg;
            X[j][i] = std::conj(avg);
        }
    if (!allFinite(X)) {
        if (code) *code = "linalg_riccati_not_converged";
        return false;
    }
    if (code) code->clear();
    return true;
}

namespace detail {

bool upperTriangularSqrt(const CMat& T, CMat& S, std::string& code) {
    const int n = (int)T.size();
    if (n == 0 || (int)T.front().size() != n) {
        code = "linalg_not_square";
        return false;
    }
    const double scale = std::max(kTiny, maxAbs(T));
    const double branchTol = 1e-10 * scale * std::max(1, n);
    const double zeroTol = scaledTol(scale, n, 256.0);
    S.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) {
        const C lambda = T[i][i];
        if (std::abs(lambda) <= zeroTol ||
            (lambda.real() < 0.0 &&
             std::fabs(lambda.imag()) <= branchTol)) {
            code = "linalg_matrix_sqrt_branch_cut";
            return false;
        }
        S[i][i] = std::sqrt(lambda);
    }
    for (int d = 1; d < n; ++d) {
        for (int i = 0; i + d < n; ++i) {
            const int j = i + d;
            C sum(0.0, 0.0);
            for (int k = i + 1; k < j; ++k) sum += S[i][k] * S[k][j];
            const C den = S[i][i] + S[j][j];
            if (std::abs(den) <= 1e-14 * scale) {
                code = "linalg_matrix_sqrt_unavailable";
                return false;
            }
            S[i][j] = (T[i][j] - sum) / den;
            if (!finiteC(S[i][j])) {
                code = "linalg_matrix_sqrt_unavailable";
                return false;
            }
        }
    }
    code.clear();
    return true;
}

bool upperTriangularLog(const CMat& T, CMat& L, std::string* codeOut) {
    const int n = (int)T.size();
    if (n == 0 || (int)T.front().size() != n) {
        if (codeOut) *codeOut = "linalg_not_square";
        return false;
    }
    const double scale = std::max(kTiny, maxAbs(T));
    const double branchTol = 1e-10 * scale * std::max(1, n);
    const double zeroTol = scaledTol(scale, n, 256.0);
    for (int i = 0; i < n; ++i) {
        const C lambda = T[i][i];
        if (std::abs(lambda) <= zeroTol) {
            if (codeOut) *codeOut = "linalg_matrix_log_domain";
            return false;
        }
        if (lambda.real() < 0.0 && std::fabs(lambda.imag()) <= branchTol) {
            if (codeOut) *codeOut = "linalg_matrix_log_branch_cut";
            return false;
        }
    }
    CMat X = T;
    int squarings = 0;
    while (squarings < 80) {
        const CMat I = identityC(n);
        const double diff = frobeniusNorm(subtractC(X, I));
        if (diff <= 0.12 * std::sqrt((double)n)) break;
        CMat S;
        std::string scode;
        if (!upperTriangularSqrt(X, S, scode)) {
            if (codeOut) *codeOut = scode;
            return false;
        }
        X = std::move(S);
        ++squarings;
    }
    const CMat I = identityC(n);
    const CMat XpI = detail::addC(X, I);
    const CMat XmI = subtractC(X, I);
    CMat invXpI;
    if (!complexInverseGj(XpI, invXpI)) {
        if (codeOut) *codeOut = "linalg_matrix_log_unavailable";
        return false;
    }
    const CMat Y = multiplyC(XmI, invXpI);
    CMat Y2 = multiplyC(Y, Y);
    CMat term = Y;
    CMat logX = Y;
    const double yScale = std::max(1e-300, frobeniusNorm(Y));
    for (int k = 1; k <= 100; ++k) {
        term = multiplyC(term, Y2);
        const double coeff = 1.0 / (2.0 * k + 1.0);
        CMat scaled = term;
        for (auto& row : scaled)
            for (C& z : row) z *= coeff;
        logX = detail::addC(logX, scaled);
        if (frobeniusNorm(term) * coeff <= 8.0 * kEps * yScale) break;
    }
    const double factor = std::ldexp(1.0, squarings);
    L = logX;
    for (auto& row : L)
        for (C& z : row) z *= 2.0 * factor;
    if (!allFinite(L)) {
        if (codeOut) *codeOut = "linalg_matrix_log_unavailable";
        return false;
    }
    if (codeOut) codeOut->clear();
    return true;
}

} // namespace detail

bool matrixSqrt(const CMat& A, CMat& S, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    if (maxAbs(A) == 0.0) {
        S.assign(n, std::vector<C>(n, C(0.0, 0.0)));
        if (code) code->clear();
        return true;
    }
    CMat Q, T;
    std::string scode;
    if (!complexSchur(A, Q, T, &scode)) {
        if (code) *code = scode;
        return false;
    }
    CMat Shat;
    if (!detail::upperTriangularSqrt(T, Shat, scode)) {
        if (code) *code = scode;
        return false;
    }
    S = multiplyQuad(Q, Shat, adjoint(Q));
    if (!allFinite(S)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool matrixLog(const CMat& A, CMat& L, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    CMat Q, T;
    std::string scode;
    if (!complexSchur(A, Q, T, &scode)) {
        if (code) *code = scode;
        return false;
    }
    CMat Lhat;
    if (!detail::upperTriangularLog(T, Lhat, &scode)) {
        if (code) *code = scode;
        return false;
    }
    L = multiplyQuad(Q, Lhat, adjoint(Q));
    if (!allFinite(L)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool matrixSin(const CMat& A, CMat& S, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    const double scale = std::max(detail::kTiny, maxAbs(A));
    const double tol = 1e-14 * scale;
    bool diagonal = true;
    for (int i = 0; i < n && diagonal; ++i)
        for (int j = 0; j < n; ++j)
            if (i != j && std::abs(A[i][j]) > tol) {
                diagonal = false;
                break;
            }
    if (diagonal) {
        S.assign(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) S[i][i] = std::sin(A[i][i]);
        if (!allFinite(S)) {
            if (code) *code = "linalg_unavailable";
            return false;
        }
        if (code) code->clear();
        return true;
    }
    const CMat iA = detail::scaleC(A, C(0.0, 1.0));
    CMat Ep, Em;
    std::string ios;
    if (!detail::matrixExp(iA, Ep, &ios) ||
        !detail::matrixExp(detail::scaleC(A, C(0.0, -1.0)), Em, &ios)) {
        if (code) *code = ios.empty() ? "linalg_matrix_exp_overflow" : ios;
        return false;
    }
    const CMat diff = detail::addC(Ep, detail::scaleC(Em, C(-1.0, 0.0)));
    S = detail::scaleC(diff, C(0.0, -0.5));
    if (!allFinite(S)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

bool matrixCos(const CMat& A, CMat& out, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    const double scale = std::max(detail::kTiny, maxAbs(A));
    const double tol = 1e-14 * scale;
    bool diagonal = true;
    for (int i = 0; i < n && diagonal; ++i)
        for (int j = 0; j < n; ++j)
            if (i != j && std::abs(A[i][j]) > tol) {
                diagonal = false;
                break;
            }
    if (diagonal) {
        out.assign(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) out[i][i] = std::cos(A[i][i]);
        if (!allFinite(out)) {
            if (code) *code = "linalg_unavailable";
            return false;
        }
        if (code) code->clear();
        return true;
    }
    const CMat iA = detail::scaleC(A, C(0.0, 1.0));
    CMat Ep, Em;
    std::string ios;
    if (!detail::matrixExp(iA, Ep, &ios) ||
        !detail::matrixExp(detail::scaleC(A, C(0.0, -1.0)), Em, &ios)) {
        if (code) *code = ios.empty() ? "linalg_matrix_exp_overflow" : ios;
        return false;
    }
    out = detail::scaleC(detail::addC(Ep, Em), C(0.5, 0.0));
    if (!allFinite(out)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

} // namespace linalg_adv
} // namespace ode
