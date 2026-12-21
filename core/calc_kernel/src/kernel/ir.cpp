// infinit — MathIR construction, text, LaTeX and JSON codec.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/ir/math_ir.hpp"

#include "kernel/json.hpp"

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

namespace calc_kernel {
namespace {

IRPtr node(IRKind kind, std::string name, std::vector<IRPtr> args = {}) {
    auto n = std::make_shared<MathIRNode>();
    n->kind = kind;
    n->name = std::move(name);
    n->args = std::move(args);
    return n;
}

std::string latexAtom(const std::string& name) {
    if (name == "pi" || name == "Pi") return "\\pi";
    if (name == "inf" || name == "infinity" || name == "oo") return "\\infty";
    if (name == "e") return "e";
    return name;
}

std::string rationalLatex(const std::string& literal) {
    const size_t slash = literal.find('/');
    if (slash == std::string::npos) return literal;
    const std::string n = literal.substr(0, slash);
    const std::string d = literal.substr(slash + 1);
    if (d == "1") return n;
    return "\\frac{" + n + "}{" + d + "}";
}

} // namespace

IRPtr irNumber(const std::string& literal) { return node(IRKind::Number, literal); }
IRPtr irSymbol(const std::string& name) { return node(IRKind::Symbol, name); }
IRPtr irAdd(std::vector<IRPtr> args) { return node(IRKind::Add, {}, std::move(args)); }
IRPtr irMul(std::vector<IRPtr> args) { return node(IRKind::Mul, {}, std::move(args)); }
IRPtr irPow(IRPtr base, IRPtr exponent) {
    return node(IRKind::Pow, {}, {std::move(base), std::move(exponent)});
}
IRPtr irCall(const std::string& name, std::vector<IRPtr> args) {
    return node(IRKind::Call, name, std::move(args));
}
IRPtr irRelation(const std::string& op, IRPtr lhs, IRPtr rhs) {
    return node(IRKind::Relation, op, {std::move(lhs), std::move(rhs)});
}
IRPtr irList(std::vector<IRPtr> items) { return node(IRKind::List, {}, std::move(items)); }

std::string irToExpression(const IRPtr& n) {
    if (!n) return "0";
    switch (n->kind) {
        case IRKind::Number:
        case IRKind::Symbol:
            return n->name;
        case IRKind::Add: {
            if (n->args.empty()) return "0";
            std::string out = "(";
            for (size_t i = 0; i < n->args.size(); ++i) {
                if (i) out += "+";
                out += irToExpression(n->args[i]);
            }
            return out + ")";
        }
        case IRKind::Mul: {
            if (n->args.empty()) return "1";
            std::string out = "(";
            for (size_t i = 0; i < n->args.size(); ++i) {
                if (i) out += "*";
                out += irToExpression(n->args[i]);
            }
            return out + ")";
        }
        case IRKind::Pow:
            if (n->args.size() != 2) return "0";
            return "(" + irToExpression(n->args[0]) + ")^(" +
                   irToExpression(n->args[1]) + ")";
        case IRKind::Call: {
            std::string out = n->name + "(";
            for (size_t i = 0; i < n->args.size(); ++i) {
                if (i) out += ",";
                out += irToExpression(n->args[i]);
            }
            return out + ")";
        }
        case IRKind::Relation:
            if (n->args.size() != 2) return "0";
            return "(" + irToExpression(n->args[0]) + ")" + n->name + "(" +
                   irToExpression(n->args[1]) + ")";
        case IRKind::List: {
            std::string out = "[";
            for (size_t i = 0; i < n->args.size(); ++i) {
                if (i) out += ",";
                out += irToExpression(n->args[i]);
            }
            return out + "]";
        }
    }
    return "0";
}

std::string irToLatex(const IRPtr& n) {
    if (!n) return "0";
    switch (n->kind) {
        case IRKind::Number:
            return rationalLatex(n->name);
        case IRKind::Symbol:
            return latexAtom(n->name);
        case IRKind::Add: {
            if (n->args.empty()) return "0";
            std::string out;
            for (size_t i = 0; i < n->args.size(); ++i) {
                const std::string term = irToLatex(n->args[i]);
                if (i == 0) {
                    out += term;
                } else if (!term.empty() && term[0] == '-') {
                    out += " - " + term.substr(1);
                } else if (!term.empty() && term[0] == '+') {
                    out += " + " + term.substr(1);
                } else {
                    out += " + " + term;
                }
            }
            return out;
        }
        case IRKind::Mul: {
            if (n->args.empty()) return "1";
            bool negative = false;
            std::vector<IRPtr> factors;
            for (const IRPtr& a : n->args) {
                if (a && a->kind == IRKind::Number && !a->name.empty() &&
                    a->name[0] == '-') {
                    negative = !negative;
                    const std::string rest = a->name.substr(1);
                    if (rest != "1") {
                        auto flipped = std::make_shared<MathIRNode>(*a);
                        flipped->name = rest;
                        factors.push_back(flipped);
                    }
                } else if (a && a->kind == IRKind::Number &&
                           a->name == "-1") {
                    negative = !negative;
                } else {
                    factors.push_back(a);
                }
            }
            if (factors.empty()) return negative ? "-1" : "1";
            std::string out;
            for (size_t i = 0; i < factors.size(); ++i) {
                if (i) out += " \\cdot ";
                IRPtr a = factors[i];
                if ((a->kind == IRKind::Add || a->kind == IRKind::Relation))
                    out += "\\left(" + irToLatex(a) + "\\right)";
                else
                    out += irToLatex(a);
            }
            return negative ? "-" + out : out;
        }
        case IRKind::Pow:
            if (n->args.size() != 2) return "0";
            if (n->args[1]->kind == IRKind::Number && n->args[1]->name == "1/2")
                return "\\sqrt{" + irToLatex(n->args[0]) + "}";
            return "{" + irToLatex(n->args[0]) + "}^{" + irToLatex(n->args[1]) + "}";
        case IRKind::Call: {
            const std::string& f = n->name;
            if (f == "sqrt" && n->args.size() == 1)
                return "\\sqrt{" + irToLatex(n->args[0]) + "}";
            if (f == "abs" && n->args.size() == 1)
                return "\\left|" + irToLatex(n->args[0]) + "\\right|";
            if ((f == "ln" || f == "log") && n->args.size() == 1)
                return "\\ln\\left(" + irToLatex(n->args[0]) + "\\right)";
            if (f == "rref" && n->args.size() == 1)
                return "\\operatorname{rref}\\left(" + irToLatex(n->args[0]) +
                       "\\right)";
            if ((f == "hermitian_transpose" || f == "conj_transpose" ||
                 f == "adjoint") &&
                n->args.size() == 1)
                return irToLatex(n->args[0]) + "^{H}";
            if (f == "decimal" && !n->args.empty()) {
                const std::string lit =
                    n->args[0] && n->args[0]->kind == IRKind::Number
                        ? n->args[0]->name
                        : "";
                const size_t slash = lit.find('/');
                const double num = std::strtod(lit.c_str(), nullptr);
                const double den =
                    slash == std::string::npos
                        ? 1.0
                        : std::strtod(lit.c_str() + slash + 1, nullptr);
                const double value = den != 0.0 ? num / den : num;
                int digits = 8;
                if (n->args.size() > 1 && n->args[1] &&
                    n->args[1]->kind == IRKind::Number)
                    digits = std::max(1, std::min(15,
                        std::atoi(n->args[1]->name.c_str())));
                char buffer[64];
                std::snprintf(buffer, sizeof(buffer), "%.*g", digits, value);
                return std::string(buffer);
            }
            if (f == "log" && n->args.size() == 2)
                return "\\log_{" + irToLatex(n->args[1]) + "}\\left(" +
                       irToLatex(n->args[0]) + "\\right)";
            std::string out = "\\" + f + "\\left(";
            for (size_t i = 0; i < n->args.size(); ++i) {
                if (i) out += ", ";
                out += irToLatex(n->args[i]);
            }
            return out + "\\right)";
        }
        case IRKind::Relation:
            if (n->args.size() != 2) return "0";
            return irToLatex(n->args[0]) +
                   (n->name == "<=" ? " \\le " : n->name == ">=" ? " \\ge " : " " + n->name + " ") +
                   irToLatex(n->args[1]);
        case IRKind::List: {
            bool matrix = !n->args.empty();
            bool structured = false;
            for (const auto& a : n->args) {
                if (!a || a->kind != IRKind::List) matrix = false;
                else if (!a->args.empty()) {
                    for (const auto& cell : a->args)
                        if (cell && cell->kind == IRKind::List) structured = true;
                }
            }
            if (matrix && !structured) {
                std::string out = "\\begin{pmatrix}";
                for (size_t r = 0; r < n->args.size(); ++r) {
                    if (r) out += " \\\\ ";
                    const auto& row = n->args[r];
                    for (size_t c = 0; c < row->args.size(); ++c) {
                        if (c) out += " & ";
                        out += irToLatex(row->args[c]);
                    }
                }
                return out + "\\end{pmatrix}";
            }
            if (structured) {
                // A structured list of factor matrices (QR, Schur, QZ, ...).
                std::string out = "\\left(";
                for (size_t i = 0; i < n->args.size(); ++i) {
                    if (i) out += ",\\; ";
                    out += irToLatex(n->args[i]);
                }
                return out + "\\right)";
            }
            std::string out = "\\{";
            for (size_t i = 0; i < n->args.size(); ++i) {
                if (i) out += ", ";
                out += irToLatex(n->args[i]);
            }
            return out + "\\}";
        }
    }
    return "0";
}

std::string irToJson(const IRPtr& n) {
    if (!n) return "{\"kind\":\"number\",\"value\":\"0\"}";
    auto kindName = [](IRKind k) {
        switch (k) {
            case IRKind::Number: return "number";
            case IRKind::Symbol: return "symbol";
            case IRKind::Add: return "add";
            case IRKind::Mul: return "mul";
            case IRKind::Pow: return "pow";
            case IRKind::Call: return "call";
            case IRKind::Relation: return "relation";
            case IRKind::List: return "list";
        }
        return "number";
    };
    std::string out = "{\"kind\":\"" + std::string(kindName(n->kind)) + "\"";
    if (n->kind == IRKind::Number)
        out += ",\"value\":" + detail::quoteJson(n->name);
    else if (!n->name.empty())
        out += ",\"name\":" + detail::quoteJson(n->name);
    if (!n->args.empty()) {
        out += ",\"args\":[";
        for (size_t i = 0; i < n->args.size(); ++i) {
            if (i) out += ",";
            out += irToJson(n->args[i]);
        }
        out += "]";
    }
    out += "}";
    return out;
}

namespace {

IRPtr fromJsonValue(const detail::Json& j, std::string* error, int depth) {
    if (depth > 200) {
        if (error) *error = "IR nesting too deep";
        return nullptr;
    }
    if (j.kind == detail::Json::Kind::String) return irSymbol(j.text);
    if (j.kind == detail::Json::Kind::Number) return irNumber(j.text);
    if (j.kind == detail::Json::Kind::Array && !j.array.empty()) {
        // MathJSON-lite: ["Add", a, b] or [a, b, c] for a list.
        if (j.array[0].isString()) {
            const std::string& head = j.array[0].text;
            std::vector<IRPtr> args;
            for (size_t i = 1; i < j.array.size(); ++i) {
                IRPtr a = fromJsonValue(j.array[i], error, depth + 1);
                if (!a) return nullptr;
                args.push_back(std::move(a));
            }
            if (head == "Add") return irAdd(std::move(args));
            if (head == "Mul" || head == "Times") return irMul(std::move(args));
            if (head == "Pow" && args.size() == 2) return irPow(args[0], args[1]);
            if (head == "List" || head == "Tuple") return irList(std::move(args));
            if (head == "Equal" || head == "Less" || head == "Greater") {
                // A relation is binary by definition; a truncated MathJSON
                // relation must be rejected instead of reading past args.
                if (args.size() != 2) {
                    if (error) *error = "relation requires exactly 2 arguments";
                    return nullptr;
                }
                const std::string op =
                    (head == "Equal") ? "=" : (head == "Less" ? "<" : ">");
                return irRelation(op, args[0], args[1]);
            }
            if (head == "Number" && args.size() == 1) return args[0];
            return irCall(head, std::move(args));
        }
        std::vector<IRPtr> items;
        for (const auto& v : j.array) {
            IRPtr a = fromJsonValue(v, error, depth + 1);
            if (!a) return nullptr;
            items.push_back(std::move(a));
        }
        return irList(std::move(items));
    }
    if (!j.isObject()) {
        if (error) *error = "unsupported IR value";
        return nullptr;
    }
    const std::string kind = j.str("kind");
    std::string name = j.str("name");
    if (kind == "number" || kind == "integer" || kind == "rational")
        return irNumber(j.str("value", name.empty() ? "0" : name));
    if (kind == "symbol" || kind == "variable")
        return irSymbol(name.empty() ? j.str("value") : name);
    std::vector<IRPtr> args;
    if (const detail::Json* a = j.get("args"); a && a->isArray()) {
        for (const auto& v : a->array) {
            IRPtr item = fromJsonValue(v, error, depth + 1);
            if (!item) return nullptr;
            args.push_back(std::move(item));
        }
    }
    if (kind == "add" || kind == "Add") return irAdd(std::move(args));
    if (kind == "mul" || kind == "Mul" || kind == "times") return irMul(std::move(args));
    if (kind == "pow" || kind == "Pow") {
        if (args.size() != 2) {
            if (error) *error = "pow needs two arguments";
            return nullptr;
        }
        return irPow(args[0], args[1]);
    }
    if (kind == "call" || kind == "Call" || kind == "function")
        return irCall(name.empty() ? "f" : name, std::move(args));
    if (kind == "relation" || kind == "Relation")
        return irRelation(name.empty() ? "=" : name,
                          args.size() > 0 ? args[0] : irNumber("0"),
                          args.size() > 1 ? args[1] : irNumber("0"));
    if (kind == "list" || kind == "List") return irList(std::move(args));
    if (error) *error = "unknown IR kind: " + kind;
    return nullptr;
}

} // namespace

IRPtr irFromJson(const std::string& json, std::string* error) {
    detail::Json j;
    if (!detail::parseJson(json, &j, error)) return nullptr;
    // A whole request object may carry the IR under "ir".
    if (j.isObject() && j.get("ir")) return fromJsonValue(*j.get("ir"), error, 0);
    return fromJsonValue(j, error, 0);
}

} // namespace calc_kernel
