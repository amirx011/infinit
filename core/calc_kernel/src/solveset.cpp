// Infinit Lab — exact equation and inequality solving.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "internal.hpp"
#include "plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <vector>

namespace calc_kernel {
namespace {


#include "solveset/helpers.inc"
#include "solveset/algebra.inc"
#include "solveset/transcendental.inc"
#include "solveset/inequality.inc"
#include "solveset/solver.inc"
} // namespace

std::unique_ptr<ISolverPlugin> makeSolvesetPlugin() {
    return std::make_unique<SolvesetPlugin>();
}

} // namespace calc_kernel
