// infinit — advanced linear algebra: generalized Schur (QZ) decomposition.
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

struct LeftRot {
    double c = 1.0;
    C s = C(0.0, 0.0);
};

struct RightRot {
    bool active = false;
    C r00 = C(1.0, 0.0), r01 = C(0.0, 0.0);
    C r10 = C(0.0, 0.0), r11 = C(1.0, 0.0);
};

LeftRot makeLeft(const C& a, const C& b) {
    LeftRot g;
    if (b == C(0.0, 0.0)) return g;
    const double aa = std::abs(a), bb = std::abs(b);
    const double h = std::hypot(aa, bb);
    if (h == 0.0) return g;
    if (aa == 0.0) {
        g.c = 0.0;
        g.s = std::conj(b) / bb;
        return g;
    }
    g.c = aa / h;
    g.s = (a / aa) * std::conj(b) / h;
    return g;
}

RightRot makeRightZeroRow(const C& a, const C& b) {
    RightRot r;
    if (a == C(0.0, 0.0)) return r;
    const double h = std::hypot(std::abs(a), std::abs(b));
    if (h == 0.0) return r;
    r.active = true;
    r.r00 = -b / h;
    r.r01 = -std::conj(a) / h;
    r.r10 = a / h;
    r.r11 = -std::conj(b) / h;
    return r;
}

void applyLeft(CMat& M, int p, const LeftRot& g) {
    if (p + 1 >= (int)M.size()) return;
    for (int j = 0; j < (int)M[p].size(); ++j) {
        const C x = M[p][j], y = M[p + 1][j];
        M[p][j] = g.c * x + g.s * y;
        M[p + 1][j] = -std::conj(g.s) * x + g.c * y;
    }
}

void applyRightR(CMat& M, int p, const RightRot& r) {
    if (!r.active) return;
    for (int i = 0; i < (int)M.size(); ++i) {
        const C x = M[i][p], y = M[i][p + 1];
        M[i][p] = r.r00 * x + r.r10 * y;
        M[i][p + 1] = r.r01 * x + r.r11 * y;
    }
}

void accumulateQ(CMat& Q, int p, const LeftRot& g) {
    // Q <- Q * G^H
    for (int i = 0; i < (int)Q.size(); ++i) {
        const C x = Q[i][p], y = Q[i][p + 1];
        Q[i][p] = g.c * x + std::conj(g.s) * y;
        Q[i][p + 1] = -g.s * x + g.c * y;
    }
}

void accumulateZ(CMat& Z, int p, const RightRot& r) {
    // Z <- Z * R
    applyRightR(Z, p, r);
}

C generalizedShift(const CMat& A, const CMat& B, int hi, double scale,
                   int iter) {
    if (hi <= 0) return C(0.0, 0.0);
    const int p = hi - 1, q = hi;
    const C a00 = A[p][p], a01 = A[p][q], a10 = A[q][p], a11 = A[q][q];
    const C b00 = B[p][p], b01 = B[p][q], b11 = B[q][q];
    (void)b01;
    const double bScale = std::max({std::abs(b00), std::abs(b11), 1e-300});
    if (iter > 25) {
        if (std::abs(b11) > 1e-14 * bScale) return a11 / b11;
        if (std::abs(b00) > 1e-14 * bScale) return a00 / b00;
        return C(0.0, 0.0);
    }
    const C c2 = b00 * b11;
    const C c1 = -(a00 * b11 + a11 * b00);
    const C c0 = a00 * a11 - a01 * a10;
    C roots[2];
    int count = 0;
    if (std::abs(c2) > 1e-14 * bScale * bScale) {
        const C disc = std::sqrt(c1 * c1 - C(4.0, 0.0) * c2 * c0);
        if (disc != C(0.0, 0.0)) {
            roots[0] = (-c1 + disc) / (C(2.0, 0.0) * c2);
            roots[1] = (-c1 - disc) / (C(2.0, 0.0) * c2);
            count = 2;
        } else {
            roots[0] = -c1 / (C(2.0, 0.0) * c2);
            count = 1;
        }
    } else if (std::abs(c1) > scale * scale * 1e-15) {
        roots[0] = -c0 / c1;
        count = 1;
    }
    if (count == 0) return C(0.0, 0.0);
    if (count == 1) return roots[0];
    if (std::abs(b11) > 1e-14 * bScale) {
        const C target = a11 / b11;
        return std::abs(roots[0] - target) <= std::abs(roots[1] - target)
                   ? roots[0]
                   : roots[1];
    }
    return std::abs(roots[0]) <= std::abs(roots[1]) ? roots[0] : roots[1];
}

} // namespace

bool qzDecomposition(const CMat& A, const CMat& B, CMat& Q, CMat& Z, CMat& S,
                     CMat& T, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || B.size() != (size_t)n || (int)A.front().size() != n ||
        (int)B.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    for (int i = 0; i < n; ++i) {
        if ((int)A[i].size() != n || (int)B[i].size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A) || !allFinite(B)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    // B = Qb Rb puts B in triangular form, then reduce A to Hessenberg while
    // preserving that form with Givens equivalences.
    CMat Qb, Rb;
    std::string qcode;
    if (!complexQr(B, Qb, Rb, &qcode)) {
        if (code) *code = qcode;
        return false;
    }
    Q = Qb;
    Z = detail::identityC(n);
    CMat H = multiplyC(adjoint(Qb), A);
    CMat U = Rb;
    for (int j = 0; j + 2 < n; ++j) {
        for (int i = n - 1; i >= j + 2; --i) {
            const LeftRot g = makeLeft(H[i - 1][j], H[i][j]);
            applyLeft(H, i - 1, g);
            applyLeft(U, i - 1, g);
            accumulateQ(Q, i - 1, g);
            const RightRot r =
                makeRightZeroRow(U[i][i - 1], U[i][i]);
            applyRightR(H, i - 1, r);
            applyRightR(U, i - 1, r);
            accumulateZ(Z, i - 1, r);
            H[i][j] = C(0.0, 0.0);
        }
    }
    for (int i = 0; i < n; ++i)
        for (int j = 0; j + 1 < i; ++j) U[i][j] = C(0.0, 0.0);
    const double scaleA = std::max(detail::kTiny, maxAbs(A));
    const double scaleB = std::max(detail::kTiny, maxAbs(B));
    const double scale = std::max(scaleA, scaleB);
    const double deflTol = detail::scaledTol(scale, n, 96.0);
    int hi = n - 1;
    int iter = 0;
    while (hi > 0) {
        int lo = hi;
        while (lo > 0) {
            const double local = std::abs(H[lo][lo]) + std::abs(H[lo - 1][lo - 1]) +
                                 std::abs(U[lo][lo]) + std::abs(U[lo - 1][lo - 1]);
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
        if (++iter > 700) {
            if (code) *code = "linalg_qz_not_converged";
            return false;
        }
        const C mu = generalizedShift(H, U, hi, scale, iter);
        const LeftRot g1 = makeLeft(H[lo][lo] - mu * U[lo][lo], H[lo + 1][lo]);
        applyLeft(H, lo, g1);
        applyLeft(U, lo, g1);
        accumulateQ(Q, lo, g1);
        for (int k = lo; k < hi; ++k) {
            const RightRot r = makeRightZeroRow(U[k + 1][k], U[k + 1][k + 1]);
            applyRightR(H, k, r);
            applyRightR(U, k, r);
            accumulateZ(Z, k, r);
            if (k + 2 <= hi) {
                const LeftRot g = makeLeft(H[k + 1][k], H[k + 2][k]);
                applyLeft(H, k + 1, g);
                applyLeft(U, k + 1, g);
                accumulateQ(Q, k + 1, g);
            }
        }
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                if (i > j + 1) H[i][j] = C(0.0, 0.0);
                if (i > j) U[i][j] = C(0.0, 0.0);
            }
        if (!allFinite(H) || !allFinite(U) || !allFinite(Q) || !allFinite(Z)) {
            if (code) *code = "linalg_unavailable";
            return false;
        }
    }
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < i; ++j) H[i][j] = C(0.0, 0.0);
    S = std::move(H);
    T = std::move(U);
    if (!allFinite(S) || !allFinite(T) || !allFinite(Q) || !allFinite(Z)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    if (code) code->clear();
    return true;
}

} // namespace linalg_adv
} // namespace ode
