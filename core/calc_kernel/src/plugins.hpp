// Infinit Lab — General Calculator plugin factory declarations.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "calc_kernel/core/plugin.hpp"

#include <memory>

namespace calc_kernel {

std::unique_ptr<ISolverPlugin> makeNumberTheoryPlugin();
std::unique_ptr<ISolverPlugin> makePolyAlgebraPlugin();
std::unique_ptr<ISolverPlugin> makeTrigFuPlugin();
std::unique_ptr<ISolverPlugin> makeSolvesetPlugin();
std::unique_ptr<ISolverPlugin> makeCalculusPlugin();
std::unique_ptr<ISolverPlugin> makeWorkbenchBridgePlugin();
std::unique_ptr<ISolverPlugin> makeDiscreteProbabilityPlugin();

// Evaluate one JSON request.  This is the implementation behind the C ABI and
// is exported for the native tests.
std::string evalJson(const std::string& request_json);

} // namespace calc_kernel
