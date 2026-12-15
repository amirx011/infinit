// Infinit Lab — exact calculus plugin: derivatives, Gruntz limits and
// singularity-aware definite integrals.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "gruntz.hpp"
#include "internal.hpp"
#include "plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "numeric.hpp"

#include "poly.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

#include "calculus/internal.hpp"

namespace calc_kernel {
using namespace calculus_detail;

std::unique_ptr<ISolverPlugin> makeCalculusPlugin() {
    return makeCalculusPluginImpl();
}

} // namespace calc_kernel
