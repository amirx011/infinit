// Infinit Lab — solid geometry, 3D vectors, lines and planes, spheres, and
// coordinate-system conversions.
//
// The algorithms and the mandatory identities follow the Phase 1 reference
// table: SymPy's exact geometry model is the differential-test oracle; the
// analytic derivations follow Fuller & Tarwater; the plane/sphere formulas use
// cofactor expansion on det3 and the exact 3x3 Cramer solver in geom_math.hpp.
// Every reported number is either exact or a labelled decimal of an exact
// expression, and every result carries machine-checked identities.
// SPDX-License-Identifier: Apache-2.0
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace ode {
namespace {

#include "geometry_3d/helpers_and_4x4.inc"
#include "geometry_3d/solid_helpers.inc"
#include "geometry_3d/solids.inc"
#include "geometry_3d/vectors.inc"
#include "geometry_3d/lines_and_planes.inc"
#include "geometry_3d/spheres.inc"
#include "geometry_3d/coordinates.inc"
}  // namespace ode
