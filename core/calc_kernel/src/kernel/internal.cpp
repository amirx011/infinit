// infinit — internal adapter between MathIR and the exact odecore tree.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/internal.hpp"

#include "kernel/action_registry.hpp"

#include <cstring>

#include <cctype>
#include <cstdlib>
#include <stdexcept>

namespace calc_kernel::detail {
namespace {

int findTopLevel(const std::string& s, const std::string& needle, int depth = 0) {
    int paren = 0, bracket = 0;
    for (size_t i = 0; i + needle.size() <= s.size(); ++i) {
        const char c = s[i];
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        else if (paren == 0 && bracket == 0 &&
                 s.compare(i, needle.size(), needle) == 0)
            return int(i);
    }
    return -1;
}

std::vector<std::string> splitArgs(const std::string& body) {
    std::vector<std::string> out;
    std::string cur;
    int paren = 0, bracket = 0;
    for (char c : body) {
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        if (c == ',' && paren == 0 && bracket == 0) {
            out.push_back(trim(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!trim(cur).empty() || !out.empty()) out.push_back(trim(cur));
    return out;
}

ode::Rational parseRationalLiteral(const std::string& text) {
    const size_t slash = text.find('/');
    if (slash == std::string::npos) {
        try {
            if (text.find('.') != std::string::npos)
                return ode::Rational::fromDouble(std::strtod(text.c_str(), nullptr));
            return ode::Rational(std::stoll(text));
        } catch (...) {
            throw std::runtime_error("invalid number: " + text);
        }
    }
    long long numerator = 0;
    long long denominator = 0;
    try {
        numerator = std::stoll(text.substr(0, slash));
        denominator = std::stoll(text.substr(slash + 1));
    } catch (...) {
        throw std::runtime_error("invalid number: " + text);
    }
    if (denominator == 0)
        throw std::runtime_error("division by zero in rational literal");
    return ode::Rational(numerator, denominator);
}

} // namespace

std::string trim(const std::string& text) {
    size_t a = 0, b = text.size();
    while (a < b && std::isspace(static_cast<unsigned char>(text[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(text[b - 1]))) --b;
    return text.substr(a, b - a);
}

bool splitTopLevelCall(const std::string& text, std::string* name,
                       std::vector<std::string>* args) {
    std::string t = trim(text);
    // A notebook may expand a definition into `(diff(...))`; the outer pair is
    // grouping, not part of the call name.
    while (t.size() >= 2 && t.front() == '(' && t.back() == ')') {
        int d = 0;
        bool wrapsAll = true;
        for (size_t i = 0; i < t.size(); ++i) {
            if (t[i] == '(') ++d;
            else if (t[i] == ')') {
                --d;
                if (d == 0 && i != t.size() - 1) {
                    wrapsAll = false;
                    break;
                }
            }
        }
        if (!wrapsAll || d != 0) break;
        t = trim(t.substr(1, t.size() - 2));
    }
    const size_t open = t.find('(');
    if (open == std::string::npos || t.back() != ')') return false;
    // The parenthesis opened after the name must close at the very end;
    // otherwise this is an expression such as `sqrt(x + 1) - sqrt(x)`.
    int depthCount = 0;
    size_t close = std::string::npos;
    for (size_t i = open; i < t.size(); ++i) {
        if (t[i] == '(') ++depthCount;
        else if (t[i] == ')') {
            if (--depthCount == 0) { close = i; break; }
        }
    }
    if (close != t.size() - 1) return false;
    const std::string head = trim(t.substr(0, open));
    if (head.empty()) return false;
    for (char c : head)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) return false;
    // Reject `2(x+1)` and `(x)(y)`; those are products.
    if (std::isdigit(static_cast<unsigned char>(head[0]))) return false;
    *name = head;
    *args = splitArgs(t.substr(open + 1, t.size() - open - 2));
    return true;
}

bool isActionCall(const std::string& name) {
    // "matrix" names the workbench action, not a callable function; matrices
    // are written as det([[...]]) or passed with action "matrix".
    if (ActionRegistry::toLower(name) == "matrix") return false;
    return ActionRegistry::instance().isAction(name);
}

namespace {

ParsedInput parseInputUncached(const std::string& text, const std::string& variable) {
    ParsedInput p;
    p.variable = variable.empty() ? "x" : variable;
    const std::string t = trim(text);
    if (t.empty()) {
        p.error = "empty expression";
        return p;
    }

    if (splitTopLevelCall(t, &p.call, &p.call_args) && isActionCall(p.call) &&
        !(ActionRegistry::toLower(p.call) == "polar" && p.call_args.size() >= 2) &&
        !(ActionRegistry::toLower(p.call) == "conj" || ActionRegistry::toLower(p.call) == "re" ||
          ActionRegistry::toLower(p.call) == "im" || ActionRegistry::toLower(p.call) == "arg")) {
        p.is_call = true;
        p.ok = true;
        // Call plugins parse the arguments they need.  Keep a best-effort
        // expression for actions such as simplify(sin(x)).
        if (!p.call_args.empty()) {
            try {
                p.expr = ode::parseODEExpr(p.call_args[0], p.variable, nullptr,
                                           {p.variable, "e", "pi"});
                p.lhs = p.expr;
            } catch (...) {
                p.expr = nullptr;
            }
        }
        // sqrt(...) and root(..., k) are both actions and ordinary functions.
        // Rebuild the mathematical expression so a nested use such as
        // integral(sqrt(x), x) keeps the radical instead of its argument.
        if (p.call == "sqrt" && p.call_args.size() == 1) {
            try {
                Ex arg = ode::parseODEExpr(p.call_args[0], p.variable, nullptr,
                                           {p.variable, "e", "pi"});
                p.expr = ode::Pow(arg, ode::Num(ode::Rational(1, 2)));
                p.lhs = p.expr;
            } catch (...) {
                p.expr = nullptr;
            }
        } else if (p.call == "root" && p.call_args.size() >= 2 &&
                   !p.call_args[0].empty()) {
            try {
                Ex arg = ode::parseODEExpr(p.call_args[0], p.variable, nullptr,
                                           {p.variable, "e", "pi"});
                long long k = std::stoll(p.call_args[1]);
                if (k < 2) {
                    p.expr = nullptr;
                    p.lhs = nullptr;
                    p.ok = false;
                    p.error = "root index must be an integer >= 2";
                    return p;
                }
                p.expr = ode::Pow(arg, ode::Num(ode::Rational(1, k)));
                p.lhs = p.expr;
            } catch (...) {
                p.expr = nullptr;
                p.lhs = nullptr;
                p.ok = false;
                p.error = "root index must be an integer >= 2";
                return p;
            }
        }
        return p;
    }

    // Relations, longest operator first at the top level.
    // The leftmost top-level operator wins; on a tie the longer spelling wins,
    // so `<=` is one relation rather than `<` followed by `=`.
    static const char* ops[] = {"<=", ">=", "==", "=", "<", ">"};
    int best = -1;
    std::string bestOp;
    for (const char* op : ops) {
        const int at = findTopLevel(t, op);
        if (at < 0) continue;
        if (best < 0 || at < best ||
            (at == best && std::strlen(op) > bestOp.size())) {
            best = at;
            bestOp = op;
        }
    }
    if (best >= 0) {
        p.is_relation = true;
        p.relation = bestOp == "==" ? "=" : bestOp;
        const std::string left = t.substr(0, size_t(best));
        const std::string right = t.substr(size_t(best) + bestOp.size());
        try {
            p.lhs = ode::parseODEExpr(left, p.variable, nullptr,
                                     {p.variable, "e", "pi"});
            p.rhs = ode::parseODEExpr(right, p.variable, nullptr,
                                     {p.variable, "e", "pi"});
            p.expr = ode::Add(p.lhs, ode::Mul(ode::Num(-1), p.rhs));
            p.ok = true;
        } catch (const std::exception& e) {
            p.error = e.what();
        }
        return p;
    }

    try {
        p.expr = ode::parseODEExpr(t, p.variable, nullptr,
                                   {p.variable, "e", "pi"});
        p.lhs = p.expr;
        p.rhs = ode::Num(0);
        p.ok = true;
    } catch (const std::exception& e) {
        p.error = e.what();
    }
    return p;
}

} // namespace

ParsedInput parseInput(const std::string& text, const std::string& variable) {
    // One request parses the same expression several times (dispatch,
    // can_handle and execute).  A per-thread one-entry cache removes that
    // duplicate work without sharing mutable state between requests.
    struct Cache {
        std::string text;
        std::string variable;
        ParsedInput value;
        bool valid{false};
    };
    static thread_local Cache cache;
    const std::string key = variable.empty() ? "x" : variable;
    if (cache.valid && cache.text == text && cache.variable == key)
        return cache.value;
    ParsedInput value = parseInputUncached(text, key);
    cache = {text, key, value, true};
    return value;
}

IRPtr irFromExpr(const Ex& e) {
    if (!e) return irNumber("0");
    using ode::Kind;
    switch (e->kind) {
        case Kind::Num: {
            std::string literal = std::to_string(e->num.n);
            if (e->num.d != 1) literal += "/" + std::to_string(e->num.d);
            return irNumber(literal);
        }
        case Kind::Sym:
            return irSymbol(e->name);
        case Kind::Add: {
            std::vector<IRPtr> args;
            args.reserve(e->args.size());
            for (const auto& a : e->args) args.push_back(irFromExpr(a));
            return irAdd(std::move(args));
        }
        case Kind::Mul: {
            std::vector<IRPtr> args;
            args.reserve(e->args.size());
            for (const auto& a : e->args) args.push_back(irFromExpr(a));
            return irMul(std::move(args));
        }
        case Kind::Pow:
            if (e->args.size() == 2) return irPow(irFromExpr(e->args[0]), irFromExpr(e->args[1]));
            return irNumber("0");
        case Kind::Func: {
            if (e->name == "Integral" && e->args.size() == 2)
                return irCall("integral", {irFromExpr(e->args[0]), irFromExpr(e->args[1])});
            std::vector<IRPtr> args;
            args.reserve(e->args.size());
            for (const auto& a : e->args) args.push_back(irFromExpr(a));
            return irCall(e->name, std::move(args));
        }
    }
    return irNumber("0");
}

Ex exprFromIR(const IRPtr& n) {
    if (!n) return ode::Num(0);
    switch (n->kind) {
        case IRKind::Number:
            return ode::Num(parseRationalLiteral(n->name));
        case IRKind::Symbol:
            return ode::Sym(n->name);
        case IRKind::Add: {
            std::vector<Ex> args;
            for (const auto& a : n->args) args.push_back(exprFromIR(a));
            return ode::Add(args);
        }
        case IRKind::Mul: {
            std::vector<Ex> args;
            for (const auto& a : n->args) args.push_back(exprFromIR(a));
            return ode::Mul(args);
        }
        case IRKind::Pow:
            if (n->args.size() == 2) return ode::Pow(exprFromIR(n->args[0]), exprFromIR(n->args[1]));
            return ode::Num(0);
        case IRKind::Call: {
            std::vector<Ex> args;
            for (const auto& a : n->args) args.push_back(exprFromIR(a));
            return ode::Fn(n->name, args);
        }
        case IRKind::Relation: {
            if (n->args.size() != 2) return ode::Num(0);
            return ode::Add(exprFromIR(n->args[0]),
                            ode::Mul(ode::Num(-1), exprFromIR(n->args[1])));
        }
        case IRKind::List: {
            std::vector<Ex> args;
            args.reserve(n->args.size());
            for (const auto& a : n->args) args.push_back(exprFromIR(a));
            return ode::Fn("List", args);
        }
    }
    return ode::Num(0);
}

std::string plain(const Ex& e) { return e ? ode::toPlain(e) : "0"; }
std::string latex(const Ex& e) { return e ? ode::toLatex(e) : "0"; }

Ex simplifyExact(const Ex& e) {
    if (!e) return ode::Num(0);
    Ex out = ode::simplifyStrong(ode::expand(e));
    return out ? out : e;
}

bool isExactConstant(const Ex& e) {
    return e && !ode::dependsOnAny(e, {"x", "y", "z", "t", "n", "theta"});
}

bool hasFunction(const Ex& e, const std::string& name) {
    if (!e) return false;
    if (e->isFunc(name)) return true;
    for (const auto& a : e->args)
        if (hasFunction(a, name)) return true;
    return false;
}

bool hasTrig(const Ex& e) {
    // Inverse functions are not trigonometric rewrites: hasTrig gates the Fu
    // pipeline, which only rewrites sin/cos/tan/cot/sec/csc.
    static const char* names[] = {"sin", "cos", "tan", "cot", "sec", "csc"};
    for (const char* n : names)
        if (hasFunction(e, n)) return true;
    return false;
}

bool sessionEnvFromJson(const Json& value, SessionEnv* env) {
    if (!env) return false;
    if (value.isNull()) return true;
    if (!value.isObject()) return false;

    // Names become regex words in expandSessionEnv, so only identifiers are
    // accepted; anything else would let a malformed request build an invalid
    // pattern.
    const auto isIdentifier = [](const std::string& name) {
        if (name.empty()) return false;
        if (!std::isalpha(static_cast<unsigned char>(name[0])) && name[0] != '_')
            return false;
        for (char c : name) {
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_')
                return false;
        }
        return true;
    };

    if (const Json* variables = value.get("variables")) {
        if (!variables->isObject()) return false;
        for (const auto& [name, body] : variables->object) {
            if (!isIdentifier(name) || !body.isString()) return false;
            env->variables[name] = body.text;
        }
    }

    if (const Json* functions = value.get("functions")) {
        if (!functions->isObject()) return false;
        for (const auto& [name, def] : functions->object) {
            if (!isIdentifier(name) || !def.isObject()) return false;
            FunctionDef parsed;
            if (const Json* params = def.get("params")) {
                if (!params->isArray()) return false;
                for (const auto& param : params->array) {
                    if (!param.isString() || !isIdentifier(param.text))
                        return false;
                    parsed.params.push_back(param.text);
                }
            }
            parsed.body = def.str("body");
            if (parsed.params.empty() || parsed.body.empty()) return false;
            env->functions[name] = std::move(parsed);
        }
    }
    return true;
}

} // namespace calc_kernel::detail

namespace calc_kernel {

bool expandSessionEnvJson(const std::string& expression,
                          const std::string& env_json, std::string* expanded) {
    if (!expanded) return false;
    *expanded = expression;
    detail::Json envelope;
    if (!detail::parseJson(env_json, &envelope, nullptr)) return false;
    SessionEnv env;
    if (!detail::sessionEnvFromJson(envelope, &env)) return false;
    if (!env.variables.empty() || !env.functions.empty())
        *expanded = expandSessionEnv(expression, env);
    return true;
}

} // namespace calc_kernel
