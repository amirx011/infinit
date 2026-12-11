// Infinit Lab — MathIR, the General Calculator intermediate representation.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace calc_kernel {

enum class IRKind {
    Number,   // exact integer/rational literal in `name`
    Symbol,   // variable or constant name
    Add,
    Mul,
    Pow,      // args[0]^args[1]
    Call,     // name(args...)
    Relation, // args[0] name args[1], name is =, <, <=, >, >=
    List      // vectors, matrices, finite sets
};

struct MathIRNode;
using IRPtr = std::shared_ptr<const MathIRNode>;

struct MathIRNode {
    IRKind kind{IRKind::Number};
    std::string name;
    std::vector<IRPtr> args;
};

IRPtr irNumber(const std::string& literal);
IRPtr irSymbol(const std::string& name);
IRPtr irAdd(std::vector<IRPtr> args);
IRPtr irMul(std::vector<IRPtr> args);
IRPtr irPow(IRPtr base, IRPtr exponent);
IRPtr irCall(const std::string& name, std::vector<IRPtr> args);
IRPtr irRelation(const std::string& op, IRPtr lhs, IRPtr rhs);
IRPtr irList(std::vector<IRPtr> items);

// Canonical text form accepted by the engine parser.
std::string irToExpression(const IRPtr& node);
// Presentation form for the app.
std::string irToLatex(const IRPtr& node);
// JSON <-> IR.
std::string irToJson(const IRPtr& node);
IRPtr irFromJson(const std::string& json, std::string* error = nullptr);

} // namespace calc_kernel
