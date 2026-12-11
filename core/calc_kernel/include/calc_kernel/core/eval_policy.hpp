// Infinit Lab — General Calculator kernel, execution policy.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>

namespace calc_kernel {

enum class PrecisionMode : std::uint8_t {
    StrictExact,     // General Calculator: never permits numeric approximation
    ExplicitNumeric  // Advanced workbenches: labelled numeric fallback only
};

struct EvalContext {
    PrecisionMode mode{PrecisionMode::StrictExact};
    int max_ast_depth{200};
    int max_steps{64};
    bool trace_steps{true};

    constexpr bool allow_numeric_fallback() const noexcept {
        return mode == PrecisionMode::ExplicitNumeric;
    }
};

} // namespace calc_kernel
