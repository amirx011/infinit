// infinit — elementary linear algebra (rank, determinant, inverse, LU,
// A x = b).
//
// The matrix type is symbolic on purpose.  A pivot is chosen only when it is
// provably nonzero after canonical simplification; when the pivot contains
// symbols the answer is the generic one and the result says so in
// `assumptions`.  Nothing is ever produced with floating point: doubles are
// used only for the optional numeric read-out and for the certificates.
// SPDX-License-Identifier: Apache-2.0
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

#include "algebra/linear_algebra/internal.hpp"

namespace ode {
using namespace linalg_detail;

namespace {
// Keep `verified` consistent with the recorded checks for every linalg topic.
Result checked(Result r) {
    syncVerified(r);
    return r;
}
} // namespace

Result linalgRankTopic(const TopicRequest& req) { return checked(linalgRank(req)); }
Result linalgDetTopic(const TopicRequest& req) { return checked(linalgDet(req)); }
Result linalgInverseTopic(const TopicRequest& req) { return checked(linalgInverse(req)); }
Result linalgLuTopic(const TopicRequest& req) { return checked(linalgLu(req)); }
Result linalgSolveTopic(const TopicRequest& req) { return checked(linalgSolve(req)); }
Result linalgSpanTopic(const TopicRequest& req) { return checked(linalgSpan(req)); }
Result linalgIndependenceTopic(const TopicRequest& req) {
    return checked(linalgIndependence(req));
}
Result linalgBasisTopic(const TopicRequest& req) { return checked(linalgBasis(req)); }
Result linalgCoordinatesTopic(const TopicRequest& req) {
    return checked(linalgCoordinates(req));
}
Result linalgChangeBasisTopic(const TopicRequest& req) {
    return checked(linalgChangeBasis(req));
}
Result linalgSubspaceTopic(const TopicRequest& req) {
    return checked(linalgSubspace(req));
}
Result linalgProjectionTopic(const TopicRequest& req) {
    return checked(linalgProjection(req));
}
Result linalgGramSchmidtTopic(const TopicRequest& req) {
    return checked(linalgGramSchmidt(req));
}
Result linalgQrTopic(const TopicRequest& req) { return checked(linalgQr(req)); }
Result linalgLeastSquaresTopic(const TopicRequest& req) {
    return checked(linalgLeastSquares(req));
}
Result linalgDiagonalizeTopic(const TopicRequest& req) {
    return checked(linalgDiagonalize(req));
}
Result linalgPowerTopic(const TopicRequest& req) { return checked(linalgPower(req)); }

Result linalgOrthogonalComplementTopic(const TopicRequest& req) {
    return checked(linalgOrthogonalComplement(req));
}
Result linalgGraphTopic(const TopicRequest& req) { return checked(linalgGraph(req)); }
Result linalgFftTopic(const TopicRequest& req) { return checked(linalgFft(req)); }
Result linalgSimilarityTopic(const TopicRequest& req) {
    return checked(linalgSimilarity(req));
}
Result linalgMatrixExpTopic(const TopicRequest& req) {
    return checked(linalgMatrixExp(req));
}
Result linalgPositiveDefiniteTopic(const TopicRequest& req) {
    return checked(linalgPositiveDefinite(req));
}
Result linalgSvdTopic(const TopicRequest& req) { return checked(linalgSvd(req)); }
Result linalgNormTopic(const TopicRequest& req) { return checked(linalgNorm(req)); }
Result linalgPowerIterationTopic(const TopicRequest& req) {
    return checked(linalgPowerIteration(req));
}
Result linalgQrAlgorithmTopic(const TopicRequest& req) {
    return checked(linalgQrAlgorithm(req));
}
Result linalgIterativeTopic(const TopicRequest& req) {
    return checked(linalgIterative(req));
}
Result linalgLpTopic(const TopicRequest& req) { return checked(linalgLp(req)); }
Result linalgGameTopic(const TopicRequest& req) { return checked(linalgGame(req)); }
Result linalgSymmetricTopic(const TopicRequest& req) {
    return checked(linalgSymmetric(req));
}

Result linalgMatrixAddTopic(const TopicRequest& req) { return checked(linalgMatrixAdd(req)); }
Result linalgMatrixSubtractTopic(const TopicRequest& req) { return checked(linalgMatrixSubtract(req)); }
Result linalgMatrixScalarTopic(const TopicRequest& req) { return checked(linalgMatrixScalar(req)); }
Result linalgMatrixMultiplyTopic(const TopicRequest& req) { return checked(linalgMatrixMultiply(req)); }
Result linalgTransposeTopic(const TopicRequest& req) { return checked(linalgTranspose(req)); }
Result linalgTraceTopic(const TopicRequest& req) { return checked(linalgTrace(req)); }
Result linalgRrefTopic(const TopicRequest& req) { return checked(linalgRref(req)); }
Result linalgGaussianTopic(const TopicRequest& req) { return checked(linalgGaussian(req)); }
Result linalgNumericSolveTopic(const TopicRequest& req) { return checked(linalgNumericSolve(req)); }
Result linalgNumericInverseTopic(const TopicRequest& req) { return checked(linalgNumericInverse(req)); }
Result linalgNumericLuTopic(const TopicRequest& req) { return checked(linalgNumericLu(req)); }
Result linalgNumericQrTopic(const TopicRequest& req) { return checked(linalgNumericQr(req)); }
Result linalgNumericCholeskyTopic(const TopicRequest& req) { return checked(linalgNumericCholesky(req)); }
Result linalgNumericSvdTopic(const TopicRequest& req) { return checked(linalgNumericSvd(req)); }
Result linalgNumericEigenTopic(const TopicRequest& req) { return checked(linalgNumericEigen(req)); }
Result linalgNumericLeastSquaresTopic(const TopicRequest& req) { return checked(linalgNumericLeastSquares(req)); }
Result linalgNumericNormTopic(const TopicRequest& req) { return checked(linalgNumericNorm(req)); }
Result linalgSparseSolveTopic(const TopicRequest& req) { return checked(linalgSparseSolve(req)); }
Result linalgMatrixEquationsTopic(const TopicRequest& req) {
    return checked(linalgMatrixEquations(req));
}
Result linalgMatrixFunctionsTopic(const TopicRequest& req) {
    return checked(linalgMatrixFunctions(req));
}
Result linalgTensorOpsTopic(const TopicRequest& req) {
    return checked(linalgTensorOps(req));
}
Result linalgMatrixCalculusTopic(const TopicRequest& req) {
    return checked(linalgMatrixCalculus(req));
}
Result linalgGershgorinTopic(const TopicRequest& req) {
    return checked(linalgGershgorin(req));
}
Result linalgEigenTransformsTopic(const TopicRequest& req) {
    return checked(linalgEigenTransforms(req));
}
Result linalgPerturbationTopic(const TopicRequest& req) {
    return checked(linalgPerturbation(req));
}
Result linalgStructuredTopic(const TopicRequest& req) {
    return checked(linalgStructured(req));
}
Result linalgMarkovTopic(const TopicRequest& req) {
    return checked(linalgMarkov(req));
}
Result linalgOrthogonalTopic(const TopicRequest& req) {
    return checked(linalgOrthogonal(req));
}
Result linalgSparsePowerTopic(const TopicRequest& req) { return checked(linalgSparsePower(req)); }
Result linalgComplexHermitianTopic(const TopicRequest& req) {
    return checked(linalgComplexHermitian(req));
}
Result linalgSchurPolarTopic(const TopicRequest& req) {
    return checked(linalgSchurPolar(req));
}
Result linalgGeneralizedEigenTopic(const TopicRequest& req) {
    return checked(linalgGeneralizedEigen(req));
}
Result linalgJordanTopic(const TopicRequest& req) {
    return checked(linalgJordan(req));
}
Result linalgPreconditioningTopic(const TopicRequest& req) {
    return checked(linalgPreconditioning(req));
}
Result linalgKrylovTopic(const TopicRequest& req) {
    return checked(linalgKrylov(req));
}
Result linalgLowRankTopic(const TopicRequest& req) {
    return checked(linalgLowRank(req));
}
Result linalgRegularizationTopic(const TopicRequest& req) {
    return checked(linalgRegularization(req));
}

Result optRayleighTopic(const TopicRequest& req) {
    return checked(optRayleigh(req));
}
Result optKktQpTopic(const TopicRequest& req) {
    return checked(optKktQp(req));
}
Result optConvex2dTopic(const TopicRequest& req) {
    return checked(optConvex2d(req));
}
Result calcInequalityVerifyTopic(const TopicRequest& req) {
    return checked(calcInequalityVerify(req));
}

} // namespace ode
