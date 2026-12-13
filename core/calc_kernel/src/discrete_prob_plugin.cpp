// Infinit Lab — discrete mathematics, logic and graph workbench plugin.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "action_registry.hpp"
#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include "internal.hpp"
#include "plugin_util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace calc_kernel {
namespace {


#include "discrete_prob_plugin/parsing.inc"
#include "discrete_prob_plugin/plugin.inc"
} // namespace

std::unique_ptr<ISolverPlugin> makeDiscreteProbabilityPlugin() {
    return std::make_unique<DiscreteProbabilityPlugin>();
}

} // namespace calc_kernel
