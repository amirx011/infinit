// infinit — advanced linear algebra: complex QR, Cholesky and Hermitian eigensolver.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_adv {

namespace {

C phaseOf(const C& z) {
    const double a = std::abs(z);
    return a > 0.0 ? z / a : C(1.0, 0.0);
}

CMat multiplyByAdjoint(const CMat& A) {
    // A * A^H is used in a few checks; kept local to avoid confusion.
    return multiplyC(A, adjoint(A));
}

} // namespace

bool complexQr(const CMat& A, CMat& Q, CMat& R, std::string* code, bool full) {
    if (A.empty() || A.front().empty()) {
        if (code) *code = "linalg_bad_matrix";
        return false;
    }
    const int m = (int)A.size();
    const int n = (int)A.front().size();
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
    R = A;
    Q = detail::identityC(m);
    const int steps = std::min(m, n);
    for (int k = 0; k < steps; ++k) {
        double norm = 0.0;
        for (int i = k; i < m; ++i) norm += std::norm(R[i][k]);
        norm = std::sqrt(norm);
        if (!std::isfinite(norm)) {
            if (code) *code = "linalg_unavailable";
            return false;
        }
        if (norm == 0.0) continue;
        const C ph = phaseOf(R[k][k]);
        const C alpha = -ph * norm;
        CVec v(m - k, C(0.0, 0.0));
        for (int i = k; i < m; ++i) v[i - k] = R[i][k];
        v[0] -= alpha;
        double vv = 0.0;
        for (const C& z : v) vv += std::norm(z);
        if (vv <= 0.0 || !std::isfinite(vv)) continue;
        for (int j = k; j < n; ++j) {
            C dot(0.0, 0.0);
            for (int i = 0; i < m - k; ++i)
                dot += std::conj(v[i]) * R[k + i][j];
            const C f = (2.0 / vv) * dot;
            for (int i = 0; i < m - k; ++i) R[k + i][j] -= f * v[i];
        }
        for (int i = k + 1; i < m; ++i) R[i][k] = C(0.0, 0.0);
        for (int i = 0; i < m; ++i) {
            C dot(0.0, 0.0);
            for (int t = 0; t < m - k; ++t)
                dot += Q[i][k + t] * v[t];
            const C f = (2.0 / vv) * dot;
            for (int t = 0; t < m - k; ++t)
                Q[i][k + t] -= f * std::conj(v[t]);
        }
    }
    if (!allFinite(Q) || !allFinite(R)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (!full && m > n) {
        CMat Qred(m, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j) Qred[i][j] = Q[i][j];
        CMat Rred(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) Rred[i][j] = R[i][j];
        Q = std::move(Qred);
        R = std::move(Rred);
    }
    if (code) code->clear();
    return true;
}

bool complexCholesky(const CMat& A, CMat& L, std::string* code) {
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
    const double baseScale = std::max(detail::kTiny, maxAbs(A));
    double hermResidual = 0.0;
    if (!isHermitian(A, &hermResidual)) {
        if (code) *code = "linalg_not_hermitian";
        return false;
    }
    const double pdTol = detail::scaledTol(baseScale, n, 128.0);
    L.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j <= i; ++j) {
            C sum = A[i][j];
            for (int k = 0; k < j; ++k) sum -= L[i][k] * std::conj(L[j][k]);
            if (i == j) {
                if (std::fabs(sum.imag()) > pdTol) {
                    if (code) *code = "linalg_not_hermitian";
                    return false;
                }
                if (!std::isfinite(sum.real()) || sum.real() <= pdTol) {
                    if (code) *code = "linalg_not_positive_definite";
                    return false;
                }
                L[i][j] = C(std::sqrt(sum.real()), 0.0);
            } else {
                if (std::abs(L[j][j]) <= pdTol) {
                    if (code) *code = "linalg_not_positive_definite";
                    return false;
                }
                L[i][j] = sum / L[j][j];
            }
            if (!detail::finiteC(L[i][j])) {
                if (code) *code = "linalg_not_positive_definite";
                return false;
            }
        }
    }
    if (code) code->clear();
    return true;
}

namespace detail {

bool realTridiagEigen(const DVec& diag, const DVec& off, DVec& values,
                      DMat& vectors) {
    const int n = (int)diag.size();
    if (n <= 0) return false;
    DVec d = diag;
    DVec e(n, 0.0);
    for (int i = 0; i + 1 < n && i < (int)off.size(); ++i) e[i] = off[i];
    DMat z(n, DVec(n, 0.0));
    for (int i = 0; i < n; ++i) z[i][i] = 1.0;
    double scale = 0.0;
    for (double v : d) scale = std::max(scale, std::fabs(v));
    for (double v : e) scale = std::max(scale, std::fabs(v));
    scale = std::max(scale, kTiny);
    const double eps = std::numeric_limits<double>::epsilon();
    for (int l = 0; l < n; ++l) {
        int iter = 0;
        while (true) {
            int m = l;
            for (; m < n - 1; ++m) {
                const double dd = std::fabs(d[m]) + std::fabs(d[m + 1]);
                if (std::fabs(e[m]) <= eps * (dd + scale * 1e-12)) {
                    e[m] = 0.0;
                    break;
                }
            }
            if (m == l) break;
            if (++iter > 200) return false;
            double g = (d[l + 1] - d[l]) / (2.0 * e[l]);
            double r = std::hypot(g, 1.0);
            g = d[m] - d[l] + e[l] / (g + (g >= 0.0 ? r : -r));
            double s = 1.0, c = 1.0, p = 0.0;
            int i = m - 1;
            bool split = false;
            for (; i >= l; --i) {
                const double f = s * e[i];
                const double b = c * e[i];
                r = std::hypot(f, g);
                e[i + 1] = r;
                if (r == 0.0 || !std::isfinite(r)) {
                    d[i + 1] -= p;
                    e[m] = 0.0;
                    split = true;
                    break;
                }
                s = f / r;
                c = g / r;
                g = d[i + 1] - p;
                const double rr = (d[i] - g) * s + 2.0 * c * b;
                p = s * rr;
                d[i + 1] = g + p;
                g = c * rr - b;
                for (int k = 0; k < n; ++k) {
                    const double fz = z[k][i + 1];
                    z[k][i + 1] = s * z[k][i] + c * fz;
                    z[k][i] = c * z[k][i] - s * fz;
                }
            }
            if (!split) {
                d[l] -= p;
                e[l] = g;
                e[m] = 0.0;
            }
            for (double& v : d)
                if (!std::isfinite(v)) return false;
        }
    }
    values = d;
    vectors = std::move(z);
    // Sort ascending, keeping the matching columns.
    for (int i = 0; i < n; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j)
            if (values[j] < values[best]) best = j;
        if (best != i) {
            std::swap(values[i], values[best]);
            for (int k = 0; k < n; ++k)
                std::swap(vectors[k][i], vectors[k][best]);
        }
    }
    return true;
}

} // namespace detail

bool hermitianEigen(const CMat& A, CVec& values, CMat& vectors,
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
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    double hermResidual = 0.0;
    if (!isHermitian(A, &hermResidual)) {
        if (code) *code = "linalg_not_hermitian";
        return false;
    }
    CMat H = A;
    // Symmetrize the tiny input asymmetry accepted by the predicate.
    for (int i = 0; i < n; ++i)
        for (int j = i; j < n; ++j) {
            const C avg = (H[i][j] + std::conj(H[j][i])) * 0.5;
            H[i][j] = avg;
            H[j][i] = std::conj(avg);
        }
    CMat Q = detail::identityC(n);
    for (int k = 0; k + 2 < n; ++k) {
        const int len = n - k - 1;
        double norm = 0.0;
        for (int i = 0; i < len; ++i) norm += std::norm(H[k + 1 + i][k]);
        norm = std::sqrt(norm);
        if (norm == 0.0 || !std::isfinite(norm)) continue;
        const C ph = phaseOf(H[k + 1][k]);
        const C alpha = -ph * norm;
        CVec v(len, C(0.0, 0.0));
        for (int i = 0; i < len; ++i) v[i] = H[k + 1 + i][k];
        v[0] -= alpha;
        double vv = 0.0;
        for (const C& z : v) vv += std::norm(z);
        if (vv <= 0.0 || !std::isfinite(vv)) continue;
        for (int j = k; j < n; ++j) {
            C dot(0.0, 0.0);
            for (int i = 0; i < len; ++i)
                dot += std::conj(v[i]) * H[k + 1 + i][j];
            const C f = (2.0 / vv) * dot;
            for (int i = 0; i < len; ++i)
                H[k + 1 + i][j] -= f * v[i];
        }
        for (int i = 0; i < n; ++i) {
            C dot(0.0, 0.0);
            for (int j = 0; j < len; ++j)
                dot += H[i][k + 1 + j] * v[j];
            const C f = (2.0 / vv) * dot;
            for (int j = 0; j < len; ++j)
                H[i][k + 1 + j] -= f * std::conj(v[j]);
        }
        for (int i = 0; i < n; ++i) {
            C dot(0.0, 0.0);
            for (int j = 0; j < len; ++j)
                dot += Q[i][k + 1 + j] * v[j];
            const C f = (2.0 / vv) * dot;
            for (int j = 0; j < len; ++j)
                Q[i][k + 1 + j] -= f * std::conj(v[j]);
        }
    }
    // The similarity may leave tiny far-band noise; keep the tridiagonal part.
    DVec diag(n, 0.0);
    DVec off(std::max(0, n - 1), 0.0);
    CVec phases(n, C(1.0, 0.0));
    double theta = 0.0;
    for (int i = 0; i < n; ++i) {
        diag[i] = H[i][i].real();
        if (i + 1 < n) {
            const C a = H[i + 1][i];
            off[i] = std::abs(a);
            if (off[i] > 0.0) theta += std::arg(a);
            phases[i + 1] = std::polar(1.0, theta);
        }
    }
    DVec wvalues;
    DMat wvecs;
    if (!detail::realTridiagEigen(diag, off, wvalues, wvecs)) {
        if (code) *code = "linalg_eigenvalues_unavailable";
        return false;
    }
    // Q D W, where D = diag(phases).
    CMat QD = Q;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) QD[i][j] *= phases[j];
    vectors.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i)
        for (int col = 0; col < n; ++col) {
            C s(0.0, 0.0);
            for (int k = 0; k < n; ++k)
                s += QD[i][k] * wvecs[k][col];
            vectors[i][col] = s;
        }
    values.assign(n, C(0.0, 0.0));
    for (int i = 0; i < n; ++i) values[i] = C(wvalues[i], 0.0);
    detail::sortEigenpairs(values, vectors, false);
    if (!detail::finiteV(values) || !allFinite(vectors)) {
        if (code) *code = "linalg_eigenvalues_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

} // namespace linalg_adv
} // namespace ode
