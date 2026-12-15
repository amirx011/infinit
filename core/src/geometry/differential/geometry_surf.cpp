// Infinit Lab — differential geometry of surfaces and geodesics.
// SPDX-License-Identifier: Apache-2.0
//
// Phase 4 workbenches: the tangent plane, the first and second fundamental
// forms, Gaussian and mean curvature, normal sections, the Christoffel
// symbols and the geodesic equations.  A surface is either parametric
// (x, y, z as functions of u and v) or a graph z = f(x, y); both reduce to
// the same parametric map before any derivative is taken.
#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "geometry/differential/internal.hpp"

namespace ode {
using namespace geometry_surf_detail;

Result geomSurfaceTangentTopic(const TopicRequest& req) {
    return geomSurfaceTangentTopicImpl(req);
}
Result geomFirstFundamentalTopic(const TopicRequest& req) {
    return geomFirstFundamentalTopicImpl(req);
}
Result geomSecondFundamentalTopic(const TopicRequest& req) {
    return geomSecondFundamentalTopicImpl(req);
}
Result geomSurfaceCurvatureTopic(const TopicRequest& req) {
    return geomSurfaceCurvatureTopicImpl(req);
}
Result geomSurfaceCurvesTopic(const TopicRequest& req) {
    return geomSurfaceCurvesTopicImpl(req);
}
Result geomChristoffelTopic(const TopicRequest& req) {
    return geomChristoffelTopicImpl(req);
}
Result geomGeodesicsTopic(const TopicRequest& req) {
    return geomGeodesicsTopicImpl(req);
}
Result geomGlobalSurfaceTopic(const TopicRequest& req) {
    return geomGlobalSurfaceTopicImpl(req);
}
Result geomRiemannMetricTopic(const TopicRequest& req) {
    return geomRiemannMetricTopicImpl(req);
}

}  // namespace ode
