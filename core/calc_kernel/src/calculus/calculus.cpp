// Infinit Lab — exact calculus plugin: derivatives, Gruntz limits and
// singularity-aware definite integrals.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "calculus/gruntz.hpp"
#include "kernel/internal.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/numeric/numeric.hpp"

#include "foundation/expression/poly.hpp"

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
