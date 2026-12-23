// infinit — assistant core bridge: ODE arbitrary-constant comparison.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"

#include <cmath>
#include <map>
#include <string>
#include <vector>

using namespace api_detail;

namespace assistant_detail {

bool isOdeArbitraryConstantName(const std::string& s) {
    if (s.empty() || s == "x" || s == "y") return false;
    const char lead = s[0];
    if (lead != 'C' && lead != 'c' && lead != 'K' && lead != 'k') return false;
    if (s.size() == 1) return true;
    std::size_t pos = 1;
    if (s[pos] == '_') ++pos;
    if (pos >= s.size()) return false;
    for (std::size_t i = pos; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

std::string normalizedConstantName(const std::string& s) {
    const char group = (s[0] == 'C' || s[0] == 'c') ? 'C' : 'K';
    std::string digits = s.substr(1);
    if (!digits.empty() && digits[0] == '_') digits = digits.substr(1);
    if (digits.empty()) digits = "1";
    return std::string(1, group) + digits;
}

ode::Ex rewriteSymbols(const ode::Ex& e,
                       const std::map<std::string, std::string>& renames) {
    if (!e) return e;
    if (e->kind == ode::Kind::Sym) {
        const auto it = renames.find(e->name);
        return it == renames.end() ? e : ode::Sym(it->second);
    }
    if (e->args.empty()) return e;
    std::vector<ode::Ex> args;
    for (const auto& arg : e->args) args.push_back(rewriteSymbols(arg, renames));
    switch (e->kind) {
        case ode::Kind::Add: return ode::Add(args);
        case ode::Kind::Mul: return ode::Mul(args);
        case ode::Kind::Pow:
            return args.size() >= 2 ? ode::Pow(args[0], args[1]) : e;
        case ode::Kind::Func: return ode::Fn(e->name, args);
        default: return e;
    }
}

ode::Ex normalizeConstants(const ode::Ex& solution, const std::string& y) {
    std::vector<std::string> syms;
    ode::collectSymbols(solution, syms);
    std::map<std::string, std::string> renames;
    for (const auto& sym : syms) {
        if (sym == "x" || sym == y) continue;
        if (isOdeArbitraryConstantName(sym))
            renames[sym] = normalizedConstantName(sym);
    }
    return renames.empty() ? solution : rewriteSymbols(solution, renames);
}

bool expressionZero(const ode::Ex& e) {
    if (!e) return false;
    if (e->isZero()) return true;
    try {
        const ode::Ex s = ode::simplifyStrong(e);
        return s && s->isZero();
    } catch (...) {
        return false;
    }
}

bool constantsEquivalentNumerically(const ode::Ex& a, const ode::Ex& b,
                                    const std::string& x) {
    std::vector<std::string> syms;
    ode::collectSymbols(a, syms);
    ode::collectSymbols(b, syms);
    std::map<std::string, double> fixed;
    double seed = 1.37;
    for (const auto& sym : syms) {
        if (sym == x) continue;
        if (!fixed.count(sym)) {
            fixed[sym] = seed;
            seed += 0.71;
        }
    }
    ode::PreparedReal pa(a), pb(b);
    if (!pa.ok() || !pb.ok()) return false;
    bool compareSet = false;
    double ratio0 = 0.0;
    int checked = 0;
    static const double kXs[] = {0.23, 0.91, 1.57, 2.41, 3.17, 3.83};
    for (double xv : kXs) {
        for (const auto& kv : fixed) {
            pa.set(kv.first, kv.second);
            pb.set(kv.first, kv.second);
        }
        pa.set(x, xv);
        pb.set(x, xv);
        bool fa = false, fb = false;
        const double va = pa.eval(&fa);
        const double vb = pb.eval(&fb);
        if (!fa || !fb || std::fabs(vb) < 1e-12) continue;
        const double ratio = va / vb;
        if (!std::isfinite(ratio)) continue;
        if (!compareSet) {
            ratio0 = ratio;
            compareSet = true;
        } else if (std::fabs(ratio - ratio0) > 1e-6 * (1.0 + std::fabs(ratio0))) {
            return false;
        }
        ++checked;
    }
    (void)checked;
    return compareSet;
}

bool constantsEquivalent(const ode::Ex& solution, const ode::Ex& expected,
                         const std::string& x, const std::string& y) {
    const ode::Ex a = normalizeConstants(solution, y);
    const ode::Ex b = normalizeConstants(expected, y);
    if (expressionZero(ode::Add(a, ode::Mul(ode::Num(-1), b)))) return true;
    try {
        const ode::Ex ratio =
            ode::simplifyStrong(ode::Mul(a, ode::Pow(b, ode::Num(-1))));
        if (ratio && !ode::dependsOn(ratio, x)) return true;
    } catch (...) {
        // fall through to deterministic sampling
    }
    return constantsEquivalentNumerically(a, b, x);
}

OdeCheckOutcome checkOdeConstants(const ode::Ex& solution, const ode::Ex* expected,
                       const std::string& x, const std::string& y) {
    OdeCheckOutcome out;
    if (!expected) {
        out.checked = true;
        out.ok = true;
        out.status = "equivalent";
        std::vector<std::string> syms;
        ode::collectSymbols(solution, syms);
        std::string names;
        for (const auto& sym : syms) {
            if (sym == x || sym == y) continue;
            if (!names.empty()) names += ", ";
            names += sym;
        }
        out.detail = names.empty() ? "no arbitrary constants"
                                   : "arbitrary constants accepted: " + names;
        return out;
    }
    out.checked = true;
    if (constantsEquivalent(solution, *expected, x, y)) {
        out.ok = true;
        out.status = "equivalent";
        out.detail = "candidate agrees with expected solution up to arbitrary constant";
    } else {
        out.ok = false;
        out.status = "mismatch";
        out.detail = "candidate differs from expected solution beyond an arbitrary constant";
    }
    return out;
}

std::size_t findTopLevel(const std::string& s, char needle) {
    int depth = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        else if (c == needle && depth == 0) return i;
    }
    return std::string::npos;
}


} // namespace assistant_detail
