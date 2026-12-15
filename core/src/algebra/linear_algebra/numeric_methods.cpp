// Infinit Lab — linear algebra workbenches: numeric_methods implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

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
    if (!parseMatrixText(req.matrixText("matrix", "4, 2; 2, 3"), A, code, 6)) {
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
        } else if (v <= 1e-10) {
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
                    if (ok && std::isfinite(v) && v <= 1e-12) {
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

void fillOrthonormalColumn(std::vector<std::vector<double>>& U, int rows,
                           int col) {
    const int cols = (int)U.front().size();
    for (int e = 0; e < rows; ++e) {
        std::vector<double> v(rows, 0.0);
        v[e] = 1.0;
        for (int j = 0; j < col; ++j) {
            const double d = dotNumeric(v, [&] {
                std::vector<double> c(rows, 0.0);
                for (int i = 0; i < rows; ++i) c[i] = U[i][j];
                return c;
            }());
            for (int i = 0; i < rows; ++i) v[i] -= d * U[i][j];
        }
        double norm = 0.0;
        for (int i = 0; i < rows; ++i) norm += v[i] * v[i];
        norm = std::sqrt(norm);
        if (norm > 1e-8) {
            for (int i = 0; i < rows; ++i) U[i][col] = v[i] / norm;
            (void)cols;
            return;
        }
    }
    for (int i = 0; i < rows; ++i) U[i][col] = 0.0;
    if (rows > 0) U[0][col] = 1.0;
}

SvdData computeSvd(const std::vector<std::vector<double>>& A) {
    SvdData out;
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    if (m >= n) {
        std::vector<std::vector<double>> B(n, std::vector<double>(n, 0.0));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                double s = 0.0;
                for (int k = 0; k < m; ++k) s += A[k][i] * A[k][j];
                B[i][j] = s;
            }
        std::vector<double> ev;
        std::vector<std::vector<double>> V;
        jacobiEigen(B, ev, V);
        out.sv.resize(n);
        out.V.assign(n, std::vector<double>(n, 0.0));
        for (int j = 0; j < n; ++j) {
            out.sv[j] = std::sqrt(std::max(ev[j], 0.0));
            for (int i = 0; i < n; ++i) out.V[i][j] = V[i][j];
        }
        // A zero eigenvalue of A^T A comes back as round-off, and its square
        // root is far above the old absolute threshold.  Cut relative to the
        // largest singular value so the rank and the null directions stay
        // clean.
        double smax = 0.0;
        for (double v : out.sv) smax = std::max(smax, v);
        const double cutoff = 1e-7 * smax;
        for (int j = 0; j < n; ++j)
            if (out.sv[j] <= cutoff) out.sv[j] = 0.0;
        out.U.assign(m, std::vector<double>(n, 0.0));
        for (int j = 0; j < n; ++j) {
            if (out.sv[j] > 0.0) {
                for (int i = 0; i < m; ++i) {
                    double s = 0.0;
                    for (int k = 0; k < n; ++k)
                        s += A[i][k] * out.V[k][j];
                    out.U[i][j] = s / out.sv[j];
                }
            } else {
                fillOrthonormalColumn(out.U, m, j);
            }
        }
        out.S.assign(n, std::vector<double>(n, 0.0));
        for (int i = 0; i < n; ++i) out.S[i][i] = out.sv[i];
    } else {
        std::vector<std::vector<double>> B(m, std::vector<double>(m, 0.0));
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < m; ++j) {
                double s = 0.0;
                for (int k = 0; k < n; ++k) s += A[i][k] * A[j][k];
                B[i][j] = s;
            }
        std::vector<double> ev;
        std::vector<std::vector<double>> U;
        jacobiEigen(B, ev, U);
        out.sv.resize(m);
        out.U.assign(m, std::vector<double>(m, 0.0));
        for (int j = 0; j < m; ++j) {
            out.sv[j] = std::sqrt(std::max(ev[j], 0.0));
            for (int i = 0; i < m; ++i) out.U[i][j] = U[i][j];
        }
        double smax = 0.0;
        for (double v : out.sv) smax = std::max(smax, v);
        const double cutoff = 1e-7 * smax;
        for (int j = 0; j < m; ++j)
            if (out.sv[j] <= cutoff) out.sv[j] = 0.0;
        out.V.assign(n, std::vector<double>(m, 0.0));
        for (int j = 0; j < m; ++j) {
            if (out.sv[j] > 0.0) {
                for (int i = 0; i < n; ++i) {
                    double s = 0.0;
                    for (int k = 0; k < m; ++k)
                        s += A[k][i] * out.U[k][j];
                    out.V[i][j] = s / out.sv[j];
                }
            } else {
                fillOrthonormalColumn(out.V, n, j);
            }
        }
        out.S.assign(m, std::vector<double>(m, 0.0));
        for (int i = 0; i < m; ++i) out.S[i][i] = out.sv[i];
    }
    for (double v : out.sv)
        if (v > 0.0) ++out.rank;
    return out;
}

Result linalgSvd(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_svd", "sigma");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "3, 0; 0, 2"), A, code, 6)) {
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
    addCheck(r, "check.svd_reconstructs_the_matrix", closeMatrix(rebuilt, N),
             "", "", "U S V^T = A");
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
             closeMatrix(AAplusA, N), "", "", "A A^+ A = A");

    const double smax = s.sv.empty() ? 0.0 : s.sv.front();
    const double smin = s.sv.empty() ? 0.0 : s.sv.back();
    std::string condition = smin > 0.0 ? numStr(smax / smin, 6) : "inf";
    r.solution = Sym("sigma = (" + sigmaText + "),   rank = " +
                     std::to_string(s.rank) + ",   cond(A) = " + condition);
    r.functions.push_back("U = " + matText(approxMatrix(s.U)));
    r.functions.push_back("S = " + matText(approxMatrix(s.S)));
    r.functions.push_back("V = " + matText(approxMatrix(s.V)));
    r.functions.push_back("A^+ = " + matText(approxMatrix(pinv)));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- norms
Result linalgNorm(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_norm", "norm");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, -2; 3, 4"), A, code, 6)) {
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
             spectral <= fro + 1e-8, "", "", "||A||_2 <= ||A||_F");
    addCheck(r, "check.norm_two_is_at_most_the_geometric_mean",
             spectral <= std::sqrt(one * inf) + 1e-8, "", "",
             "||A||_2 <= sqrt(||A||_1 ||A||_inf)");

    r.solution = Sym("||A||_1 = " + numStr(one, 6) + ",   ||A||_inf = " +
                     numStr(inf, 6) + ",   ||A||_2 = " +
                     numStr(spectral, 6) + ",   cond_2(A) = " +
                     (std::isfinite(cond) ? numStr(cond, 6) : "inf"));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- power iteration
// Largest eigenvalue magnitude from the characteristic polynomial.  Power
// iteration cannot separate eigenvalues of equal magnitude (a conjugate pair,
// or lambda and -lambda), so the converged pair is only accepted when it
// really is the dominant one.
double spectralRadiusNumeric(const SMat& A) {
    const int n = (int)A.size();
    const Ex lambda = Sym("lambda");
    SMat shifted(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            shifted[i][j] =
                (i == j) ? simp(Add(lambda, Mul(Num(-1), A[i][j])))
                         : simp(Mul(Num(-1), A[i][j]));
    Poly ch;
    if (!toPoly(simp(determinantByCofactors(shifted)), "lambda", ch) ||
        ch.deg() < 1)
        return -1.0;
    double rho = 0.0;
    for (const auto& z : charPolyRoots(ch)) rho = std::max(rho, std::abs(z));
    return rho;
}

Result linalgPowerIteration(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_power_iteration", "lambda");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 6)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    std::vector<Ex> startEx;
    std::vector<double> userStart(n, 1.0);
    const bool hasUserStart =
        parseVectorText(req.text("start", ""), startEx, code) &&
        (int)startEx.size() == n;
    if (hasUserStart) {
        for (int i = 0; i < n; ++i) {
            bool ok = false;
            userStart[i] = evalReal(startEx[i], {}, &ok);
            if (!ok) userStart[i] = 1.0;
        }
    }

    // Power iteration converges linearly at |lambda_2 / lambda_1|.  A fixed
    // 80-step budget left some matrices with a visible residual, so the
    // method now restarts from the coordinate vectors when the first start
    // does not converge, and refuses to present a pair that still fails
    // A v = lambda v.
    std::vector<double> bestX(n, 0.0), x(n, 0.0);
    double bestMu = 0.0;
    double bestResidual = 1e300;
    bool bestConverged = false;
    std::vector<std::vector<double>> snapshots;
    std::vector<double> snapshotMu;
    std::vector<int> snapshotIter;

    const int attempts = hasUserStart ? 1 : (n + 1);
    for (int attempt = 0; attempt < attempts; ++attempt) {
        if (hasUserStart) {
            x = userStart;
        } else {
            x.assign(n, 0.0);
            if (attempt == 0)
                x.assign(n, 1.0);
            else
                x[attempt - 1] = 1.0;
        }
        double norm = 0.0;
        for (double v : x) norm += v * v;
        norm = std::sqrt(norm);
        if (norm < 1e-14) continue;
        for (double& v : x) v /= norm;

        std::vector<std::vector<double>> attemptSnapshots;
        std::vector<double> attemptMu;
        std::vector<int> attemptIter;
        int nextCapture = 2;
        double mu = 0.0;
        // A ratio |lambda_2/lambda_1| close to one needs a long run; 4000
        // steps cover a ratio of 0.995 down to a residual of 1e-10.
        for (int iter = 1; iter <= 4000; ++iter) {
            std::vector<double> y(n, 0.0);
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) y[i] += N[i][j] * x[j];
            double ynorm = 0.0;
            for (double v : y) ynorm += v * v;
            ynorm = std::sqrt(ynorm);
            if (ynorm < 1e-14) break;
            for (int i = 0; i < n; ++i) x[i] = y[i] / ynorm;
            std::vector<double> ax(n, 0.0);
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) ax[i] += N[i][j] * x[j];
            mu = dotNumeric(x, ax);
            double stepResidual = 0.0;
            for (int i = 0; i < n; ++i) {
                const double d = ax[i] - mu * x[i];
                stepResidual += d * d;
            }
            stepResidual = std::sqrt(stepResidual);
            if (iter == 1 || iter >= nextCapture || stepResidual < 1e-12) {
                attemptSnapshots.push_back(x);
                attemptMu.push_back(mu);
                attemptIter.push_back(iter);
                if (iter >= nextCapture) nextCapture *= 2;
            }
            if (stepResidual < 1e-12) break;
        }
        std::vector<double> ax(n, 0.0);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) ax[i] += N[i][j] * x[j];
        double residual = 0.0;
        for (int i = 0; i < n; ++i) {
            const double d = ax[i] - mu * x[i];
            residual += d * d;
        }
        residual = std::sqrt(residual);
        // A start vector orthogonal to the dominant eigenvector converges to
        // the next eigenvalue.  Every attempt is a valid eigenpair, so keep
        // the converged one with the largest magnitude instead of the first
        // one that happens to converge.
        const bool converged = residual < 1e-8;
        bool take = false;
        if (converged) {
            if (!bestConverged || std::fabs(mu) > std::fabs(bestMu) + 1e-12)
                take = true;
        } else if (!bestConverged && residual < bestResidual) {
            take = true;
        }
        if (take) {
            bestResidual = residual;
            bestMu = mu;
            bestX = x;
            bestConverged = converged;
            snapshots = attemptSnapshots;
            snapshotMu = attemptMu;
            snapshotIter = attemptIter;
        }
    }

    for (size_t k = 0; k < snapshots.size(); ++k) {
        std::vector<Ex> v(n, Num(0));
        for (int i = 0; i < n; ++i) v[i] = approxEx(snapshots[k][i]);
        addStep(r, "step.title.iterate",
                Sym("k = " + std::to_string(snapshotIter[k]) +
                    ",   lambda = " + numStr(snapshotMu[k], 8) +
                    ",   x = " + tupleText(v)),
                "step.note.power_iteration_follows_the_dominant_eigenvector");
    }
    // Eight printed digits make a residual of 1e-5 invisible in the answer.
    if (bestResidual > 1e-5) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "linalg_power_iteration_not_converged";
        r.errorDetail = "||A x - lambda x|| = " + numStr(bestResidual, 6);
        return r;
    }
    double rho = -1.0;
    try {
        rho = spectralRadiusNumeric(A);
    } catch (...) {
        rho = -1.0;
    }
    if (rho > 0.0 && std::fabs(bestMu) < rho * (1.0 - 1e-6)) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "linalg_power_iteration_not_converged";
        r.errorDetail =
            "the eigenvalues of largest magnitude tie at " + numStr(rho, 6) +
            "; power iteration does not separate them";
        return r;
    }

    std::vector<Ex> xEx(n, Num(0));
    for (int i = 0; i < n; ++i) xEx[i] = approxEx(bestX[i]);
    addStep(r, "step.title.iterate",
            Sym("lambda = " + numStr(bestMu, 8) + ",   x = " +
                tupleText(xEx)),
            "step.note.power_iteration_follows_the_dominant_eigenvector");
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v", true, "", "",
             "||A x - lambda x|| = " + numStr(bestResidual, 4));
    r.solution = Sym("lambda_1 = " + numStr(bestMu, 8) + ",   v_1 = " +
                     tupleText(xEx));
    r.functions.push_back("lambda_1 = " + numStr(bestMu, 8));
    r.functions.push_back("v_1 = " + tupleText(xEx));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- QR algorithm
// Householder reduction of a symmetric matrix to tridiagonal form
// (Trefethen & Bau, Algorithm 26.1).  On a tridiagonal matrix a negligible
// subdiagonal entry really does split off a converged eigenvalue, which is
// what makes deflation in the shifted QR iteration valid.
void tridiagonalizeSymmetric(std::vector<std::vector<double>>& T) {
    const int n = (int)T.size();
    for (int k = 0; k + 2 < n; ++k) {
        double norm = 0.0;
        for (int i = k + 1; i < n; ++i) norm += T[i][k] * T[i][k];
        norm = std::sqrt(norm);
        if (norm < 1e-300) continue;
        std::vector<double> v(n - k - 1, 0.0);
        for (int i = k + 1; i < n; ++i) v[i - k - 1] = T[i][k];
        const double alpha = v[0] >= 0.0 ? -norm : norm;
        v[0] -= alpha;
        double vv = 0.0;
        for (double t : v) vv += t * t;
        if (vv < 1e-300) continue;
        std::vector<double> y(n, 0.0);
        for (int i = 0; i < n; ++i) {
            double s = 0.0;
            for (int t = 0; t < (int)v.size(); ++t)
                s += T[i][k + 1 + t] * v[t];
            y[i] = s;
        }
        double c = 0.0;
        for (int t = 0; t < (int)v.size(); ++t) c += v[t] * y[k + 1 + t];
        for (int i = k + 1; i < n; ++i)
            for (int j = k + 1; j < n; ++j)
                T[i][j] -= 2.0 / vv *
                               (v[i - k - 1] * y[j] + y[i] * v[j - k - 1]) -
                           4.0 * c / (vv * vv) * v[i - k - 1] * v[j - k - 1];
        for (int i = k + 2; i < n; ++i) T[i][k] = T[k][i] = 0.0;
        T[k + 1][k] = T[k][k + 1] = alpha;
    }
}

// Householder QR (Trefethen & Bau, Algorithm 10.1).  The shifted matrix in the
// QR iteration is nearly singular, and modified Gram-Schmidt loses
// orthogonality exactly there, so the reflector form is used instead.
void householderQr(const std::vector<std::vector<double>>& A,
                   std::vector<std::vector<double>>& Q,
                   std::vector<std::vector<double>>& R) {
    const int n = (int)A.size();
    R = A;
    Q.assign(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) Q[i][i] = 1.0;
    for (int k = 0; k + 1 < n; ++k) {
        double norm = 0.0;
        for (int i = k; i < n; ++i) norm += R[i][k] * R[i][k];
        norm = std::sqrt(norm);
        if (norm < 1e-300) continue;
        std::vector<double> v(n - k, 0.0);
        for (int i = k; i < n; ++i) v[i - k] = R[i][k];
        const double alpha = v[0] >= 0.0 ? -norm : norm;
        v[0] -= alpha;
        double vv = 0.0;
        for (double t : v) vv += t * t;
        if (vv < 1e-300) continue;
        for (int j = k; j < n; ++j) {
            double d = 0.0;
            for (int i = k; i < n; ++i) d += v[i - k] * R[i][j];
            d = 2.0 * d / vv;
            for (int i = k; i < n; ++i) R[i][j] -= d * v[i - k];
        }
        for (int i = 0; i < n; ++i) {
            double d = 0.0;
            for (int t = k; t < n; ++t) d += Q[i][t] * v[t - k];
            d = 2.0 * d / vv;
            for (int t = k; t < n; ++t) Q[i][t] -= d * v[t - k];
        }
    }
}

Result linalgQrAlgorithm(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_qr_algorithm", "lambda");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 6)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    if (!symmetricMatrix(A)) {
        failCode(r, "linalg_not_symmetric");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    const int n = (int)N.size();
    double initialOff = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) initialOff += N[i][j] * N[i][j];
    initialOff = std::sqrt(initialOff);
    std::vector<std::vector<double>> Ak = N;
    double finalOff = initialOff;
    tridiagonalizeSymmetric(Ak);
    // Shifted QR with deflation (Trefethen & Bau, Algorithm 25.2).  A shift
    // near the trailing eigenvalue makes the last subdiagonal entry vanish
    // quickly, and the active block then shrinks by one.
    int active = n;
    int iterations = 0;
    while (active > 1 && iterations < 200) {
        int lo = active - 1;
        while (lo > 0) {
            const double scale = std::fabs(Ak[lo - 1][lo - 1]) +
                                 std::fabs(Ak[lo][lo]);
            if (std::fabs(Ak[lo][lo - 1]) <= 1e-14 * std::max(1.0, scale))
                break;
            --lo;
        }
        if (lo == active - 1) {
            Ak[active - 1][active - 2] = 0.0;
            Ak[active - 2][active - 1] = 0.0;
            --active;
            continue;
        }
        ++iterations;
        const double a = Ak[active - 2][active - 2];
        const double b = Ak[active - 2][active - 1];
        const double d = Ak[active - 1][active - 1];
        double mu = d;
        if (std::fabs(b) > 1e-300) {
            const double delta = 0.5 * (a - d);
            const double sign = delta >= 0.0 ? 1.0 : -1.0;
            mu = d - b * b / (delta + sign * std::sqrt(delta * delta + b * b));
        }
        const int size = active - lo;
        std::vector<std::vector<double>> B(size, std::vector<double>(size, 0.0));
        for (int i = 0; i < size; ++i)
            for (int j = 0; j < size; ++j)
                B[i][j] = Ak[lo + i][lo + j] - (i == j ? mu : 0.0);
        std::vector<std::vector<double>> Qb, Rb;
        householderQr(B, Qb, Rb);
        const std::vector<std::vector<double>> C = multiplyNumeric(Rb, Qb);
        for (int i = 0; i < size; ++i)
            for (int j = 0; j < size; ++j)
                Ak[lo + i][lo + j] = C[i][j] + (i == j ? mu : 0.0);
        for (int i = lo; i < active; ++i)
            for (int j = i + 1; j < active; ++j) {
                const double avg = 0.5 * (Ak[i][j] + Ak[j][i]);
                Ak[i][j] = Ak[j][i] = avg;
            }
        // The QR step preserves the tridiagonal band; drop the round-off that
        // appears just outside it so the deflation test stays meaningful.
        for (int i = lo; i < active; ++i)
            for (int j = lo; j < active; ++j)
                if (i - j > 1 || j - i > 1) Ak[i][j] = 0.0;
        finalOff = 0.0;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) finalOff += Ak[i][j] * Ak[i][j];
        finalOff = std::sqrt(finalOff);
        if (iterations == 1 || iterations % 5 == 0) {
            addStep(r, "step.title.qr_iteration",
                    Sym("A_" + std::to_string(iterations) + " = " + matText(
                            approxMatrix(Ak)) + ",   offdiag = " +
                        numStr(finalOff, 6)),
                    "step.note.the_qr_iteration_pushes_the_matrix_toward_triangular_form");
        }
    }
    finalOff = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) finalOff += Ak[i][j] * Ak[i][j];
    finalOff = std::sqrt(finalOff);
    addCheck(r, "check.qr_iteration_reduces_the_off_diagonal_part",
             finalOff <= initialOff + 1e-9, "", "",
             "offdiag(A_k) decreases");
    if (finalOff > 1e-6) r.warnings.push_back("warning.qr_not_converged");
    std::vector<Ex> values(n, Num(0));
    std::string list;
    for (int i = 0; i < n; ++i) {
        values[i] = approxEx(Ak[i][i]);
        if (i) list += ",   ";
        list += "lambda_" + std::to_string(i + 1) + " = " +
                numStr(Ak[i][i], 8);
    }
    addStep(r, "step.title.find_the_eigenvalues", Sym(list),
            "step.note.a_converged_qr_iteration_exposes_the_eigenvalues_on_the_diagonal");
    r.solution = Sym(list);
    for (int i = 0; i < n; ++i)
        r.functions.push_back("lambda_" + std::to_string(i + 1) + " = " +
                              numStr(Ak[i][i], 8));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- iterative solvers
Result linalgIterative(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_iterative", "x");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "4, 1; 1, 3"), A, code, 6)) {
        failCode(r, code);
        return r;
    }
    std::vector<Ex> b;
    if (!parseVectorText(req.text("rhs", "1, 2"), b, code)) {
        failCode(r, "linalg_bad_rhs");
        return r;
    }
    const int n = (int)A.size();
    if (A.size() != A.front().size() || (int)b.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   b = " + tupleText(b)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    std::vector<double> rhs(n, 0.0);
    for (int i = 0; i < n; ++i) {
        if (hasSymbols(b[i])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        rhs[i] = evalReal(b[i], {}, &ok);
        if (!ok) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
    }
    for (int i = 0; i < n; ++i)
        if (std::fabs(N[i][i]) < 1e-14) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
    const bool gaussSeidel = req.text("method", "jacobi") == "gauss_seidel";
    std::vector<double> x(n, 0.0);
    std::vector<double> old(n, 0.0);
    double initialResidual = 0.0;
    for (int i = 0; i < n; ++i) initialResidual += rhs[i] * rhs[i];
    initialResidual = std::sqrt(initialResidual);
    int lastIteration = 0;
    bool blewUp = false;
    for (int iter = 1; iter <= 1000; ++iter) {
        lastIteration = iter;
        old = x;
        for (int i = 0; i < n; ++i) {
            double s = rhs[i];
            for (int j = 0; j < n; ++j) {
                if (j == i) continue;
                s -= N[i][j] * (gaussSeidel ? x[j] : old[j]);
            }
            x[i] = s / N[i][i];
        }
        double change = 0.0;
        for (int i = 0; i < n; ++i)
            change = std::max(change, std::fabs(x[i] - old[i]));
        if (iter == 1 || iter % 4 == 0 || change < 1e-14) {
            addStep(r, "step.title.iterate",
                    Sym("k = " + std::to_string(iter) + ",   x = " +
                        tupleText([&] {
                            std::vector<Ex> v(n, Num(0));
                            for (int i = 0; i < n; ++i) v[i] = approxEx(x[i]);
                            return v;
                        }())),
                    "step.note.jacobi_and_gauss_seidel_trade_storage_for_iterations");
        }
        double magnitude = 0.0;
        for (double v : x) magnitude = std::max(magnitude, std::fabs(v));
        if (magnitude > 1e6) {
            blewUp = true;
            break;
        }
        if (change < 1e-15) break;
    }
    std::vector<double> ax(n, 0.0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) ax[i] += N[i][j] * x[j];
    double residual = 0.0;
    for (int i = 0; i < n; ++i) residual += (ax[i] - rhs[i]) * (ax[i] - rhs[i]);
    residual = std::sqrt(residual);
    // A residual is meaningful only relative to the size of b.  The plan
    // forbids presenting an unverified iterate as the answer, so a divergence
    // or a residual above 1e-5 relative is an error, not a warning.
    const double tolerance = 1e-5 * std::max(1.0, initialResidual);
    const bool diverged =
        blewUp || (initialResidual > 0.0 && residual > initialResidual);
    addCheck(r, "check.iterative_residual_is_small", residual <= tolerance,
             "", "", "||A x - b|| = " + numStr(residual, 4));
    if (diverged || residual > tolerance) {
        r.ok = false;
        r.verified = false;
        r.errorCode = diverged ? "linalg_iterative_diverged"
                               : "linalg_iterative_not_converged";
        r.errorDetail = "||A x - b|| = " + numStr(residual, 6) +
                        ", tolerance = " + numStr(tolerance, 6);
        return r;
    }
    std::vector<Ex> xEx(n, Num(0));
    for (int i = 0; i < n; ++i) xEx[i] = approxEx(x[i]);
    r.solution = Sym("x = " + tupleText(xEx) +
                     ",   ||A x - b|| = " + numStr(residual, 6));
    r.functions.push_back("x = " + tupleText(xEx));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- linear programming
Result linalgLp(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_lp", "z");
    std::vector<Ex> c;
    std::string code;
    if (!parseVectorText(req.text("objective", "3, 2"), c, code) ||
        (int)c.size() != 2) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    SMat A;
    if (!parseMatrixText(req.text("constraints", "1, 1; 1, 0; 0, 1"), A,
                         code, 8) ||
        (int)A.front().size() != 2) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    std::vector<Ex> b;
    if (!parseVectorText(req.text("bounds", "4, 2, 3"), b, code) ||
        b.size() != A.size()) {
        failCode(r, "linalg_bad_rhs");
        return r;
    }
    const int m = (int)A.size();
    addStep(r, "step.title.write_the_problem",
            Sym("max " + tupleText(c) + " . x   s.t.   A x <= b,   x >= 0"),
            "step.note.the_simplex_method_walks_between_vertices");
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   b = " + tupleText(b) +
                ",   c = " + tupleText(c)));

    std::vector<std::vector<double>> Ad(m, std::vector<double>(2, 0.0));
    std::vector<double> bd(m, 0.0), cd(2, 0.0);
    for (int i = 0; i < m; ++i) {
        if (hasSymbols(b[i])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        bd[i] = evalReal(b[i], {}, &ok);
        if (!ok) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        if (bd[i] < -1e-12) {
            failCode(r, "linalg_lp_negative_rhs");
            return r;
        }
        for (int j = 0; j < 2; ++j) {
            if (hasSymbols(A[i][j])) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
            Ad[i][j] = evalReal(A[i][j], {}, &ok);
            if (!ok) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
        }
    }
    for (int j = 0; j < 2; ++j) {
        if (hasSymbols(c[j])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        cd[j] = evalReal(c[j], {}, &ok);
        if (!ok) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
    }

    const int cols = 2 + m + 1;
    std::vector<std::vector<double>> T(m + 1,
                                       std::vector<double>(cols, 0.0));
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < 2; ++j) T[i][j] = Ad[i][j];
        T[i][2 + i] = 1.0;
        T[i][cols - 1] = bd[i];
    }
    for (int j = 0; j < 2; ++j) T[m][j] = -cd[j];
    std::vector<int> basis(m, 0);
    for (int i = 0; i < m; ++i) basis[i] = 2 + i;
    addStep(r, "step.title.build_the_tableau",
            Sym("T = " + matText(approxMatrix(T))),
            "step.note.the_tableau_holds_the_slacks_and_the_reduced_costs");

    bool unbounded = false;
    for (int iter = 0; iter < 50; ++iter) {
        int enter = -1;
        double best = -1e-9;
        for (int j = 0; j < cols - 1; ++j)
            if (T[m][j] < best) {
                best = T[m][j];
                enter = j;
            }
        if (enter < 0) break;
        int leave = -1;
        double bestRatio = 1e18;
        for (int i = 0; i < m; ++i) {
            if (T[i][enter] > 1e-9) {
                const double ratio = T[i][cols - 1] / T[i][enter];
                if (ratio < bestRatio - 1e-12) {
                    bestRatio = ratio;
                    leave = i;
                }
            }
        }
        if (leave < 0) {
            unbounded = true;
            break;
        }
        const double pivot = T[leave][enter];
        for (int j = 0; j < cols; ++j) T[leave][j] /= pivot;
        for (int i = 0; i <= m; ++i) {
            if (i == leave) continue;
            const double factor = T[i][enter];
            if (std::fabs(factor) < 1e-15) continue;
            for (int j = 0; j < cols; ++j) T[i][j] -= factor * T[leave][j];
        }
        basis[leave] = enter;
        addStep(r, "step.title.eliminate",
                Sym("pivot row " + std::to_string(leave + 1) + ", column " +
                    std::to_string(enter + 1)),
                "step.note.the_simplex_method_walks_between_vertices");
    }
    if (unbounded) {
        failCode(r, "linalg_lp_unbounded");
        return r;
    }
    std::vector<double> x(2, 0.0);
    for (int i = 0; i < m; ++i)
        if (basis[i] < 2) x[basis[i]] = T[i][cols - 1];
    const double value = cd[0] * x[0] + cd[1] * x[1];
    bool feasible = true;
    for (int i = 0; i < m; ++i) {
        double lhs = Ad[i][0] * x[0] + Ad[i][1] * x[1];
        if (lhs > bd[i] + 1e-7) feasible = false;
    }
    if (!feasible) {
        failCode(r, "linalg_lp_infeasible");
        return r;
    }
    addCheck(r, "check.simplex_vertex_is_feasible", feasible, "", "",
             "A x <= b, x >= 0");
    addStep(r, "step.title.read_the_optimum",
            Sym("x = (" + numStr(x[0], 8) + ", " + numStr(x[1], 8) +
                "),   z = " + numStr(value, 8)),
            "step.note.the_optimum_is_attained_at_a_vertex");
    r.solution = Sym("x = (" + numStr(x[0], 6) + ", " + numStr(x[1], 6) +
                     "),   z = " + numStr(value, 6));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- matrix games
Result linalgGame(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_game", "v");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "3, 0; 0, 2"), A, code, 6)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != 2 || A.front().size() != 2) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    double a[2][2];
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j) {
            if (hasSymbols(A[i][j])) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
            bool ok = false;
            a[i][j] = evalReal(A[i][j], {}, &ok);
            if (!ok) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
        }
    const double rowMin0 = std::min(a[0][0], a[0][1]);
    const double rowMin1 = std::min(a[1][0], a[1][1]);
    const double maximin = std::max(rowMin0, rowMin1);
    const double colMax0 = std::max(a[0][0], a[1][0]);
    const double colMax1 = std::max(a[0][1], a[1][1]);
    const double minimax = std::min(colMax0, colMax1);

    if (std::fabs(maximin - minimax) < 1e-9) {
        const int row = rowMin0 >= rowMin1 ? 0 : 1;
        const int col = colMax0 <= colMax1 ? 0 : 1;
        addStep(r, "step.title.find_the_saddle_point",
                Sym("maximin = minimax = " + numStr(maximin, 8) +
                    ",   row " + std::to_string(row + 1) + ", column " +
                    std::to_string(col + 1)),
                "step.note.a_saddle_point_is_a_pure_strategy_equilibrium");
        // Report the pure equilibrium in the same strategy-vector shape as
        // the mixed case, so the answer always has one readable form.
        const std::string rowStrategy = row == 0 ? "(1, 0)" : "(0, 1)";
        const std::string colStrategy = col == 0 ? "(1, 0)" : "(0, 1)";
        r.solution = Sym("value = " + numStr(maximin, 8) +
                         ",   row strategy = " + rowStrategy +
                         ",   column strategy = " + colStrategy);
        return r;
    }

    const double denom = a[0][0] + a[1][1] - a[0][1] - a[1][0];
    if (std::fabs(denom) < 1e-12) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    const double value =
        (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / denom;
    const double p = (a[1][1] - a[1][0]) / denom;
    const double q = (a[1][1] - a[0][1]) / denom;
    addStep(r, "step.title.solve_the_mixed_game",
            Sym("p = " + numStr(p, 8) + ",   q = " + numStr(q, 8) +
                ",   value = " + numStr(value, 8)),
            "step.note.mixed_strategies_equalize_the_expected_payoffs");
    const double rowPayoff = p * (q * a[0][0] + (1.0 - q) * a[0][1]) +
                             (1.0 - p) * (q * a[1][0] + (1.0 - q) * a[1][1]);
    addCheck(r, "check.mixed_strategies_attain_the_value",
             std::fabs(rowPayoff - value) < 1e-7, "", "",
             "expected payoff = " + numStr(rowPayoff, 6));
    r.solution = Sym("value = " + numStr(value, 8) + ",   row strategy = (" +
                     numStr(p, 6) + ", " + numStr(1.0 - p, 6) +
                     "),   column strategy = (" + numStr(q, 6) + ", " +
                     numStr(1.0 - q, 6) + ")");
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
