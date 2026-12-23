// infinit — bounded AST serialization for the assistant core bridge.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"

#include <algorithm>
#include <string>

using namespace api_detail;

namespace assistant_detail {

namespace {

const char* kindName(ode::Kind kind) {
    switch (kind) {
        case ode::Kind::Num: return "number";
        case ode::Kind::Sym: return "symbol";
        case ode::Kind::Add: return "add";
        case ode::Kind::Mul: return "multiply";
        case ode::Kind::Pow: return "power";
        case ode::Kind::Func: return "function";
    }
    return "unknown";
}

class AstWriter {
public:
    AstWriter(const AstLimits& limits, const infinit_cancel_token_t* token)
        : limits_(limits), token_(token) {}

    std::string write(const ode::Ex& e, int depth) {
        if (!e) return "null";
        throwIfCancelled(token_);
        if (depth > limits_.maxDepth) {
            truncated_ = true;
            return "{\"type\":\"truncated\"}";
        }
        if (nodes_ >= limits_.maxNodes) {
            truncated_ = true;
            return "{\"type\":\"truncated\"}";
        }
        ++nodes_;
        if (depth > depth_) depth_ = depth;

        switch (e->kind) {
            case ode::Kind::Num:
                return "{\"type\":\"number\",\"value\":" +
                       q(ode::rationalToString(e->num)) + "}";
            case ode::Kind::Sym:
                return "{\"type\":\"symbol\",\"name\":" + q(e->name) + "}";
            case ode::Kind::Add:
            case ode::Kind::Mul: {
                std::string out = "{\"type\":\"";
                out += kindName(e->kind);
                out += "\",\"children\":[";
                for (std::size_t i = 0; i < e->args.size(); ++i) {
                    if (i) out += ",";
                    out += write(e->args[i], depth + 1);
                }
                out += "]}";
                return out;
            }
            case ode::Kind::Pow: {
                std::string out = "{\"type\":\"power\",\"base\":";
                out += e->args.size() > 0 ? write(e->args[0], depth + 1) : "null";
                out += ",\"exponent\":";
                out += e->args.size() > 1 ? write(e->args[1], depth + 1) : "null";
                out += "}";
                return out;
            }
            case ode::Kind::Func: {
                std::string out = "{\"type\":\"function\",\"name\":" +
                                  q(e->name) + ",\"arguments\":[";
                for (std::size_t i = 0; i < e->args.size(); ++i) {
                    if (i) out += ",";
                    out += write(e->args[i], depth + 1);
                }
                out += "]}";
                return out;
            }
        }
        return "{\"type\":\"unknown\"}";
    }

    int nodeCount() const { return nodes_; }
    int depth() const { return depth_; }
    bool truncated() const { return truncated_; }

private:
    AstLimits limits_;
    const infinit_cancel_token_t* token_;
    int nodes_ = 0;
    int depth_ = 0;
    bool truncated_ = false;
};

} // namespace

AstLimits readAstLimits(const JVal& request) {
    AstLimits limits;
    limits.maxDepth = intArg(request, "max_ast_depth", 64, 1, 256);
    limits.maxNodes = intArg(request, "max_ast_nodes", 4096, 1, 100000);
    return limits;
}

AstResult astJson(const ode::Ex& expr, const AstLimits& limits,
                  const infinit_cancel_token_t* token) {
    AstResult result;
    result.json = "{";
    {
        AstWriter writer(limits, token);
        const std::string root = writer.write(expr, 0);
        result.nodeCount = writer.nodeCount();
        result.depth = writer.depth();
        result.truncated = writer.truncated();
        result.json += "\"root\":" + root;
    }
    if (expr) {
        result.json += ",\"plain\":" + q(ode::toPlain(expr));
        result.json += ",\"pretty\":" + q(ode::toPretty(expr));
        result.json += ",\"latex\":" + q(ode::toLatex(expr));
    } else {
        result.json += ",\"plain\":\"\",\"pretty\":\"\",\"latex\":\"\"";
    }
    result.json += ",\"node_count\":" + std::to_string(result.nodeCount);
    result.json += ",\"depth\":" + std::to_string(result.depth);
    result.json += ",\"truncated\":";
    result.json += result.truncated ? "true" : "false";
    result.json += ",\"max_depth\":" + std::to_string(limits.maxDepth);
    result.json += ",\"max_nodes\":" + std::to_string(limits.maxNodes);
    result.json += "}";
    return result;
}

} // namespace assistant_detail
