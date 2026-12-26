// infinit — linear algebra workbenches: declarations shared inside the linalg domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "algebra/linear_algebra/linalg.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <string>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

using SMat = std::vector<std::vector<Ex>>;

std::string noteKeyFor(const std::string& titleKey);

void addStep(Result& r, const std::string& titleKey, const Ex& math = nullptr,
             const std::string& noteKey = "", const std::string& params = "");

std::string numStr(double v, int digits = 8, double scale = 1.0);

// ---------------------------------------------------------------- exact helpers
size_t sizeOf(const Ex& e);

Ex simp(const Ex& e);

Ex tidy(const Ex& e);

bool zeroFast(const Ex& e);

bool zeroEx(const Ex& e);

bool isProvablyZero(const Ex& e);

size_t sizeOf(const Ex& e);

bool hasSymbols(const Ex& e);

bool hasDivision(const Ex& e);

std::string normalizeText(int row, const Ex& pivot);

std::string plain(const Ex& e);

std::string reciprocalFactor(const Ex& det);

void replaceAll(std::string& s, const std::string& from, const std::string& to);

std::string matText(const SMat& A);

std::string vectorText(const std::vector<Ex>& v);

std::string rowVectorText(const std::vector<Ex>& v);

std::string tupleText(const std::vector<Ex>& v);

std::vector<std::string> splitCells(const std::string& row);

bool parseMatrixText(const std::string& raw, SMat& A, std::string& code,
                     int maxSize, int maxRows = 0);

bool parseVectorText(const std::string& raw, std::vector<Ex>& v,
                     std::string& code, int maxSize = 8);

SMat identityMatrix(int n);

SMat multiplyMatrices(const SMat& A, const SMat& B);

std::vector<Ex> multiplyMatrixVector(const SMat& A, const std::vector<Ex>& v);

std::string rowOpText(int target, int pivot, const Ex& factor);

struct Rref {
    SMat m;
    std::vector<int> pivots;
    std::vector<std::string> ops;
    bool symbolic = false;
};

Rref rowReduce(SMat A, bool recordOps);

struct Determinant {
    Ex value;
    bool singular = false;
    bool symbolic = false;
    std::vector<std::string> ops;
};

Determinant determinantByElimination(SMat A);

Ex determinantByCofactors(const SMat& A);

struct Inverse {
    bool ok = false;
    SMat value;
    std::vector<std::string> ops;
    bool symbolic = false;
};

Inverse inverseByGaussJordan(const SMat& A, bool recordOps);

struct Lu {
    SMat L, U, P;
    std::vector<std::string> ops;
    bool zeroPivot = false;
    bool symbolic = false;
};

Lu luDecompose(SMat A);

bool matricesEqual(const SMat& A, const SMat& B);

bool matricesClose(const SMat& A, const SMat& B, double tol = 1e-6);

bool isIdentity(const SMat& A);

bool isIdentityNumeric(const SMat& A, double tol = 1e-6);

bool numericMatrix(const SMat& A, std::vector<std::vector<double>>& out);

bool numericValue(const Ex& e, double& out);

Result linalgRank(const TopicRequest& req);

Result linalgDet(const TopicRequest& req);

Result linalgInverse(const TopicRequest& req);

Result linalgLu(const TopicRequest& req);

SMat columnMatrix(const SMat& V);

int vectorSetRank(const SMat& V);

std::string vectorListText(const SMat& V, const std::string& prefix);

std::string basisText(const std::vector<std::vector<Ex>>& basis);

std::string combinationText(const std::vector<Ex>& c, const std::string& prefix);

std::vector<Ex> linearCombination(const SMat& V, const std::vector<Ex>& c);

// One combination of the vectors that equals the target, or a report that no
// combination exists.  Free coordinates are set to zero.
struct Combination {
    bool found = false;
    std::vector<Ex> coeffs;
    SMat augmented;
    SMat rref;
    std::vector<int> pivots;
    std::vector<std::string> ops;
};

Combination combineToTarget(const SMat& V, const std::vector<Ex>& b);

void addNumericVectorStep(Result& r, const std::vector<Ex>& v,
                          const std::string& label);

std::string vectorNamesText(int count);

std::string spanNameText(int count);

bool isIndependentSet(const std::vector<std::vector<Ex>>& basis);

Result linalgSpan(const TopicRequest& req);

Result linalgIndependence(const TopicRequest& req);

Result linalgBasis(const TopicRequest& req);

Result linalgCoordinates(const TopicRequest& req);

Result linalgChangeBasis(const TopicRequest& req);

Result linalgSubspace(const TopicRequest& req);

Ex dotProduct(const std::vector<Ex>& a, const std::vector<Ex>& b);

std::vector<Ex> scaleVector(const std::vector<Ex>& v, const Ex& c);

std::vector<Ex> subtractVectors(const std::vector<Ex>& a,
                                const std::vector<Ex>& b);

std::vector<Ex> tidyVector(const std::vector<Ex>& v);

std::vector<Ex> columnVector(const SMat& A, int j);

SMat transposeMatrix(const SMat& A);

bool zeroVector(const std::vector<Ex>& v);

std::string vectorListTuple(const std::vector<std::vector<Ex>>& vs);

bool solveSquareSystem(const SMat& G, const std::vector<Ex>& b,
                       std::vector<Ex>& x, Rref& g);

SMat gramMatrix(const SMat& B);

std::vector<Ex> matrixTransposeVector(const SMat& A,
                                      const std::vector<Ex>& v);

Result linalgProjection(const TopicRequest& req);

Result linalgGramSchmidt(const TopicRequest& req);

// ---------------------------------------------------------------- QR
// Defined with the extension routines below.  The QR certificate evaluates
// these numerically: multiplying two radical matrices symbolically expands
// their common denominators until an int64 overflows.
std::vector<std::vector<double>> multiplyNumeric(
    const std::vector<std::vector<double>>& A,
    const std::vector<std::vector<double>>& B);

std::vector<std::vector<double>> transposeNumeric(
    const std::vector<std::vector<double>>& A);

bool closeMatrix(const std::vector<std::vector<double>>& A,
                 const std::vector<std::vector<double>>& B, double tol);

Result linalgQr(const TopicRequest& req);

Result linalgLeastSquares(const TopicRequest& req);

// ---------------------------------------------------------------- diagonalization
Ex approxEx(double v);

using CMat = std::vector<std::vector<std::complex<double>>>;

struct Diagonalization {
    bool ok = false;
    std::string code;
    SMat P;
    SMat D;
    SMat Pinv;
    std::vector<Ex> eigenvalues;
    bool numeric = false;      // eigenpairs are floating-point approximations
    bool complexEigen = false; // at least one eigenvalue has a nonzero part
    bool verified = false;     // A P = P D was checked
    // Numeric path only: the same factors kept as complex doubles so callers
    // such as the matrix exponential can combine coefficients without
    // multiplying opaque decimal symbols.
    CMat cP, cPinv;
    std::vector<std::complex<double>> cValues;
};

Ex complexToEx(const std::complex<double>& z);

CMat multiplyComplex(const CMat& A, const CMat& B);

std::vector<std::complex<double>> charPolyRoots(const Poly& ch,
                                                bool* converged = nullptr);

int complexRref(CMat M, double tol, std::vector<int>& pivots, CMat& R);

bool complexInverse(CMat A, CMat& inv, double tol);

Diagonalization numericDiagonalize(const SMat& A, const Poly& ch);

Diagonalization diagonalizeMatrix(const SMat& A);

std::string eigenvalueListText(const std::vector<Ex>& values);

Result linalgDiagonalize(const TopicRequest& req);

Result linalgPower(const TopicRequest& req);

Result linalgSolve(const TopicRequest& req);

Ex approxEx(double v);

SMat approxMatrix(const std::vector<std::vector<double>>& A);

std::string complexText(double re, double im, int digits = 6);

bool symmetricMatrix(const SMat& A);

std::string trimText(const std::string& raw);

std::vector<std::vector<Ex>> nullBasisFrom(const Rref& g, int cols);

std::string basisTupleText(const std::vector<std::vector<Ex>>& basis);

bool closeMatrix(const std::vector<std::vector<double>>& A,
                 const std::vector<std::vector<double>>& B,
                 double tol = 1e-7);

bool jacobiEigen(std::vector<std::vector<double>> A,
                 std::vector<double>& values,
                 std::vector<std::vector<double>>& vectors,
                 int maxSweeps = 80);

std::vector<std::vector<double>> multiplyNumeric(
    const std::vector<std::vector<double>>& A,
    const std::vector<std::vector<double>>& B);

std::vector<std::vector<double>> transposeNumeric(
    const std::vector<std::vector<double>>& A);

Result linalgOrthogonalComplement(const TopicRequest& req);

Result linalgGraph(const TopicRequest& req);

void fftRec(std::vector<std::complex<double>>& a, bool invert);

Result linalgFft(const TopicRequest& req);

Result linalgSimilarity(const TopicRequest& req);

Result linalgMatrixExp(const TopicRequest& req);

Result linalgPositiveDefinite(const TopicRequest& req);

double dotNumeric(const std::vector<double>& a, const std::vector<double>& b);

struct SvdData {
    std::vector<std::vector<double>> U, S, V;
    std::vector<double> sv;
    int rank = 0;
};

SvdData computeSvd(const std::vector<std::vector<double>>& A);

Result linalgSvd(const TopicRequest& req);

Result linalgNorm(const TopicRequest& req);

double spectralRadiusNumeric(const SMat& A);

Result linalgPowerIteration(const TopicRequest& req);

void tridiagonalizeSymmetric(std::vector<std::vector<double>>& T);

void householderQr(const std::vector<std::vector<double>>& A,
                   std::vector<std::vector<double>>& Q,
                   std::vector<std::vector<double>>& R);

Result linalgQrAlgorithm(const TopicRequest& req);

Result linalgIterative(const TopicRequest& req);

Result linalgLp(const TopicRequest& req);

Result linalgGame(const TopicRequest& req);

Result linalgSymmetric(const TopicRequest& req);

// ---------------------------------------------------------------- advanced numeric/sparse internals
constexpr int kExactMax = 8;
constexpr int kNumericMax = 200;
constexpr int kSparseMaxN = 20000;
constexpr size_t kSparseMaxNnz = 400000;
constexpr size_t kMaxMatrixInput = 2'000'000;

using DMat = std::vector<std::vector<double>>;
using DVec = std::vector<double>;
using CMatD = std::vector<std::vector<std::complex<double>>>;
using CVec = std::vector<std::complex<double>>;

bool parseNumericMatrixText(const std::string& raw, DMat& A, std::string& code,
                           int maxN = kNumericMax);
bool parseNumericVectorText(const std::string& raw, DVec& v, std::string& code,
                            int maxN);
std::string numericMatrixText(const DMat& A, int digits = 6);
std::string numericVectorText(const DVec& v, int digits = 6,
                              size_t maxEntries = 40);
double denseMaxAbs(const DMat& A);
double vectorNorm2(const DVec& v);
bool denseSymmetric(const DMat& A, double tol = 1e-12);
void fillApproxVector(Result& r, const std::string& name, const DVec& v);
std::string lowerAscii(std::string s);

struct SparseMatrix {
    int n = 0;
    std::vector<int> rowPtr;
    std::vector<int> col;
    std::vector<double> val;
    size_t nnz() const { return val.size(); }
};

DVec sparseMultiply(const SparseMatrix& A, const DVec& x);
double sparseResidual(const SparseMatrix& A, const DVec& x, const DVec& b);
bool parseSparseMatrix(const std::string& raw, SparseMatrix& A,
                       std::string& code, bool& hadHeader);

struct SparsePrecond {
    enum class Kind { None, IC0, ILU0 };
    Kind kind = Kind::None;
    int n = 0;
    SparseMatrix L;          // IC(0): lower triangular factor incl. diagonal
    SparseMatrix Lt;         // IC(0): transpose of L for the back solve
    SparseMatrix W;          // ILU(0): combined L (unit) and U pattern/values
    std::vector<int> diag;   // IC(0): position of L[i][i] in L.val; ILU(0): U[i][i] in W.val
    std::vector<double> diagVal;  // IC(0): L[i][i]

    bool apply(const DVec& r, DVec& z) const {
        if (kind == Kind::None) {
            z = r;
            return true;
        }
        if (n <= 0 || (int)r.size() != n) return false;
        z.assign(n, 0.0);
        if (kind == Kind::IC0) {
            DVec y(n, 0.0);
            for (int i = 0; i < n; ++i) {
                double s = r[i];
                for (int k = L.rowPtr[i]; k < L.rowPtr[i + 1]; ++k) {
                    const int j = L.col[k];
                    if (j >= i) break;
                    s -= L.val[k] * y[j];
                }
                const double d = diagVal[i];
                if (!(std::fabs(d) > 1e-300) || !std::isfinite(d)) return false;
                y[i] = s / d;
            }
            for (int i = n - 1; i >= 0; --i) {
                double s = y[i];
                for (int k = Lt.rowPtr[i]; k < Lt.rowPtr[i + 1]; ++k) {
                    const int j = Lt.col[k];
                    if (j <= i) continue;
                    s -= Lt.val[k] * z[j];
                }
                const double d = diagVal[i];
                z[i] = s / d;
            }
            return true;
        }
        // ILU(0): forward solve with the unit lower factor, backward with U.
        DVec y(n, 0.0);
        for (int i = 0; i < n; ++i) {
            double s = r[i];
            for (int k = W.rowPtr[i]; k < W.rowPtr[i + 1]; ++k) {
                const int j = W.col[k];
                if (j >= i) break;
                s -= W.val[k] * y[j];
            }
            y[i] = s;
        }
        for (int i = n - 1; i >= 0; --i) {
            double s = y[i];
            for (int k = W.rowPtr[i]; k < W.rowPtr[i + 1]; ++k) {
                const int j = W.col[k];
                if (j <= i) continue;
                s -= W.val[k] * z[j];
            }
            const double d = W.val[diag[i]];
            if (!(std::fabs(d) > 1e-300) || !std::isfinite(d)) return false;
            z[i] = s / d;
        }
        return true;
    }
};

bool buildIC0(const SparseMatrix& A, SparsePrecond& P, std::string& code);
bool buildILU0(const SparseMatrix& A, SparsePrecond& P, std::string& code);

struct IterResult {
    bool converged = false;
    bool breakdown = false;
    DVec x;
    int iterations = 0;
    double residual = 0.0;
};

IterResult sparseCg(const SparseMatrix& A, const DVec& b, double tol,
                    int maxIter, const SparsePrecond* pre = nullptr);
IterResult sparseBiCGStab(const SparseMatrix& A, const DVec& b, double tol,
                          int maxIter, const SparsePrecond* pre = nullptr);
IterResult sparseGmres(const SparseMatrix& A, const DVec& b, double tol,
                       int maxIter, int restart = 30,
                       const SparsePrecond* pre = nullptr);
IterResult sparseRelaxation(const SparseMatrix& A, const DVec& b, double tol,
                            int maxIter, bool gaussSeidel);
bool looksComplexText(const std::string& raw);
Result linalgSparseSolveComplex(const TopicRequest& req);

// ---------------------------------------------------------------- advanced exact & numeric
Result linalgMatrixAdd(const TopicRequest& req);
Result linalgMatrixSubtract(const TopicRequest& req);
Result linalgMatrixScalar(const TopicRequest& req);
Result linalgMatrixMultiply(const TopicRequest& req);
Result linalgTranspose(const TopicRequest& req);
Result linalgTrace(const TopicRequest& req);
Result linalgRref(const TopicRequest& req);
Result linalgGaussian(const TopicRequest& req);

Result linalgNumericSolve(const TopicRequest& req);
Result linalgNumericInverse(const TopicRequest& req);
Result linalgNumericLu(const TopicRequest& req);
Result linalgNumericQr(const TopicRequest& req);
Result linalgNumericCholesky(const TopicRequest& req);
Result linalgNumericSvd(const TopicRequest& req);
Result linalgNumericEigen(const TopicRequest& req);
Result linalgNumericLeastSquares(const TopicRequest& req);
Result linalgNumericNorm(const TopicRequest& req);

Result linalgSparseSolve(const TopicRequest& req);
Result linalgSparsePower(const TopicRequest& req);

Result linalgComplexHermitian(const TopicRequest& req);
Result linalgSchurPolar(const TopicRequest& req);
Result linalgGeneralizedEigen(const TopicRequest& req);
Result linalgJordan(const TopicRequest& req);
Result linalgPreconditioning(const TopicRequest& req);
Result linalgKrylov(const TopicRequest& req);
Result linalgLowRank(const TopicRequest& req);
Result linalgRegularization(const TopicRequest& req);
Result linalgMatrixEquations(const TopicRequest& req);
Result linalgMatrixFunctions(const TopicRequest& req);

Result linalgTensorOps(const TopicRequest& req);
Result linalgMatrixCalculus(const TopicRequest& req);
Result linalgGershgorin(const TopicRequest& req);
Result linalgEigenTransforms(const TopicRequest& req);
Result linalgPerturbation(const TopicRequest& req);
Result linalgStructured(const TopicRequest& req);
Result linalgMarkov(const TopicRequest& req);
Result linalgOrthogonal(const TopicRequest& req);

} // namespace linalg_detail

Result optRayleigh(const TopicRequest& req);
Result optKktQp(const TopicRequest& req);
Result optConvex2d(const TopicRequest& req);
Result calcInequalityVerify(const TopicRequest& req);

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
