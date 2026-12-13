// Infinit Lab — elementary linear algebra (rank, determinant, inverse, LU,
// A x = b).
//
// The matrix type is symbolic on purpose.  A pivot is chosen only when it is
// provably nonzero after canonical simplification; when the pivot contains
// symbols the answer is the generic one and the result says so in
// `assumptions`.  Nothing is ever produced with floating point: doubles are
// used only for the optional numeric read-out and for the certificates.
// SPDX-License-Identifier: Apache-2.0
#include "linalg.hpp"

#include "expr.hpp"
#include "numeric.hpp"
#include "poly.hpp"
#include "topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <string>
#include <vector>

namespace ode {
namespace {


#include "linalg/core_helpers.inc"
#include "linalg/core_topics.inc"
#include "linalg/vector_applications.inc"
#include "linalg/decompositions.inc"
#include "linalg/extensions.inc"
#include "linalg/numeric_methods.inc"
#include "linalg/games_and_spectral.inc"
} // namespace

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

} // namespace ode
