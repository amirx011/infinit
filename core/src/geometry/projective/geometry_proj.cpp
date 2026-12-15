// Infinit Lab — projective, algebraic and computational geometry.
// SPDX-License-Identifier: Apache-2.0
//
// Phase 5 workbenches: the projective plane, barycentric coordinates, the
// resultant (Sylvester determinant) and its elimination role, arbitrary-degree
// Bezier curves, and the Delaunay triangulation with its Voronoi dual.
// Phase 6b adds the computational-geometry workbenches: polygon clipping, the
// exact convex hull and quadric-error mesh simplification.
#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "geometry/projective/internal.hpp"

namespace ode {
using namespace geometry_proj_detail;

Result geomProjective2dTopic(const TopicRequest& req) {
    return geomProjective2dTopicImpl(req);
}
Result geomBarycentricTopic(const TopicRequest& req) {
    return geomBarycentricTopicImpl(req);
}
Result geomResultantElimTopic(const TopicRequest& req) {
    return geomResultantElimTopicImpl(req);
}
Result geomBezierSplineTopic(const TopicRequest& req) {
    return geomBezierSplineTopicImpl(req);
}
Result geomVoronoiDelaunayTopic(const TopicRequest& req) {
    return geomVoronoiDelaunayTopicImpl(req);
}
Result geomPolygonClipTopic(const TopicRequest& req) {
    return geomPolygonClipTopicImpl(req);
}
Result geomConvexHullTopic(const TopicRequest& req) {
    return geomConvexHullTopicImpl(req);
}
Result geomMeshSimplifyTopic(const TopicRequest& req) {
    return geomMeshSimplifyTopicImpl(req);
}

}  // namespace ode
