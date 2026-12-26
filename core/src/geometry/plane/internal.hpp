// infinit — foundational 2D geometry workbenches: declarations shared inside the geometry_basic domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"

#include <string>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_plane_detail {

std::string lowerText(std::string text);

Ex closestOnSegment(const geom::Vec2Ex& p, const geom::Vec2Ex& a,
                    const geom::Vec2Ex& b, geom::Vec2Ex* q, bool* atEndpoint);

geom::Vec2Ex parsePoint2(const TopicRequest& req, const std::string& xKey,
                         const std::string& yKey, const std::string& dx,
                         const std::string& dy);

}  // namespace geometry_plane_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

}  // namespace ode
