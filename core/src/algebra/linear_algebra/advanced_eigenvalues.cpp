// infinit — advanced linear algebra: eigenvalue and eigenvector algorithms.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace {

// ---------------------------------------------------------------- complex eigen
CMatD toComplex(const DMat& A) {
    CMatD C(A.size(), CVec(A[0].size(), 0.0));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j)
            C[i][j] = std::complex<double>(A[i][j], 0.0);
    return C;
}

void complexHessenberg(CMatD& H) {
    const int n = (int)H.size();
    for (int k = 0; k + 2 < n; ++k) {
        double norm = 0.0;
        for (int i = k + 1; i < n; ++i) norm += std::norm(H[i][k]);
        norm = std::sqrt(norm);
        if (norm < 1e-300) continue;
        const std::complex<double> x0 = H[k + 1][k];
        const std::complex<double> phase =
            std::abs(x0) > 1e-300 ? x0 / std::abs(x0) : std::complex<double>(1.0, 0.0);
        const std::complex<double> alpha = -phase * norm;
        CVec v(n - k - 1, 0.0);
        v[0] = x0 - alpha;
        for (int i = k + 2; i < n; ++i) v[i - k - 1] = H[i][k];
        double vv = 0.0;
        for (const auto& z : v) vv += std::norm(z);
        if (vv < 1e-300) continue;
        for (int j = 0; j < n; ++j) {
            std::complex<double> dot = 0.0;
            for (int i = 0; i < (int)v.size(); ++i)
                dot += std::conj(v[i]) * H[k + 1 + i][j];
            const std::complex<double> c = 2.0 * dot / vv;
            for (int i = 0; i < (int)v.size(); ++i)
                H[k + 1 + i][j] -= v[i] * c;
        }
        for (int i = 0; i < n; ++i) {
            std::complex<double> dot = 0.0;
            for (int j = 0; j < (int)v.size(); ++j)
                dot += H[i][k + 1 + j] * v[j];
            const std::complex<double> c = 2.0 * dot / vv;
            for (int j = 0; j < (int)v.size(); ++j)
                H[i][k + 1 + j] -= c * std::conj(v[j]);
        }
    }
}

bool complexEigenvalues(const DMat& A, CVec& values) {
    const int n = (int)A.size();
    if (n == 0) return false;
    const double matScale = denseMaxAbs(A);
    if (!std::isfinite(matScale)) return false;
    if (matScale == 0.0) {
        values.assign(n, std::complex<double>(0.0, 0.0));
        return true;
    }
    const double eps = std::numeric_limits<double>::epsilon();
    CMatD H = toComplex(A);
    complexHessenberg(H);
    values.clear();
    int hi = n - 1;
    int iter = 0;
    const int maxIter = 200 * n + 1000;
    while (hi >= 0 && iter < maxIter) {
        if (hi == 0) {
            values.push_back(H[0][0]);
            hi = -1;
            break;
        }
        int lo = hi;
        while (lo > 0) {
            const double scale =
                std::abs(H[lo - 1][lo - 1]) + std::abs(H[lo][lo]);
            const double ref = scale > 0.0 ? scale : matScale;
            if (std::abs(H[lo][lo - 1]) <= 10.0 * eps * ref) {
                H[lo][lo - 1] = 0.0;
                break;
            }
            --lo;
        }
        if (lo == hi) {
            values.push_back(H[hi][hi]);
            --hi;
            iter = 0;
            continue;
        }
        std::complex<double> mu;
        if (iter > 0 && iter % 10 == 0) {
            const double s =
                std::abs(H[hi][hi - 1]) +
                (hi - 1 > lo ? std::abs(H[hi - 1][hi - 2]) : 0.0);
            mu = std::complex<double>(0.75 * s, 0.4375 * s);
        } else {
            const std::complex<double> a = H[hi - 1][hi - 1];
            const std::complex<double> b = H[hi - 1][hi];
            const std::complex<double> c = H[hi][hi - 1];
            const std::complex<double> d = H[hi][hi];
            const std::complex<double> tr = a + d;
            const std::complex<double> disc =
                std::sqrt(tr * tr - 4.0 * (a * d - b * c));
            const std::complex<double> l1 = 0.5 * (tr + disc);
            const std::complex<double> l2 = 0.5 * (tr - disc);
            mu = (std::abs(l1 - d) <= std::abs(l2 - d)) ? l1 : l2;
        }
        if (!std::isfinite(mu.real()) || !std::isfinite(mu.imag()))
            return false;
        for (int i = lo; i <= hi; ++i) H[i][i] -= mu;
        struct Rot {
            int i;
            double c;
            std::complex<double> s;
        };
        std::vector<Rot> rots;
        for (int i = lo + 1; i <= hi; ++i) {
            const std::complex<double> p = H[i - 1][i - 1];
            const std::complex<double> q = H[i][i - 1];
            const double r = std::hypot(std::abs(p), std::abs(q));
            double cc = 1.0;
            std::complex<double> ss = 0.0;
            if (r < 1e-300) {
                cc = 1.0;
                ss = 0.0;
            } else if (std::abs(p) < 1e-300) {
                cc = 0.0;
                ss = std::conj(q) / std::abs(q);
            } else {
                cc = std::abs(p) / r;
                ss = (p / std::abs(p)) * std::conj(q) / r;
            }
            for (int j = 0; j < n; ++j) {
                const std::complex<double> x = H[i - 1][j];
                const std::complex<double> y = H[i][j];
                H[i - 1][j] = cc * x + ss * y;
                H[i][j] = -std::conj(ss) * x + cc * y;
            }
            rots.push_back({i, cc, ss});
        }
        // R Q with Q = G_1^H ... G_m^H: apply the right factors in order.
        for (const auto& rot : rots) {
            const int i = rot.i;
            for (int r = 0; r < n; ++r) {
                const std::complex<double> x = H[r][i - 1];
                const std::complex<double> y = H[r][i];
                H[r][i - 1] = rot.c * x + std::conj(rot.s) * y;
                H[r][i] = -rot.s * x + rot.c * y;
            }
        }
        for (int i = lo; i <= hi; ++i) H[i][i] += mu;
        ++iter;
        const double ref = std::max(
            matScale * 1e-12,
            std::abs(H[hi][hi]) + std::abs(H[hi - 1][hi - 1]));
        if (iter > 30 && std::abs(H[hi][hi - 1]) <= 1e-12 * ref) {
            H[hi][hi - 1] = 0.0;
        }
        if (!std::isfinite(H[hi][hi].real()) ||
            !std::isfinite(H[hi][hi].imag()))
            return false;
    }
    if (hi >= 0) return false;
    if ((int)values.size() != n) return false;
    const double sortTol = 1e-10 * matScale;
    std::sort(values.begin(), values.end(), [sortTol](const auto& a,
                                                      const auto& b) {
        if (std::fabs(a.real() - b.real()) > sortTol)
            return a.real() < b.real();
        return a.imag() < b.imag();
    });
    return true;
}

CVec complexEigenvector(const DMat& A, std::complex<double> lambda) {
    const int n = (int)A.size();
    CMatD B = toComplex(A);
    for (int i = 0; i < n; ++i) B[i][i] -= lambda;
    const double tol = 1e-9 * std::max(1e-300, denseMaxAbs(A));
    std::vector<int> pivots;
    CMatD R;
    const int rank = complexRref(B, tol, pivots, R);
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (std::find(pivots.begin(), pivots.end(), freeCol) != pivots.end()) continue;
        CVec v(n, 0.0);
        v[freeCol] = 1.0;
        for (int i = 0; i < rank; ++i) v[pivots[i]] = -R[i][freeCol];
        double norm = 0.0;
        for (const auto& z : v) norm += std::norm(z);
        norm = std::sqrt(norm);
        if (norm > 1e-12) {
            for (auto& z : v) z /= norm;
            return v;
        }
    }
    return {};
}

bool complexAvMinusLambdaVSmall(const DMat& A, const CVec& v,
                                std::complex<double> lambda) {
    const int n = (int)A.size();
    if ((int)v.size() != n) return false;
    double scale = std::max(1e-300, denseMaxAbs(A));
    double vnorm = 0.0;
    for (const auto& z : v) vnorm += std::norm(z);
    vnorm = std::sqrt(vnorm);
    if (vnorm < 1e-13) return false;
    double residual = 0.0;
    for (int i = 0; i < n; ++i) {
        std::complex<double> s = -lambda * v[i];
        for (int j = 0; j < n; ++j) s += A[i][j] * v[j];
        residual += std::norm(s);
    }
    residual = std::sqrt(residual);
    return residual <= 1e-6 * scale * vnorm;
}

std::string eigenValueText(const CVec& values) {
    std::string s;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) s += ",   ";
        s += "lambda_" + std::to_string(i + 1) + " = " +
             complexText(values[i].real(), values[i].imag(), 8);
    }
    return s;
}

} // namespace

Result linalgNumericEigen(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_eigen", "lambda");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "2, 1; 1, 2"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    const double matScale = std::max(1e-300, denseMaxAbs(A));
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    struct EigenPair {
        std::complex<double> lambda;
        CVec v;
    };
    std::vector<EigenPair> pairs;
    CVec values;
    if (denseSymmetric(A)) {
        std::vector<double> vals;
        std::vector<std::vector<double>> vecs;
        if (!jacobiEigen(A, vals, vecs)) {
            failCode(r, "linalg_unavailable");
            return r;
        }
        for (int j = 0; j < n; ++j) {
            const double lambda = vals[j];
            values.push_back(std::complex<double>(lambda, 0.0));
            CVec v(n, 0.0);
            for (int i = 0; i < n; ++i)
                v[i] = std::complex<double>(vecs[i][j], 0.0);
            pairs.push_back({std::complex<double>(lambda, 0.0), std::move(v)});
        }
        addStep(r, "step.title.find_the_eigenvalues",
                Sym(eigenValueText(values)),
                "step.note.a_symmetric_matrix_has_real_eigenvalues");
    } else {
        if (!complexEigenvalues(A, values)) {
            failCode(r, "linalg_eigenvalues_unavailable");
            return r;
        }
        addStep(r, "step.title.find_the_eigenvalues",
                Sym(eigenValueText(values)),
                "step.note.eigenvalues_are_the_roots_of_the_characteristic_polynomial");
        // Group repeated eigenvalues to report the algebraic multiplicity.
        std::vector<std::complex<double>> distinct;
        std::vector<int> algebraic;
        for (const auto& z : values) {
            bool found = false;
            for (size_t k = 0; k < distinct.size(); ++k) {
                const double tol =
                    1e-6 * std::max({std::abs(z), std::abs(distinct[k]),
                                     1e-12 * matScale});
                if (std::abs(z - distinct[k]) <= tol) {
                    ++algebraic[k];
                    found = true;
                    break;
                }
            }
            if (!found) {
                distinct.push_back(z);
                algebraic.push_back(1);
            }
        }
        int geometricTotal = 0;
        for (size_t k = 0; k < distinct.size(); ++k) {
            const CVec v = complexEigenvector(A, distinct[k]);
            if (!v.empty()) {
                pairs.push_back({distinct[k], v});
                ++geometricTotal;
            }
            if (algebraic[k] > 1 && !v.empty()) {
                // Try to complete the eigenspace for a repeated eigenvalue.
                CMatD B = toComplex(A);
                for (int i = 0; i < n; ++i) B[i][i] -= distinct[k];
                const double tol = 1e-9 * matScale;
                std::vector<int> pivots;
                CMatD R;
                const int rank = complexRref(B, tol, pivots, R);
                for (int freeCol = 0; freeCol < n; ++freeCol) {
                    if (std::find(pivots.begin(), pivots.end(), freeCol) !=
                        pivots.end())
                        continue;
                    CVec w(n, 0.0);
                    w[freeCol] = 1.0;
                    for (int i = 0; i < rank; ++i)
                        w[pivots[i]] = -R[i][freeCol];
                    double nw = 0.0;
                    for (const auto& z : w) nw += std::norm(z);
                    nw = std::sqrt(nw);
                    if (nw < 1e-12) continue;
                    for (auto& z : w) z /= nw;
                    bool duplicate = false;
                    for (const auto& old : pairs)
                        if (old.v.size() == w.size()) {
                            std::complex<double> overlap = 0.0;
                            for (size_t i = 0; i < w.size(); ++i)
                                overlap += std::conj(old.v[i]) * w[i];
                            if (std::abs(overlap) > 1.0 - 1e-8) duplicate = true;
                        }
                    if (!duplicate) {
                        pairs.push_back({distinct[k], w});
                        ++geometricTotal;
                    }
                }
            }
        }
        if (geometricTotal < n) r.warnings.push_back("warning.matrix_defective");
    }
    std::string vecText;
    for (size_t k = 0; k < pairs.size(); ++k) {
        if (k) vecText += ",   ";
        vecText += "v_" + std::to_string(k + 1) + " = (";
        for (int i = 0; i < n; ++i) {
            if (i) vecText += ", ";
            vecText += complexText(pairs[k].v[i].real(), pairs[k].v[i].imag(), 6);
        }
        vecText += ")";
    }
    if (!vecText.empty()) {
        addStep(r, "step.title.find_the_eigenvectors", Sym(vecText),
                "step.note.eigenvectors_solve_a_minus_lambda_i_v_0");
    }
    bool residualsOk = !pairs.empty();
    for (const auto& pair : pairs) {
        if (!complexAvMinusLambdaVSmall(A, pair.v, pair.lambda))
            residualsOk = false;
    }
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v", residualsOk, "", "",
             "A v = lambda v");
    if (denseSymmetric(A)) {
        addCheck(r, "check.eigenvectors_are_independent",
                 (int)pairs.size() == n && residualsOk, "", "",
                 "orthonormal eigenvectors");
    }
    r.solution = Sym(eigenValueText(values));
    for (size_t i = 0; i < values.size(); ++i)
        r.functions.push_back("lambda_" + std::to_string(i + 1) + " = " +
                              complexText(values[i].real(), values[i].imag(), 8));
    for (size_t k = 0; k < pairs.size(); ++k) {
        std::string line = "v_" + std::to_string(k + 1) + " = (";
        for (int i = 0; i < n; ++i) {
            if (i) line += ", ";
            line += complexText(pairs[k].v[i].real(), pairs[k].v[i].imag(), 6);
        }
        line += ")";
        r.functions.push_back(line);
    }
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
