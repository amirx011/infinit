// infinit — advanced linear algebra: sparse iterative solvers and topics.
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

// ---------------------------------------------------------------- iterative methods
IterResult sparseCg(const SparseMatrix& A, const DVec& b, double tol,
                    int maxIter, const SparsePrecond* pre) {
    IterResult out;
    const int n = A.n;
    DVec x(n, 0.0), r = b, p = r, Ap(n, 0.0), z(n, 0.0);
    const bool usePre = pre && pre->kind != SparsePrecond::Kind::None &&
                        pre->kind == SparsePrecond::Kind::IC0;
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double target = tol * rawBnorm;
    out.residual = vectorNorm2(r);
    if (out.residual <= target) {
        out.converged = true;
        out.x = x;
        return out;
    }
    if (usePre) {
        if (!pre->apply(r, z)) {
            out.breakdown = true;
            return out;
        }
        p = z;
    } else {
        z = r;
    }
    double rr = 0.0;
    for (int i = 0; i < n; ++i) rr += r[i] * z[i];
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        Ap = sparseMultiply(A, p);
        double pAp = 0.0;
        for (int i = 0; i < n; ++i) pAp += p[i] * Ap[i];
        if (std::fabs(pAp) < 1e-300) {
            out.breakdown = true;
            break;
        }
        const double alpha = rr / pAp;
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        const double rrNew = [&] {
            double s = 0.0;
            for (double v : r) s += v * v;
            return s;
        }();
        out.residual = std::sqrt(rrNew);
        if (out.residual <= target) {
            out.converged = true;
            out.x = x;
            return out;
        }
        if (rrNew < 1e-300) break;
        if (usePre) {
            if (!pre->apply(r, z)) {
                out.breakdown = true;
                break;
            }
        } else {
            z = r;
        }
        double rzNew = 0.0;
        for (int i = 0; i < n; ++i) rzNew += r[i] * z[i];
        if (std::fabs(rzNew) < 1e-300 || !std::isfinite(rzNew)) {
            out.breakdown = true;
            break;
        }
        const double beta = rzNew / rr;
        for (int i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
        rr = rzNew;
    }
    out.x = x;
    out.residual = sparseResidual(A, x, b);
    return out;
}

IterResult sparseBiCGStab(const SparseMatrix& A, const DVec& b, double tol,
                          int maxIter, const SparsePrecond* pre) {
    IterResult out;
    const int n = A.n;
    DVec x(n, 0.0), r = b, rhat = b, p(n, 0.0), v(n, 0.0), s(n, 0.0), t(n, 0.0);
    const bool usePre = pre && pre->kind != SparsePrecond::Kind::None;
    DVec phat(n, 0.0), shat(n, 0.0);
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double target = tol * rawBnorm;
    out.residual = vectorNorm2(r);
    if (out.residual <= target) {
        out.converged = true;
        out.x = x;
        return out;
    }
    double rho = 1.0, alpha = 1.0, omega = 1.0;
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        double rhoNew = 0.0;
        for (int i = 0; i < n; ++i) rhoNew += rhat[i] * r[i];
        if (std::fabs(rhoNew) < 1e-300) {
            out.breakdown = true;
            break;
        }
        const double beta = (rhoNew / rho) * (alpha / omega);
        for (int i = 0; i < n; ++i)
            p[i] = r[i] + beta * (p[i] - omega * v[i]);
        if (usePre) {
            if (!pre->apply(p, phat)) {
                out.breakdown = true;
                break;
            }
        } else {
            phat = p;
        }
        v = sparseMultiply(A, phat);
        double rhatv = 0.0;
        for (int i = 0; i < n; ++i) rhatv += rhat[i] * v[i];
        if (std::fabs(rhatv) < 1e-300) {
            out.breakdown = true;
            break;
        }
        alpha = rhoNew / rhatv;
        for (int i = 0; i < n; ++i) s[i] = r[i] - alpha * v[i];
        const double snorm = vectorNorm2(s);
        if (snorm <= target) {
            for (int i = 0; i < n; ++i) x[i] += alpha * phat[i];
            out.residual = sparseResidual(A, x, b);
            if (out.residual <= target) {
                out.converged = true;
                out.x = x;
                return out;
            }
            if (!std::isfinite(out.residual)) {
                out.breakdown = true;
                break;
            }
            // The recursive residual fell below the target before the true
            // residual did.  Restart from the measured residual instead of
            // reporting a false convergence (large Laplacian systems lose the
            // recurrence after a few hundred steps).
            for (int i = 0; i < n; ++i) r[i] = b[i];
            DVec Ax = sparseMultiply(A, x);
            for (int i = 0; i < n; ++i) r[i] -= Ax[i];
            std::fill(p.begin(), p.end(), 0.0);
            std::fill(v.begin(), v.end(), 0.0);
            rho = alpha = omega = 1.0;
            continue;
        }
        if (usePre) {
            if (!pre->apply(s, shat)) {
                out.breakdown = true;
                break;
            }
        } else {
            shat = s;
        }
        t = sparseMultiply(A, shat);
        double tt = 0.0, ts = 0.0;
        for (int i = 0; i < n; ++i) {
            tt += t[i] * t[i];
            ts += t[i] * s[i];
        }
        if (tt < 1e-300) {
            out.breakdown = true;
            break;
        }
        omega = ts / tt;
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * phat[i] + omega * shat[i];
            r[i] = s[i] - omega * t[i];
        }
        out.residual = sparseResidual(A, x, b);
        if (out.residual <= target) {
            out.converged = true;
            out.x = x;
            return out;
        }
        if (!std::isfinite(out.residual)) {
            out.breakdown = true;
            break;
        }
        if (std::fabs(omega) < 1e-300) {
            out.breakdown = true;
            break;
        }
        rho = rhoNew;
    }
    out.x = x;
    out.residual = sparseResidual(A, x, b);
    return out;
}

IterResult sparseGmres(const SparseMatrix& A, const DVec& b, double tol,
                       int maxIter, int restart,
                       const SparsePrecond* pre) {
    IterResult out;
    const int n = A.n;
    DVec x(n, 0.0);
    const bool usePre = pre && pre->kind != SparsePrecond::Kind::None;
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double target = tol * rawBnorm;
    int total = 0;
    double residual = vectorNorm2(b);
    if (residual <= target) {
        out.converged = true;
        out.x = x;
        out.residual = residual;
        return out;
    }
    const int m = std::min(std::max(2, restart), n);
    while (total < maxIter && residual > target) {
        DVec r = b;
        DVec Ax = sparseMultiply(A, x);
        for (int i = 0; i < n; ++i) r[i] -= Ax[i];
        const double beta = vectorNorm2(r);
        if (beta <= target) break;
        std::vector<DVec> V(m + 1, DVec(n, 0.0));
        for (int i = 0; i < n; ++i) V[0][i] = r[i] / beta;
        DMat H(m + 1, DVec(m, 0.0));
        DVec cs(m, 0.0), sn(m, 0.0), g(m + 1, 0.0);
        g[0] = beta;
        int k = 0;
        for (; k < m && total < maxIter; ++k) {
            ++total;
            DVec wv = V[k];
            if (usePre && !pre->apply(V[k], wv)) {
                out.breakdown = true;
                break;
            }
            DVec w = sparseMultiply(A, wv);
            for (int j = 0; j <= k; ++j) {
                double h = 0.0;
                for (int i = 0; i < n; ++i) h += w[i] * V[j][i];
                H[j][k] = h;
                for (int i = 0; i < n; ++i) w[i] -= h * V[j][i];
            }
            // Reorthogonalize (CGS2) so loss of orthogonality cannot corrupt
            // the Arnoldi relation after a restart or near convergence.
            for (int j = 0; j <= k; ++j) {
                double h = 0.0;
                for (int i = 0; i < n; ++i) h += w[i] * V[j][i];
                H[j][k] += h;
                for (int i = 0; i < n; ++i) w[i] -= h * V[j][i];
            }
            const double hNext = vectorNorm2(w);
            H[k + 1][k] = hNext;
            if (hNext > 1e-300) {
                for (int i = 0; i < n; ++i) V[k + 1][i] = w[i] / hNext;
            }
            for (int j = 0; j < k; ++j) {
                const double t1 = cs[j] * H[j][k] + sn[j] * H[j + 1][k];
                const double t2 = -sn[j] * H[j][k] + cs[j] * H[j + 1][k];
                H[j][k] = t1;
                H[j + 1][k] = t2;
            }
            const double a = H[k][k], b2 = H[k + 1][k];
            const double r = std::hypot(a, b2);
            if (r < 1e-300) {
                cs[k] = 1.0;
                sn[k] = 0.0;
            } else {
                cs[k] = a / r;
                sn[k] = b2 / r;
            }
            H[k][k] = cs[k] * a + sn[k] * b2;
            H[k + 1][k] = 0.0;
            const double gk = g[k];
            g[k] = cs[k] * gk;
            g[k + 1] = -sn[k] * gk;
            residual = std::fabs(g[k + 1]);
            if (residual <= target) {
                ++k;
                break;
            }
            if (hNext < 1e-300) {
                ++k;
                break;
            }
        }
        if (k == 0) break;
        DVec y(k, 0.0);
        for (int i = k - 1; i >= 0; --i) {
            double s = g[i];
            for (int j = i + 1; j < k; ++j) s -= H[i][j] * y[j];
            if (std::fabs(H[i][i]) < 1e-300) {
                out.breakdown = true;
                break;
            }
            y[i] = s / H[i][i];
        }
        if (out.breakdown) break;
        DVec corr(n, 0.0);
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < n; ++i) corr[i] += V[j][i] * y[j];
        if (usePre && !pre->apply(corr, corr)) {
            out.breakdown = true;
            break;
        }
        for (int i = 0; i < n; ++i) x[i] += corr[i];
        residual = sparseResidual(A, x, b);
    }
    out.x = x;
    out.iterations = total;
    out.residual = sparseResidual(A, x, b);
    out.converged = out.residual <= target;
    return out;
}

IterResult sparseRelaxation(const SparseMatrix& A, const DVec& b, double tol,
                            int maxIter, bool gaussSeidel) {
    IterResult out;
    const int n = A.n;
    double aMax = 0.0;
    for (double v : A.val) aMax = std::max(aMax, std::fabs(v));
    const double aRef = std::max(1e-300, aMax);
    DVec diag(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k)
            if (A.col[k] == i) diag[i] = A.val[k];
        if (!std::isfinite(diag[i]) || std::fabs(diag[i]) < 1e-14 * aRef) {
            out.breakdown = true;
            return out;
        }
    }
    DVec x(n, 0.0), old(n, 0.0);
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double xBlowupLimit =
        1e8 * std::max(1.0, rawBnorm / aRef);
    const double target = tol * rawBnorm;
    double lastResidual = sparseResidual(A, x, b);
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        old = x;
        for (int i = 0; i < n; ++i) {
            double s = b[i];
            for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
                const int j = A.col[k];
                if (j == i) continue;
                s -= A.val[k] * (gaussSeidel ? x[j] : old[j]);
            }
            x[i] = s / diag[i];
        }
        double change = 0.0, magnitude = 0.0;
        bool nonFinite = false;
        for (int i = 0; i < n; ++i) {
            if (!std::isfinite(x[i]))
                nonFinite = true;
            else
                magnitude = std::max(magnitude, std::fabs(x[i]));
            change = std::max(change, std::fabs(x[i] - old[i]));
        }
        const double xRef = std::max(1e-300, magnitude);
        if (nonFinite || !std::isfinite(magnitude) ||
            magnitude > xBlowupLimit) {
            out.breakdown = true;
            break;
        }
        if (it == maxIter || it % 16 == 0 || change <= tol * xRef) {
            lastResidual = sparseResidual(A, x, b);
            if (!std::isfinite(lastResidual)) {
                out.breakdown = true;
                break;
            }
            if (lastResidual <= target) {
                out.converged = true;
                break;
            }
        }
        if (change < 1e-15 * xRef) break;
    }
    out.x = x;
    out.residual = sparseResidual(A, x, b);
    if (!std::isfinite(out.residual)) out.breakdown = true;
    return out;
}

// ================================================================ sparse topics
Result linalgSparseSolve(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_sparse_solve", "x");
    const std::string matrixRaw =
        req.matrixText("matrix", "1 1 4\n1 2 1\n2 1 1\n2 2 3");
    const std::string rhsRaw = req.text("rhs", "5, 4");
    if (looksComplexText(matrixRaw) || looksComplexText(rhsRaw))
        return linalgSparseSolveComplex(req);
    SparseMatrix A;
    bool hadHeader = false;
    std::string code;
    if (!parseSparseMatrix(matrixRaw, A, code, hadHeader)) {
        failCode(r, code);
        return r;
    }
    DVec b;
    if (!parseNumericVectorText(rhsRaw, b, code, A.n)) {
        failCode(r, code);
        return r;
    }
    if ((int)b.size() != A.n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const std::string method = lowerAscii(req.text("method", "bicgstab"));
    std::string solver = method;
    std::string preName = lowerAscii(req.text("preconditioner", "none"));
    if (method == "preconditioned") {
        solver = "auto";
        if (preName == "none") preName = "auto";
    } else if (method == "pcg" || method == "preconditioned_cg" ||
               method == "ic0") {
        solver = "cg";
        preName = "ic0";
    } else if (method == "preconditioned_gmres") {
        solver = "gmres";
        preName = "ilu0";
    } else if (method == "preconditioned_bicgstab" || method == "pilu" ||
               method == "ilu0") {
        solver = "bicgstab";
        preName = "ilu0";
    }
    const bool validSolver =
        solver == "cg" || solver == "gmres" || solver == "jacobi" ||
        solver == "gauss_seidel" || solver == "gs" ||
        solver == "bicgstab" || solver == "auto";
    const bool validPre = preName == "none" || preName == "ic0" ||
                          preName == "ilu0" || preName == "auto";
    if (!validSolver || !validPre) {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const double tol = std::max(1e-14, std::min(1e-2, req.number("tol", 1e-8)));
    const int maxIter = clampedInt(req.number("max_iter", 2000), 1, 100000);
    addStep(r, "step.title.write_the_matrix",
            Sym("A: " + std::to_string(A.n) + " x " + std::to_string(A.n) +
                ", nnz = " + std::to_string(A.nnz()) + ",   method = " + method));
    SparsePrecond pre;
    bool usePre = false;
    if (preName == "ic0") {
        if (!buildIC0(A, pre, code)) {
            failCode(r, code);
            return r;
        }
        usePre = true;
    } else if (preName == "ilu0") {
        if (!buildILU0(A, pre, code)) {
            failCode(r, code);
            return r;
        }
        usePre = true;
    } else if (preName == "auto") {
        if (solver == "auto" || solver == "cg") {
            if (buildIC0(A, pre, code)) {
                usePre = true;
                solver = "cg";
            } else if (solver == "cg") {
                if (!buildILU0(A, pre, code)) {
                    failCode(r, code);
                    return r;
                }
                usePre = true;
            } else {
                solver = "bicgstab";
                if (!buildILU0(A, pre, code)) {
                    failCode(r, code);
                    return r;
                }
                usePre = true;
            }
        } else {
            if (!buildILU0(A, pre, code)) {
                failCode(r, code);
                return r;
            }
            usePre = true;
        }
    }
    if (solver == "auto") {
        if (buildIC0(A, pre, code)) {
            usePre = true;
            solver = "cg";
        } else if (buildILU0(A, pre, code)) {
            usePre = true;
            solver = "bicgstab";
        } else {
            failCode(r, code);
            return r;
        }
    }
    IterResult res;
    if (solver == "cg") {
        res = sparseCg(A, b, tol, maxIter, usePre ? &pre : nullptr);
    } else if (solver == "gmres") {
        res = sparseGmres(A, b, tol, maxIter,
                          clampedInt(req.number("restart", 30), 2, 200),
                          usePre ? &pre : nullptr);
    } else if (solver == "jacobi") {
        res = sparseRelaxation(A, b, tol, maxIter, false);
    } else if (solver == "gauss_seidel" || solver == "gs") {
        res = sparseRelaxation(A, b, tol, maxIter, true);
    } else {
        res = sparseBiCGStab(A, b, tol, maxIter, usePre ? &pre : nullptr);
    }
    if (usePre) {
        r.functions.push_back(std::string("preconditioner = ") +
                              (pre.kind == SparsePrecond::Kind::IC0 ? "ic0"
                                                                    : "ilu0"));
    }
    const double rawBnorm = vectorNorm2(b);
    addStep(r, "step.title.run_the_algorithm",
            Sym("iterations = " + std::to_string(res.iterations) +
                ",   ||A x - b|| = " + numStr(res.residual, 8)),
            "step.note.iterative_methods_trade_storage_for_iterations");
    if (!res.converged || res.breakdown) {
        // A refused topic reports no checks (D-021); the residual lives in the
        // error detail, not in a failing certificate.
        r.checks.clear();
        r.ok = false;
        r.verified = false;
        r.errorCode = res.breakdown ? "linalg_iterative_diverged"
                                    : "linalg_iterative_not_converged";
        r.errorDetail = "||A x - b|| = " + numStr(res.residual, 6) +
                        ", tolerance = " + numStr(tol * rawBnorm, 6);
        return r;
    }
    const double checkTol = rawBnorm == 0.0 ? 0.0 : 1e-5 * rawBnorm;
    addCheck(r, "check.iterative_residual_is_small",
             res.residual <= checkTol, "", "",
             "||A x - b|| = " + numStr(res.residual, 6));
    r.hasNumeric = true;
    r.numericValue = res.residual;
    r.solution = Sym("x = " + numericVectorText(res.x) +
                     ",   ||A x - b|| = " + numStr(res.residual, 6));
    fillApproxVector(r, "x", res.x);
    r.functions.push_back("iterations = " + std::to_string(res.iterations));
    r.functions.push_back("residual = " + numStr(res.residual, 8));
    return r;
}

Result linalgSparsePower(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_sparse_power", "lambda");
    SparseMatrix A;
    bool hadHeader = false;
    std::string code;
    if (!parseSparseMatrix(req.matrixText("matrix",
                                          "1 1 2\n1 2 1\n2 1 1\n2 2 2"),
                           A, code, hadHeader)) {
        failCode(r, code);
        return r;
    }
    const std::string method = req.text("method", "power");
    const bool isInverse =
        (method == "inverse" || method == "inverse_iteration");
    if (!isInverse && method != "power" && method != "power_iteration") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const int maxIter = clampedInt(req.number("max_iter", 1000), 1, 100000);
    const double tol = std::max(1e-14, std::min(1e-3, req.number("tol", 1e-8)));
    addStep(r, "step.title.write_the_matrix",
            Sym("A: " + std::to_string(A.n) + " x " + std::to_string(A.n) +
                ", nnz = " + std::to_string(A.nnz()) +
                ",   method = " + method));
    // A non-uniform deterministic start avoids the all-ones vector being an
    // exact eigenvector of common symmetric stencils (e.g. a 1-D Laplacian),
    // which would converge to a subdominant eigenvalue.
    DVec x(A.n, 0.0);
    for (int i = 0; i < A.n; ++i) x[i] = 1.0 + 0.5 * (i + 1) / (double)A.n;
    {
        const double norm0 = vectorNorm2(x);
        for (double& v : x) v /= norm0;
    }
    double lambda = 0.0;
    bool converged = false;
    bool breakdown = false;
    int iterations = 0;
    double residual = 0.0;
    for (int it = 1; it <= maxIter; ++it) {
        iterations = it;
        DVec y;
        if (isInverse) {
            IterResult solve = sparseBiCGStab(A, x, 1e-12, 1000);
            if (!solve.converged) {
                breakdown = true;
                break;
            }
            y = solve.x;
        } else {
            y = sparseMultiply(A, x);
        }
        const double ynorm = vectorNorm2(y);
        if (!(ynorm > 1e-300)) {
            breakdown = true;
            break;
        }
        double dot = 0.0;
        for (int i = 0; i < A.n; ++i) dot += x[i] * y[i];
        if (isInverse && std::fabs(dot) <= 1e-15 * ynorm) {
            breakdown = true;
            break;
        }
        lambda = isInverse ? (1.0 / dot) : dot;
        if (!std::isfinite(lambda)) {
            breakdown = true;
            break;
        }
        const double align = dot < 0.0 ? -1.0 : 1.0;
        for (int i = 0; i < A.n; ++i) y[i] = align * y[i] / ynorm;
        double diff = 0.0;
        for (int i = 0; i < A.n; ++i) diff += (y[i] - x[i]) * (y[i] - x[i]);
        x = y;
        residual = 0.0;
        DVec ax = sparseMultiply(A, x);
        for (int i = 0; i < A.n; ++i) {
            const double d = ax[i] - lambda * x[i];
            residual += d * d;
        }
        residual = std::sqrt(residual);
        if (residual <= tol * std::max(1.0, std::fabs(lambda)) &&
            std::sqrt(diff) <= tol) {
            converged = true;
            break;
        }
    }
    addStep(r, "step.title.run_the_algorithm",
            Sym("lambda = " + numStr(lambda, 8) + ",   iterations = " +
                std::to_string(iterations) + ",   ||A v - lambda v|| = " +
                numStr(residual, 8)),
            "step.note.power_iteration_follows_the_dominant_eigenvector");
    if (!converged || breakdown) {
        r.checks.clear();
        r.ok = false;
        r.verified = false;
        r.errorCode = "linalg_power_iteration_not_converged";
        r.errorDetail = "||A v - lambda v|| = " + numStr(residual, 6);
        return r;
    }
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v",
             residual <= 1e-5 * std::max(1.0, std::fabs(lambda)), "", "",
             "||A v - lambda v|| = " + numStr(residual, 6));
    r.solution = Sym("lambda = " + numStr(lambda, 8) + ",   v = " +
                     numericVectorText(x));
    r.functions.push_back("lambda = " + numStr(lambda, 8));
    fillApproxVector(r, "v", x);
    r.functions.push_back("iterations = " + std::to_string(iterations));
    r.functions.push_back("residual = " + numStr(residual, 8));
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
