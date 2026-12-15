// Infinit Lab — internal adapter between MathIR and the exact odecore tree.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "calc_kernel/core/plugin.hpp"
#include "calc_kernel/ir/human_parser.hpp"

#include "foundation/expression/expr.hpp"
#include "kernel/json.hpp"
#include "analysis/calculus/limits.hpp"
#include "foundation/expression/poly.hpp"

#include <string>
#include <vector>

namespace calc_kernel::detail {

using Ex = ode::Ex;

struct ParsedInput {
    bool ok{false};
    std::string error;
    bool is_relation{false};
    std::string relation;
    bool is_call{false};
    std::string call;
    std::vector<std::string> call_args;
    std::string variable{"x"};
    Ex lhs;
    Ex rhs;
    Ex expr; // lhs - rhs for a relation, otherwise the expression itself
};

ParsedInput parseInput(const std::string& text, const std::string& variable);

IRPtr irFromExpr(const Ex& e);
Ex exprFromIR(const IRPtr& node);

std::string plain(const Ex& e);
std::string latex(const Ex& e);

// Exact simplification only.  Never introduces a numeric approximation.
Ex simplifyExact(const Ex& e);
bool isExactConstant(const Ex& e);
bool hasTrig(const Ex& e);
bool hasFunction(const Ex& e, const std::string& name);

// Partial fraction decomposition over Q (implemented in poly_algebra.cpp).
// Shared with telescoping series in the calculus plugin.
Ex decomposePartialFractions(const Ex& expr, const std::string& var);

// Decodes the optional notebook environment:
//   {"variables":{"a":"3"},"functions":{"f":{"params":["x"],"body":"x^2"}}}
// Returns false for a malformed shape so the caller can answer bad_request.
bool sessionEnvFromJson(const Json& value, SessionEnv* env);

// Splits "name(a, b)" into name and top-level arguments.  Returns false when
// the text is not a single call.
bool splitTopLevelCall(const std::string& text, std::string* name,
                       std::vector<std::string>* args);
std::string trim(const std::string& text);

} // namespace calc_kernel::detail
