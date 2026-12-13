// Infinit Lab — numeric graph sampling, domain/range scans and direction fields.
// SPDX-License-Identifier: Apache-2.0
#include "graph.hpp"

#include "expr.hpp"
#include "numeric.hpp"
#include "poly.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <set>
#include <utility>
#include <vector>

namespace ode {
namespace {

#include "graph/helpers.inc"
#include "graph/domain_and_sampling.inc"
#include "graph/field_helpers.inc"
#include "graph/field_and_trajectory.inc"
#include "graph/surface.inc"
#include "graph/scenes.inc"
} // namespace ode
