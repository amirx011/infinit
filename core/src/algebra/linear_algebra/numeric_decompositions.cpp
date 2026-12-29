// infinit — linear algebra workbenches: numeric decompositions (positive definite, SVD, norms) implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <limits>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

// ---------------------------------------------------------------- positive definite
Result linalgPositiveDefinite(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_positive_definite", "L");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "4, 2; 2, 3"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    if (!symmetricMatrix(A)) {
        failCode(r, "linalg_not_symmetric");
        return r;
    }

    double aScale = 0.0;
    for (const auto& row : A)
        for (const auto& entry : row) {
            bool ok = false;
            const double v = evalReal(entry, {}, &ok);
            if (ok && std::isfinite(v))
                aScale = std::max(aScale, std::fabs(v));
        }
    aScale = std::max(aScale, 1e-300);

    std::vector<Ex> minors;
    bool numericOk = true;
    bool positive = true;
    for (int k = 1; k <= n; ++k) {
        SMat sub(k, std::vector<Ex>(k, Num(0)));
        for (int i = 0; i < k; ++i)
            for (int j = 0; j < k; ++j) sub[i][j] = A[i][j];
        const Ex m = determinantByCofactors(sub);
        minors.push_back(m);
        if (hasSymbols(m)) {
            numericOk = false;
            continue;
        }
        bool ok = false;
        const double v = evalReal(m, {}, &ok);
        if (!ok || !std::isfinite(v)) {
            numericOk = false;
        } else if (v <= 1e-10 * std::pow(aScale, k)) {
            positive = false;
        }
    }
    std::string minorText;
    for (int k = 0; k < n; ++k) {
        if (k) minorText += ",   ";
        minorText += "D_" + std::to_string(k + 1) + " = " + plain(minors[k]);
    }
    addStep(r, "step.title.compute_the_leading_minors", Sym(minorText),
            "step.note.sylvester_criterion_checks_the_leading_minors");
    if (numericOk && !positive) {
        failCode(r, "linalg_not_positive_definite");
        return r;
    }

    SMat L(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j <= i; ++j) {
            Ex sum = A[i][j];
            for (int k = 0; k < j; ++k)
                sum = Add(sum, Mul(Num(-1), Mul(L[i][k], L[j][k])));
            sum = tidy(sum);
            if (i == j) {
                if (!hasSymbols(sum)) {
                    bool ok = false;
                    const double v = evalReal(sum, {}, &ok);
                    if (ok && std::isfinite(v) && v <= 1e-12 * aScale) {
                        failCode(r, "linalg_not_positive_definite");
                        return r;
                    }
                }
                L[i][j] = simp(Sqrt(sum));
            } else {
                if (zeroEx(L[j][j])) {
                    failCode(r, "linalg_not_positive_definite");
                    return r;
                }
                L[i][j] = tidy(Mul(sum, Pow(L[j][j], Num(-1))));
            }
        }
    }
    addStep(r, "step.title.build_cholesky",
            Sym("A = L L^T,   L = " + matText(L)),
            "step.note.cholesky_is_the_square_root_of_a_positive_definite_matrix");
    addCheck(r, "check.cholesky_reconstructs_the_matrix",
             matricesEqual(multiplyMatrices(L, transposeMatrix(L)), A), "", "",
             "L L^T = A");
    bool lower = true;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (!zeroEx(L[i][j])) lower = false;
    addCheck(r, "check.cholesky_is_lower_triangular", lower, "", "",
             "L is lower triangular");

    r.solution = Sym("A = L L^T,   L = " + matText(L));
    r.functions.push_back("L = " + matText(L));
    r.functions.push_back("L^T = " + matText(transposeMatrix(L)));
    if (!numericOk) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- SVD
double dotNumeric(const std::vector<double>& a, const std::vector<double>& b) {
    double s = 0.0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) s += a[i] * b[i];
    return s;
}

SvdData computeSvd(const std::vector<std::vector<double>>& A) {
    SvdData out;
    if (A.empty() || A.front().empty()) return out;
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    if (m >= n) {
        std::vector<std::vector<double>> B = A;
        std::vector<std::vector<double>> V(n, std::vector<double>(n, 0.0));
        for (int i = 0; i < n; ++i) V[i][i] = 1.0;
        // One-sided Jacobi on A itself, never on A^T A: squaring the condition
        // number would erase singular values below sqrt(eps) * sigma_max.
        for (int sweep = 0; sweep < 80; ++sweep) {
            bool changed = false;
            for (int p = 0; p < n; ++p) {
                for (int q = p + 1; q < n; ++q) {
                    double alpha = 0.0, beta = 0.0, gamma = 0.0;
                    for (int i = 0; i < m; ++i) {
                        alpha += B[i][p] * B[i][p];
                        beta += B[i][q] * B[i][q];
                        gamma += B[i][p] * B[i][q];
                    }
                    if (std::fabs(gamma) <=
                        1e-15 * std::sqrt(alpha) * std::sqrt(beta))
                        continue;
                    changed = true;
                    const double zeta = (beta - alpha) / (2.0 * gamma);
                    const double sign = zeta >= 0.0 ? 1.0 : -1.0;
                    const double t =
                        sign / (std::fabs(zeta) + std::sqrt(1.0 + zeta * zeta));
                    const double c = 1.0 / std::sqrt(1.0 + t * t);
                    const double s = c * t;
                    for (int i = 0; i < m; ++i) {
                        const double bp = B[i][p], bq = B[i][q];
                        B[i][p] = c * bp - s * bq;
                        B[i][q] = s * bp + c * bq;
                    }
                    for (int i = 0; i < n; ++i) {
                        const double vp = V[i][p], vq = V[i][q];
                        V[i][p] = c * vp - s * vq;
                        V[i][q] = s * vp + c * vq;
                    }
                }
            }
            if (!changed) break;
        }
        std::vector<std::pair<double, int>> order;
        for (int j = 0; j < n; ++j) {
            double ss = 0.0;
            for (int i = 0; i < m; ++i) ss += B[i][j] * B[i][j];
            order.emplace_back(std::sqrt(ss), j);
        }
        std::sort(order.begin(), order.end(),
                  [](const auto& a, const auto& b) { return a.first > b.first; });
        out.sv.assign(n, 0.0);
        out.U.assign(m, std::vector<double>(n, 0.0));
        out.V.assign(n, std::vector<double>(n, 0.0));
        out.S.assign(n, std::vector<double>(n, 0.0));
        const double smax = order.empty() ? 0.0 : order.front().first;
        // Rounding noise in the Jacobi iteration leaves singular values of a
        // rank-deficient matrix around a few eps * smax; a single eps fail
        // margin mistakes them for nonzero directions.  The conventional
        // rank-revealing threshold keeps those directions zero.
        const double cutoff = 64.0 * std::numeric_limits<double>::epsilon() *
                              std::max(m, n) * smax;
        for (int j = 0; j < n; ++j) {
            const int src = order[j].second;
            double sigma = order[j].first;
            if (sigma <= cutoff) sigma = 0.0;
            out.sv[j] = sigma;
            out.S[j][j] = sigma;
            for (int i = 0; i < n; ++i) out.V[i][j] = V[i][src];
            if (sigma > 0.0) {
                for (int i = 0; i < m; ++i) out.U[i][j] = B[i][src] / sigma;
            }
        }
        for (int j = 0; j < n; ++j) {
            if (out.sv[j] > 0.0) continue;
            for (int e = 0; e < m; ++e) {
                std::vector<double> v(m, 0.0);
                v[e] = 1.0;
                for (int j2 = 0; j2 < j; ++j2) {
                    double d = 0.0;
                    for (int i = 0; i < m; ++i) d += v[i] * out.U[i][j2];
                    for (int i = 0; i < m; ++i) v[i] -= d * out.U[i][j2];
                }
                double nv = 0.0;
                for (int i = 0; i < m; ++i) nv += v[i] * v[i];
                nv = std::sqrt(nv);
                if (nv > 1e-8) {
                    for (int i = 0; i < m; ++i) out.U[i][j] = v[i] / nv;
                    break;
                }
            }
        }
        for (int j = 0; j < n; ++j)
            if (out.sv[j] > cutoff) out.rank++;
    } else {
        std::vector<std::vector<double>> At(n, std::vector<double>(m, 0.0));
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j) At[j][i] = A[i][j];
        SvdData t = computeSvd(At);
        out.sv = t.sv;
        out.S = t.S;
        out.U = t.V; // m x m
        out.V = t.U; // n x m
        out.rank = t.rank;
    }
    return out;
}

Result linalgSvd(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_svd", "sigma");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "3, 0; 0, 2"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    const SvdData s = computeSvd(N);
    double nScale = 0.0;
    for (const auto& row : N)
        for (double v : row) nScale = std::max(nScale, std::fabs(v));
    const double nRef = std::max(1e-300, nScale);
    const int k = (int)s.sv.size();
    std::string sigmaText;
    for (int i = 0; i < k; ++i) {
        if (i) sigmaText += ",   ";
        sigmaText += "sigma_" + std::to_string(i + 1) + " = " +
                     numStr(s.sv[i], 8);
    }
    addStep(r, "step.title.compute_the_singular_values", Sym(sigmaText),
            "step.note.the_singular_values_are_the_square_roots_of_the_eigenvalues_of_a_t_a");
    addStep(r, "step.title.build_u_and_v",
            Sym("U = " + matText(approxMatrix(s.U)) + ",   S = " +
                matText(approxMatrix(s.S)) + ",   V = " +
                matText(approxMatrix(s.V))),
            "step.note.svd_diagonalizes_the_map_into_rotation_scale_rotation");

    const std::vector<std::vector<double>> Vt = transposeNumeric(s.V);
    const std::vector<std::vector<double>> rebuilt =
        multiplyNumeric(multiplyNumeric(s.U, s.S), Vt);
    addCheck(r, "check.svd_reconstructs_the_matrix",
             closeMatrix(rebuilt, N, 1e-7 * nRef), "", "",
             "U S V^T = A");
    const std::vector<std::vector<double>> UtU =
        multiplyNumeric(transposeNumeric(s.U), s.U);
    bool unit = true;
    for (int i = 0; i < (int)UtU.size(); ++i)
        for (int j = 0; j < (int)UtU[i].size(); ++j) {
            const double want = (i == j) ? 1.0 : 0.0;
            if (std::fabs(UtU[i][j] - want) > 1e-7) unit = false;
        }
    addCheck(r, "check.u_has_orthonormal_columns", unit, "", "",
             "U^T U = I");

    // Moore-Penrose pseudoinverse from the same factorization.
    const int rows = (int)N.size();
    const int cols = (int)N.front().size();
    std::vector<std::vector<double>> pinv(cols,
                                          std::vector<double>(rows, 0.0));
    for (int i = 0; i < cols; ++i)
        for (int j = 0; j < rows; ++j) {
            double sum = 0.0;
            for (int p = 0; p < k; ++p)
                if (s.sv[p] > 0.0)
                    sum += s.V[i][p] * (1.0 / s.sv[p]) * s.U[j][p];
            pinv[i][j] = sum;
        }
    addStep(r, "step.title.compute_the_pseudoinverse",
            Sym("A^+ = V S^+ U^T = " + matText(approxMatrix(pinv))),
            "step.note.the_pseudoinverse_inverts_only_the_nonzero_singular_directions");
    const std::vector<std::vector<double>> AAplusA =
        multiplyNumeric(multiplyNumeric(N, pinv), N);
    addCheck(r, "check.pseudoinverse_satisfies_the_penrose_identity",
             closeMatrix(AAplusA, N, 1e-7 * nRef), "", "",
             "A A^+ A = A");

    const double smax = s.sv.empty() ? 0.0 : s.sv.front();
    const double smin = s.sv.empty() ? 0.0 : s.sv.back();
    std::string condition = smin > 0.0 ? numStr(smax / smin, 6) : "inf";
    r.solution = Sym("sigma = (" + sigmaText + "),   rank = " +
                     std::to_string(s.rank) + ",   cond(A) = " + condition);
    r.functions.push_back("U = " + matText(approxMatrix(s.U)));
    r.functions.push_back("S = " + matText(approxMatrix(s.S)));
    r.functions.push_back("V = " + matText(approxMatrix(s.V)));
    r.functions.push_back("A^+ = " + matText(approxMatrix(pinv)));
    return r;
}

// ---------------------------------------------------------------- norms
Result linalgNorm(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_norm", "norm");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, -2; 3, 4"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    const int m = (int)N.size();
    const int n = (int)N.front().size();
    double one = 0.0, inf = 0.0, fro = 0.0;
    for (int j = 0; j < n; ++j) {
        double s = 0.0;
        for (int i = 0; i < m; ++i) s += std::fabs(N[i][j]);
        one = std::max(one, s);
    }
    for (int i = 0; i < m; ++i) {
        double s = 0.0;
        for (int j = 0; j < n; ++j) s += std::fabs(N[i][j]);
        inf = std::max(inf, s);
    }
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) fro += N[i][j] * N[i][j];
    fro = std::sqrt(fro);
    const SvdData s = computeSvd(N);
    const double spectral = s.sv.empty() ? 0.0 : s.sv.front();
    const double smin = s.sv.empty() ? 0.0 : s.sv.back();
    const double cond = smin > 0.0 ? spectral / smin : INFINITY;

    addStep(r, "step.title.compute_the_norms",
            Sym("||A||_1 = " + numStr(one, 8) + ",   ||A||_inf = " +
                numStr(inf, 8) + ",   ||A||_F = " + numStr(fro, 8)),
            "step.note.the_one_and_infinity_norms_are_maximum_column_and_row_sums");
    addStep(r, "step.title.compute_the_condition_number",
            Sym("||A||_2 = " + numStr(spectral, 8) + ",   cond_2(A) = " +
                (std::isfinite(cond) ? numStr(cond, 6) : "inf")),
            "step.note.the_condition_number_measures_error_amplification");
    addCheck(r, "check.spectral_norm_is_at_most_the_frobenius_norm",
             spectral <= fro + 1e-9 * std::max(1e-300, fro), "", "",
             "||A||_2 <= ||A||_F");
    const double geom = std::sqrt(one * inf);
    addCheck(r, "check.norm_two_is_at_most_the_geometric_mean",
             spectral <= geom + 1e-9 * std::max(1e-300, geom), "", "",
             "||A||_2 <= sqrt(||A||_1 ||A||_inf)");

    r.solution = Sym("||A||_1 = " + numStr(one, 6) + ",   ||A||_inf = " +
                     numStr(inf, 6) + ",   ||A||_2 = " +
                     numStr(spectral, 6) + ",   cond_2(A) = " +
                     (std::isfinite(cond) ? numStr(cond, 6) : "inf"));
    return r;
}


} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
