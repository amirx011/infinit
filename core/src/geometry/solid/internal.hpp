// Infinit Lab — 3D geometry workbenches: declarations shared inside the geometry_3d domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_3d_detail {

std::string lowerText(std::string text);

Ex det4(const std::array<std::array<Ex, 4>, 4>& m);

bool solve4x4(const std::array<std::array<Ex, 4>, 4>& A,
              const std::array<Ex, 4>& b, std::array<Ex, 4>* out);

Ex angleBetween(const geom::Vec3Ex& u, const geom::Vec3Ex& v);

Ex planeValue(const geom::Vec3Ex& n, const Ex& d, const geom::Vec3Ex& p);

geom::Vec3Ex scaledAdd(const geom::Vec3Ex& base, const Ex& k,
                       const geom::Vec3Ex& direction);

bool planeFromPoints(const geom::Vec3Ex& p1, const geom::Vec3Ex& p2,
                     const geom::Vec3Ex& p3, geom::Vec3Ex* n, Ex* d);

} // namespace geometry_3d_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
