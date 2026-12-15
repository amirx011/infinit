// Infinit Lab — discrete mathematics, logic and graph workbench plugin.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/action_registry.hpp"
#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include "kernel/internal.hpp"
#include "kernel/plugin_util.hpp"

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

#include "probability_statistics/discrete_probability/internal.hpp"

namespace calc_kernel {
using namespace discrete_prob_plugin_detail;

std::unique_ptr<ISolverPlugin> makeDiscreteProbabilityPlugin() {
    return makeDiscreteProbabilityPluginImpl();
}

} // namespace calc_kernel
