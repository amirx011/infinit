// Infinit Lab — Gruntz limits for exp-log expressions.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/expression/expr.hpp"

#include <string>

namespace calc_kernel::detail {

struct ExactLimit {
    enum class Kind { Finite, PosInf, NegInf, Undefined };
    Kind kind{Kind::Undefined};
    ode::Ex value;
    std::string status; // ok, dne.oscillating, dne.mismatch_sides, exact.unsupported
    std::string detail;
};

// dir: -1 left, +1 right, 0 two-sided.  `point` may be a finite expression or
// Sym("inf") / -Sym("inf").
ExactLimit exactLimit(const ode::Ex& f, const std::string& var,
                      const ode::Ex& point, int dir);

} // namespace calc_kernel::detail
