// Infinit Lab — Phase 3 linear-algebra bridge: transforms, conics, quadrics,
// quadratic forms and least-squares fitting.
//
// The derivations follow Fuller & Tarwater, Analytic Geometry (chapters 4-5
// and 11), Strang, Introduction to Linear Algebra (chapters 5-6), Hoffman &
// Kunze (chapters 8-10), Dunn & Parberry for the affine conventions, and
// Eberly, Classifying Quadrics using Exact Arithmetic, for the 17 quadric
// classes.  The classification is exact: rational coefficients are read as
// rationals, the eigenvalue signs come from Descartes' rule of signs on the
// characteristic polynomial, and the degenerate cases use the reduced forms
// in Eberly's listings.  A numeric eigenvalue or eigenvector is only a
// labelled presentation aid; it never decides the class.
// SPDX-License-Identifier: Apache-2.0
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"
#include "solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace {

#include "geometry_lin/exact_helpers.inc"
#include "geometry_lin/transform_2d.inc"
#include "geometry_lin/transform_3d.inc"
#include "geometry_lin/numeric_svd.inc"
#include "geometry_lin/conic.inc"
#include "geometry_lin/conic_properties.inc"
#include "geometry_lin/exact_rational.inc"
#include "geometry_lin/quadric.inc"
#include "geometry_lin/quadratic_form.inc"
#include "geometry_lin/least_squares.inc"
}  // namespace

Result geomTransform2dTopic(const TopicRequest& req) {
    return geomTransform2dTopicImpl(req);
}
Result geomTransform3dTopic(const TopicRequest& req) {
    return geomTransform3dTopicImpl(req);
}
Result geomConicClassifyTopic(const TopicRequest& req) {
    return geomConicClassifyTopicImpl(req);
}
Result geomConicPropertiesTopic(const TopicRequest& req) {
    return geomConicPropertiesTopicImpl(req);
}
Result geomQuadricClassifyTopic(const TopicRequest& req) {
    return geomQuadricClassifyTopicImpl(req);
}
Result geomQuadraticFormTopic(const TopicRequest& req) {
    return geomQuadraticFormTopicImpl(req);
}
Result geomLeastSquaresFitTopic(const TopicRequest& req) {
    return geomLeastSquaresFitTopicImpl(req);
}

}  // namespace ode
