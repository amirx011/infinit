// Infinit Lab — human math notation parser.
// SPDX-License-Identifier: Apache-2.0
//
// Turns the way a reader writes mathematics (Unicode digits and symbols,
// implicit multiplication, `int ... dx`, `lim x->0 ...`, `sum k=1 to n ...`)
// into the canonical expression syntax understood by the kernel.  The parser
// never guesses silently: a competing reading such as `1/2x` is returned as an
// explicit ambiguity option.
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace calc_kernel {

struct AmbiguityOption {
    std::string label_latex; // math rendering for the reader, e.g. \frac{1}{2x}
    std::string expression;  // exact alternative, e.g. 1/(2*x)
};

struct HumanParseResult {
    bool ok{false};
    std::string canonical_expr;       // expression handed to the kernel
    std::string interpreted_as_latex; // how the kernel understood it
    std::vector<AmbiguityOption> ambiguities;
    std::string error;
};

struct FunctionDef {
    std::vector<std::string> params;
    std::string body;
};

struct SessionEnv {
    std::unordered_map<std::string, std::string> variables;
    std::unordered_map<std::string, FunctionDef> functions;
};

// Converts human notation to canonical kernel syntax and collects ambiguities.
HumanParseResult parseHumanMath(const std::string& raw);

// Rewrites notebook definitions (variables and parameterised functions) into
// the expression.  `max_depth` bounds chains of definitions; the function
// bodies are never evaluated here.
std::string expandSessionEnv(const std::string& expr, const SessionEnv& env,
                             int max_depth = 16);

// Same expansion with the notebook `env` object still in JSON form.  Returns
// false when the envelope is malformed (non-identifier names, non-string
// bodies, functions without parameters), so the caller can report an error
// instead of silently keeping session names symbolic.
bool expandSessionEnvJson(const std::string& expression,
                          const std::string& env_json, std::string* expanded);

} // namespace calc_kernel
