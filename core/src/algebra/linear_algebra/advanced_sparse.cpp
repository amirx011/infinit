// infinit — advanced linear algebra: Bunch-Kaufman LDLT, Krylov and randomized SVD.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_adv {

namespace {

CVec matVecC(const CMat& A, const CVec& x) {
    CVec y(A.size(), C(0.0, 0.0));
    for (size_t i = 0; i < A.size(); ++i) {
        C s(0.0, 0.0);
        for (size_t j = 0; j < A[i].size() && j < x.size(); ++j)
            s += A[i][j] * x[j];
        y[i] = s;
    }
    return y;
}

double normC(const CVec& v) {
    double s = 0.0;
    for (const C& z : v) s += std::norm(z);
    return std::sqrt(s);
}

CVec unitStart(int n) {
    CVec q(n, C(0.0, 0.0));
    if (n > 0) q[0] = C(1.0, 0.0);
    return q;
}

} // namespace

namespace detail {

bool triangularEigenvectors(const CMat& T, const CMat& Qbase, CVec& values,
                            CMat& vectors) {
    const int n = (int)T.size();
    if (n == 0 || (int)T.front().size() != n) return false;
    CMat Y(n, std::vector<C>(n, C(0.0, 0.0)));
    values.assign(n, C(0.0, 0.0));
    const double scale = std::max(detail::kTiny, maxAbs(T));
    const double tol = 64.0 * kEps * scale * std::max(1, n);
    for (int col = 0; col < n; ++col) {
        const C lambda = T[col][col];
        values[col] = lambda;
        CVec y(n, C(0.0, 0.0));
        y[col] = C(1.0, 0.0);
        for (int j = col - 1; j >= 0; --j) {
            C sum(0.0, 0.0);
            for (int l = j + 1; l <= col; ++l) sum += T[j][l] * y[l];
            const C den = T[j][j] - lambda;
            if (std::abs(den) <= tol) {
                // Repeated eigenvalue: the smallest-norm continuation keeps
                // the computed vector finite; true defective blocks are
                // handled by the Jordan decomposition instead.
                y[j] = C(0.0, 0.0);
            } else {
                y[j] = -sum / den;
            }
        }
        double ny = 0.0;
        for (const C& z : y) ny += std::norm(z);
        ny = std::sqrt(ny);
        if (ny <= 0.0 || !std::isfinite(ny)) return false;
        for (int i = 0; i < n; ++i) Y[i][col] = y[i] / ny;
    }
    const CMat Qm = Qbase.empty() ? identityC(n) : Qbase;
    vectors = multiplyC(Qm, Y);
    for (const auto& row : vectors)
        for (const C& z : row)
            if (!finiteC(z)) return false;
    return true;
}

CMat addC(const CMat& A, const CMat& B) {
    if (A.size() != B.size()) return {};
    CMat C = A;
    for (size_t i = 0; i < A.size(); ++i) {
        if (A[i].size() != B[i].size()) return {};
        for (size_t j = 0; j < A[i].size(); ++j) C[i][j] += B[i][j];
    }
    return C;
}

bool matrixExp(const CMat& A, CMat& E, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    double norm = 0.0;
    for (const auto& row : A)
        for (const C& z : row) norm = std::max(norm, std::abs(z));
    int s = 0;
    double scaled = n * norm;
    while (scaled > 0.5 && s < 60) {
        scaled *= 0.5;
        ++s;
    }
    const double factor = std::ldexp(1.0, -s);
    CMat B = A;
    for (auto& row : B)
        for (C& z : row) z *= factor;
    CMat term = identityC(n);
    CMat sum = term;
    for (int k = 1; k <= 80; ++k) {
        term = multiplyC(term, B);
        for (auto& row : term)
            for (C& z : row) z /= (double)k;
        sum = addC(sum, term);
        double tn = 0.0;
        for (const auto& row : term)
            for (const C& z : row) tn += std::norm(z);
        tn = std::sqrt(tn);
        if (tn <= 8.0 * kEps * std::max(1.0, (double)n))
            break;
    }
    E = sum;
    for (int i = 0; i < s; ++i) E = multiplyC(E, E);
    if (!allFinite(E)) {
        if (code) *code = "linalg_matrix_exp_overflow";
        return false;
    }
    if (code) code->clear();
    return true;
}

} // namespace detail

bool ldltBunchKaufman(const DMat& A, DMat& L, DMat& D, DMat& P,
                      std::string* code) {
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
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!std::isfinite(A[i][j])) {
                if (code) *code = "linalg_numeric_required";
                return false;
            }
            if (std::fabs(A[i][j] - A[j][i]) >
                1e-8 * std::max({detail::kTiny, std::fabs(A[i][j]),
                                 std::fabs(A[j][i])})) {
                if (code) *code = "linalg_not_symmetric";
                return false;
            }
        }
    }
    DMat W = A;
    L.assign(n, DVec(n, 0.0));
    D.assign(n, DVec(n, 0.0));
    std::vector<int> perm(n);
    for (int i = 0; i < n; ++i) perm[i] = i;
    const double alpha = (1.0 + std::sqrt(17.0)) / 8.0;
    double scale = 0.0;
    for (const auto& row : A)
        for (double v : row) scale = std::max(scale, std::fabs(v));
    scale = std::max(scale, detail::kTiny);
    const double tol = detail::scaledTol(scale, n, 64.0);
    auto swapSym = [&](int a, int b, int k) {
        if (a == b) return;
        std::swap(W[a], W[b]);
        for (int r = 0; r < n; ++r) std::swap(W[r][a], W[r][b]);
        for (int c = 0; c < k; ++c) std::swap(L[a][c], L[b][c]);
        std::swap(perm[a], perm[b]);
    };
    int k = 0;
    while (k < n) {
        const int active = n - k;
        if (active == 1) {
            const double d = W[k][k];
            if (std::fabs(d) <= tol) {
                if (code) *code = "linalg_singular_matrix";
                return false;
            }
            L[k][k] = 1.0;
            D[k][k] = d;
            ++k;
            break;
        }
        // Bunch-Kaufman pivot search on column k.
        int r = k;
        double lambda = 0.0;
        for (int i = k + 1; i < n; ++i) {
            const double a = std::fabs(W[i][k]);
            if (a > lambda) {
                lambda = a;
                r = i;
            }
        }
        const double absakk = std::fabs(W[k][k]);
        bool oneByOne = false;
        if (absakk >= alpha * lambda) {
            oneByOne = true;
        } else if (lambda <= tol) {
            oneByOne = true;
        } else {
            double rowMax = 0.0;
            for (int j = k; j < n; ++j)
                rowMax = std::max(rowMax, std::fabs(W[r][j]));
            if (absakk * rowMax >= alpha * lambda * lambda) {
                oneByOne = true;
            } else if (std::fabs(W[r][r]) >= alpha * rowMax) {
                swapSym(k, r, k);
                oneByOne = true;
            }
        }
        if (oneByOne) {
            const double d = W[k][k];
            if (std::fabs(d) <= tol || !std::isfinite(d)) {
                if (code) *code = "linalg_singular_matrix";
                return false;
            }
            D[k][k] = d;
            L[k][k] = 1.0;
            for (int i = k + 1; i < n; ++i) L[i][k] = W[i][k] / d;
            for (int i = k + 1; i < n; ++i) {
                for (int j = k + 1; j < n; ++j)
                    W[i][j] -= L[i][k] * W[k][j];
            }
            for (int i = k + 1; i < n; ++i) W[i][k] = W[k][i] = 0.0;
            ++k;
            continue;
        }
        // 2x2 pivot: move k to k+1 and r to k.  The chosen pair is
        // (k, r) from the active block; swap r into position k+1.
        swapSym(k + 1, r, k);
        const double a = W[k][k];
        const double b = W[k][k + 1];
        const double c = W[k + 1][k + 1];
        const double det = a * c - b * b;
        const double blockScale = std::max({detail::kTiny, std::fabs(a),
                                            std::fabs(b), std::fabs(c)});
        if (!std::isfinite(det) ||
            std::fabs(det) <= detail::scaledTol(blockScale * blockScale, 2, 128.0)) {
            if (code) *code = "linalg_singular_matrix";
            return false;
        }
        D[k][k] = a;
        D[k][k + 1] = D[k + 1][k] = b;
        D[k + 1][k + 1] = c;
        L[k][k] = 1.0;
        L[k + 1][k + 1] = 1.0;
        L[k + 1][k] = 0.0;
        for (int i = k + 2; i < n; ++i) {
            const double x = W[i][k];
            const double y = W[i][k + 1];
            L[i][k] = (c * x - b * y) / det;
            L[i][k + 1] = (-b * x + a * y) / det;
            if (!std::isfinite(L[i][k]) || !std::isfinite(L[i][k + 1])) {
                if (code) *code = "linalg_singular_matrix";
                return false;
            }
        }
        for (int i = k + 2; i < n; ++i) {
            for (int j = k + 2; j < n; ++j) {
                const double li0 = L[i][k], li1 = L[i][k + 1];
                const double lj0 = L[j][k], lj1 = L[j][k + 1];
                W[i][j] -= li0 * (a * lj0 + b * lj1) +
                           li1 * (b * lj0 + c * lj1);
            }
        }
        for (int i = k + 2; i < n; ++i)
            W[i][k] = W[k][i] = W[i][k + 1] = W[k + 1][i] = 0.0;
        k += 2;
    }
    P.assign(n, DVec(n, 0.0));
    for (int i = 0; i < n; ++i) P[i][perm[i]] = 1.0;
    for (const auto& row : L)
        for (double v : row)
            if (!std::isfinite(v)) {
                if (code) *code = "linalg_unavailable";
                return false;
            }
    if (code) code->clear();
    return true;
}

KrylovResult lanczosEigen(const CMat& A, int maxSteps, double tol) {
    KrylovResult out;
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        out.code = "linalg_not_square";
        return out;
    }
    if (!isHermitian(A)) {
        out.code = "linalg_not_hermitian";
        return out;
    }
    if (maxSteps <= 0) maxSteps = n;
    const int K = std::min(maxSteps, n);
    const double scale = std::max(detail::kTiny, maxAbs(A));
    const double breakdownTol = detail::scaledTol(scale, n, 64.0);
    std::vector<CVec> Q;
    CVec q = unitStart(n);
    DVec alpha;
    DVec beta;
    double betaPrev = 0.0;
    for (int j = 0; j < K; ++j) {
        Q.push_back(q);
        CVec w = matVecC(A, q);
        if (j > 0) {
            for (int i = 0; i < n; ++i) w[i] -= betaPrev * Q[j - 1][i];
        }
        const C a = innerProduct(q, w);
        for (int i = 0; i < n; ++i) w[i] -= a * q[i];
        // Full reorthogonalization, twice.
        for (int pass = 0; pass < 2; ++pass) {
            for (int i = 0; i <= j; ++i) {
                const C dot = innerProduct(Q[i], w);
                for (int r = 0; r < n; ++r) w[r] -= dot * Q[i][r];
            }
        }
        const double b = normC(w);
        alpha.push_back(a.real());
        if (j + 1 >= K) break;
        if (b <= breakdownTol) break;
        beta.push_back(b);
        betaPrev = b;
        q = w;
        for (C& z : q) z /= b;
    }
    const int k = (int)Q.size();
    CMat T(k, std::vector<C>(k, C(0.0, 0.0)));
    for (int i = 0; i < k; ++i) {
        T[i][i] = C(alpha[i], 0.0);
        if (i + 1 < k) {
            const double b = beta[i];
            T[i][i + 1] = T[i + 1][i] = C(b, 0.0);
        }
    }
    CVec vals;
    CMat Y;
    std::string ecode;
    if (!hermitianEigen(T, vals, Y, &ecode)) {
        out.code = ecode;
        return out;
    }
    const int m = (int)vals.size();
    out.values = vals;
    out.vectors.assign(n, std::vector<C>(m, C(0.0, 0.0)));
    for (int col = 0; col < m; ++col) {
        CVec v(n, C(0.0, 0.0));
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < n; ++i)
                v[i] += Q[j][i] * Y[j][col];
        for (int i = 0; i < n; ++i) out.vectors[i][col] = v[i];
    }
    double residual = 0.0;
    for (int col = 0; col < m; ++col) {
        CVec v(n, C(0.0, 0.0));
        for (int i = 0; i < n; ++i) v[i] = out.vectors[i][col];
        const CVec Av = matVecC(A, v);
        CVec r = Av;
        for (int i = 0; i < n; ++i) r[i] -= vals[col] * v[i];
        residual = std::max(residual, normC(r));
    }
    out.residual = residual;
    out.iterations = k;
    out.ok = allFinite(out.vectors) &&
             std::isfinite(residual) && detail::finiteV(out.values);
    if (!out.ok) out.code = "linalg_krylov_not_converged";
    else out.code.clear();
    (void)tol;
    return out;
}

KrylovResult arnoldiEigen(const CMat& A, int maxSteps, double tol) {
    KrylovResult out;
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        out.code = "linalg_not_square";
        return out;
    }
    if (maxSteps <= 0) maxSteps = n;
    const int K = std::min(maxSteps, n);
    const double scale = std::max(detail::kTiny, maxAbs(A));
    const double breakdownTol = detail::scaledTol(scale, n, 64.0);
    std::vector<CVec> Q;
    CVec q = unitStart(n);
    CMat H(K, std::vector<C>(K, C(0.0, 0.0)));
    int k = 0;
    for (int j = 0; j < K; ++j) {
        Q.push_back(q);
        CVec w = matVecC(A, q);
        for (int pass = 0; pass < 2; ++pass) {
            for (int i = 0; i <= j; ++i) {
                const C h = innerProduct(Q[i], w);
                H[i][j] += h;
                for (int r = 0; r < n; ++r) w[r] -= h * Q[i][r];
            }
        }
        ++k;
        const double hnext = normC(w);
        if (j + 1 >= K) break;
        if (hnext <= breakdownTol) break;
        H[j + 1][j] = C(hnext, 0.0);
        q = w;
        for (C& z : q) z /= hnext;
    }
    CMat Hk(k, std::vector<C>(k, C(0.0, 0.0)));
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < k; ++j) Hk[i][j] = H[i][j];
    CMat Qs, T;
    std::string scode;
    if (!complexSchur(Hk, Qs, T, &scode)) {
        out.code = scode;
        return out;
    }
    CVec vals;
    CMat Y;
    if (!detail::triangularEigenvectors(T, Qs, vals, Y)) {
        out.code = "linalg_krylov_not_converged";
        return out;
    }
    const int m = (int)vals.size();
    out.values = vals;
    out.vectors.assign(n, std::vector<C>(m, C(0.0, 0.0)));
    for (int col = 0; col < m; ++col) {
        CVec v(n, C(0.0, 0.0));
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < n; ++i)
                v[i] += Q[j][i] * Y[j][col];
        double nv = normC(v);
        if (nv > 0.0)
            for (int i = 0; i < n; ++i) out.vectors[i][col] = v[i] / nv;
    }
    double residual = 0.0;
    for (int col = 0; col < m; ++col) {
        CVec v(n, C(0.0, 0.0));
        for (int i = 0; i < n; ++i) v[i] = out.vectors[i][col];
        const CVec Av = matVecC(A, v);
        CVec r = Av;
        for (int i = 0; i < n; ++i) r[i] -= vals[col] * v[i];
        residual = std::max(residual, normC(r));
    }
    out.residual = residual;
    out.iterations = k;
    out.ok = allFinite(out.vectors) && std::isfinite(residual) &&
             detail::finiteV(out.values);
    if (!out.ok) out.code = "linalg_krylov_not_converged";
    else out.code.clear();
    (void)tol;
    return out;
}

RandomizedSvd randomizedSvd(const CMat& A, int targetRank, int oversample,
                            int powerIterations, unsigned seed) {
    RandomizedSvd out;
    if (A.empty() || A.front().empty()) {
        out.code = "linalg_bad_matrix";
        return out;
    }
    const int m = (int)A.size(), n = (int)A.front().size();
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            out.code = "linalg_ragged_matrix";
            return out;
        }
    }
    if (!allFinite(A)) {
        out.code = "linalg_numeric_required";
        return out;
    }
    const int rankCap = std::min(m, n);
    const int k = std::max(1, std::min(targetRank, rankCap));
    const int l = std::min(n, std::max(k, k + std::max(0, oversample)));
    const int q = std::max(0, std::min(powerIterations, 5));
    std::mt19937 rng(seed);
    std::normal_distribution<double> dist(0.0, 1.0);
    CMat Omega(n, std::vector<C>(l, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < l; ++j)
            Omega[i][j] = C(dist(rng), dist(rng)) / std::sqrt(2.0);
    CMat Y = multiplyC(A, Omega);
    CMat Qy;
    for (int it = 0; it < q; ++it) {
        CMat Q, R;
        std::string code;
        if (!complexQr(Y, Q, R, &code, true)) {
            out.code = code;
            return out;
        }
        CMat Ql(m, std::vector<C>(l, C(0.0, 0.0)));
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < l; ++j) Ql[i][j] = Q[i][j];
        CMat Z = multiplyC(adjoint(Ql), A);  // l x n
        CMat Qz, Rz;
        if (!complexQr(adjoint(Z), Qz, Rz, &code, true)) {
            out.code = code;
            return out;
        }
        // First l columns of Qz span range(Z^H) = range(A^H Ql).
        CMat Qr(n, std::vector<C>(l, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < l; ++j) Qr[i][j] = Qz[i][j];
        Y = multiplyC(A, Qr);
    }
    CMat Q, R;
    std::string qcode;
    if (!complexQr(Y, Q, R, &qcode, true)) {
        out.code = qcode;
        return out;
    }
    CMat Ql(m, std::vector<C>(l, C(0.0, 0.0)));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < l; ++j) Ql[i][j] = Q[i][j];
    CMat B = multiplyC(adjoint(Ql), A);
    const ComplexSvd svd = complexSvd(B);
    if (!svd.ok) {
        out.code = svd.code;
        return out;
    }
    const int r = std::min({k, (int)svd.sv.size(), l});
    // Q * Ub
    CMat QU = multiplyC(Ql, svd.U);
    out.U.assign(m, std::vector<C>(r, C(0.0, 0.0)));
    out.V.assign(n, std::vector<C>(r, C(0.0, 0.0)));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < r; ++j) out.U[i][j] = QU[i][j];
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < r; ++j) out.V[i][j] = svd.V[i][j];
    out.S.assign(r, std::vector<C>(r, C(0.0, 0.0)));
    out.sv.resize(r);
    const double maxSv = r > 0 ? svd.sv[0].real() : 0.0;
    const double tol = detail::scaledTol(maxSv, std::max(m, n), 64.0);
    out.rank = 0;
    for (int i = 0; i < r; ++i) {
        const C s = svd.sv[i];
        out.sv[i] = s;
        out.S[i][i] = s;
        if (s.real() > tol) ++out.rank;
    }
    const CMat approx = multiplyC(multiplyC(out.U, out.S), adjoint(out.V));
    const CMat diff = subtractC(A, approx);
    out.error = frobeniusNorm(diff) /
                std::max(detail::kTiny, frobeniusNorm(A));
    if (!allFinite(out.U) || !allFinite(out.V) || !allFinite(out.S) ||
        !std::isfinite(out.error)) {
        out.code = "linalg_svd_unavailable";
        return out;
    }
    out.ok = true;
    out.code.clear();
    return out;
}

} // namespace linalg_adv
} // namespace ode
