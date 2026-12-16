// Infinit Lab — elementary linear algebra (rank, determinant, inverse, LU,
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

Result linalgRankTopic(const TopicRequest& req) { return linalgRank(req); }
Result linalgDetTopic(const TopicRequest& req) { return linalgDet(req); }
Result linalgInverseTopic(const TopicRequest& req) { return linalgInverse(req); }
Result linalgLuTopic(const TopicRequest& req) { return linalgLu(req); }
Result linalgSolveTopic(const TopicRequest& req) { return linalgSolve(req); }
Result linalgSpanTopic(const TopicRequest& req) { return linalgSpan(req); }
Result linalgIndependenceTopic(const TopicRequest& req) {
    return linalgIndependence(req);
}
Result linalgBasisTopic(const TopicRequest& req) { return linalgBasis(req); }
Result linalgCoordinatesTopic(const TopicRequest& req) {
    return linalgCoordinates(req);
}
Result linalgChangeBasisTopic(const TopicRequest& req) {
    return linalgChangeBasis(req);
}
Result linalgSubspaceTopic(const TopicRequest& req) {
    return linalgSubspace(req);
}
Result linalgProjectionTopic(const TopicRequest& req) {
    return linalgProjection(req);
}
Result linalgGramSchmidtTopic(const TopicRequest& req) {
    return linalgGramSchmidt(req);
}
Result linalgQrTopic(const TopicRequest& req) { return linalgQr(req); }
Result linalgLeastSquaresTopic(const TopicRequest& req) {
    return linalgLeastSquares(req);
}
Result linalgDiagonalizeTopic(const TopicRequest& req) {
    return linalgDiagonalize(req);
}
Result linalgPowerTopic(const TopicRequest& req) { return linalgPower(req); }

Result linalgOrthogonalComplementTopic(const TopicRequest& req) {
    return linalgOrthogonalComplement(req);
}
Result linalgGraphTopic(const TopicRequest& req) { return linalgGraph(req); }
Result linalgFftTopic(const TopicRequest& req) { return linalgFft(req); }
Result linalgSimilarityTopic(const TopicRequest& req) {
    return linalgSimilarity(req);
}
Result linalgMatrixExpTopic(const TopicRequest& req) {
    return linalgMatrixExp(req);
}
Result linalgPositiveDefiniteTopic(const TopicRequest& req) {
    return linalgPositiveDefinite(req);
}
Result linalgSvdTopic(const TopicRequest& req) { return linalgSvd(req); }
Result linalgNormTopic(const TopicRequest& req) { return linalgNorm(req); }
Result linalgPowerIterationTopic(const TopicRequest& req) {
    return linalgPowerIteration(req);
}
Result linalgQrAlgorithmTopic(const TopicRequest& req) {
    return linalgQrAlgorithm(req);
}
Result linalgIterativeTopic(const TopicRequest& req) {
    return linalgIterative(req);
}
Result linalgLpTopic(const TopicRequest& req) { return linalgLp(req); }
Result linalgGameTopic(const TopicRequest& req) { return linalgGame(req); }
Result linalgSymmetricTopic(const TopicRequest& req) {
    return linalgSymmetric(req);
}

Result linalgMatrixAddTopic(const TopicRequest& req) { return linalgMatrixAdd(req); }
Result linalgMatrixSubtractTopic(const TopicRequest& req) { return linalgMatrixSubtract(req); }
Result linalgMatrixScalarTopic(const TopicRequest& req) { return linalgMatrixScalar(req); }
Result linalgMatrixMultiplyTopic(const TopicRequest& req) { return linalgMatrixMultiply(req); }
Result linalgTransposeTopic(const TopicRequest& req) { return linalgTranspose(req); }
Result linalgTraceTopic(const TopicRequest& req) { return linalgTrace(req); }
Result linalgRrefTopic(const TopicRequest& req) { return linalgRref(req); }
Result linalgGaussianTopic(const TopicRequest& req) { return linalgGaussian(req); }
Result linalgNumericSolveTopic(const TopicRequest& req) { return linalgNumericSolve(req); }
Result linalgNumericInverseTopic(const TopicRequest& req) { return linalgNumericInverse(req); }
Result linalgNumericLuTopic(const TopicRequest& req) { return linalgNumericLu(req); }
Result linalgNumericQrTopic(const TopicRequest& req) { return linalgNumericQr(req); }
Result linalgNumericCholeskyTopic(const TopicRequest& req) { return linalgNumericCholesky(req); }
Result linalgNumericSvdTopic(const TopicRequest& req) { return linalgNumericSvd(req); }
Result linalgNumericEigenTopic(const TopicRequest& req) { return linalgNumericEigen(req); }
Result linalgNumericLeastSquaresTopic(const TopicRequest& req) { return linalgNumericLeastSquares(req); }
Result linalgNumericNormTopic(const TopicRequest& req) { return linalgNumericNorm(req); }
Result linalgSparseSolveTopic(const TopicRequest& req) { return linalgSparseSolve(req); }
Result linalgSparsePowerTopic(const TopicRequest& req) { return linalgSparsePower(req); }

} // namespace ode
