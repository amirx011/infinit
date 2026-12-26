// infinit — advanced linear algebra: sparse IC(0) and ILU(0) preconditioners.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

// ---------------------------------------------------------------- preconditioners
namespace {

int sparseEntryIndex(const SparseMatrix& A, int row, int col) {
    int lo = A.rowPtr[row], hi = A.rowPtr[row + 1] - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int c = A.col[mid];
        if (c == col) return mid;
        if (c < col) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

} // namespace

bool buildIC0(const SparseMatrix& A, SparsePrecond& P, std::string& code) {
    const int n = A.n;
    if (n <= 0) {
        code = "linalg_bad_matrix";
        return false;
    }
    double scaleA = 0.0;
    for (double v : A.val) scaleA = std::max(scaleA, std::fabs(v));
    scaleA = std::max(scaleA, 1e-300);
    const double symTol = 256.0 * std::numeric_limits<double>::epsilon() *
                          scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            const int j = A.col[k];
            const int mirror = sparseEntryIndex(A, j, i);
            const double other = mirror >= 0 ? A.val[mirror] : 0.0;
            if (std::fabs(A.val[k] - other) > symTol) {
                code = "linalg_not_symmetric";
                return false;
            }
        }
    }
    SparseMatrix L;
    L.n = n;
    L.rowPtr.assign(n + 1, 0);
    P.diag.assign(n, -1);
    P.diagVal.assign(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            if (A.col[k] <= i) {
                L.col.push_back(A.col[k]);
                L.val.push_back(A.val[k]);
            }
        }
        L.rowPtr[i + 1] = (int)L.col.size();
        const int first = L.rowPtr[i];
        const int last = L.rowPtr[i + 1] - 1;
        if (last < first || L.col[last] != i) {
            code = "linalg_singular_matrix";
            return false;
        }
        P.diag[i] = last;
    }
    const double pivotTol = 128.0 * std::numeric_limits<double>::epsilon() *
                            scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        const int diagPos = P.diag[i];
        for (int idx = L.rowPtr[i]; idx < diagPos; ++idx) {
            const int kcol = L.col[idx];
            const int kDiag = P.diag[kcol];
            double sum = L.val[idx];
            int a = L.rowPtr[i];
            int b = L.rowPtr[kcol];
            while (a < idx && b < kDiag) {
                const int ca = L.col[a], cb = L.col[b];
                if (ca < cb) ++a;
                else if (cb < ca) ++b;
                else {
                    sum -= L.val[a] * L.val[b];
                    ++a;
                    ++b;
                }
            }
            const double dk = P.diagVal[kcol];
            if (!(std::fabs(dk) > 1e-300) || !std::isfinite(dk)) {
                code = "linalg_singular_matrix";
                return false;
            }
            const double v = sum / dk;
            if (!std::isfinite(v)) {
                code = "linalg_not_positive_definite";
                return false;
            }
            L.val[idx] = v;
        }
        double d = L.val[diagPos];
        for (int idx = L.rowPtr[i]; idx < diagPos; ++idx) {
            const double v = L.val[idx];
            d -= v * v;
        }
        if (!std::isfinite(d) || d <= pivotTol) {
            code = "linalg_not_positive_definite";
            return false;
        }
        const double root = std::sqrt(d);
        P.diagVal[i] = root;
        L.val[diagPos] = root;
    }
    // Transpose of the lower triangular factor.
    std::vector<std::vector<std::pair<int, double>>> rows(n);
    for (int i = 0; i < n; ++i) {
        for (int k = L.rowPtr[i]; k < L.rowPtr[i + 1]; ++k)
            rows[L.col[k]].push_back({i, L.val[k]});
    }
    SparseMatrix Lt;
    Lt.n = n;
    Lt.rowPtr.assign(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        std::sort(rows[i].begin(), rows[i].end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [c, v] : rows[i]) {
            Lt.col.push_back(c);
            Lt.val.push_back(v);
        }
        Lt.rowPtr[i + 1] = (int)Lt.col.size();
    }
    P.kind = SparsePrecond::Kind::IC0;
    P.n = n;
    P.L = std::move(L);
    P.Lt = std::move(Lt);
    P.W = SparseMatrix();
    code.clear();
    return true;
}

bool buildILU0(const SparseMatrix& A, SparsePrecond& P, std::string& code) {
    const int n = A.n;
    if (n <= 0 || A.nnz() == 0) {
        code = "linalg_bad_matrix";
        return false;
    }
    SparseMatrix W = A;
    double scaleA = 0.0;
    for (double v : W.val) scaleA = std::max(scaleA, std::fabs(v));
    scaleA = std::max(scaleA, 1e-300);
    P.diag.assign(n, -1);
    for (int i = 0; i < n; ++i) {
        const int pos = sparseEntryIndex(W, i, i);
        if (pos < 0) {
            code = "linalg_singular_matrix";
            return false;
        }
        P.diag[i] = pos;
    }
    const double pivotTol = 64.0 * std::numeric_limits<double>::epsilon() *
                            scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        const int rowEnd = W.rowPtr[i + 1];
        for (int idx = W.rowPtr[i]; idx < rowEnd; ++idx) {
            const int k = W.col[idx];
            if (k >= i) break;
            const int kDiag = P.diag[k];
            const double pivot = W.val[kDiag];
            if (!std::isfinite(pivot) || std::fabs(pivot) <= pivotTol) {
                code = "linalg_singular_matrix";
                return false;
            }
            const double lik = W.val[idx] / pivot;
            if (!std::isfinite(lik)) {
                code = "linalg_singular_matrix";
                return false;
            }
            W.val[idx] = lik;
            for (int kj = kDiag + 1; kj < W.rowPtr[k + 1]; ++kj) {
                const int j = W.col[kj];
                const int ij = sparseEntryIndex(W, i, j);
                if (ij >= 0) W.val[ij] -= lik * W.val[kj];
            }
        }
        const int diagPos = P.diag[i];
        if (!std::isfinite(W.val[diagPos]) ||
            std::fabs(W.val[diagPos]) <= pivotTol) {
            code = "linalg_singular_matrix";
            return false;
        }
    }
    P.kind = SparsePrecond::Kind::ILU0;
    P.n = n;
    P.W = std::move(W);
    P.L = SparseMatrix();
    P.Lt = SparseMatrix();
    P.diagVal.clear();
    code.clear();
    return true;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
