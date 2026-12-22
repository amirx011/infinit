// infinit — free-form PDE input front-end.
//
// Turns textbook PDE notation (`u_xx`, `∂²u/∂t²`, `du/dx`, ...) into the
// constant-coefficient forms the existing PDE workbenches solve.  Parsing
// stays in the exact engine: the app sends one string and receives the same
// Result contract as every other workbench.
// SPDX-License-Identifier: Apache-2.0
#include "workbenches/topics.hpp"

#include "workbenches/internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {

constexpr char kPartialSentinel = '\x1d';
constexpr double kPdeEps = 1e-12;

struct PartialDeriv {
    std::string dep;
    std::map<std::string, int> vars;
    int total = 0;
};

std::string trimText(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

bool isIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c));
}
bool isIdentPart(char c) {
    return std::isalnum(static_cast<unsigned char>(c));
}

void skipSpaces(const std::string& s, size_t& i) {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
}

int superscriptDigit(const std::string& s, size_t i, size_t& len) {
    static const char* digits[] = {
        "\xE2\x81\xB0", "\xE2\x81\xB1", "\xE2\x81\xB2", "\xE2\x81\xB3",
        "\xE2\x81\xB4", "\xE2\x81\xB5", "\xE2\x81\xB6", "\xE2\x81\xB7",
        "\xE2\x81\xB8", "\xE2\x81\xB9"};
    for (int d = 0; d < 10; ++d) {
        const size_t n = std::string(digits[d]).size();
        if (s.compare(i, n, digits[d]) == 0) {
            len = n;
            return d;
        }
    }
    if (s.compare(i, 2, "\xC2\xB9") == 0) { len = 2; return 1; }
    if (s.compare(i, 2, "\xC2\xB2") == 0) { len = 2; return 2; }
    if (s.compare(i, 2, "\xC2\xB3") == 0) { len = 2; return 3; }
    return -1;
}

// A reduced version of parse.cpp's normalisation, run before PDE notation is
// rewritten.  Superscript runs (`∂²u/∂x²`) become `^2` so one scanner sees
// every spelling the same way.
std::string normalizePdeBasics(std::string s) {
    s = replaceAll(s, "−", "-");
    s = replaceAll(s, "×", "*");
    s = replaceAll(s, "·", "*");
    s = replaceAll(s, "⋅", "*");
    s = replaceAll(s, "÷", "/");
    s = replaceAll(s, "π", "pi");
    s = replaceAll(s, "\\partial", "∂");
    s = replaceAll(s, "∂", std::string(1, kPartialSentinel));
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        int sign = 0;
        std::string digits;
        size_t j = i;
        while (j < s.size()) {
            if (s.compare(j, 3, "\xE2\x81\xBA") == 0) {
                sign = 1; j += 3; continue;
            }
            if (s.compare(j, 3, "\xE2\x81\xBB") == 0) {
                sign = -1; j += 3; continue;
            }
            size_t len = 0;
            const int d = superscriptDigit(s, j, len);
            if (d < 0) break;
            digits += static_cast<char>('0' + d);
            j += len;
        }
        if (!digits.empty()) {
            if (!out.empty() && out.back() == '^') out.pop_back();
            out += '^';
            if (sign < 0) out += '-';
            out += digits;
            i = j;
            continue;
        }
        if (j > i) {
            out += s.substr(i, j - i);
            i = j;
            continue;
        }
        out += s[i++];
    }
    return out;
}

struct NormalizedNotation {
    std::string text;
    std::vector<PartialDeriv> derivs;
};

std::string nextMarker(NormalizedNotation& n) {
    return "__pde" + std::to_string(n.derivs.size() - 1);
}

std::string addDeriv(NormalizedNotation& n, const std::string& dep,
                     const std::map<std::string, int>& vars) {
    PartialDeriv d;
    d.dep = dep;
    d.vars = vars;
    for (const auto& kv : vars) d.total += kv.second;
    n.derivs.push_back(d);
    return nextMarker(n);
}

bool parseCaretOrder(const std::string& s, size_t& i, int& order) {
    order = 1;
    skipSpaces(s, i);
    if (i >= s.size() || s[i] != '^') return true;
    ++i;
    skipSpaces(s, i);
    bool brace = false;
    if (i < s.size() && s[i] == '{') {
        brace = true;
        ++i;
        skipSpaces(s, i);
    }
    size_t start = i;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    if (i == start) return false;
    const std::string digits = s.substr(start, i - start);
    if (digits.size() > 2) return false;
    order = std::stoi(digits);
    skipSpaces(s, i);
    if (brace) {
        if (i >= s.size() || s[i] != '}') return false;
        ++i;
    }
    return order >= 1 && order <= 10;
}

std::string readIdentifier(const std::string& s, size_t& i) {
    if (i >= s.size() || !isIdentStart(s[i])) return "";
    size_t b = i++;
    while (i < s.size() && isIdentPart(s[i])) ++i;
    return s.substr(b, i - b);
}

// A denominator coordinate in `du/dx`: x, y and t are read one letter at a
// time so `dxdy` is two differentials; longer names such as theta stay whole.
std::string readDenomVar(const std::string& s, size_t& i) {
    skipSpaces(s, i);
    if (i >= s.size() || !isIdentStart(s[i])) return "";
    const char c = s[i];
    if (c == 'x' || c == 'y' || c == 't') {
        const char next = i + 1 < s.size() ? s[i + 1] : '\0';
        if (!std::isalpha(static_cast<unsigned char>(next)) || next == 'd' ||
            next == kPartialSentinel) {
            ++i;
            return std::string(1, c);
        }
    }
    return readIdentifier(s, i);
}

bool isCoordinate(const std::string& name) {
    return name == "x" || name == "y" || name == "t" ||
           name == "z" || name == "r" || name == "theta" ||
           name == "phi" || name == "s";
}

// Read a run of coordinate names in a subscript such as `rr`, `thetatheta`
// or `rtheta`.  Longer names are matched greedily before single letters.
bool scanSubscriptCoords(const std::string& s, size_t start, size_t& end,
                         std::map<std::string, int>& vars, int& total) {
    vars.clear();
    total = 0;
    size_t p = start;
    while (p < s.size()) {
        if (s.compare(p, 5, "theta") == 0) {
            vars["theta"] += 1;
            total += 1;
            p += 5;
            continue;
        }
        if (s.compare(p, 3, "phi") == 0) {
            vars["phi"] += 1;
            total += 1;
            p += 3;
            continue;
        }
        const char c = s[p];
        if (c == 'x' || c == 'y' || c == 't' || c == 'r') {
            vars[std::string(1, c)] += 1;
            total += 1;
            ++p;
            continue;
        }
        break;
    }
    end = p;
    return total >= 1 && total <= 10;
}

bool parseSubscriptCoords(const std::string& content,
                          std::map<std::string, int>& vars, int& total) {
    vars.clear();
    total = 0;
    for (size_t i = 0; i < content.size();) {
        const char c = content[i];
        if (c == ' ' || c == ',') {
            ++i;
            continue;
        }
        if (content.compare(i, 5, "theta") == 0) {
            vars["theta"] += 1;
            total += 1;
            i += 5;
            continue;
        }
        if (content.compare(i, 3, "phi") == 0) {
            vars["phi"] += 1;
            total += 1;
            i += 3;
            continue;
        }
        if (c == 'x' || c == 'y' || c == 't' || c == 'r') {
            vars[std::string(1, c)] += 1;
            total += 1;
            ++i;
            continue;
        }
        return false;
    }
    return total >= 1 && total <= 10;
}

// Parse ∂^n u / ∂x^a ∂y^b ... starting at `start`.
bool parsePartialDeriv(const std::string& s, size_t start, size_t& end,
                       PartialDeriv& out, bool& malformed) {
    malformed = false;
    size_t i = start;
    int leading = 0;
    while (true) {
        skipSpaces(s, i);
        if (i >= s.size() || s[i] != kPartialSentinel) break;
        ++i;
        leading += 1;
        skipSpaces(s, i);
        if (i < s.size() && s[i] == '^') {
            int ord = 1;
            if (!parseCaretOrder(s, i, ord)) {
                malformed = true;
                return false;
            }
            leading += ord - 1;
        }
    }
    if (leading < 1) return false;
    skipSpaces(s, i);
    const std::string dep = readIdentifier(s, i);
    if (dep.empty()) {
        malformed = true;
        return false;
    }
    skipSpaces(s, i);
    if (i >= s.size() || s[i] != '/') return false;
    ++i;
    skipSpaces(s, i);
    bool paren = false;
    if (i < s.size() && s[i] == '(') {
        paren = true;
        ++i;
    }
    std::map<std::string, int> vars;
    int denominatorOrder = 0;
    while (true) {
        skipSpaces(s, i);
        if (i < s.size() && s[i] == kPartialSentinel) {
            ++i;
            skipSpaces(s, i);
            const std::string v = readDenomVar(s, i);
            if (v.empty()) {
                malformed = true;
                return false;
            }
            int ord = 1;
            if (!parseCaretOrder(s, i, ord)) {
                malformed = true;
                return false;
            }
            vars[v] += ord;
            denominatorOrder += ord;
            continue;
        }
        break;
    }
    if (vars.empty()) {
        malformed = true;
        return false;
    }
    if (paren) {
        skipSpaces(s, i);
        if (i >= s.size() || s[i] != ')') {
            malformed = true;
            return false;
        }
        ++i;
    }
    if (leading != denominatorOrder) {
        malformed = true;
        return false;
    }
    out.dep = dep;
    out.vars = vars;
    out.total = leading;
    end = i;
    return true;
}

// Parse d^n u / dx^n or du/dx.  Returns false without throwing when the text
// is not a derivative (for example an ordinary parameter named d).
bool parseDifferentialDeriv(const std::string& s, size_t start, size_t& end,
                            PartialDeriv& out, bool& malformed) {
    malformed = false;
    size_t i = start;
    if (i >= s.size() || s[i] != 'd') return false;
    if (i > 0 && (std::isalpha(static_cast<unsigned char>(s[i - 1])) ||
                  s[i - 1] == '_'))
        return false;
    ++i;
    int leading = 1;
    skipSpaces(s, i);
    if (i < s.size() && s[i] == '^') {
        if (!parseCaretOrder(s, i, leading)) {
            malformed = true;
            return false;
        }
    }
    skipSpaces(s, i);
    const std::string dep = readIdentifier(s, i);
    if (dep.empty()) return false;
    skipSpaces(s, i);
    if (i >= s.size() || s[i] != '/') return false;
    ++i;
    skipSpaces(s, i);
    bool paren = false;
    if (i < s.size() && s[i] == '(') {
        paren = true;
        ++i;
    }
    std::map<std::string, int> vars;
    int denominatorOrder = 0;
    while (true) {
        skipSpaces(s, i);
        if (i < s.size() && s[i] == 'd' &&
            !(i > 0 && (isIdentPart(s[i - 1]) || s[i - 1] == '_'))) {
            ++i;
            skipSpaces(s, i);
            const std::string v = readDenomVar(s, i);
            if (v.empty()) {
                malformed = true;
                return false;
            }
            int ord = 1;
            if (!parseCaretOrder(s, i, ord)) {
                malformed = true;
                return false;
            }
            vars[v] += ord;
            denominatorOrder += ord;
            continue;
        }
        break;
    }
    if (vars.empty()) {
        malformed = true;
        return false;
    }
    if (paren) {
        skipSpaces(s, i);
        if (i >= s.size() || s[i] != ')') {
            malformed = true;
            return false;
        }
        ++i;
    }
    if (leading != denominatorOrder) {
        malformed = true;
        return false;
    }
    out.dep = dep;
    out.vars = vars;
    out.total = leading;
    end = i;
    return true;
}

// Rewrite every derivative spelling to an opaque marker the expression parser
// keeps as one symbol.  The marker table remembers what each marker means.
NormalizedNotation normalizePdeNotation(const std::string& raw) {
    NormalizedNotation out;
    const std::string s = normalizePdeBasics(raw);

    // Pass 1: ∂.../∂... and d.../d... forms.
    std::string stage;
    stage.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        if (s[i] == kPartialSentinel) {
            size_t end = i;
            PartialDeriv d;
            bool malformed = false;
            if (!parsePartialDeriv(s, i, end, d, malformed)) {
                throw EngineError("invalid_derivative",
                                  "invalid partial derivative notation");
            }
            stage += addDeriv(out, d.dep, d.vars);
            i = end;
            continue;
        }
        if (s[i] == 'd') {
            size_t end = i;
            PartialDeriv d;
            bool malformed = false;
            const bool ok = parseDifferentialDeriv(s, i, end, d, malformed);
            if (malformed) {
                throw EngineError("invalid_derivative",
                                  "invalid derivative notation");
            }
            if (ok) {
                stage += addDeriv(out, d.dep, d.vars);
                i = end;
                continue;
            }
        }
        stage += s[i++];
    }

    // Pass 2: subscript forms u_x, u_xx, u_{xy}, u_{x,t}.  Only x, y and t are
    // recognised as PDE coordinates; other subscripts stay ordinary symbols.
    std::string text;
    text.reserve(stage.size());
    for (size_t i = 0; i < stage.size();) {
        if (!isIdentStart(stage[i])) {
            text += stage[i++];
            continue;
        }
        const size_t baseStart = i;
        const std::string base = readIdentifier(stage, i);
        size_t j = i;
        skipSpaces(stage, j);
        if (j >= stage.size() || stage[j] != '_') {
            text += base;
            continue;
        }
        size_t k = j + 1;
        skipSpaces(stage, k);
        std::string content;
        size_t after = k;
        if (k < stage.size() && stage[k] == '{') {
            const size_t close = stage.find('}', k + 1);
            if (close == std::string::npos) {
                text += base;
                i = baseStart + base.size();
                continue;
            }
            content = stage.substr(k + 1, close - k - 1);
            after = close + 1;
        } else {
            size_t p = k;
            std::map<std::string, int> tmpVars;
            int tmpTotal = 0;
            if (!scanSubscriptCoords(stage, k, p, tmpVars, tmpTotal)) {
                text += base;
                continue;
            }
            // A subscript run must end at a delimiter, not in the middle of
            // an unrelated identifier.
            if (p < stage.size() &&
                (isIdentPart(stage[p]) || stage[p] == '_')) {
                text += base;
                continue;
            }
            content = stage.substr(k, p - k);
            after = p;
        }
        std::map<std::string, int> vars;
        int total = 0;
        if (!parseSubscriptCoords(content, vars, total)) {
            text += base;
            continue;
        }
        text += addDeriv(out, base, vars);
        i = after;
    }

    out.text = text;
    return out;
}

// Split top-level clauses on commas, semicolons and newlines.  Parentheses and
// braces protect inner commas such as u(x,0) and subscript braces.
std::vector<std::string> splitClauses(const std::string& s) {
    std::vector<std::string> out;
    int depth = 0;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        else if (depth == 0 && (c == ',' || c == ';' || c == '\n')) {
            std::string piece = trimText(s.substr(start, i - start));
            if (!piece.empty()) out.push_back(std::move(piece));
            start = i + 1;
        }
    }
    std::string piece = trimText(s.substr(start));
    if (!piece.empty()) out.push_back(std::move(piece));
    return out;
}

std::vector<std::string> splitTopLevelChar(const std::string& s, char sep) {
    std::vector<std::string> out;
    int depth = 0;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        else if (c == sep && depth == 0) {
            out.push_back(trimText(s.substr(start, i - start)));
            start = i + 1;
        }
    }
    out.push_back(trimText(s.substr(start)));
    return out;
}

bool hasTopLevelEquals(const std::string& s) {
    return splitTopLevelChar(s, '=').size() >= 2;
}

// Numeric value of a coordinate/parameter expression.  Only pi and e are
// accepted as symbolic constants; a named parameter is reported separately by
// the callers that allow a symbolic side length.
bool constantNumber(const Ex& e, double* out) {
    if (!e || !out) return false;
    std::vector<std::string> syms;
    collectSymbols(e, syms);
    for (const auto& s : syms) {
        if (s != "pi" && s != "e") return false;
    }
    bool ok = false;
    const double v = evalReal(e, {}, &ok);
    if (!ok || !std::isfinite(v)) return false;
    *out = v;
    return true;
}

struct PointCondition {
    bool derivative = false;
    PartialDeriv deriv;
    std::string dep;
    Ex args[2];
    Ex value;
};

bool parsePointCall(const std::string& lhs, PointCondition& out,
                    std::string& errorCode) {
    std::string s = trimText(lhs);
    const size_t open = s.find('(');
    if (open == std::string::npos || s.back() != ')') {
        errorCode = "bad_expression";
        return false;
    }
    const std::string prefix = trimText(s.substr(0, open));
    const std::string inner = s.substr(open + 1, s.size() - open - 2);
    if (prefix.empty()) {
        errorCode = "bad_expression";
        return false;
    }
    const auto args = splitTopLevelChar(inner, ',');
    if (args.size() != 2) {
        errorCode = "unsupported_form";
        return false;
    }
    try {
        for (int k = 0; k < 2; ++k) {
            if (args[k].empty()) {
                errorCode = "bad_expression";
                return false;
            }
            out.args[k] = parseExpr(args[k]);
        }
        NormalizedNotation n = normalizePdeNotation(prefix);
        Ex head = parseExpr(n.text);
        if (!head || !head->isSym()) {
            errorCode = "unsupported_form";
            return false;
        }
        if (head->name.rfind("__pde", 0) == 0) {
            const size_t idx = static_cast<size_t>(std::stoul(head->name.substr(5)));
            if (idx >= n.derivs.size()) {
                errorCode = "bad_expression";
                return false;
            }
            out.derivative = true;
            out.deriv = n.derivs[idx];
            out.dep = out.deriv.dep;
        } else {
            out.derivative = false;
            out.dep = head->name;
        }
    } catch (const EngineError& e) {
        errorCode = e.code;
        return false;
    } catch (...) {
        errorCode = "bad_expression";
        return false;
    }
    return true;
}

// Parse `u(x,0) = sin(x)` and chained boundary forms such as
// `u(0,t) = u(L,t) = 0`.  Returns false with a stable result code on failure.
bool parseConditionClause(const std::string& clause, std::vector<PointCondition>& out,
                          std::string& errorCode) {
    const auto pieces = splitTopLevelChar(clause, '=');
    if (pieces.size() < 2) {
        errorCode = "bad_expression";
        return false;
    }
    for (const auto& piece : pieces) {
        if (piece.empty()) {
            errorCode = "equation_sides";
            return false;
        }
    }
    const std::string valueText = pieces.back();
    Ex value;
    try {
        if (valueText.find('(') != std::string::npos &&
            valueText.rfind("u", 0) == 0) {
            // The last piece of a chain is the scalar value; a call here is
            // not a valid condition.
            errorCode = "bad_expression";
            return false;
        }
        value = parseExpr(valueText);
    } catch (const EngineError& e) {
        errorCode = e.code;
        return false;
    } catch (...) {
        errorCode = "bad_expression";
        return false;
    }
    for (size_t i = 0; i + 1 < pieces.size(); ++i) {
        PointCondition cond;
        if (!parsePointCall(pieces[i], cond, errorCode)) return false;
        cond.value = value;
        out.push_back(std::move(cond));
    }
    return true;
}

Result makeFailure(const std::string& code) {
    Result r;
    r.mode = "pde";
    failCode(r, code);
    return r;
}

struct EquationData {
    std::string dep;
    std::map<std::string, double> derivs;
    double uCoef = 0.0;
    double constant = 0.0;
    // Terms independent of u and its derivatives (the right-hand side source
    // moved to the left as in lhs - rhs = 0).
    Ex source = nullptr;
    // Quasilinear coefficients of terms u * u_<coord>.
    std::map<std::string, double> quasilinear;
};

std::string derivKey(const PartialDeriv& d) {
    std::string key;
    for (const auto& kv : d.vars) {
        for (int i = 0; i < kv.second; ++i) key += kv.first;
    }
    return key;
}

void collectTermFactors(const Ex& term, std::vector<Ex>& factors) {
    if (!term) return;
    if (term->isMul()) {
        for (const auto& f : term->args) collectTermFactors(f, factors);
    } else {
        factors.push_back(term);
    }
}

// Expand and classify every additive term as a constant coefficient times one
// derivative, the dependent variable itself, or a constant.  Anything
// nonlinear or variable-coefficient is refused instead of guessed at.
bool extractEquation(const Ex& parsed, const std::vector<PartialDeriv>& derivs,
                     EquationData& out, std::string& errorCode) {
    std::map<std::string, PartialDeriv> markerMap;
    for (size_t i = 0; i < derivs.size(); ++i)
        markerMap["__pde" + std::to_string(i)] = derivs[i];

    Ex expanded;
    try {
        expanded = expand(parsed);
    } catch (...) {
        expanded = parsed;
    }
    std::vector<Ex> terms;
    if (expanded && expanded->isAdd()) terms = expanded->args;
    else if (expanded) terms.push_back(expanded);

    std::string dep;
    for (const auto& kv : markerMap) {
        if (kv.second.dep.empty()) continue;
        if (dep.empty()) dep = kv.second.dep;
        else if (dep != kv.second.dep) {
            errorCode = "unsupported_form";
            return false;
        }
    }
    std::vector<Ex> sourceTerms;
    for (const auto& term : terms) {
        if (!term) continue;
        // A term with no derivative marker and no dependent variable is part
        // of the inhomogeneous source Q(x,t) rather than a coefficient.
        bool tiedToUnknown = false;
        std::vector<std::string> termSyms;
        collectSymbols(term, termSyms);
        for (const auto& name : termSyms) {
            if (markerMap.count(name) || (!dep.empty() && name == dep)) {
                tiedToUnknown = true;
                break;
            }
        }
        if (!tiedToUnknown) {
            double cv = 0.0;
            if (constantNumber(term, &cv)) {
                out.constant += cv;
            } else {
                sourceTerms.push_back(term);
            }
            continue;
        }
        std::vector<Ex> factors;
        collectTermFactors(term, factors);
        double coeff = 1.0;
        std::string entity;  // "" constant, "u", or derivative key
        bool entityIsDeriv = false;
        bool haveSecond = false;
        std::string secondEntity;
        bool secondIsDeriv = false;
        bool bad = false;

        auto addEntity = [&](const std::string& name, bool isDeriv) -> bool {
            if (entity.empty()) {
                entity = name;
                entityIsDeriv = isDeriv;
                return true;
            }
            if (!haveSecond) {
                if (entityIsDeriv != isDeriv) {
                    haveSecond = true;
                    secondEntity = name;
                    secondIsDeriv = isDeriv;
                    return true;
                }
            }
            return false;
        };

        for (const auto& f : factors) {
            if (!f) { bad = true; break; }
            if (f->isNum()) {
                coeff *= f->num.toDouble();
                continue;
            }
            if (f->isSym()) {
                const auto mit = markerMap.find(f->name);
                if (mit != markerMap.end()) {
                    if (dep.empty()) dep = mit->second.dep;
                    if (mit->second.dep != dep) {
                        errorCode = "unsupported_form";
                        return false;
                    }
                    if (!addEntity(derivKey(mit->second), true)) {
                        bad = true;
                        break;
                    }
                    for (const auto& kv : mit->second.vars) {
                        if (!isCoordinate(kv.first)) {
                            errorCode = "unsupported_form";
                            return false;
                        }
                    }
                    if (mit->second.total > 2) {
                        errorCode = "unsupported_form";
                        return false;
                    }
                    continue;
                }
                if (f->name == "pi") { coeff *= kPi; continue; }
                if (f->name == "e") { coeff *= std::exp(1.0); continue; }
                // The dependent variable is known once a derivative has been
                // seen; `u` itself is always accepted as the dependent name.
                if (!dep.empty() && f->name == dep) {
                    if (!addEntity("u", false)) { bad = true; break; }
                    continue;
                }
                if (dep.empty() && f->name == "u") {
                    dep = "u";
                    if (!addEntity("u", false)) { bad = true; break; }
                    continue;
                }
                // A bare symbol can still be a constant expression only if it
                // is a named parameter; the workbench needs numeric
                // coefficients, so refuse instead of silently treating it as
                // zero.
                errorCode = "unsupported_form";
                return false;
            }
            if (f->isPow()) {
                if (f->args.size() != 2) { bad = true; break; }
                const Ex& base = f->args[0];
                const Ex& exp = f->args[1];
                if (base && exp && base->isNum() && exp->isNum()) {
                    const double b = base->num.toDouble();
                    const double p = exp->num.toDouble();
                    if (b < 0.0 && std::fabs(p - std::round(p)) > 1e-12) {
                        bad = true;
                        break;
                    }
                    coeff *= std::pow(b, p);
                    continue;
                }
                double pv = 0.0;
                if (base && exp && constantNumber(f, &pv)) {
                    coeff *= pv;
                    continue;
                }
                // Any power of a derivative, dependent variable, coordinate
                // or parameter is nonlinear or has a variable coefficient.
                errorCode = "unsupported_form";
                return false;
            }
            if (f->isFunc()) {
                // Constant-valued functions such as sqrt(2), ln(2), sin(pi/4)
                // are fine; functions of a coordinate or of u are not.
                std::vector<std::string> syms;
                collectSymbols(f, syms);
                bool onlyConstants = true;
                for (const auto& s : syms) {
                    if (s != "pi" && s != "e") { onlyConstants = false; break; }
                }
                if (!onlyConstants) {
                    errorCode = "unsupported_form";
                    return false;
                }
                double v = 0.0;
                if (!constantNumber(f, &v)) {
                    errorCode = "unsupported_form";
                    return false;
                }
                coeff *= v;
                continue;
            }
            bad = true;
            break;
        }
        if (bad) {
            errorCode = "unsupported_form";
            return false;
        }
        if (haveSecond) {
            const bool firstVar = !entityIsDeriv && entity == "u";
            const bool firstDeriv = entityIsDeriv;
            const bool secondVar = !secondIsDeriv && secondEntity == "u";
            const bool secondDeriv = secondIsDeriv;
            if (!((firstVar && secondDeriv) || (firstDeriv && secondVar))) {
                errorCode = "unsupported_form";
                return false;
            }
            const std::string& dk = firstDeriv ? entity : secondEntity;
            out.quasilinear[dk] += coeff;
        } else if (entity.empty()) {
            out.constant += coeff;
        } else if (entity == "u") {
            out.uCoef += coeff;
        } else {
            out.derivs[entity] += coeff;
        }
    }
    if (dep.empty()) {
        errorCode = "unsupported_form";
        return false;
    }
    out.dep = dep;
    if (!sourceTerms.empty()) out.source = Add(sourceTerms);
    // Remove terms that cancelled numerically so form detection sees the
    // equation the reader actually wrote.
    for (auto it = out.derivs.begin(); it != out.derivs.end();) {
        if (std::fabs(it->second) < kPdeEps) it = out.derivs.erase(it);
        else ++it;
    }
    if (std::fabs(out.uCoef) < kPdeEps) out.uCoef = 0.0;
    if (std::fabs(out.constant) < kPdeEps) out.constant = 0.0;
    for (auto it = out.quasilinear.begin(); it != out.quasilinear.end();) {
        if (std::fabs(it->second) < kPdeEps) it = out.quasilinear.erase(it);
        else ++it;
    }
    return true;
}

Ex simplifyPdeSafe(const Ex& e);
bool isZeroExpr(const Ex& e);
Result callTopic(const std::string& topic, const std::string& lang,
                 const std::map<std::string, double>& nums,
                 const std::map<std::string, std::string>& strs);

struct PolarEquationData {
    std::string dep;
    std::map<std::string, Ex> derivs;
    Ex uCoef = Num(0);
    Ex source = Num(0);
};

bool extractPolarEquation(const Ex& parsed, const std::vector<PartialDeriv>& derivs,
                          PolarEquationData& out, std::string& errorCode) {
    std::map<std::string, PartialDeriv> markerMap;
    for (size_t i = 0; i < derivs.size(); ++i)
        markerMap["__pde" + std::to_string(i)] = derivs[i];

    Ex expanded;
    try {
        expanded = expand(parsed);
    } catch (...) {
        expanded = parsed;
    }
    std::vector<Ex> terms;
    if (expanded && expanded->isAdd()) terms = expanded->args;
    else if (expanded) terms.push_back(expanded);

    std::string dep;
    for (const auto& kv : markerMap) {
        if (kv.second.dep.empty()) continue;
        if (dep.empty()) dep = kv.second.dep;
        else if (dep != kv.second.dep) {
            errorCode = "unsupported_form";
            return false;
        }
    }
    std::vector<Ex> sourceTerms;
    for (const auto& term : terms) {
        if (!term) continue;
        std::vector<std::string> syms;
        collectSymbols(term, syms);
        bool tied = false;
        for (const auto& name : syms) {
            if (markerMap.count(name) || (!dep.empty() && name == dep) ||
                name == "u") {
                tied = true;
                break;
            }
        }
        if (!tied) {
            sourceTerms.push_back(term);
            continue;
        }
        std::vector<Ex> factors;
        collectTermFactors(term, factors);
        Ex coeff = Num(1);
        std::string entity;
        bool bad = false;
        for (const auto& f : factors) {
            if (!f) { bad = true; break; }
            if (f->isSym()) {
                const auto mit = markerMap.find(f->name);
                if (mit != markerMap.end()) {
                    if (dep.empty()) dep = mit->second.dep;
                    if (mit->second.dep != dep) {
                        errorCode = "unsupported_form";
                        return false;
                    }
                    if (!entity.empty()) { bad = true; break; }
                    entity = derivKey(mit->second);
                    continue;
                }
                if (f->name == dep || f->name == "u") {
                    if (dep.empty()) dep = f->name;
                    if (!entity.empty()) { bad = true; break; }
                    entity = "u";
                    continue;
                }
                coeff = Mul(coeff, f);
                continue;
            }
            std::vector<std::string> fsyms;
            collectSymbols(f, fsyms);
            bool hasEntity = false;
            for (const auto& name : fsyms) {
                if (markerMap.count(name) || (!dep.empty() && name == dep) ||
                    name == "u") {
                    hasEntity = true;
                    break;
                }
            }
            if (hasEntity) { bad = true; break; }
            coeff = Mul(coeff, f);
        }
        if (bad) {
            errorCode = "unsupported_form";
            return false;
        }
        if (entity.empty()) {
            sourceTerms.push_back(term);
            continue;
        }
        if (entity == "u") out.uCoef = Add(out.uCoef, coeff);
        else out.derivs[entity] = Add(out.derivs[entity], coeff);
    }
    if (dep.empty()) {
        errorCode = "unsupported_form";
        return false;
    }
    out.dep = dep;
    out.uCoef = simplifyPdeSafe(out.uCoef);
    out.source = sourceTerms.empty() ? Num(0) : simplifyPdeSafe(Add(sourceTerms));
    for (auto& kv : out.derivs) kv.second = simplifyPdeSafe(kv.second);
    return true;
}

double evalPolarCoeff(const Ex& e, double r, double theta) {
    bool ok = false;
    const double v = evalReal(e, {{"r", r},
                                  {"theta", theta},
                                  {"x", r * std::cos(theta)},
                                  {"y", r * std::sin(theta)}},
                              &ok);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

bool matchPolarForm(const PolarEquationData& eq, bool& spherical, double& k2,
                    Ex& rhsSource) {
    for (const auto& kv : eq.derivs) {
        if (kv.first != "rr" && kv.first != "r" &&
            kv.first != "thetatheta" && kv.first != "theta")
            return false;
    }
    auto get = [&](const std::string& key) -> Ex {
        const auto it = eq.derivs.find(key);
        return it == eq.derivs.end() ? Num(0) : it->second;
    };
    const Ex A = get("rr");
    if (!A || isZeroExpr(A)) return false;
    const Ex Cr = get("r");
    const Ex Ctt = get("thetatheta");
    const Ex Ct = get("theta");
    const double rPts[] = {0.7, 1.3, 2.1};
    const double thPts[] = {0.4, 1.1, 2.0};
    bool polarMatch = true, sphereMatch = true;
    for (double r : rPts) {
        for (double th : thPts) {
            const double a = evalPolarCoeff(A, r, th);
            if (!std::isfinite(a) || std::fabs(a) < 1e-12) return false;
            const double cr = evalPolarCoeff(Cr, r, th) / a;
            const double ctt = evalPolarCoeff(Ctt, r, th) / a;
            const double ct = evalPolarCoeff(Ct, r, th) / a;
            if (!std::isfinite(cr) || !std::isfinite(ctt) || !std::isfinite(ct))
                return false;
            if (std::fabs(ctt) > 1e-8) {
                const double want = 1.0 / (r * r);
                if (std::fabs(ctt - want) > 1e-5 * (1.0 + std::fabs(ctt) + want))
                    return false;
            }
            if (std::fabs(cr - 1.0 / r) > 1e-5 * (1.0 + std::fabs(cr)))
                polarMatch = false;
            if (std::fabs(cr - 2.0 / r) > 1e-5 * (1.0 + std::fabs(cr)))
                sphereMatch = false;
            if (std::fabs(ct) > 1e-6 * (1.0 + std::fabs(ct)))
                polarMatch = false;
            const double st = std::sin(th);
            if (std::fabs(st) > 1e-8) {
                const double wantCt = std::cos(th) / (st * r * r);
                if (std::fabs(ct - wantCt) >
                    1e-4 * (1.0 + std::fabs(ct) + std::fabs(wantCt)))
                    sphereMatch = false;
            } else {
                sphereMatch = false;
            }
        }
    }
    if (!polarMatch && !sphereMatch) return false;
    spherical = !polarMatch && sphereMatch;
    double kVal = 0.0;
    bool haveK = false;
    for (double r : rPts) {
        for (double th : thPts) {
            const double a = evalPolarCoeff(A, r, th);
            const double cu = evalPolarCoeff(eq.uCoef, r, th) / a;
            if (!std::isfinite(cu)) return false;
            if (!haveK) {
                kVal = cu;
                haveK = true;
            } else if (std::fabs(cu - kVal) >
                       1e-5 * (1.0 + std::fabs(cu) + std::fabs(kVal))) {
                return false;
            }
        }
    }
    if (haveK && std::fabs(kVal) > 1e-8) {
        if (kVal < 0.0) return false;
        k2 = kVal;
    } else {
        k2 = 0.0;
    }
    rhsSource = simplifyPdeSafe(Mul(Num(-1), eq.source, Pow(A, Num(-1))));
    return true;
}

bool polarRadius(const Ex& e, double& out) {
    double v = 0.0;
    if (constantNumber(e, &v)) {
        if (!(v > 1e-12) || !std::isfinite(v)) return false;
        out = v;
        return true;
    }
    std::vector<std::string> syms;
    collectSymbols(e, syms);
    if (syms.size() == 1) {
        if (syms[0] == "R" || syms[0] == "a" || syms[0] == "L" ||
            syms[0] == "l" || syms[0] == "R1") {
            out = 1.0;
            return true;
        }
        if (syms[0] == "R2") {
            out = 2.0;
            return true;
        }
    }
    return false;
}

bool trySolvePolarPde(const Ex& parsed, const std::vector<PartialDeriv>& derivs,
                      const std::vector<PointCondition>& conditions,
                      const std::string& lang, Result& out) {
    PolarEquationData eq;
    std::string errorCode;
    if (!extractPolarEquation(parsed, derivs, eq, errorCode)) return false;
    auto onlyRT = [](const Ex& e) {
        return !dependsOnAny(e, {"x", "y", "t", "z", "s", "phi"});
    };
    if (!onlyRT(eq.uCoef) || !onlyRT(eq.source)) return false;
    for (const auto& kv : eq.derivs)
        if (!onlyRT(kv.second)) return false;
    bool spherical = false;
    double k2 = 0.0;
    Ex rhsSource;
    if (!matchPolarForm(eq, spherical, k2, rhsSource)) return false;

    struct RadialBC {
        double R = 0.0;
        Ex f;
    };
    std::vector<RadialBC> bcs;
    for (const auto& c : conditions) {
        if (c.dep != eq.dep || c.derivative) return false;
        if (!c.args[1] || !c.args[1]->isSym("theta")) return false;
        double R = 0.0;
        if (!polarRadius(c.args[0], R)) return false;
        if (dependsOnAny(c.value, {"r", "x", "y", "t", "z", "s", "phi"}))
            return false;
        bcs.push_back({R, c.value});
    }
    std::sort(bcs.begin(), bcs.end(),
              [](const RadialBC& a, const RadialBC& b) { return a.R < b.R; });
    for (size_t i = 1; i < bcs.size(); ++i) {
        if (std::fabs(bcs[i].R - bcs[i - 1].R) < 1e-9) return false;
    }
    const bool hasSource = !isZeroExpr(rhsSource);
    if (spherical) {
        if (bcs.size() > 1 || hasSource || k2 > 1e-12) return false;
        const double R = bcs.empty() ? 1.0 : bcs[0].R;
        Ex f = bcs.empty() ? parseExpr("cos(theta)") : bcs[0].f;
        std::map<std::string, double> nums{{"R", R}, {"n", 5.0}};
        std::map<std::string, std::string> strs{{"f", toPlain(f)}};
        out = callTopic("pde_sphere", lang, nums, strs);
        return true;
    }
    if (bcs.size() >= 2) {
        if (bcs.size() > 2 || hasSource || k2 > 1e-12) return false;
        const double R1 = bcs[0].R, R2 = bcs[1].R;
        if (!(R2 > R1)) return false;
        std::map<std::string, double> nums{{"R1", R1}, {"R2", R2}, {"n", 5.0}};
        std::map<std::string, std::string> strs{
            {"f1", toPlain(bcs[0].f)}, {"f2", toPlain(bcs[1].f)}};
        out = callTopic("pde_annulus", lang, nums, strs);
        return true;
    }
    const double R = bcs.empty() ? 1.0 : bcs[0].R;
    // Poisson and Helmholtz on a disk are solved with homogeneous boundary
    // data; pure Laplace still supports a nonzero rim value via pde_disk.
    if ((k2 > 1e-12 || hasSource) && !bcs.empty() && bcs[0].f &&
        !isZeroExpr(bcs[0].f)) {
        failCode(out, "unsupported_pde_bc");
        return true;
    }
    if (k2 > 1e-12) {
        if (bcs.empty()) return false;
        const double k = std::sqrt(k2);
        std::map<std::string, double> nums{
            {"R", R}, {"k", k}, {"m", 4.0}, {"N", 8.0}};
        std::map<std::string, std::string> strs{
            {"domain", "disk"}, {"f", toPlain(rhsSource)}};
        out = callTopic("pde_helmholtz", lang, nums, strs);
        return true;
    }
    if (hasSource) {
        if (bcs.empty()) return false;
        std::map<std::string, double> nums{{"R", R}, {"m", 4.0}, {"N", 8.0}};
        std::map<std::string, std::string> strs{
            {"domain", "disk"}, {"f", toPlain(rhsSource)}};
        out = callTopic("pde_poisson", lang, nums, strs);
        return true;
    }
    Ex f = bcs.empty() ? parseExpr("sin(theta)") : bcs[0].f;
    std::map<std::string, double> nums{{"R", R}, {"n", 5.0}};
    std::map<std::string, std::string> strs{{"f", toPlain(f)}};
    out = callTopic("pde_disk", lang, nums, strs);
    return true;
}

bool closeZero(double v) {
    return std::fabs(v) < 1e-9;
}

bool isZeroExpr(const Ex& e) {
    if (!e) return false;
    try {
        Ex s = simplify(e);
        return s && s->isZero();
    } catch (...) {
        return false;
    }
}

bool dependsOnAnySymbol(const Ex& e, const std::vector<std::string>& vars) {
    for (const auto& v : vars) {
        if (dependsOn(e, v)) return true;
    }
    return false;
}

// Compare a parsed coordinate with zero / a side length.
bool coordIsZero(const Ex& e) {
    double v = 0.0;
    return constantNumber(e, &v) && std::fabs(v) < 1e-10;
}

// A side length in a boundary condition may be a number, pi, or a named
// symbolic length such as L/a/b.  Named lengths fall back to pi, matching the
// workbench defaults.
bool boundaryLength(const Ex& e, const std::set<std::string>& symbolicAllowed,
                    double* out, bool* symbolic) {
    double v = 0.0;
    if (constantNumber(e, &v)) {
        if (!(v > 1e-12) || !std::isfinite(v)) return false;
        *out = v;
        *symbolic = false;
        return true;
    }
    std::vector<std::string> syms;
    collectSymbols(e, syms);
    if (syms.size() == 1 && symbolicAllowed.count(syms[0])) {
        *out = kPi;
        *symbolic = true;
        return true;
    }
    return false;
}

void renameTextYToT(std::string& s);

Ex renameExSymbol(const Ex& e, const std::string& from, const std::string& to) {
    if (!e) return nullptr;
    if (e->isSym()) {
        if (e->name == from) return Sym(to);
        if (e->name.find(from) != std::string::npos &&
            e->name.find(' ') != std::string::npos) {
            // Legible text stored in a Sym node (a proof step's equation).
            std::string s = e->name;
            renameTextYToT(s);
            return Sym(s);
        }
        return e;
    }
    if (e->isNum()) return e;
    if (e->isAdd()) {
        std::vector<Ex> args;
        for (const auto& a : e->args) args.push_back(renameExSymbol(a, from, to));
        return Add(args);
    }
    if (e->isMul()) {
        std::vector<Ex> args;
        for (const auto& a : e->args) args.push_back(renameExSymbol(a, from, to));
        return Mul(args);
    }
    if (e->isPow() && e->args.size() == 2)
        return Pow(renameExSymbol(e->args[0], from, to),
                   renameExSymbol(e->args[1], from, to));
    if (e->isFunc()) {
        std::vector<Ex> args;
        for (const auto& a : e->args) args.push_back(renameExSymbol(a, from, to));
        return Fn(e->name, args);
    }
    return e;
}

void renameTextYToT(std::string& s) {
    s = replaceAll(s, "u_y", "u_t");
    {
        std::string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size();) {
            if (s.compare(i, 2, "dy") == 0) {
                const bool leftWord = i > 0 &&
                    (isIdentPart(s[i - 1]) || s[i - 1] == '_');
                const bool rightWord = i + 2 < s.size() &&
                    (isIdentPart(s[i + 2]) || s[i + 2] == '_');
                if (!leftWord && !rightWord) {
                    out += "dt";
                    i += 2;
                    continue;
                }
            }
            out += s[i++];
        }
        s = std::move(out);
    }
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == 'y') {
            const bool leftWord = i > 0 &&
                (isIdentPart(s[i - 1]) || s[i - 1] == '_');
            const bool rightWord = i + 1 < s.size() &&
                (isIdentPart(s[i + 1]) || s[i + 1] == '_');
            if (!leftWord && !rightWord) {
                out += 't';
                continue;
            }
        }
        out += c;
    }
    s = std::move(out);
}

void renameYToT(Result& r) {
    auto fixEx = [](Ex& e) {
        if (!e) return;
        e = renameExSymbol(e, "y", "t");
    };
    fixEx(r.solution);
    fixEx(r.normalized);
    fixEx(r.explicitY);
    fixEx(r.paramX);
    fixEx(r.paramY);
    for (auto& e : r.roots) fixEx(e);
    for (auto& step : r.steps) {
        fixEx(step.math);
        renameTextYToT(step.title);
        renameTextYToT(step.note);
        renameTextYToT(step.noteMath);
        renameTextYToT(step.params);
    }
    for (auto& check : r.checks) {
        renameTextYToT(check.name);
        renameTextYToT(check.detail);
        renameTextYToT(check.detailMath);
        renameTextYToT(check.params);
    }
    for (auto& a : r.assumptions) renameTextYToT(a);
    for (auto& w : r.warnings) renameTextYToT(w);
}

// Rewrite the accepted symbolic side names (`L`, `a`, `l`) to the parameter
// name the target workbench substitutes.  Without this a profile such as
// sin(pi*x/L) would keep an unresolved symbol when the side was named `a`.
Ex simplifyPdeSafe(const Ex& e) {
    if (!e) return e;
    try { return simplify(e); } catch (...) { return e; }
}

Ex canonicalProfile(Ex profile, const std::string& canonical,
                    std::initializer_list<const char*> aliases) {
    if (!profile) return profile;
    for (const char* alias : aliases) {
        if (canonical == alias) continue;
        if (dependsOn(profile, alias))
            profile = substitute(profile, alias, Sym(canonical));
    }
    return profile;
}

// Turn the profile into a string for a topic workbench.  Wave does not apply
// the usual `L` substitution itself, so any symbolic L is resolved here.
std::string profileForWave(const Ex& profile, double L) {
    if (!profile) return "";
    Ex subst = profile;
    if (dependsOn(profile, "L")) {
        const Ex lExpr = std::fabs(L - kPi) < 1e-9 ? Sym("pi") : numEx(L);
        subst = substitute(profile, "L", lExpr);
    }
    return toPlain(subst);
}

Result callTopic(const std::string& topic, const std::string& lang,
                 const std::map<std::string, double>& nums,
                 const std::map<std::string, std::string>& strs) {
    TopicRequest tr;
    tr.topic = topic;
    tr.lang = lang;
    tr.nums = nums;
    tr.strs = strs;
    Result r = solveTopic(tr);
    r.mode = "pde";
    return r;
}

} // namespace

Result solvePDE(const std::string& input, const std::string& lang) {
    try {
        const std::string trimmed = trimText(input);
        if (trimmed.empty()) return makeFailure("bad_expression");
        if (trimmed.size() > 1000) return makeFailure("too_long");

        const auto clauses = splitClauses(trimmed);
        if (clauses.empty()) return makeFailure("bad_expression");
        const std::string& eqClause = clauses.front();
        if (!hasTopLevelEquals(eqClause))
            return makeFailure("bad_expression");

        // Normalise and parse the equation itself.
        NormalizedNotation norm = normalizePdeNotation(eqClause);
        Ex parsed;
        try {
            parsed = parseODEExpr(norm.text, "x", nullptr);
        } catch (const std::exception& e) {
            Result r;
            r.mode = "pde";
            topics_detail::failFrom(r, e, "pde");
            return r;
        }
        // Parse all remaining clauses as point/boundary conditions.
        std::vector<PointCondition> conditions;
        std::string errorCode;
        for (size_t i = 1; i < clauses.size(); ++i) {
            if (!parseConditionClause(clauses[i], conditions, errorCode))
                return makeFailure(errorCode);
        }

        // Polar/spherical equations carry variable coefficients (1/r, 1/r^2,
        // cot(theta)/r^2), so they get a dedicated extractor before the
        // constant-coefficient path.
        bool polarCandidate = false;
        for (const auto& d : norm.derivs) {
            for (const auto& kv : d.vars) {
                if (kv.first == "r" || kv.first == "theta" || kv.first == "phi")
                    polarCandidate = true;
            }
        }
        if (polarCandidate) {
            Result polarResult;
            if (trySolvePolarPde(parsed, norm.derivs, conditions, lang,
                                 polarResult)) {
                polarResult.mode = "pde";
                return polarResult;
            }
        }

        EquationData eq;
        if (!extractEquation(parsed, norm.derivs, eq, errorCode))
            return makeFailure(errorCode);
        for (const auto& c : conditions) {
            if (!c.dep.empty() && c.dep != eq.dep) return makeFailure("bad_expression");
        }

        // Determine whether this is a second-order equation and which
        // coordinates it uses.
        bool hasSecondOrder = false;
        bool hasOrderGt2 = false;
        bool usesY = false, usesT = false;
        for (const auto& kv : eq.derivs) {
            const std::string& key = kv.first;
            if (key.size() >= 2) hasSecondOrder = true;
            if (key.size() > 2) hasOrderGt2 = true;
            for (char c : key) {
                if (c == 'y') usesY = true;
                else if (c == 't') usesT = true;
            }
        }
        if (hasOrderGt2) return makeFailure("unsupported_form");
        for (const auto& kv : eq.derivs) {
            // Only x, y and t are PDE coordinates here.
            for (char c : kv.first) {
                if (c != 'x' && c != 'y' && c != 't')
                    return makeFailure("unsupported_form");
            }
        }

        auto coefficient = [&](const std::string& key) -> double {
            auto it = eq.derivs.find(key);
            return it == eq.derivs.end() ? 0.0 : it->second;
        };
        auto hasOnlyKeys = [&](std::initializer_list<const char*> keys) {
            for (const auto& kv : eq.derivs) {
                bool found = false;
                for (const char* k : keys) {
                    if (kv.first == k) { found = true; break; }
                }
                if (!found) return false;
            }
            return true;
        };

        // Undo the lhs - rhs form of the parsed equation to recover the
        // right-hand side source: parsed = ... + source - rhs.
        Ex rhsSource = nullptr;
        if (eq.source || !closeZero(eq.constant)) {
            if (eq.source) rhsSource = Mul(Num(-1), eq.source);
            if (!closeZero(eq.constant))
                rhsSource = rhsSource ? Add(rhsSource, numEx(-eq.constant))
                                      : numEx(-eq.constant);
            try { rhsSource = simplify(rhsSource); } catch (...) {}
        }
        const bool hasRhsSource = rhsSource && !isZeroExpr(rhsSource);

        // ------------------------------------------- quasilinear first order
        if (!eq.quasilinear.empty()) {
            if (hasSecondOrder || eq.quasilinear.size() != 1 ||
                eq.quasilinear.count("x") == 0) {
                return makeFailure("unsupported_form");
            }
            for (const auto& kv : eq.derivs) {
                if (kv.first != "t" && kv.first != "x")
                    return makeFailure("unsupported_form");
            }
            const double ct = coefficient("t");
            const double qx = eq.quasilinear["x"];
            const double cx = coefficient("x");
            if (closeZero(ct) || closeZero(qx) || !closeZero(eq.uCoef) ||
                !closeZero(eq.constant) || eq.source) {
                return makeFailure("unsupported_form");
            }
            Ex profile;
            bool profileSeen = false;
            for (const auto& c : conditions) {
                if (c.dep != eq.dep) return makeFailure("bad_expression");
                if (c.derivative) return makeFailure("unsupported_form");
                if (c.args[0]->isSym("x") && coordIsZero(c.args[1])) {
                    if (profileSeen) {
                        try {
                            if (!equals(profile, c.value))
                                return makeFailure("unsupported_form");
                        } catch (...) {
                            return makeFailure("unsupported_form");
                        }
                    } else {
                        profileSeen = true;
                        profile = c.value;
                    }
                    continue;
                }
                return makeFailure("unsupported_form");
            }
            if (profile &&
                dependsOnAnySymbol(profile, {"t", "y", "z", "r", "theta", "s"}))
                return makeFailure("bad_profile");
            std::map<std::string, double> nums;
            std::map<std::string, std::string> strs;
            if (profile) strs["f"] = toPlain(profile);
            Result r;
            const double a = qx / ct;
            const double b = cx / ct;
            if (closeZero(b)) {
                nums["c"] = a;
                r = callTopic("pde_burgers", lang, nums, strs);
            } else {
                strs["speed"] = toPlain(Add(Mul(numEx(a), Sym("u")), numEx(b)));
                r = callTopic("pde_quasilinear", lang, nums, strs);
            }
            r.mode = "pde";
            return r;
        }

        // ------------------------------------------------------------ heat
        if (hasSecondOrder && hasOnlyKeys({"t", "xx"}) &&
            !closeZero(coefficient("t")) && !closeZero(coefficient("xx")) &&
            closeZero(eq.uCoef)) {
            const double ct = coefficient("t");
            const double cxx = coefficient("xx");
            const double diffusivity = -cxx / ct;
            if (!std::isfinite(diffusivity) || diffusivity <= kPdeEps)
                return makeFailure("bad_coefficients");
            const double alpha = std::sqrt(diffusivity);
            if (!std::isfinite(alpha) || alpha <= kPdeEps)
                return makeFailure("bad_coefficients");
            Ex profile;
            double L = kPi;
            bool lengthSet = false;
            bool hasSpatialBoundary = false;
            std::vector<std::string> coords{"x", "t"};
            for (const auto& c : conditions) {
                if (c.dep != eq.dep) return makeFailure("bad_expression");
                // initial profile u(x,0) = f(x)
                if (!c.derivative && c.args[0]->isSym("x") &&
                    coordIsZero(c.args[1])) {
                    if (dependsOn(c.value, "t") ||
                        dependsOnAnySymbol(c.value, {"y", "z", "r", "theta", "s"}))
                        return makeFailure("bad_profile");
                    profile = c.value;
                    continue;
                }
                // initial time derivative is not part of the heat problem
                if (c.derivative) return makeFailure("unsupported_form");
                // zero Dirichlet boundary at x = 0 or x = L
                if (c.args[1]->isSym("t")) {
                    if (!isZeroExpr(c.value)) return makeFailure("unsupported_form");
                    hasSpatialBoundary = true;
                    if (coordIsZero(c.args[0])) continue;
                    double side = 0.0;
                    bool symbolic = false;
                    if (!boundaryLength(c.args[0], {"L", "a", "l"}, &side, &symbolic))
                        return makeFailure("unsupported_form");
                    if (lengthSet && std::fabs(side - L) > 1e-9)
                        return makeFailure("unsupported_form");
                    L = side;
                    lengthSet = true;
                    continue;
                }
                return makeFailure("unsupported_form");
            }
            if (conditions.empty() && !profile) { /* use workbench defaults */ }
            // No spatial boundary data means the problem lives on the whole
            // line: use the heat-kernel / Fourier workbench.
            if (!hasSpatialBoundary && profile && !hasRhsSource) {
                std::map<std::string, double> knums{{"alpha", alpha}};
                std::map<std::string, std::string> kstrs{{"f", toPlain(profile)}};
                return callTopic("pde_heat_kernel", lang, knums, kstrs);
            }
            std::map<std::string, double> nums{{"alpha", alpha}, {"L", L}, {"n", 5.0}};
            std::map<std::string, std::string> strs;
            if (profile) {
                profile = canonicalProfile(profile, "L", {"L", "a", "l"});
                strs["f"] = toPlain(profile);
            }
            if (hasRhsSource) {
                Ex source = simplifyPdeSafe(Mul(numEx(1.0 / ct), rhsSource));
                source = canonicalProfile(source, "L", {"L", "a", "l"});
                if (dependsOnAnySymbol(source, {"y", "z", "r", "theta", "s"}))
                    return makeFailure("bad_profile");
                strs["Q"] = toPlain(source);
            }
            return callTopic("heat", lang, nums, strs);
        }

        // ------------------------------------------------------------ wave
        if (hasSecondOrder && hasOnlyKeys({"tt", "xx"}) &&
            !closeZero(coefficient("tt")) && !closeZero(coefficient("xx")) &&
            closeZero(eq.uCoef)) {
            const double ctt = coefficient("tt");
            const double cxx = coefficient("xx");
            const double speed2 = -cxx / ctt;
            if (!std::isfinite(speed2) || speed2 <= 0.0)
                return makeFailure("bad_coefficients");
            const double speed = std::sqrt(speed2);
            if (!std::isfinite(speed) || speed <= 1e-12)
                return makeFailure("bad_coefficients");
            Ex profile;
            Ex velocity;
            bool hasVelocity = false;
            bool hasSpatialBoundary = false;
            double L = kPi;
            bool lengthSet = false;
            for (const auto& c : conditions) {
                if (c.dep != eq.dep) return makeFailure("bad_expression");
                if (!c.derivative && c.args[0]->isSym("x") &&
                    coordIsZero(c.args[1])) {
                    if (dependsOn(c.value, "t") ||
                        dependsOnAnySymbol(c.value, {"y", "z", "r", "theta", "s"}))
                        return makeFailure("bad_profile");
                    profile = c.value;
                    continue;
                }
                if (c.derivative) {
                    // initial velocity u_t(x,0) = g(x)
                    if (c.deriv.total == 1 && c.deriv.vars.size() == 1 &&
                        c.deriv.vars.count("t") &&
                        c.args[0]->isSym("x") && coordIsZero(c.args[1])) {
                        if (dependsOn(c.value, "t") ||
                            dependsOnAnySymbol(c.value, {"y", "z", "r", "theta", "s"}))
                            return makeFailure("bad_profile");
                        velocity = c.value;
                        hasVelocity = true;
                        continue;
                    }
                    return makeFailure("unsupported_form");
                }
                if (c.args[1]->isSym("t")) {
                    if (!isZeroExpr(c.value)) return makeFailure("unsupported_form");
                    hasSpatialBoundary = true;
                    if (coordIsZero(c.args[0])) continue;
                    double side = 0.0;
                    bool symbolic = false;
                    if (!boundaryLength(c.args[0], {"L", "a", "l"}, &side, &symbolic))
                        return makeFailure("unsupported_form");
                    if (lengthSet && std::fabs(side - L) > 1e-9)
                        return makeFailure("unsupported_form");
                    L = side;
                    lengthSet = true;
                    continue;
                }
                return makeFailure("unsupported_form");
            }
            std::map<std::string, double> nums{{"a", speed}, {"L", L}, {"n", 5.0}};
            std::map<std::string, std::string> strs;
            if (profile) {
                profile = canonicalProfile(profile, "L", {"L", "a", "l"});
                strs["f"] = profileForWave(profile, L);
            }
            if (hasVelocity) {
                velocity = canonicalProfile(velocity, "L", {"L", "a", "l"});
                strs["g"] = profileForWave(velocity, L);
            }
            if (!hasSpatialBoundary && hasVelocity && !isZeroExpr(velocity)) {
                // Whole-line d'Alembert solution when no boundary data is
                // supplied and the initial velocity is nonzero.
                if (hasRhsSource) return makeFailure("unsupported_form");
                std::map<std::string, double> wnums{
                    {"c", speed}, {"L", L}, {"N", 10.0}, {"x0", 0.5 * L}};
                std::map<std::string, std::string> wstrs = strs;
                wstrs["domain"] = "infinite";
                return callTopic("wave_derivation", lang, wnums, wstrs);
            }
            if (hasRhsSource) {
                Ex source = simplifyPdeSafe(Mul(numEx(1.0 / ctt), rhsSource));
                source = canonicalProfile(source, "L", {"L", "a", "l"});
                if (dependsOnAnySymbol(source, {"y", "z", "r", "theta", "s"}))
                    return makeFailure("bad_profile");
                strs["F"] = profileForWave(source, L);
            }
            return callTopic("wave", lang, nums, strs);
        }

        // ------------------------------------ Laplace/Poisson/Helmholtz
        if (hasSecondOrder && hasOnlyKeys({"xx", "yy"}) &&
            !closeZero(coefficient("xx")) && !closeZero(coefficient("yy"))) {
            const double A = coefficient("xx");
            const double C = coefficient("yy");
            bool equalCoeffs = std::fabs(A - C) <= 1e-9 * (1.0 + std::fabs(A) + std::fabs(C));

            if (equalCoeffs) {
                Ex profile;
                double a = kPi, b = kPi;
                bool aSet = false, bSet = false;
                bool topProfileSeen = false;
                for (const auto& c : conditions) {
                    if (c.dep != eq.dep) return makeFailure("bad_expression");
                    if (c.derivative) return makeFailure("unsupported_form");
                    // x-boundaries: u(0,y)=0, u(a,y)=0
                    if (c.args[1]->isSym("y")) {
                        if (!isZeroExpr(c.value)) return makeFailure("unsupported_form");
                        if (coordIsZero(c.args[0])) continue;
                        double side = 0.0;
                        bool symbolic = false;
                        if (!boundaryLength(c.args[0], {"a", "L", "l"}, &side, &symbolic))
                            return makeFailure("unsupported_form");
                        if (aSet && std::fabs(side - a) > 1e-9)
                            return makeFailure("unsupported_form");
                        a = side;
                        aSet = true;
                        continue;
                    }
                    // bottom y = 0 must be zero
                    if (c.args[0]->isSym("x") && coordIsZero(c.args[1])) {
                        if (!isZeroExpr(c.value)) return makeFailure("unsupported_form");
                        continue;
                    }
                    // top y = b supplies the profile f(x)
                    if (c.args[0]->isSym("x")) {
                        if (dependsOn(c.value, "y") ||
                            dependsOnAnySymbol(c.value, {"t", "z"}))
                            return makeFailure("bad_profile");
                        double side = 0.0;
                        bool symbolic = false;
                        if (!boundaryLength(c.args[1], {"b", "a", "L", "l"}, &side, &symbolic))
                            return makeFailure("unsupported_form");
                        if (bSet && std::fabs(side - b) > 1e-9)
                            return makeFailure("unsupported_form");
                        b = side;
                        bSet = true;
                        profile = c.value;
                        topProfileSeen = true;
                        continue;
                    }
                    return makeFailure("unsupported_form");
                }
                const double F = eq.uCoef;
                const bool forced = hasRhsSource || !closeZero(F);
                if (forced) {
                    if (topProfileSeen && !isZeroExpr(profile))
                        return makeFailure("unsupported_form");
                    if (!closeZero(eq.constant))
                        return makeFailure("unsupported_form");
                    Ex source = rhsSource;
                    if (source) {
                        try {
                            source = simplify(Mul(source,
                                                  Pow(numEx(A), Num(-1))));
                        } catch (...) {
                        }
                    } else {
                        source = Num(0);
                    }
                    std::map<std::string, double> nums{
                        {"a", a}, {"b", b}, {"nx", 6.0}, {"ny", 6.0}};
                    std::map<std::string, std::string> strs;
                    strs["f"] = toPlain(source);
                    const double k2 = F / A;
                    if (k2 > 1e-12) {
                        nums["k"] = std::sqrt(k2);
                        return callTopic("pde_helmholtz", lang, nums, strs);
                    }
                    if (k2 < -1e-12) return makeFailure("unsupported_form");
                    return callTopic("pde_poisson", lang, nums, strs);
                }
                std::map<std::string, double> nums{{"a", a}, {"b", b}, {"n", 5.0}};
                std::map<std::string, std::string> strs;
                if (topProfileSeen) {
                    profile = canonicalProfile(profile, "a", {"a", "L", "l"});
                    strs["f"] = toPlain(profile);
                }
                return callTopic("laplace_pde", lang, nums, strs);
            }

            if (hasRhsSource || !closeZero(eq.uCoef) ||
                !closeZero(eq.constant))
                return makeFailure("unsupported_form");

            // Pure A u_xx + C u_yy = 0: the separation workbench handles the
            // general ratio and returns the eigenfunction series.
            double L = kPi;
            bool lengthSet = false;
            for (const auto& c : conditions) {
                if (c.dep != eq.dep) return makeFailure("bad_expression");
                if (c.derivative) return makeFailure("unsupported_form");
                if (c.args[1]->isSym("y")) {
                    if (!isZeroExpr(c.value)) return makeFailure("unsupported_form");
                    if (coordIsZero(c.args[0])) continue;
                    double side = 0.0;
                    bool symbolic = false;
                    if (!boundaryLength(c.args[0], {"L", "l"}, &side, &symbolic))
                        return makeFailure("unsupported_form");
                    if (lengthSet && std::fabs(side - L) > 1e-9)
                        return makeFailure("unsupported_form");
                    L = side;
                    lengthSet = true;
                    continue;
                }
                // Any initial/top profile is outside the pure separation form.
                return makeFailure("unsupported_form");
            }
            std::map<std::string, double> nums{
                {"A", A}, {"C", C}, {"L", L}, {"n", 1.0}};
            return callTopic("pde_separation", lang, nums, {});
        }

        // ------------------------------------------------------ first order
        if (!hasSecondOrder) {
            // Determine the two-variable coordinate pair.  The transport
            // workbench uses (x,y); an equation in (x,t) is mapped y <-> t.
            bool xytPresent = usesY && usesT;
            if (xytPresent) return makeFailure("unsupported_form");
            const bool timeMode = usesT;
            const std::string second = timeMode ? "t" : "y";
            for (const auto& kv : eq.derivs) {
                const std::string& key = kv.first;
                if (key.size() != 1 || (key != "x" && key != second))
                    return makeFailure("unsupported_form");
            }
            if (eq.derivs.empty()) return makeFailure("unsupported_form");
            double cx = coefficient("x");
            double c2 = coefficient(second);
            if (closeZero(cx) && closeZero(c2))
                return makeFailure("unsupported_form");
            // Normalise the equation to a u_x + b u_<second> = p u + q.
            const double a = cx;
            const double b = c2;
            const double p = -eq.uCoef;
            const double q = -eq.constant;
            Ex profile;
            bool profileSeen = false;
            for (const auto& c : conditions) {
                if (c.dep != eq.dep) return makeFailure("bad_expression");
                if (c.derivative) return makeFailure("unsupported_form");
                if (c.args[0]->isSym("x") && coordIsZero(c.args[1])) {
                    if (profileSeen) {
                        try {
                            if (!equals(profile, c.value))
                                return makeFailure("unsupported_form");
                        } catch (...) {
                            return makeFailure("unsupported_form");
                        }
                    } else {
                        profileSeen = true;
                        profile = c.value;
                    }
                    continue;
                }
                // Any other condition (for example u(0,y) = ...) is not on
                // the initial line y = 0 supported by this workbench.
                return makeFailure("unsupported_form");
            }
            if (profile &&
                dependsOnAnySymbol(profile, {second, "y", "t", "z", "r", "theta", "s"})) {
                // The initial profile must be a function of x alone.
                return makeFailure("bad_profile");
            }
            std::map<std::string, double> nums{{"a", a}, {"b", b}};
            std::map<std::string, std::string> strs;
            if (profile) strs["f"] = toPlain(profile);
            Result r;
            if (closeZero(p)) {
                nums["c"] = q;
                r = callTopic("pde_first_order", lang, nums, strs);
            } else {
                nums["p"] = p;
                nums["q"] = q;
                r = callTopic("pde_characteristics", lang, nums, strs);
            }
            if (timeMode && r.ok) renameYToT(r);
            r.mode = "pde";
            return r;
        }

        // -------------------------------------------------- general second order
        const double A = coefficient("xx");
        const double B = coefficient("xy");
        const double C = coefficient("yy");
        const double D = coefficient("x");
        const double E = coefficient("y");
        const double F = eq.uCoef;
        if (closeZero(A) && closeZero(B) && closeZero(C))
            return makeFailure("bad_principal_part");
        // General classification only knows (x,y) second-order equations.
        for (const auto& kv : eq.derivs) {
            const std::string& key = kv.first;
            if (key.find('t') != std::string::npos)
                return makeFailure("unsupported_form");
            if (key.size() == 1 && key != "x" && key != "y")
                return makeFailure("unsupported_form");
        }
        std::map<std::string, double> nums{
            {"A", A}, {"B", B}, {"C", C}, {"D", D}, {"E", E}, {"F", F}};
        return callTopic("pde_classify", lang, nums, {});
    } catch (const std::exception& e) {
        Result r;
        r.mode = "pde";
        topics_detail::failFrom(r, e, "pde");
        return r;
    }
}

} // namespace ode
