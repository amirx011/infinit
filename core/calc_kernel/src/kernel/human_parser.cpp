// infinit — human math notation parser.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/ir/human_parser.hpp"

#include "kernel/geometry_actions.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <regex>
#include <unordered_set>

namespace calc_kernel {
namespace {

const std::unordered_set<std::string>& knownFunctions() {
    static const std::unordered_set<std::string> kFns = [] {
        std::unordered_set<std::string> fns = {
            "sin",    "cos",      "tan",     "cot",     "sec",      "csc",
            "asin",   "acos",     "atan",    "sinh",    "cosh",     "tanh",
            "ln",     "log",      "exp",     "sqrt",    "abs",      "floor",
            "ceil",   "conj",     "re",      "im",      "arg",      "polar",
            "atan2",  "diff",     "integral", "int",    "lim",      "limit",
            "sum",    "product",  "solve",   "factor",  "expand",   "simplify",
            "taylor", "det",      "rank",    "rref",    "integrate", "subs",
            "evalf",  "nsolve", "numeric_solve", "implicit_diff", "parametric_diff",
            "series_test", "jacobian_det", "mgf_pmf", "inverse", "transpose", "trace",
            "eigenvalues", "multiply", "product_matrix", "matrix_add",
            "add_matrices", "matrix_subtract", "subtract_matrices", "matrix_scale",
            "scale_matrix", "matrix_scalar", "solve_system",
            "hermitian_transpose", "conj_transpose", "is_hermitian", "is_unitary",
            "complex_qr", "complex_cholesky", "hermitian_eigen", "schur", "polar",
            "qz", "generalized_eigen", "jordan", "ldlt",
            "sparse_preconditioned_solve", "lanczos", "arnoldi",
            "randomized_svd", "tikhonov", "tsvd", "sylvester", "riccati",
            "matrix_sqrt", "matrix_log", "ode", "dsolve", "ode_system",
            "numeric_ode_system", "ode_complex", "complex_ode", "pde",
            "opt_rayleigh", "opt_kkt_qp", "opt_convex_2d",
            "calc_inequality_verify", "complex_analysis"};
        for (const auto name : detail::kGeometryActionNames)
            fns.emplace(name);
        return fns;
    }();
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

bool isIdentChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool sameIgnoreCase(const std::string& a, const char* b) {
    const size_t n = std::char_traits<char>::length(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

std::string trimRange(const std::string& s, size_t begin, size_t end) {
    while (begin < end && std::isspace(static_cast<unsigned char>(s[begin])))
        ++begin;
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(s[end - 1])))
        --end;
    return s.substr(begin, end - begin);
}

// True when `pos` is a bound occurrence or declaration inside a summation,
// product or integral call.  Free occurrences outside that call still expand.
bool inBoundScope(const std::string& s, size_t pos, const std::string& name) {
    std::vector<size_t> opens;
    for (size_t i = 0; i < pos; ++i) {
        if (s[i] == '(') opens.push_back(i);
        else if (s[i] == ')' && !opens.empty()) opens.pop_back();
    }
    for (auto it = opens.rbegin(); it != opens.rend(); ++it) {
        const size_t open = *it;
        size_t headEnd = open;
        while (headEnd > 0 &&
               std::isspace(static_cast<unsigned char>(s[headEnd - 1])))
            --headEnd;
        size_t headStart = headEnd;
        while (headStart > 0 && isIdentChar(s[headStart - 1])) --headStart;
        const std::string head = s.substr(headStart, headEnd - headStart);
        if (!sameIgnoreCase(head, "sum") &&
            !sameIgnoreCase(head, "product") &&
            !sameIgnoreCase(head, "integral"))
            continue;
        int depth = 0;
        size_t close = std::string::npos;
        for (size_t i = open; i < s.size(); ++i) {
            if (s[i] == '(') ++depth;
            else if (s[i] == ')' && --depth == 0) {
                close = i;
                break;
            }
        }
        if (close == std::string::npos) continue;
        std::vector<std::pair<size_t, size_t>> args;
        size_t argStart = open + 1;
        int nested = 0;
        for (size_t i = open + 1; i < close; ++i) {
            const char c = s[i];
            if (c == '(' || c == '[' || c == '{') ++nested;
            else if (c == ')' || c == ']' || c == '}') --nested;
            else if (c == ',' && nested == 0) {
                args.emplace_back(argStart, i);
                argStart = i + 1;
            }
        }
        args.emplace_back(argStart, close);
        if (args.size() < 2) continue;
        const std::string bound = trimRange(s, args[1].first, args[1].second);
        const bool bindsName =
            bound == name ||
            (bound.size() > name.size() + 1 &&
             bound.compare(0, name.size(), name) == 0 &&
             bound[name.size()] == '=');
        if (!bindsName) continue;
        if ((pos >= args[0].first && pos < args[0].second) ||
            (pos >= args[1].first && pos < args[1].second))
            return true;
    }
    return false;
}

std::string replaceIdentifier(const std::string& s, const std::string& name,
                              const std::string& replacement,
                              bool respectBounds,
                              const std::vector<bool>* protectedPositions = nullptr) {
    if (name.empty()) return s;
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (s.compare(i, name.size(), name) == 0 &&
            (i == 0 || !isIdentChar(s[i - 1])) &&
            (i + name.size() == s.size() ||
             !isIdentChar(s[i + name.size()]))) {
            const bool protectedPosition =
                protectedPositions && i < protectedPositions->size() &&
                (*protectedPositions)[i];
            if (!protectedPosition &&
                (!respectBounds || !inBoundScope(s, i, name))) {
                out += replacement;
            } else {
                out += name;
            }
            i += name.size();
            continue;
        }
        out.push_back(s[i++]);
    }
    return out;
}

size_t matchingParen(const std::string& s, size_t open) {
    int depth = 0;
    char quote = 0;
    for (size_t i = open; i < s.size(); ++i) {
        const char c = s[i];
        if (quote != 0) {
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == '(') ++depth;
        else if (c == ')' && --depth == 0) return i;
    }
    return std::string::npos;
}

// Marks the identifier positions that name `key=value` arguments of a
// geometry call.  Session variables expand inside the values, but must never
// rewrite argument keys such as `a=1` or `x=sin(u)`.
void markGeometryArgumentKeys(const std::string& s, size_t open, size_t close,
                              std::vector<bool>* mask) {
    auto markOne = [&](size_t begin, size_t end) {
        size_t equals = std::string::npos;
        int depth = 0;
        char quote = 0;
        for (size_t k = begin; k < end; ++k) {
            const char c = s[k];
            if (quote != 0) {
                if (c == quote) quote = 0;
                continue;
            }
            if (c == '"' || c == '\'') {
                quote = c;
                continue;
            }
            if (c == '(' || c == '[' || c == '{') ++depth;
            else if (c == ')' || c == ']' || c == '}') {
                if (depth > 0) --depth;
            } else if (c == '=' && depth == 0) {
                equals = k;
                break;
            }
        }
        if (equals == std::string::npos) return;
        size_t ks = begin;
        while (ks < equals &&
               std::isspace(static_cast<unsigned char>(s[ks])))
            ++ks;
        size_t ke = equals;
        while (ke > ks &&
               std::isspace(static_cast<unsigned char>(s[ke - 1])))
            --ke;
        if (ke - ks >= 2 &&
            ((s[ks] == '"' && s[ke - 1] == '"') ||
             (s[ks] == '\'' && s[ke - 1] == '\''))) {
            ++ks;
            --ke;
            while (ks < ke &&
                   std::isspace(static_cast<unsigned char>(s[ks])))
                ++ks;
            while (ke > ks &&
                   std::isspace(static_cast<unsigned char>(s[ke - 1])))
                --ke;
        }
        if (ks >= ke) return;
        if (!(std::isalpha(static_cast<unsigned char>(s[ks])) || s[ks] == '_'))
            return;
        for (size_t k = ks + 1; k < ke; ++k)
            if (!isIdentChar(s[k])) return;
        for (size_t k = ks; k < ke; ++k) (*mask)[k] = true;
    };

    size_t start = open + 1;
    int depth = 0;
    char quote = 0;
    for (size_t i = open + 1; i < close; ++i) {
        const char c = s[i];
        if (quote != 0) {
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') {
            ++depth;
            continue;
        }
        if (c == ')' || c == ']' || c == '}') {
            if (depth > 0) --depth;
            continue;
        }
        if (c == ',' && depth == 0) {
            markOne(start, i);
            start = i + 1;
        }
    }
    markOne(start, close);
}

std::vector<bool> geometryArgumentKeyMask(const std::string& s) {
    std::vector<bool> mask(s.size(), false);
    size_t i = 0;
    while (i < s.size()) {
        if (!(std::isalpha(static_cast<unsigned char>(s[i])) || s[i] == '_') ||
            (i > 0 && isIdentChar(s[i - 1]))) {
            ++i;
            continue;
        }
        size_t end = i + 1;
        while (end < s.size() && isIdentChar(s[end])) ++end;
        const std::string_view name(s.data() + i, end - i);
        if (!detail::isGeometryAction(name)) {
            i = end;
            continue;
        }
        size_t p = end;
        while (p < s.size() &&
               std::isspace(static_cast<unsigned char>(s[p])))
            ++p;
        if (p >= s.size() || s[p] != '(') {
            i = end;
            continue;
        }
        const size_t close = matchingParen(s, p);
        if (close == std::string::npos) {
            i = end;
            continue;
        }
        markGeometryArgumentKeys(s, p, close, &mask);
        i = close + 1;
    }
    return mask;
}

// sin^-1(x) -> asin(x), sin^2(x) -> (sin(x))^2.  Balanced parenthesis scanning
// keeps nested arguments such as sin^2(2*(x+1)) and cos^-1(sqrt(x)) intact.
std::string rewriteTrigPowers(std::string s) {
    static const char* kTrig[] = {"sin", "cos", "tan", "sec", "csc", "cot"};
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (!std::isalpha(static_cast<unsigned char>(s[i])) ||
            (i > 0 && isIdentChar(s[i - 1]))) {
            out.push_back(s[i++]);
            continue;
        }
        size_t wordEnd = i;
        while (wordEnd < s.size() &&
               std::isalpha(static_cast<unsigned char>(s[wordEnd])))
            ++wordEnd;
        const std::string word = s.substr(i, wordEnd - i);
        bool trig = false;
        for (const char* name : kTrig) {
            if (sameIgnoreCase(word, name)) {
                trig = true;
                break;
            }
        }
        if (!trig) {
            out.append(s, i, wordEnd - i);
            i = wordEnd;
            continue;
        }
        size_t j = wordEnd;
        while (j < s.size() &&
               std::isspace(static_cast<unsigned char>(s[j])))
            ++j;
        if (j >= s.size() || s[j] != '^') {
            out.append(s, i, wordEnd - i);
            i = wordEnd;
            continue;
        }
        ++j;
        while (j < s.size() &&
               std::isspace(static_cast<unsigned char>(s[j])))
            ++j;
        bool inverse = false;
        size_t exponentEnd = j;
        if (j < s.size() && s[j] == '(' && j + 3 < s.size() &&
            s[j + 1] == '-' && s[j + 2] == '1' && s[j + 3] == ')') {
            inverse = true;
            exponentEnd = j + 4;
        } else if (j + 1 < s.size() && s[j] == '-' && s[j + 1] == '1') {
            inverse = true;
            exponentEnd = j + 2;
        }
        std::string power;
        if (!inverse) {
            if (j >= s.size() ||
                !std::isdigit(static_cast<unsigned char>(s[j]))) {
                out.append(s, i, wordEnd - i);
                i = wordEnd;
                continue;
            }
            while (j < s.size() &&
                   std::isdigit(static_cast<unsigned char>(s[j])))
                ++j;
            power = s.substr(exponentEnd, j - exponentEnd);
            exponentEnd = j;
        }
        j = exponentEnd;
        while (j < s.size() &&
               std::isspace(static_cast<unsigned char>(s[j])))
            ++j;
        if (j >= s.size() || s[j] != '(') {
            out.append(s, i, wordEnd - i);
            i = wordEnd;
            continue;
        }
        int depth = 0;
        size_t close = std::string::npos;
        for (size_t k = j; k < s.size(); ++k) {
            if (s[k] == '(') ++depth;
            else if (s[k] == ')' && --depth == 0) {
                close = k;
                break;
            }
        }
        if (close == std::string::npos) {
            out.append(s, i, wordEnd - i);
            i = wordEnd;
            continue;
        }
        const std::string arg = s.substr(j + 1, close - j - 1);
        if (inverse) {
            const bool inverseTrigs =
                sameIgnoreCase(word, "sin") || sameIgnoreCase(word, "cos") ||
                sameIgnoreCase(word, "tan");
            if (!inverseTrigs) {
                out.append(s, i, close + 1 - i);
                i = close + 1;
                continue;
            }
            out += "a" + word + "(" + rewriteTrigPowers(arg) + ")";
        } else {
            out += "(" + word + "(" + rewriteTrigPowers(arg) + "))^" + power;
        }
        i = close + 1;
    }
    return out;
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
                      std::string* argOut, std::size_t from = 0) {
    std::size_t pos = from;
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

// Splits a call's argument text on top-level commas, keeping nested calls and
// matrix/list brackets intact.  `f(g(1, 2), 3)` has two arguments.
std::vector<std::string> splitTopLevelArgs(const std::string& raw) {
    std::vector<std::string> out;
    int depth = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const char c = raw[i];
        if (c == '(' || c == '[' || c == '{')
            ++depth;
        else if (c == ')' || c == ']' || c == '}') {
            if (depth > 0) --depth;
        } else if (c == ',' && depth == 0) {
            out.push_back(trimCopy(raw.substr(start, i - start)));
            start = i + 1;
        }
    }
    out.push_back(trimCopy(raw.substr(start)));
    return out;
}

// Replaces every parameter of a function body simultaneously, so an argument
// that names another parameter (`f(y, x)`) is never rewritten a second time.
std::string substituteParams(const std::string& body,
                             const std::vector<std::string>& params,
                             const std::vector<std::string>& args) {
    std::string out;
    out.reserve(body.size() + 16);
    std::size_t i = 0;
    while (i < body.size()) {
        const char c = body[i];
        if (!(std::isalpha(static_cast<unsigned char>(c)) || c == '_')) {
            out.push_back(c);
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        while (j < body.size() && isIdentChar(body[j])) ++j;
        const std::string ident = body.substr(i, j - i);
        bool replaced = false;
        for (std::size_t k = 0; k < params.size() && k < args.size(); ++k) {
            if (ident != params[k]) continue;
            if (args[k] == params[k] || inBoundScope(body, i, ident))
                out += ident;
            else
                out += "(" + args[k] + ")";
            replaced = true;
            break;
        }
        if (!replaced) out += ident;
        i = j;
    }
    return out;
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

    // Each name is replaced literally, so `$` in a session value is never
    // interpreted as a regex replacement template.
    struct VariablePattern {
        std::string name;
        const std::string* value = nullptr;
    };
    std::vector<VariablePattern> patterns;
    patterns.reserve(env.variables.size());
    for (const auto& [var, val] : env.variables) {
        if (knownFunctions().count(var) || env.functions.count(var)) continue;
        patterns.push_back({var, &val});
    }

    constexpr int kMaxExpansionsPerStep = 64;
    for (int step = 0; step < max_depth; ++step) {
        bool changed = false;
        int expansions = 0;

        // A named derivative f'(x) -> diff(body, param), then substitute.
        for (const auto& [name, def] : env.functions) {
            if (knownFunctions().count(name)) continue;
            if (def.params.size() != 1 || name.empty()) continue;
            std::size_t st = 0, en = 0;
            std::string arg;
            while (expansions < kMaxExpansionsPerStep &&
                   findBalancedCall(cur, name, /*prime=*/true, &st, &en,
                                    &arg)) {
                std::string expanded =
                    "diff(" + def.body + ", " + def.params[0] + ")";
                if (arg != def.params[0])
                    expanded = "subs(" + expanded + ", " + def.params[0] +
                               "=" + arg + ")";
                cur.replace(st, en - st, "(" + expanded + ")");
                changed = true;
                ++expansions;
            }
        }

        // f(2) or f(2, 3) -> body with each parameter replaced by its
        // argument.  A call with the wrong arity is left for the kernel to
        // diagnose instead of being substituted with missing arguments.
        for (const auto& [name, def] : env.functions) {
            if (knownFunctions().count(name)) continue;
            if (def.params.empty() || name.empty()) continue;
            std::size_t searchFrom = 0;
            while (expansions < kMaxExpansionsPerStep) {
                std::size_t st = 0, en = 0;
                std::string arg;
                if (!findBalancedCall(cur, name, /*prime=*/false, &st, &en,
                                      &arg, searchFrom))
                    break;
                const std::vector<std::string> args = splitTopLevelArgs(arg);
                if (args.size() != def.params.size()) {
                    searchFrom = st + 1;
                    continue;
                }
                const std::string body =
                    substituteParams(def.body, def.params, args);
                cur.replace(st, en - st, "(" + body + ")");
                changed = true;
                ++expansions;
                searchFrom = 0;
            }
        }

        // User variables never shadow a known function name, a function
        // definition, or a variable bound by a call such as sum(..., k, ...).
        for (const auto& pattern : patterns) {
            if (cur.find(pattern.name) == std::string::npos) continue;
            const std::vector<bool> protectedPositions =
                geometryArgumentKeyMask(cur);
            const std::string next =
                replaceIdentifier(cur, pattern.name,
                                  "(" + *pattern.value + ")",
                                  /*respectBounds=*/true,
                                  &protectedPositions);
            if (next != cur) {
                cur = next;
                changed = true;
            }
        }

        if (!changed) break;
        if (cur.size() > 100000) break; // a cyclic definition must not grow
    }
    return cur;
}

} // namespace calc_kernel
