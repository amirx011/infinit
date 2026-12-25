// infinit — advanced linear algebra numeric primitives.
//
// Dense complex/real decompositions, sparse-preconditioner helpers and matrix
// functions used by the topic workbenches and the calc_kernel bridge.  Every
// routine reports success explicitly and returns a stable machine-readable
// failure code; no routine returns a non-finite factor silently.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/expression/expr.hpp"

#include <complex>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_adv {

using C = std::complex<double>;
using CMat = std::vector<std::vector<C>>;
using CVec = std::vector<C>;
using DMat = std::vector<std::vector<double>>;
using DVec = std::vector<double>;

// ---------------------------------------------------------------- conversion
bool parseComplexMatrix(const std::string& raw, CMat& A, std::string& code,
                        int maxN = 80);
bool parseComplexVector(const std::string& raw, CVec& v, std::string& code,
                        int maxN = 400);
bool parseRealMatrix(const std::string& raw, DMat& A, std::string& code,
                     int maxN = 200);
bool parseRealVector(const std::string& raw, DVec& v, std::string& code,
                     int maxN = 400);

Ex complexEx(const C& z, double scale = 0.0);
std::vector<std::vector<Ex>> complexMatrixEx(const CMat& A, double scale = 0.0);
std::vector<Ex> complexVectorEx(const CVec& v, double scale = 0.0);
std::string complexNumberText(const C& z, int digits = 8, double scale = 0.0);
std::string complexMatrixText(const CMat& A, int digits = 8, double scale = 0.0);
std::string realMatrixText(const DMat& A, int digits = 8, double scale = 0.0);
std::string realVectorText(const DVec& v, int digits = 8, double scale = 0.0);

// ---------------------------------------------------------------- predicates
CMat adjoint(const CMat& A);
CMat transposeC(const CMat& A);
CMat multiplyC(const CMat& A, const CMat& B);
CVec multiplyC(const CMat& A, const CVec& x);
CMat subtractC(const CMat& A, const CMat& B);
double frobeniusNorm(const CMat& A);
double maxAbs(const CMat& A);
bool allFinite(const CMat& A);
bool isHermitian(const CMat& A, double* residual = nullptr);
bool isUnitary(const CMat& A, double* residual = nullptr);
C innerProduct(const CVec& u, const CVec& v);

// ---------------------------------------------------------------- phase 1
bool complexQr(const CMat& A, CMat& Q, CMat& R, std::string* code = nullptr,
               bool full = false);
bool complexCholesky(const CMat& A, CMat& L, std::string* code = nullptr);
bool hermitianEigen(const CMat& A, CVec& values, CMat& vectors,
                    std::string* code = nullptr);

// ---------------------------------------------------------------- phase 2
bool complexSchur(const CMat& A, CMat& Q, CMat& T, std::string* code = nullptr);
struct ComplexSvd {
    bool ok = false;
    std::string code;
    CMat U, S, V;  // U is m x k (or m x m when full), V is n x k (or n x n)
    CMat Vfull;    // n x n unitary completion when available
    CVec sv;
    int rank = 0;
};
ComplexSvd complexSvd(const CMat& A);
bool polarDecomposition(const CMat& A, CMat& U, CMat& P,
                        std::string* code = nullptr);
bool qzDecomposition(const CMat& A, const CMat& B, CMat& Q, CMat& Z, CMat& S,
                     CMat& T, std::string* code = nullptr);
bool jordanDecomposition(const CMat& A, CMat& P, CMat& J,
                         std::string* code = nullptr);

// ---------------------------------------------------------------- phase 3
bool ldltBunchKaufman(const DMat& A, DMat& L, DMat& D, DMat& P,
                      std::string* code = nullptr);
struct SparseSolveResult {
    bool ok = false;
    std::string code;
    DVec x;
    double residual = 0.0;
    int iterations = 0;
    std::string preconditioner = "none";
    int size = 0;
    int nnz = 0;
};
SparseSolveResult sparsePreconditionedSolve(
    const DMat& A, const DVec& b,
    const std::string& method = "preconditioned",
    const std::string& preconditioner = "auto", double tol = 1e-8,
    int maxIter = 2000, int restart = 30);
SparseSolveResult sparsePreconditionedSolveText(
    const std::string& matrix, const std::string& rhs,
    const std::string& method = "preconditioned",
    const std::string& preconditioner = "auto", double tol = 1e-8,
    int maxIter = 2000, int restart = 30);
struct KrylovResult {
    bool ok = false;
    std::string code;
    CVec values;
    CMat vectors;
    double residual = 0.0;
    int iterations = 0;
};
KrylovResult lanczosEigen(const CMat& A, int maxSteps, double tol);
KrylovResult arnoldiEigen(const CMat& A, int maxSteps, double tol);
struct RandomizedSvd {
    bool ok = false;
    std::string code;
    CMat U, S, V;
    CVec sv;
    int rank = 0;
    double error = 0.0;
};
RandomizedSvd randomizedSvd(const CMat& A, int targetRank, int oversample,
                            int powerIterations, unsigned seed = 2024u);

// ---------------------------------------------------------------- phase 4
bool tikhonovSolve(const CMat& A, const CVec& b, double lambda, CVec& x,
                   std::string* code = nullptr);
bool tsvdSolve(const CMat& A, const CVec& b, double relTol, CVec& x, int& rank,
               std::string* code = nullptr);
bool solveSylvester(const CMat& A, const CMat& B, const CMat& C, CMat& X,
                    std::string* code = nullptr);
bool solveDiscreteLyapunov(const CMat& A, const CMat& Q, CMat& X,
                           std::string* code = nullptr);
bool solveRiccatiCare(const CMat& A, const CMat& B, const CMat& Q,
                      const CMat& R, CMat& X, std::string* code = nullptr);
bool matrixSqrt(const CMat& A, CMat& S, std::string* code = nullptr);
bool matrixLog(const CMat& A, CMat& L, std::string* code = nullptr);
bool matrixSin(const CMat& A, CMat& S, std::string* code = nullptr);
bool matrixCos(const CMat& A, CMat& out, std::string* code = nullptr);

} // namespace linalg_adv
} // namespace ode
