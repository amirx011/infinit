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

#include "solveset/internal.hpp"

namespace calc_kernel {
using namespace solveset_detail;

std::unique_ptr<ISolverPlugin> makeSolvesetPlugin() {
    return makeSolvesetPluginImpl();
}

} // namespace calc_kernel
