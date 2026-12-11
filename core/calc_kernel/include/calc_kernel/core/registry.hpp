// Infinit Lab — General Calculator plugin registry.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "calc_kernel/core/plugin.hpp"

namespace calc_kernel {

class SolverRegistry {
public:
    void register_plugin(std::unique_ptr<ISolverPlugin> plugin) {
        plugins_.push_back(std::move(plugin));
        std::sort(plugins_.begin(), plugins_.end(),
                  [](const auto& a, const auto& b) {
                      return a->priority() > b->priority();
                  });
    }

    SolveOutcome dispatch(const SolveRequest& req) const {
        for (const auto& plugin : plugins_) {
            if (!plugin->can_handle(req)) continue;
            SolveOutcome outcome = plugin->execute(req);
            if (req.context.mode == PrecisionMode::StrictExact &&
                outcome.numeric_only) {
                SolveOutcome blocked;
                blocked.handled = true;
                blocked.closed_form = false;
                blocked.numeric_only = false;
                blocked.result_ir = req.input_ir;
                blocked.diagnostic_code =
                    "policy_violation.numeric_blocked_in_general_calc";
                return blocked;
            }
            if (outcome.handled) return outcome;
        }
        SolveOutcome unsupported;
        unsupported.result_ir = req.input_ir;
        unsupported.diagnostic_code = "calc.unsupported_form";
        return unsupported;
    }

    std::size_t size() const { return plugins_.size(); }

private:
    std::vector<std::unique_ptr<ISolverPlugin>> plugins_;
};

} // namespace calc_kernel
