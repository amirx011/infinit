// infinit — advanced linear algebra: complex Schur, SVD and polar decomposition.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_adv {

namespace {

C wilkinsonShift(const CMat& H, int lo, int hi, double scale, int iter) {
    if (hi <= lo) return H[hi][hi];
    const C a = H[hi - 1][hi - 1];
    const C b = H[hi - 1][hi];
    const C c = H[hi][hi - 1];
    const C d = H[hi][hi];
    if (iter > 30 || std::abs(c) == 0.0) {
        if (iter > 30 && std::abs(c) > 0.0)
            return d + C(0.75, 0.5) * std::abs(c);
        return d;
    }
    const C mid = (a + d) * 0.5;
    const C delta = (a - d) * 0.5;
    C disc = std::sqrt(delta * delta + b * c);
    const C l1 = mid + disc;
    const C l2 = mid - disc;
    (void)scale;
    return std::abs(l1 - d) <= std::abs(l2 - d) ? l1 : l2;
}

bool svdTall(const CMat& A, CMat& Ufull, CMat& S, CMat& V, CVec& sv,
             int& rank) {
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    CMat B = A;
    CMat Vwork = detail::identityC(n);
    const double scale = maxAbs(A);
    const double tol = detail::scaledTol(scale, std::max(m, n), 64.0);
    if (scale == 0.0) {
        sv.assign(n, C(0.0, 0.0));
        S.assign(m, std::vector<C>(n, C(0.0, 0.0)));
        V = Vwork;
        Ufull = detail::identityC(m);
        rank = 0;
        return true;
    }
    for (int sweep = 0; sweep < 80; ++sweep) {
        double off = 0.0;
        double total = 0.0;
        for (int p = 0; p < n; ++p) {
            for (int q = p + 1; q < n; ++q) {
                C alpha(0.0, 0.0), beta(0.0, 0.0), gamma(0.0, 0.0);
                for (int i = 0; i < m; ++i) {
                    alpha += std::norm(B[i][p]);
                    beta += std::norm(B[i][q]);
                    gamma += std::conj(B[i][p]) * B[i][q];
                }
                const double a = alpha.real(), b = beta.real();
                total += std::fabs(a) + std::fabs(b);
                const double g = std::abs(gamma);
                const double thresh =
                    8.0 * std::numeric_limits<double>::epsilon() *
                    std::sqrt(std::max(0.0, a)) *
                    std::sqrt(std::max(0.0, b));
                if (g <= thresh) continue;
                off += g;
                const double tau = (b - a) / (2.0 * g);
                const double root = std::hypot(tau, 1.0);
                const double t = tau >= 0.0 ? -1.0 / (tau + root)
                                            : 1.0 / (-tau + root);
                const double c = 1.0 / std::sqrt(1.0 + t * t);
                const double s = t * c;
                const C e = std::conj(gamma) / g;  // exp(-i arg(gamma))
                for (int i = 0; i < m; ++i) {
                    const C bp = B[i][p];
                    const C bq = B[i][q] * e;
                    B[i][p] = c * bp + s * bq;
                    B[i][q] = -s * bp + c * bq;
                }
                for (int i = 0; i < n; ++i) {
                    const C vp = Vwork[i][p];
                    const C vq = Vwork[i][q] * e;
                    Vwork[i][p] = c * vp + s * vq;
                    Vwork[i][q] = -s * vp + c * vq;
                }
            }
        }
        if (total <= 0.0 || off <= 1e-14 * total) break;
    }
    CVec raw(n, C(0.0, 0.0));
    for (int j = 0; j < n; ++j) {
        double s = 0.0;
        for (int i = 0; i < m; ++i) s += std::norm(B[i][j]);
        raw[j] = C(std::sqrt(s), 0.0);
        if (!std::isfinite(raw[j].real())) return false;
    }
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int i, int j) {
        return raw[i].real() > raw[j].real();
    });
    const double maxSv = n > 0 ? raw[order[0]].real() : 0.0;
    const double rankTol = detail::scaledTol(maxSv, std::max(m, n), 64.0);
    V.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) V[i][j] = Vwork[i][order[j]];
    Ufull.assign(m, std::vector<C>(m, C(0.0, 0.0)));
    sv.assign(std::min(m, n), C(0.0, 0.0));
    S.assign(m, std::vector<C>(n, C(0.0, 0.0)));
    rank = 0;
    std::vector<bool> filled(m, false);
    for (int j = 0; j < n; ++j) {
        const double s = raw[order[j]].real();
        if (j < std::min(m, n)) sv[j] = C(s <= rankTol ? 0.0 : s, 0.0);
        if (s > rankTol && rank < m) {
            for (int i = 0; i < m; ++i)
                Ufull[i][rank] = B[i][order[j]] / s;
            filled[rank] = true;
            if (rank < std::min(m, n))
                S[rank][rank] = C(s, 0.0);
            ++rank;
        }
    }
    // Complete U to a unitary basis by modified Gram-Schmidt on e_k.
    int col = rank;
    for (int e = 0; e < m && col < m; ++e) {
        CVec v(m, C(0.0, 0.0));
        v[e] = C(1.0, 0.0);
        for (int pass = 0; pass < 2; ++pass) {
            for (int j = 0; j < col; ++j) {
                C dot(0.0, 0.0);
                for (int i = 0; i < m; ++i)
                    dot += std::conj(Ufull[i][j]) * v[i];
                for (int i = 0; i < m; ++i) v[i] -= dot * Ufull[i][j];
            }
        }
        double nv = 0.0;
        for (const C& z : v) nv += std::norm(z);
        nv = std::sqrt(nv);
        if (nv <= 1e-12) continue;
        for (int i = 0; i < m; ++i) Ufull[i][col] = v[i] / nv;
        filled[col] = true;
        ++col;
    }
    if (col < m) return false;
    return true;
}

} // namespace

bool complexSchur(const CMat& A, CMat& Q, CMat& T, std::string* code) {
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
    CMat H = A;
    Q = detail::identityC(n);
    const double baseScale = std::max(detail::kTiny, maxAbs(A));
    // Householder reduction to upper Hessenberg form.
    for (int k = 0; k + 2 < n; ++k) {
        const int len = n - k - 1;
        double norm = 0.0;
        for (int i = 0; i < len; ++i) norm += std::norm(H[k + 1 + i][k]);
        norm = std::sqrt(norm);
        if (norm == 0.0 || !std::isfinite(norm)) continue;
        const C ph = std::abs(H[k + 1][k]) > 0.0
                         ? H[k + 1][k] / std::abs(H[k + 1][k])
                         : C(1.0, 0.0);
        const C alpha = -ph * norm;
        CVec v(len, C(0.0, 0.0));
        for (int i = 0; i < len; ++i) v[i] = H[k + 1 + i][k];
        v[0] -= alpha;
        double vv = 0.0;
        for (const C& z : v) vv += std::norm(z);
        if (vv <= 0.0) continue;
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
        for (int i = k + 2; i < n; ++i) H[i][k] = C(0.0, 0.0);
    }
    const double scale = std::max(detail::kTiny, maxAbs(H));
    const double deflTol = detail::scaledTol(scale, n, 64.0);
    int hi = n - 1;
    int iter = 0;
    while (hi > 0) {
        int lo = hi;
        while (lo > 0) {
            const double local = std::fabs(H[lo][lo].real()) +
                                 std::fabs(H[lo - 1][lo - 1].real()) + scale;
            if (std::abs(H[lo][lo - 1]) <= deflTol * std::max(1.0, local / scale)) {
                H[lo][lo - 1] = C(0.0, 0.0);
                break;
            }
            --lo;
        }
        if (lo == hi) {
            --hi;
            iter = 0;
            continue;
        }
        if (++iter > 600) {
            if (code) *code = "linalg_schur_not_converged";
            return false;
        }
        const C mu = wilkinsonShift(H, lo, hi, scale, iter);
        const int s = hi - lo + 1;
        CMat B(s, std::vector<C>(s, C(0.0, 0.0)));
        for (int i = 0; i < s; ++i)
            for (int j = 0; j < s; ++j)
                B[i][j] = H[lo + i][lo + j] - (i == j ? mu : C(0.0, 0.0));
        CMat Qr, R;
        std::string qcode;
        if (!complexQr(B, Qr, R, &qcode)) {
            if (code) *code = qcode;
            return false;
        }
        // Left multiply rows lo..hi by Qr^H.
        CMat Hleft = H;
        for (int i = 0; i < s; ++i) {
            for (int j = 0; j < n; ++j) {
                C sum(0.0, 0.0);
                for (int k = 0; k < s; ++k)
                    sum += std::conj(Qr[k][i]) * H[lo + k][j];
                Hleft[lo + i][j] = sum;
            }
        }
        // Right multiply columns lo..hi by Qr.
        CMat Hright = Hleft;
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < s; ++j) {
                C sum(0.0, 0.0);
                for (int k = 0; k < s; ++k)
                    sum += Hleft[i][lo + k] * Qr[k][j];
                Hright[i][lo + j] = sum;
            }
        }
        H = std::move(Hright);
        // Accumulate Q <- Q * block(Qr).
        CMat Qnew = Q;
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < s; ++j) {
                C sum(0.0, 0.0);
                for (int k = 0; k < s; ++k)
                    sum += Q[i][lo + k] * Qr[k][j];
                Qnew[i][lo + j] = sum;
            }
        }
        Q = std::move(Qnew);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j + 1 < i; ++j)
                if (i > j + 1) H[i][j] = C(0.0, 0.0);
        if (!allFinite(H) || !allFinite(Q)) {
            if (code) *code = "linalg_unavailable";
            return false;
        }
    }
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < i; ++j) H[i][j] = C(0.0, 0.0);
    T = std::move(H);
    if (!allFinite(T) || !allFinite(Q)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

ComplexSvd complexSvd(const CMat& A) {
    ComplexSvd out;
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
    try {
        if (m >= n) {
            if (!svdTall(A, out.U, out.S, out.V, out.sv, out.rank)) {
                out.code = "linalg_svd_unavailable";
                return out;
            }
            out.Vfull = out.V;
        } else {
            const CMat Ah = adjoint(A);
            ComplexSvd b = complexSvd(Ah);
            if (!b.ok) {
                out.code = b.code;
                return out;
            }
            out.U = b.V;                 // m x m
            out.V = b.U;                 // n x n
            out.Vfull = out.V;
            out.S.assign(m, std::vector<C>(n, C(0.0, 0.0)));
            for (int i = 0; i < std::min(m, n); ++i)
                out.S[i][i] = b.S[i][i];
            out.sv = b.sv;
            out.rank = b.rank;
        }
    } catch (...) {
        out.code = "linalg_svd_unavailable";
        return out;
    }
    if (!allFinite(out.U) || !allFinite(out.V) || !allFinite(out.S)) {
        out.code = "linalg_svd_unavailable";
        return out;
    }
    out.ok = true;
    out.code.clear();
    return out;
}

bool polarDecomposition(const CMat& A, CMat& U, CMat& P, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    const ComplexSvd svd = complexSvd(A);
    if (!svd.ok) {
        if (code) *code = svd.code;
        return false;
    }
    // A = W S V^H, so P = V S V^H and U = W V^H.
    P.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            C s(0.0, 0.0);
            for (int k = 0; k < n; ++k)
                s += svd.V[i][k] * svd.sv[k] * std::conj(svd.V[j][k]);
            P[i][j] = s;
        }
    }
    U = multiplyC(svd.U, adjoint(svd.V));
    if (!allFinite(U) || !allFinite(P)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

} // namespace linalg_adv
} // namespace ode
