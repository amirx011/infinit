// Infinit Lab — exact discrete mathematics implementation.
// SPDX-License-Identifier: Apache-2.0
#include "infinit/discrete.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace infinit {
namespace discrete {
namespace {

#include "discrete/modular_math.inc"
#include "discrete/rational_linear.inc"
#include "discrete/recurrence_helpers.inc"
#include "discrete/combinatorics.inc"
#include "discrete/number_theory.inc"
#include "discrete/recurrences.inc"
#include "discrete/logic.inc"
#include "discrete/relations.inc"
#include "discrete/graphs.inc"
#include "discrete/groups.inc"
} // namespace discrete
} // namespace infinit
