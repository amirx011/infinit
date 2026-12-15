// Infinit Lab — human math notation parser.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/ir/human_parser.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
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
        {"\u2034", "'''"}, {"\u2057", "''''"},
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

    // Function-call notation with a trailing differential: `integral(x^2) dx`
    // and `∫(x^2)dx`.  A space before dx is optional; the closing parenthesis
    // separates the integrand from the differential.  A trailing `from a to b`
    // makes it definite.
    static const std::regex kCallInt(
        R"(^\s*(?:int|integrate|integral)\s*\((.+)\)\s*\*?\s*d\s*([a-zA-Z])(?:\s+from\s+([^\s]+)\s+to\s+([^\s]+))?\s*$)",
        std::regex::icase);
    if (std::regex_match(s, m, kCallInt)) {
        if (m[3].matched && m[4].matched) {
            return "integral(" + m[1].str() + ", " + m[2].str() + ", " +
                   m[3].str() + ", " + m[4].str() + ")";
        }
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
        // `log2(...)`) is part of the call name, not a coefficient.  Scan
        // back over the whole digit run first: in `12x` the previous character
        // is a digit, but the number is still a coefficient.
        if (std::isdigit(static_cast<unsigned char>(cur))) {
            std::size_t j = i;
            while (j > 0 && std::isdigit(static_cast<unsigned char>(s[j - 1])))
                --j;
            if (j > 0 && (std::isalpha(static_cast<unsigned char>(s[j - 1])) ||
                          s[j - 1] == '_'))
                continue;

            // Keep scientific notation such as 1e-5 intact.
            if ((next == 'e' || next == 'E') && i + 2 < s.size() &&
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

// Finds `name(arg)` or `name'(arg)` with balanced parentheses, so a nested
// argument such as `f(sin(x))` is replaced as a whole instead of being dropped.
bool findBalancedCall(const std::string& s, const std::string& name, bool prime,
                      std::size_t* startOut, std::size_t* endOut,
                      std::string* argOut) {
    std::size_t pos = 0;
    while ((pos = s.find(name, pos)) != std::string::npos) {
        const bool leftOk =
            pos == 0 || !(std::isalnum(static_cast<unsigned char>(s[pos - 1])) ||
                          s[pos - 1] == '_');
        std::size_t p = pos + name.size();
        if (!leftOk) {
            ++pos;
            continue;
        }
        if (prime) {
            if (p >= s.size() || s[p] != '\'') {
                ++pos;
                continue;
            }
            ++p;
        } else if (p < s.size() && s[p] == '\'') {
            ++pos;
            continue;
        }
        while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p])))
            ++p;
        if (p >= s.size() || s[p] != '(') {
            ++pos;
            continue;
        }
        int depth = 0;
        std::size_t close = std::string::npos;
        for (std::size_t i = p; i < s.size(); ++i) {
            if (s[i] == '(') ++depth;
            else if (s[i] == ')' && --depth == 0) {
                close = i;
                break;
            }
        }
        if (close == std::string::npos) {
            ++pos;
            continue;
        }
        *startOut = pos;
        *endOut = close + 1;
        *argOut = trimCopy(s.substr(p + 1, close - p - 1));
        return true;
    }
    return false;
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

    // The step loop revisits the same names, and compiling two regexes per
    // variable per step used to dominate the cost of a large session.  The
    // patterns depend only on the name, so compile each one on first use: a
    // session usually defines far more names than any single cell reads.
    struct VariablePattern {
        std::string name;
        const std::string* value = nullptr;
        std::optional<std::regex> bound;
        std::optional<std::regex> word;
    };
    std::vector<VariablePattern> patterns;
    patterns.reserve(env.variables.size());
    for (const auto& [var, val] : env.variables) {
        if (knownFunctions().count(var) || env.functions.count(var)) continue;
        patterns.push_back({var, &val, std::nullopt, std::nullopt});
    }

    for (int step = 0; step < max_depth; ++step) {
        bool changed = false;

        // A named derivative f'(x) -> diff(body, param), then substitute.
        for (const auto& [name, def] : env.functions) {
            if (def.params.size() != 1 || name.empty()) continue;
            std::size_t st = 0, en = 0;
            std::string arg;
            if (findBalancedCall(cur, name, /*prime=*/true, &st, &en, &arg)) {
                std::string expanded =
                    "diff(" + def.body + ", " + def.params[0] + ")";
                if (arg != def.params[0])
                    expanded = "subs(" + expanded + ", " + def.params[0] +
                               "=" + arg + ")";
                cur.replace(st, en - st, "(" + expanded + ")");
                changed = true;
            }
        }

        // f(2) -> body with the parameter replaced by (2).
        for (const auto& [name, def] : env.functions) {
            if (def.params.size() != 1 || name.empty()) continue;
            std::size_t st = 0, en = 0;
            std::string arg;
            if (findBalancedCall(cur, name, /*prime=*/false, &st, &en, &arg)) {
                std::string body = def.body;
                if (arg != def.params[0]) {
                    body = std::regex_replace(
                        body, std::regex("\\b" + def.params[0] + "\\b"),
                        "(" + arg + ")");
                }
                cur.replace(st, en - st, "(" + body + ")");
                changed = true;
            }
        }

        // User variables never shadow a known function name, a function
        // definition, or a variable bound by a call such as sum(..., k, ...).
        for (auto& pattern : patterns) {
            // A plain substring test rejects most names for free; the regex
            // still decides word boundaries and bound variables.
            if (cur.find(pattern.name) == std::string::npos) continue;
            if (!pattern.bound)
                pattern.bound.emplace(
                    ",\\s*" + pattern.name + "\\s*(?:[,\\)=]|->)");
            if (!pattern.word)
                pattern.word.emplace("\\b" + pattern.name + "\\b");
            if (std::regex_search(cur, *pattern.bound)) continue;
            if (std::regex_search(cur, *pattern.word)) {
                cur = std::regex_replace(cur, *pattern.word,
                                         "(" + *pattern.value + ")");
                changed = true;
            }
        }

        if (!changed) break;
        if (cur.size() > 100000) break; // a cyclic definition must not grow
    }
    return cur;
}

} // namespace calc_kernel
