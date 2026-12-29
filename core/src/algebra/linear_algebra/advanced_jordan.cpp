// infinit — advanced linear algebra: numerical Jordan canonical form.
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

namespace detail {

int rankC(const CMat& A, double tol) {
    if (A.empty() || A.front().empty()) return 0;
    CMat M = A;
    const int m = (int)M.size(), n = (int)M.front().size();
    int rank = 0;
    for (int col = 0; col < n && rank < m; ++col) {
        int pivot = -1;
        double best = tol;
        for (int r = rank; r < m; ++r) {
            const double a = std::abs(M[r][col]);
            if (a > best) {
                best = a;
                pivot = r;
            }
        }
        if (pivot < 0) continue;
        if (pivot != rank) std::swap(M[pivot], M[rank]);
        const C lead = M[rank][col];
        for (int j = col; j < n; ++j) M[rank][j] /= lead;
        for (int r = 0; r < m; ++r) {
            if (r == rank) continue;
            const C f = M[r][col];
            if (std::abs(f) <= tol * 0.01) {
                M[r][col] = C(0.0, 0.0);
                continue;
            }
            for (int j = col; j < n; ++j) M[r][j] -= f * M[rank][j];
        }
        ++rank;
    }
    return rank;
}

CMat nullspaceC(const CMat& A, double tol) {
    CMat out;
    if (A.empty() || A.front().empty()) return out;
    CMat M = A;
    const int m = (int)M.size(), n = (int)M.front().size();
    int rank = 0;
    std::vector<int> pivots;
    for (int col = 0; col < n && rank < m; ++col) {
        int pivot = -1;
        double best = tol;
        for (int r = rank; r < m; ++r) {
            const double a = std::abs(M[r][col]);
            if (a > best) {
                best = a;
                pivot = r;
            }
        }
        if (pivot < 0) continue;
        if (pivot != rank) std::swap(M[pivot], M[rank]);
        const C lead = M[rank][col];
        for (int j = col; j < n; ++j) M[rank][j] /= lead;
        for (int r = 0; r < m; ++r) {
            if (r == rank) continue;
            const C f = M[r][col];
            if (std::abs(f) <= tol * 0.01) {
                M[r][col] = C(0.0, 0.0);
                continue;
            }
            for (int j = col; j < n; ++j) M[r][j] -= f * M[rank][j];
        }
        pivots.push_back(col);
        ++rank;
    }
    std::vector<bool> isPivot(n, false);
    for (int p : pivots) isPivot[p] = true;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        CVec v(n, C(0.0, 0.0));
        v[freeCol] = C(1.0, 0.0);
        for (int r = 0; r < rank; ++r)
            v[pivots[r]] = -M[r][freeCol];
        double norm = 0.0;
        for (const C& z : v) norm += std::norm(z);
        norm = std::sqrt(norm);
        if (norm > 0.0)
            for (C& z : v) z /= norm;
        out.push_back(std::move(v));
    }
    return out;
}

} // namespace detail

namespace {

CVec matVec(const CMat& A, const CVec& x) {
    CVec y(A.size(), C(0.0, 0.0));
    for (size_t i = 0; i < A.size(); ++i) {
        C s(0.0, 0.0);
        for (size_t j = 0; j < A[i].size() && j < x.size(); ++j)
            s += A[i][j] * x[j];
        y[i] = s;
    }
    return y;
}

double vecNorm(const CVec& v) {
    double s = 0.0;
    for (const C& z : v) s += std::norm(z);
    return std::sqrt(s);
}

bool addOrtho(std::vector<CVec>& ortho, CVec v, double tol) {
    const int n = (int)v.size();
    double norm0 = vecNorm(v);
    if (!(norm0 > 0.0) || !std::isfinite(norm0)) return false;
    for (C& z : v) z /= norm0;
    for (int pass = 0; pass < 2; ++pass) {
        for (const CVec& q : ortho) {
            C dot(0.0, 0.0);
            for (int i = 0; i < n; ++i) dot += std::conj(q[i]) * v[i];
            for (int i = 0; i < n; ++i) v[i] -= dot * q[i];
        }
    }
    const double nv = vecNorm(v);
    if (nv <= tol) return false;
    for (C& z : v) z /= nv;
    ortho.push_back(std::move(v));
    return true;
}

bool chainIndependent(const std::vector<CVec>& chain,
                      const std::vector<CVec>& ortho, double tol) {
    std::vector<CVec> tmp = ortho;
    for (const CVec& v : chain) {
        if (!addOrtho(tmp, v, tol)) return false;
    }
    return true;
}

} // namespace

bool jordanDecomposition(const CMat& A, CMat& P, CMat& J, std::string* code) {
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
    (void)Q;
    CVec eig;
    eig.reserve(n);
    double eigScale = 0.0;
    for (int i = 0; i < n; ++i) {
        eig.push_back(T[i][i]);
        eigScale = std::max(eigScale, std::abs(T[i][i]));
    }
    std::sort(eig.begin(), eig.end(), [](const C& a, const C& b) {
        if (a.real() != b.real()) return a.real() < b.real();
        return a.imag() < b.imag();
    });
    const double aScale = std::max(detail::kTiny, maxAbs(A));
    // A defective block of multiplicity n is numerically split by Schur at
    // about eps^(1/n).  Keep that cluster together, but retry with a tighter
    // threshold if the merge could not build a valid Jordan chain (which is
    // what happens when nearby but distinct eigenvalues were merged).
    const double clusterRef = std::max({1.0, eigScale, 0.25 * aScale});
    const double looseTol =
        16.0 * std::pow(detail::kEps, 1.0 / (double)n) * clusterRef;
    const double tightTol = 16.0 * std::cbrt(detail::kEps) * clusterRef;
    struct Cluster {
        C lambda;
        int mult = 0;
    };
    auto makeClusters = [&](double clusterTol) {
        std::vector<Cluster> clusters;
        for (const C& z : eig) {
            bool placed = false;
            for (auto& c : clusters) {
                if (std::abs(z - c.lambda) <= clusterTol * (1.0 + c.mult)) {
                    c.lambda = (c.lambda * (double)c.mult + z) / (double)(c.mult + 1);
                    ++c.mult;
                    placed = true;
                    break;
                }
            }
            if (!placed) clusters.push_back({z, 1});
        }
        return clusters;
    };
    const double orthoTol = 1e-7;
    auto tryBuild = [&](const std::vector<Cluster>& clusters) -> bool {
        std::vector<CVec> Pcols;
        CMat Jlocal(n, std::vector<C>(n, C(0.0, 0.0)));
        std::vector<CVec> ortho;

        for (const Cluster& cl : clusters) {
            const int m = cl.mult;
            const C lambda = cl.lambda;
            CMat B = A;
            for (int i = 0; i < n; ++i) B[i][i] -= lambda;
            // N[k] is a basis of ker(B^k), k = 1..m.  The right singular
            // vectors of B^k below the scaled rank threshold give a stable
            // orthonormal basis even when the shifted power is badly conditioned.
            std::vector<std::vector<CVec>> N(m + 1);
            std::vector<int> nk(m + 1, 0);
            CMat power = B;
            const double bScale = std::max(detail::kTiny, maxAbs(B));
            for (int k = 1; k <= m; ++k) {
                if (k > 1) power = multiplyC(power, B);
                if (!allFinite(power)) {
                    if (code) *code = "linalg_jordan_not_converged";
                    return false;
                }
                const ComplexSvd svd = complexSvd(power);
                if (!svd.ok) {
                    if (code) *code = svd.code;
                    return false;
                }
                const double maxSv = svd.sv.empty() ? 0.0 : svd.sv[0].real();
                // Relative SVD cutoffs degenerate when B^k is itself rounding
                // noise from a defective nilpotent block.  Add an absolute floor
                // proportional to the worst-case rounding in a product of k
                // shifted matrices.
                double bPow = 1.0;
                for (int t = 0; t < k; ++t) bPow *= bScale;
                if (!std::isfinite(bPow)) bPow = std::max(detail::kTiny, maxSv);
                const double powerTol =
                    256.0 * detail::kEps * std::max(1, n) * bPow;
                const double tol = std::max(
                    detail::scaledTol(std::max(detail::kTiny, maxSv), n, 1024.0),
                    powerTol);
                int rank = 0;
                for (const C& s : svd.sv)
                    if (s.real() > tol) ++rank;
                N[k].clear();
                for (int col = rank; col < n; ++col) {
                    CVec v(n, C(0.0, 0.0));
                    for (int r = 0; r < n; ++r) v[r] = svd.V[r][col];
                    double nv = vecNorm(v);
                    if (nv > 0.0 && detail::finiteV(v)) {
                        for (C& z : v) z /= nv;
                        N[k].push_back(std::move(v));
                    }
                }
                if (static_cast<int>(N[k].size()) < nk[k - 1]) {
                    N[k] = N[k - 1];
                }
                nk[k] = static_cast<int>(N[k].size());
            }
            // Number of blocks of exact size k.
            std::vector<int> exact(m + 1, 0);
            for (int k = m; k >= 1; --k) {
                const int atLeast = nk[k] - nk[k - 1];
                const int nextAtLeast = (k < m) ? (nk[k + 1] - nk[k]) : 0;
                exact[k] = std::max(0, atLeast - nextAtLeast);
            }
            // Nullspace bases for smaller powers are used to create clean
            // representatives outside the previously selected chains.
            std::vector<CVec> selectedThisCluster;
            int expected = 0;
            for (int k = 1; k <= m; ++k) expected += k * exact[k];
            (void)expected;
            for (int k = m; k >= 1; --k) {
                int need = exact[k];
                if (need <= 0) continue;
                std::vector<CVec> candidates = N[k];
                // Add residuals of N[k] modulo N[k-1] to improve the chance of
                // finding a fresh block top when the RREF basis is skewed.
                if (k > 1) {
                    std::vector<CVec> lowerOrtho;
                    for (const CVec& v : N[k - 1]) addOrtho(lowerOrtho, v, 1e-12);
                    for (CVec v : N[k]) {
                        for (const CVec& q : lowerOrtho) {
                            C dot(0.0, 0.0);
                            for (int i = 0; i < n; ++i) dot += std::conj(q[i]) * v[i];
                            for (int i = 0; i < n; ++i) v[i] -= dot * q[i];
                        }
                        if (vecNorm(v) > 1e-8) candidates.push_back(std::move(v));
                    }
                }
                for (const CVec& top : candidates) {
                    if (need == 0) break;
                    std::vector<CVec> chain;
                    chain.reserve(k);
                    CVec cur = top;
                    bool bad = false;
                    for (int t = 0; t < k; ++t) {
                        if (!detail::finiteV(cur) ||
                            vecNorm(cur) <= 1e-14 * bScale) {
                            bad = true;
                            break;
                        }
                        chain.push_back(cur);
                        if (t + 1 < k) cur = matVec(B, cur);
                    }
                    if (bad) continue;
                    if (!chainIndependent(chain, ortho, orthoTol)) continue;
                    // Reverse to bottom-to-top: B p_1 = 0, B p_j = p_{j-1}.
                    std::reverse(chain.begin(), chain.end());
                    const int offset = (int)Pcols.size() + (int)selectedThisCluster.size();
                    for (const CVec& v : chain) {
                        if (!addOrtho(ortho, v, orthoTol)) {
                            bad = true;
                            break;
                        }
                        selectedThisCluster.push_back(v);
                    }
                    if (bad) {
                        if (code) *code = "linalg_jordan_not_converged";
                        return false;
                    }
                    for (int j = 0; j < k; ++j) {
                        Jlocal[offset + j][offset + j] = lambda;
                        if (j + 1 < k) Jlocal[offset + j][offset + j + 1] = C(1.0, 0.0);
                    }
                    --need;
                }
                if (need > 0) {
                    if (code) *code = "linalg_jordan_not_converged";
                    return false;
                }
            }
            for (const CVec& v : selectedThisCluster) Pcols.push_back(v);
        }
        if ((int)Pcols.size() != n) {
            if (code) *code = "linalg_jordan_not_converged";
            return false;
        }
        // P is stored as a list of column vectors; materialize the matrix.
        CMat Pmat(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) Pmat[i][j] = Pcols[j][i];
        if (!allFinite(Pmat) || !allFinite(Jlocal)) {
            if (code) *code = "linalg_unavailable";
            return false;
        }
        P = std::move(Pmat);
        J = std::move(Jlocal);
        if (code) code->clear();
        return true;
    };

    if (tryBuild(makeClusters(looseTol))) return true;
    if (n > 3 && tryBuild(makeClusters(tightTol))) return true;
    if (tryBuild(makeClusters(0.0))) return true;
    if (code) *code = "linalg_jordan_not_converged";
    return false;
}

} // namespace linalg_adv
} // namespace ode
