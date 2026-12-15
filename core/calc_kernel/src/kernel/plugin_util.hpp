// Infinit Lab — shared plugin helpers.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "kernel/internal.hpp"

namespace calc_kernel::detail {

inline SolveOutcome outcomeFor(const SolveRequest& req, const Ex& result,
                               bool closed_form = true) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = closed_form;
    out.numeric_only = false;
    if (result) {
        out.result_expr = plain(result);
        out.result_latex = latex(result);
        out.result_ir = *irFromExpr(result);
    } else {
        out.result_expr = "";
        out.result_latex = "";
        out.result_ir = req.input_ir;
    }
    return out;
}

inline void addStep(SolveOutcome& out, const std::string& title,
                    const std::string& math, const std::string& rule = {},
                    const std::string& note = {}) {
    out.proof.add(title, math, rule, note);
}

} // namespace calc_kernel::detail
