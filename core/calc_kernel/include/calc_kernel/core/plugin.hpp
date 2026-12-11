// Infinit Lab — General Calculator plugin contract.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <string>
#include <vector>

#include "calc_kernel/core/eval_policy.hpp"
#include "calc_kernel/core/proof_tree.hpp"
#include "calc_kernel/ir/math_ir.hpp"

namespace calc_kernel {

struct SolveRequest {
    MathIRNode input_ir;
    std::string expression;
    std::string variable{"x"};
    std::string requested_action{"auto"};
    EvalContext context;
};

struct SolveOutcome {
    bool handled{false};
    bool closed_form{false};
    bool numeric_only{false}; // Guaranteed false under StrictExact
    MathIRNode result_ir;
    std::string result_expr;
    std::string result_latex;
    ProofTree proof;
    std::vector<std::string> next_actions;
    std::string diagnostic_code;
    // Exact solution sets, when the action is an equation or inequality.
    std::vector<std::string> finite_solutions;
    // LaTeX for each entry of finite_solutions, in the same order.
    std::vector<std::string> finite_solutions_latex;
    std::string solution_set;
};

class ISolverPlugin {
public:
    virtual ~ISolverPlugin() = default;
    virtual std::string name() const = 0;
    virtual int priority() const = 0; // Higher value = higher priority
    virtual bool can_handle(const SolveRequest& req) const = 0;
    virtual SolveOutcome execute(const SolveRequest& req) const = 0;
};

} // namespace calc_kernel
