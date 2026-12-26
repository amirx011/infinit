// infinit — linear algebra workbenches: spectral algorithms (power iteration, QR) implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <limits>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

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
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 8)) {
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
    double aScale = 0.0;
    for (const auto& row : N)
        for (double v : row) aScale = std::max(aScale, std::fabs(v));
    const double aRef = std::max(1e-300, aScale);
    const double convergeTol = 1e-8 * aRef;
    const double stepStopTol = 1e-12 * aRef;
    const double finalTol = 1e-5 * aRef;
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
            if (ynorm < 1e-14 * aRef) break;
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
            if (iter == 1 || iter >= nextCapture || stepResidual < stepStopTol) {
                attemptSnapshots.push_back(x);
                attemptMu.push_back(mu);
                attemptIter.push_back(iter);
                if (iter >= nextCapture) nextCapture *= 2;
            }
            if (stepResidual < stepStopTol) break;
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
        const bool converged = residual < convergeTol;
        bool take = false;
        if (converged) {
            if (!bestConverged ||
                std::fabs(mu) > std::fabs(bestMu) + 1e-12 * aRef)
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
    // Eight printed digits make a residual of 1e-5 relative to the scale
    // invisible in the answer.
    if (!std::isfinite(bestResidual) || bestResidual > finalTol) {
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
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 8)) {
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
    double aScale = 0.0;
    for (const auto& row : N)
        for (double v : row) aScale = std::max(aScale, std::fabs(v));
    const double aRef = std::max(1e-300, aScale);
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
            if (std::fabs(Ak[lo][lo - 1]) <=
                1e-14 * std::max(aRef, scale))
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
            mu = d - b * b / (delta + sign * std::hypot(delta, b));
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
                        numStr(finalOff, 8)),
                    "step.note.the_qr_iteration_pushes_the_matrix_toward_triangular_form");
        }
    }
    finalOff = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) finalOff += Ak[i][j] * Ak[i][j];
    finalOff = std::sqrt(finalOff);
    addCheck(r, "check.qr_iteration_reduces_the_off_diagonal_part",
             finalOff <= initialOff + 1e-9 * aRef, "", "",
             "offdiag(A_k) decreases");
    if (!std::isfinite(finalOff) || finalOff > 1e-6 * aRef) {
        r.warnings.push_back("warning.qr_not_converged");
        r.verified = false;
    }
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
    return r;
}


} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
