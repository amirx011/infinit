// Infinit Lab — human math notation parser.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/ir/human_parser.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <unordered_set>

namespace calc_kernel {
namespace {

const std::unordered_set<std::string>& knownFunctions() {
    static const std::unordered_set<std::string> kFns = {
        "sin",    "cos",      "tan",     "cot",     "sec",      "csc",
        "asin",   "acos",     "atan",    "sinh",    "cosh",     "tanh",
        "ln",     "log",      "exp",     "sqrt",    "abs",      "floor",
        "ceil",   "diff",     "integral", "int",    "lim",      "limit",
        "sum",    "product",  "solve",   "factor",  "expand",   "simplify",
        "taylor", "det",      "rank",    "rref",    "integrate", "subs",
        "evalf",  "jacobian_det", "mgf_pmf"};
    return kFns;
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    std::size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

std::string trimCopy(const std::string& s) {
    const std::size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const std::size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Persian/Arabic-Indic digits and the symbols commonly typed on a phone
// keyboard.  The literals use universal character names so the source stays
// language-free for the i18n guard.
std::string normalizeUnicode(std::string s) {
    static const std::pair<const char*, const char*> kDigits[] = {
        {"\u06F0", "0"}, {"\u06F1", "1"}, {"\u06F2", "2"},
        {"\u06F3", "3"}, {"\u06F4", "4"}, {"\u06F5", "5"},
        {"\u06F6", "6"}, {"\u06F7", "7"}, {"\u06F8", "8"},
        {"\u06F9", "9"}, {"\u0660", "0"}, {"\u0661", "1"},
        {"\u0662", "2"}, {"\u0663", "3"}, {"\u0664", "4"},
        {"\u0665", "5"}, {"\u0666", "6"}, {"\u0667", "7"},
        {"\u0668", "8"}, {"\u0669", "9"},
    };
    for (const auto& [src, dst] : kDigits) replaceAll(s, src, dst);

    static const std::pair<const char*, const char*> kSymbols[] = {
        {"\u2212", "-"}, {"\u2013", "-"}, {"\u00D7", "*"},
        {"\u00B7", "*"}, {"\u00F7", "/"}, {"\u03C0", "pi"},
        {"\u221E", "inf"}, {"\u2264", "<="}, {"\u2265", ">="},
        {"\u2260", "!="}, {"\u2192", "->"}, {"\u00B2", "^2"},
        {"\u00B3", "^3"}, {"\u221A", "sqrt"}, {"\u222B", "int "},
        {"\u2211", "sum "}, {"\u2032", "'"}, {"\u2033", "''"},
    };
    for (const auto& [src, dst] : kSymbols) replaceAll(s, src, dst);
    return s;
}

// sin^-1(x) -> asin(x), sin^2(x) -> (sin(x))^2.
std::string rewriteTrigPowers(std::string s) {
    static const std::regex kInvTrig(
        R"(\b(sin|cos|tan)\s*\^\s*\(?-1\)?\s*\(([^()]+)\))",
        std::regex::icase);
    s = std::regex_replace(s, kInvTrig, "a$1($2)");

    static const std::regex kPowTrig(
        R"(\b(sin|cos|tan|sec|csc|cot)\s*\^\s*(\d+)\s*\(([^()]+)\))",
        std::regex::icase);
    s = std::regex_replace(s, kPowTrig, "($1($3))^$2");
    return s;
}

// Natural integral, derivative, limit and sum sentences.
std::string rewriteNaturalCommands(std::string s) {
    std::smatch m;
    static const std::regex kDefInt(
        R"(^\s*(?:int|integrate|integral)\s+([^\s]+)\s+to\s+([^\s]+)\s+(.+?)\s+d([a-zA-Z])\s*$)",
        std::regex::icase);
    if (std::regex_match(s, m, kDefInt)) {
        return "integral(" + m[3].str() + ", " + m[4].str() + ", " +
               m[1].str() + ", " + m[2].str() + ")";
    }

    static const std::regex kIndefInt(
        R"(^\s*(?:int|integrate|integral)\s+(.+?)\s+d([a-zA-Z])\s*$)",
        std::regex::icase);
    if (std::regex_match(s, m, kIndefInt)) {
        return "integral(" + m[1].str() + ", " + m[2].str() + ")";
    }

    static const std::regex kDiffOp(
        R"(^\s*d(?:\^(\d+))?\s*/\s*d([a-zA-Z])(?:\^\d+)?\s*(.+)$)");
    if (std::regex_match(s, m, kDiffOp)) {
        const std::string order = m[1].matched ? (", " + m[1].str()) : "";
        return "diff(" + m[3].str() + ", " + m[2].str() + order + ")";
    }

    static const std::regex kLim(
        R"(^\s*lim(?:it)?\s+([a-zA-Z])\s*->\s*([^\s]+)\s+(.+)$)",
        std::regex::icase);
    if (std::regex_match(s, m, kLim)) {
        return "lim(" + m[3].str() + ", " + m[1].str() + "->" + m[2].str() +
               ")";
    }

    static const std::regex kSum(
        R"(^\s*sum\s+([a-zA-Z])\s*=\s*([^\s]+)\s+to\s+([^\s]+)\s+(.+)$)",
        std::regex::icase);
    if (std::regex_match(s, m, kSum)) {
        return "sum(" + m[4].str() + ", " + m[1].str() + ", " + m[2].str() +
               ", " + m[3].str() + ")";
    }
    return s;
}

// 2x -> 2*x, 3(x+1) -> 3*(x+1), (x+1)(x-1) -> (x+1)*(x-1).
std::string insertImplicitMultiplication(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char cur = s[i];
        out.push_back(cur);
        if (i + 1 >= s.size()) continue;
        const char next = s[i + 1];

        const bool curDigitOrClose =
            std::isdigit(static_cast<unsigned char>(cur)) || cur == ')' ||
            cur == ']';
        const bool nextAlphaOrOpen =
            std::isalpha(static_cast<unsigned char>(next)) || next == '(' ||
            next == '[';
        if (!curDigitOrClose || !nextAlphaOrOpen) continue;

        // A digit that ends an identifier (`stirling2(...)`, `ttest1(...)`,
        // `log2(...)`) is part of the call name, not a coefficient.
        if (std::isdigit(static_cast<unsigned char>(cur)) && i > 0 &&
            (std::isalnum(static_cast<unsigned char>(s[i - 1])) ||
             s[i - 1] == '_'))
            continue;

        // Keep scientific notation such as 1e-5 intact.
        if (std::isdigit(static_cast<unsigned char>(cur)) &&
            (next == 'e' || next == 'E')) {
            if (i + 2 < s.size() &&
                (s[i + 2] == '+' || s[i + 2] == '-' ||
                 std::isdigit(static_cast<unsigned char>(s[i + 2]))))
                continue;
        }
        out.push_back('*');
    }
    return out;
}

// 1/2x is read by precedence as (1/2)*x; offer 1/(2*x) explicitly.
void detectAmbiguities(const std::string& raw,
                       std::vector<AmbiguityOption>* options) {
    static const std::regex kDivImplicit(
        R"((\b\d+)\s*/\s*(\d+)([a-zA-Z]\w*))");
    std::smatch m;
    if (std::regex_search(raw, m, kDivImplicit)) {
        std::string alt = std::regex_replace(raw, kDivImplicit, "$1/($2*$3)");
        options->push_back(AmbiguityOption{
            "\\frac{" + m[1].str() + "}{" + m[2].str() + m[3].str() + "}",
            trimCopy(alt)});
    }
}

bool balanced(const std::string& s) {
    std::vector<char> stack;
    for (char c : s) {
        if (c == '(' || c == '[' || c == '{') stack.push_back(c);
        if (c == ')' || c == ']' || c == '}') {
            const char want = c == ')' ? '(' : (c == ']' ? '[' : '{');
            if (stack.empty() || stack.back() != want) return false;
            stack.pop_back();
        }
    }
    return stack.empty();
}

} // namespace

HumanParseResult parseHumanMath(const std::string& raw) {
    HumanParseResult res;
    if (raw.size() > 10000) {
        res.error = "expression too long";
        return res;
    }
    std::string s = normalizeUnicode(raw);
    detectAmbiguities(s, &res.ambiguities);
    s = rewriteTrigPowers(s);
    s = rewriteNaturalCommands(s);
    s = insertImplicitMultiplication(s);
    s = trimCopy(s);

    if (s.empty()) {
        res.error = "empty expression";
        return res;
    }
    if (!balanced(s)) {
        res.error = "unbalanced brackets";
        return res;
    }
    res.ok = true;
    res.canonical_expr = s;
    // A full LaTeX rendering needs the expression AST, which the kernel builds
    // after parsing; the canonical text is the honest intermediate form.
    res.interpreted_as_latex = s;
    return res;
}

std::string expandSessionEnv(const std::string& expr, const SessionEnv& env,
                             int max_depth) {
    std::string cur = expr;
    if (max_depth <= 0) return cur;
    for (int step = 0; step < max_depth; ++step) {
        bool changed = false;

        // A named derivative f'(x) -> diff(body, param), then substitute.
        for (const auto& [name, def] : env.functions) {
            if (def.params.size() != 1 || name.empty()) continue;
            const std::regex primeRx("\\b" + name + "'\\s*\\(([^()]*)\\)");
            std::smatch m;
            if (std::regex_search(cur, m, primeRx)) {
                const std::string arg = trimCopy(m[1].str());
                std::string expanded =
                    "diff(" + def.body + ", " + def.params[0] + ")";
                if (arg != def.params[0])
                    expanded = "subs(" + expanded + ", " + def.params[0] +
                               "=" + arg + ")";
                cur = std::regex_replace(cur, primeRx, "(" + expanded + ")",
                                         std::regex_constants::format_first_only);
                changed = true;
            }
        }

        // f(2) -> body with the parameter replaced by (2).
        for (const auto& [name, def] : env.functions) {
            if (def.params.size() != 1 || name.empty()) continue;
            const std::regex callRx("\\b" + name + "\\s*\\(([^()]*)\\)");
            std::smatch m;
            if (std::regex_search(cur, m, callRx)) {
                const std::string arg = trimCopy(m[1].str());
                std::string body = def.body;
                if (arg != def.params[0]) {
                    body = std::regex_replace(
                        body, std::regex("\\b" + def.params[0] + "\\b"),
                        "(" + arg + ")");
                }
                cur = std::regex_replace(cur, callRx, "(" + body + ")",
                                         std::regex_constants::format_first_only);
                changed = true;
            }
        }

        // User variables never shadow a known function name.
        for (const auto& [var, val] : env.variables) {
            if (knownFunctions().count(var)) continue;
            const std::regex varRx("\\b" + var + "\\b");
            if (std::regex_search(cur, varRx)) {
                cur = std::regex_replace(cur, varRx, "(" + val + ")");
                changed = true;
            }
        }

        if (!changed) break;
        if (cur.size() > 100000) break; // a cyclic definition must not grow
    }
    return cur;
}

} // namespace calc_kernel
