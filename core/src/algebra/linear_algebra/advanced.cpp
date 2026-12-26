// infinit — advanced linear algebra: public sparse-solve API.
//
// The public linalg_adv entry points live in this translation unit outside the
// internal visibility pragma; the matrix, decomposition, eigen, preconditioner
// and iterative implementations live in the sibling advanced_*.cpp units.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {

using namespace linalg_detail;

namespace linalg_adv {
namespace {

SparseSolveResult runSparseSolver(const linalg_detail::SparseMatrix& A,
                                  const DVec& b,
                                  const std::string& methodArg,
                                  const std::string& preArg, double tolArg,
                                  int maxIterArg, int restartArg) {
    SparseSolveResult out;
    out.size = A.n;
    out.nnz = static_cast<int>(A.nnz());
    if (static_cast<int>(b.size()) != A.n) {
        out.code = "linalg_dimension_mismatch";
        return out;
    }
    std::string method = methodArg;
    for (char& c : method)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    std::string solver = method;
    std::string preName = preArg;
    for (char& c : preName)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (preName.empty()) preName = "auto";
    if (method == "preconditioned" || method == "preconditioned_solve") {
        solver = "auto";
        if (preName == "none") preName = "auto";
    } else if (method == "pcg" || method == "preconditioned_cg" ||
               method == "ic0") {
        solver = "cg";
        preName = "ic0";
    } else if (method == "preconditioned_gmres" || method == "pgmres") {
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
        out.code = "linalg_bad_method";
        return out;
    }
    const double tol = std::max(1e-14, std::min(1e-2, tolArg));
    const int maxIter = std::max(1, std::min(100000, maxIterArg));
    const int restart = std::max(2, std::min(200, restartArg));
    linalg_detail::SparsePrecond pre;
    bool usePre = false;
    std::string code;
    if (preName == "ic0") {
        if (!linalg_detail::buildIC0(A, pre, code)) {
            out.code = code;
            return out;
        }
        usePre = true;
    } else if (preName == "ilu0") {
        if (!linalg_detail::buildILU0(A, pre, code)) {
            out.code = code;
            return out;
        }
        usePre = true;
    } else if (preName == "auto") {
        if (solver == "auto" || solver == "cg") {
            if (linalg_detail::buildIC0(A, pre, code)) {
                usePre = true;
                solver = "cg";
            } else if (solver == "cg") {
                if (!linalg_detail::buildILU0(A, pre, code)) {
                    out.code = code;
                    return out;
                }
                usePre = true;
            } else {
                solver = "bicgstab";
                if (!linalg_detail::buildILU0(A, pre, code)) {
                    out.code = code;
                    return out;
                }
                usePre = true;
            }
        } else {
            if (!linalg_detail::buildILU0(A, pre, code)) {
                out.code = code;
                return out;
            }
            usePre = true;
        }
    }
    if (solver == "auto") {
        if (linalg_detail::buildIC0(A, pre, code)) {
            usePre = true;
            solver = "cg";
        } else if (linalg_detail::buildILU0(A, pre, code)) {
            usePre = true;
            solver = "bicgstab";
        } else {
            out.code = code;
            return out;
        }
    }
    auto res = linalg_detail::sparseBiCGStab(A, b, tol, maxIter,
                                             usePre ? &pre : nullptr);
    if (solver == "cg")
        res = linalg_detail::sparseCg(A, b, tol, maxIter,
                                      usePre ? &pre : nullptr);
    else if (solver == "gmres")
        res = linalg_detail::sparseGmres(A, b, tol, maxIter, restart,
                                         usePre ? &pre : nullptr);
    else if (solver == "jacobi")
        res = linalg_detail::sparseRelaxation(A, b, tol, maxIter, false);
    else if (solver == "gauss_seidel" || solver == "gs")
        res = linalg_detail::sparseRelaxation(A, b, tol, maxIter, true);
    out.x = res.x;
    out.residual = res.residual;
    out.iterations = res.iterations;
    out.preconditioner = usePre
                             ? (pre.kind == linalg_detail::SparsePrecond::Kind::IC0
                                    ? "ic0"
                                    : "ilu0")
                             : "none";
    if (!res.converged || res.breakdown) {
        out.code = res.breakdown ? "linalg_iterative_diverged"
                                 : "linalg_iterative_not_converged";
        return out;
    }
    out.ok = true;
    return out;
}

} // namespace

SparseSolveResult sparsePreconditionedSolve(const DMat& A, const DVec& b,
                                            const std::string& method,
                                            const std::string& preconditioner,
                                            double tol, int maxIter,
                                            int restart) {
    SparseSolveResult out;
    if (A.empty() || A.front().empty()) {
        out.code = "linalg_bad_matrix";
        return out;
    }
    const int n = static_cast<int>(A.size());
    for (const auto& row : A)
        if (static_cast<int>(row.size()) != n) {
            out.code = "linalg_not_square";
            return out;
        }
    linalg_detail::SparseMatrix S;
    S.n = n;
    S.rowPtr.assign(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!std::isfinite(A[i][j])) {
                out.code = "linalg_numeric_required";
                return out;
            }
            if (A[i][j] != 0.0) {
                S.col.push_back(j);
                S.val.push_back(A[i][j]);
            }
        }
        S.rowPtr[i + 1] = static_cast<int>(S.col.size());
    }
    return runSparseSolver(S, b, method, preconditioner, tol, maxIter, restart);
}

SparseSolveResult sparsePreconditionedSolveText(
    const std::string& matrix, const std::string& rhs,
    const std::string& method, const std::string& preconditioner, double tol,
    int maxIter, int restart) {
    DMat dense;
    std::string code;
    if (parseRealMatrix(matrix, dense, code) && !dense.empty() &&
        dense.size() == dense.front().size()) {
        DVec b;
        if (!parseRealVector(rhs, b, code, 400)) {
            SparseSolveResult out;
            out.code = code;
            return out;
        }
        return sparsePreconditionedSolve(dense, b, method, preconditioner, tol,
                                         maxIter, restart);
    }
    linalg_detail::SparseMatrix S;
    bool hadHeader = false;
    if (!linalg_detail::parseSparseMatrix(matrix, S, code, hadHeader)) {
        SparseSolveResult out;
        out.code = code.empty() ? "linalg_bad_matrix" : code;
        return out;
    }
    DVec b;
    if (!linalg_adv::parseRealVector(rhs, b, code, 400)) {
        SparseSolveResult out;
        out.code = code;
        return out;
    }
    return runSparseSolver(S, b, method, preconditioner, tol, maxIter, restart);
}

} // namespace linalg_adv

} // namespace ode
