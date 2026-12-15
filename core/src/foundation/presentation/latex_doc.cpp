// LaTeX -> document kind + project syntax.  See latex_doc.hpp.
#include "foundation/presentation/latex_doc.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>

#include "foundation/presentation/latex_conv.hpp"

namespace ode {
namespace {

std::string trimRight(const std::string& s) {
    size_t e = s.size();
    while (e > 0 && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(0, e);
}

std::string trimLeft(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    return s.substr(b);
}

std::string trim(const std::string& s) { return trimLeft(trimRight(s)); }

void eraseAll(std::string& s, const std::string& needle) {
    if (needle.empty()) return;
    size_t pos = 0;
    while ((pos = s.find(needle, pos)) != std::string::npos) s.erase(pos, needle.size());
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

// Index of the '}' that closes the group opened at `open`, honouring escapes
// and nested groups.  `open` must point at '{'.
bool findGroup(const std::string& s, size_t open, size_t* close) {
    if (open >= s.size() || s[open] != '{') return false;
    int depth = 0;
    for (size_t i = open; i < s.size(); ++i) {
        if (s[i] == '\\') {
            ++i;  // escape; the escaped character is data, not a bracket
            continue;
        }
        if (s[i] == '{') {
            ++depth;
        } else if (s[i] == '}') {
            if (--depth == 0) {
                *close = i;
                return true;
            }
        }
    }
    return false;
}

// The model writes `\mathrm { x }`, `\operatorname* { l i m }`.  Collapse the
// whitespace between a control word and the group it takes so the strict
// converter sees the spelling it already understands.
std::string squeezeControlSpaces(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (s[i] != '\\' || i + 1 >= s.size() ||
            !std::isalpha(static_cast<unsigned char>(s[i + 1]))) {
            out += s[i++];
            continue;
        }
        size_t nameEnd = i + 1;
        while (nameEnd < s.size() &&
               std::isalpha(static_cast<unsigned char>(s[nameEnd]))) {
            ++nameEnd;
        }
        out.append(s, i, nameEnd - i);
        size_t after = nameEnd;
        while (after < s.size() &&
               std::isspace(static_cast<unsigned char>(s[after]))) {
            ++after;
        }
        if (after < s.size() && s[after] == '{') {
            i = after;  // drop the spaces, keep the brace
        } else {
            out.append(s, nameEnd, after - nameEnd);
            i = after;
        }
    }
    return out;
}

// Removes whitespace inside a plain group taken by `command`:
// `\operatorname{ l i m }` -> `\operatorname{lim}`.  Groups that contain
// macros or nested groups are left alone.
void squeezeGroupAfter(std::string& s, const std::string& command) {
    size_t pos = 0;
    while (pos < s.size()) {
        size_t at = s.find(command, pos);
        if (at == std::string::npos) return;
        size_t nameEnd = at + command.size();
        if (nameEnd < s.size() &&
            std::isalpha(static_cast<unsigned char>(s[nameEnd]))) {
            pos = nameEnd;
            continue;
        }
        size_t open = nameEnd;
        while (open < s.size() &&
               std::isspace(static_cast<unsigned char>(s[open]))) {
            ++open;
        }
        size_t close = 0;
        if (open >= s.size() || s[open] != '{' || !findGroup(s, open, &close)) {
            pos = nameEnd;
            continue;
        }
        bool plain = true;
        for (size_t i = open + 1; i < close; ++i) {
            if (!std::isalnum(static_cast<unsigned char>(s[i])) &&
                !std::isspace(static_cast<unsigned char>(s[i]))) {
                plain = false;
                break;
            }
        }
        if (!plain) {
            pos = close + 1;
            continue;
        }
        std::string squeezed;
        for (size_t i = open + 1; i < close; ++i) {
            if (!std::isspace(static_cast<unsigned char>(s[i]))) squeezed += s[i];
        }
        s.replace(open + 1, close - open - 1, squeezed);
        pos = open + 1 + squeezed.size() + 1;
    }
}

// Font and text wrappers carry no mathematics: `\textsc{ c o s }` and
// `\mathbf{1}` mean `cos` and `1`.  The recognizer emits these when the page
// uses small caps or bold, so unwrapping them keeps the reading.
void unwrapGroupAfter(std::string& s, const std::string& command) {
    size_t pos = 0;
    while (pos < s.size()) {
        size_t at = s.find(command, pos);
        if (at == std::string::npos) return;
        size_t nameEnd = at + command.size();
        if (nameEnd < s.size() &&
            std::isalpha(static_cast<unsigned char>(s[nameEnd]))) {
            pos = nameEnd;
            continue;
        }
        size_t open = nameEnd;
        while (open < s.size() &&
               std::isspace(static_cast<unsigned char>(s[open]))) {
            ++open;
        }
        size_t close = 0;
        if (open >= s.size() || s[open] != '{' || !findGroup(s, open, &close)) {
            // `\bf 1` uses the command as a switch, not a function.  Dropping
            // the command keeps the digit the switch applied to.
            s.erase(at, nameEnd - at);
            pos = at;
            continue;
        }
        std::string inner = s.substr(open + 1, close - open - 1);
        bool plain = true;
        for (char c : inner) {
            if (!std::isalnum(static_cast<unsigned char>(c)) &&
                !std::isspace(static_cast<unsigned char>(c))) {
                plain = false;
                break;
            }
        }
        if (plain) {
            std::string squeezed;
            for (char c : inner) {
                if (!std::isspace(static_cast<unsigned char>(c))) squeezed += c;
            }
            inner = squeezed;
        }
        s.replace(at, close - at + 1, inner);
        pos = at + inner.size();
    }
}

// `\operatorname*` is the subscripted form of the operator; the star is
// decoration and confuses the tokenizer (`*` becomes a multiplication).
void eraseStarAfterOperatorname(std::string& s) {
    size_t pos = 0;
    const std::string name = "\\operatorname";
    while ((pos = s.find(name, pos)) != std::string::npos) {
        size_t after = pos + name.size();
        size_t star = after;
        while (star < s.size() &&
               std::isspace(static_cast<unsigned char>(s[star]))) {
            ++star;
        }
        if (star < s.size() && s[star] == '*') {
            s.erase(star, 1);
            pos = star;
        } else {
            pos = after;
        }
    }
}

std::string normalise(const std::string& raw) {
    std::string s = trim(raw);
    if (s.size() >= 2 && s.front() == '$' && s.back() == '$') {
        s = trim(s.substr(1, s.size() - 2));
    }
    if (s.size() >= 4 && s.compare(0, 2, "\\[") == 0 &&
        s.compare(s.size() - 2, 2, "\\]") == 0) {
        s = trim(s.substr(2, s.size() - 4));
    }
    if (s.size() >= 4 && s.compare(0, 2, "\\(") == 0 &&
        s.compare(s.size() - 2, 2, "\\)") == 0) {
        s = trim(s.substr(2, s.size() - 4));
    }
    eraseStarAfterOperatorname(s);
    s = squeezeControlSpaces(s);
    squeezeGroupAfter(s, "\\mathrm");
    squeezeGroupAfter(s, "\\operatorname");
    for (const char* cmd : {"\\mathbf", "\\mathit", "\\mathsf", "\\mathtt",
                            "\\textsc", "\\textrm", "\\text", "\\bf", "\\rm",
                            "\\it"}) {
        unwrapGroupAfter(s, cmd);
    }
    // The model occasionally writes `\sp` for a superscript.
    replaceAll(s, "\\sp", "^");
    // Pure layout commands.
    for (const char* cmd : {"\\displaystyle", "\\textstyle", "\\scriptstyle",
                            "\\scriptscriptstyle", "\\limits", "\\nolimits",
                            "\\left", "\\right", "\\big", "\\Big", "\\bigg",
                            "\\Bigg"}) {
        eraseAll(s, cmd);
    }
    for (const char* cmd : {"\\,", "\\;", "\\:", "\\!", "\\quad", "\\qquad"}) {
        replaceAll(s, cmd, " ");
    }
    replaceAll(s, "~", " ");
    // The differential must survive as a plain `d` for the integral split.
    replaceAll(s, "\\mathrm{dx}", "dx");
    replaceAll(s, "{\\rm dx}", "dx");
    replaceAll(s, "\\mathrm{d}", "d");
    replaceAll(s, "{\\rm d}", "d");
    replaceAll(s, "\\mathrm d", "d");
    return trim(s);
}

// Splits at top-level `sep`; groups, brackets and escapes hide separators.
std::vector<std::string> splitTopLevel(const std::string& s, char sep) {
    std::vector<std::string> out;
    int depth = 0;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '\\') {
            ++i;
            continue;
        }
        if (c == '{' || c == '(' || c == '[') ++depth;
        else if (c == '}' || c == ')' || c == ']') --depth;
        else if (c == sep && depth == 0) {
            out.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    out.push_back(s.substr(start));
    return out;
}

int countTopLevel(const std::string& s, char wanted) {
    int depth = 0;
    int count = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '\\') {
            ++i;
            continue;
        }
        if (c == '{' || c == '(' || c == '[') ++depth;
        else if (c == '}' || c == ')' || c == ']') depth = std::max(0, depth - 1);
        else if (c == wanted && depth == 0) ++count;
    }
    return count;
}

// A whole document wrapped in braces (`{ \left[ ... \right] }`) keeps the
// depth counters busy, so peel the outer braces first.
std::string unwrapOuter(std::string s) {
    for (;;) {
        s = trim(s);
        if (s.size() < 2 || s.front() != '{') return s;
        size_t close = 0;
        if (!findGroup(s, 0, &close) || close != s.size() - 1) return s;
        s = s.substr(1, s.size() - 2);
    }
}

bool convertExpr(const std::string& text, std::string* out, std::string* error) {
    LatexConv c = latexToExpr(text);
    if (!c.ok) {
        *error = c.error;
        return false;
    }
    *out = c.bare;
    return true;
}

// Bounds and limits may sit at infinity, which the core spells `inf` and the
// expression converter would split into the product i*n*f.
bool convertPoint(const std::string& raw, std::string* out) {
    std::string t = trim(raw);
    replaceAll(t, "\\infty", "inf");
    replaceAll(t, "\xE2\x88\x9E", "inf");  // ∞
    t = trim(t);
    if (!t.empty() && t.front() == '+') t = trim(t.substr(1));
    if (t == "inf" || t == "-inf") {
        *out = t;
        return true;
    }
    LatexConv c = latexToExpr(t);
    if (!c.ok) return false;
    *out = c.bare;
    return true;
}

struct EnvMatch {
    std::string name;
    std::string errorReason;
    size_t begin = 0;       // index of '\begin'
    size_t bodyStart = 0;   // just after \begin{...}
    size_t bodyEnd = 0;     // index of '\end'
    size_t endClose = 0;    // index of the '}' closing \end{...}
};

bool findEnvironment(const std::string& s, EnvMatch* match) {
    static const char* kEnvs[] = {"matrix", "bmatrix", "pmatrix", "Bmatrix",
                                  "vmatrix", "Vmatrix", "smallmatrix", "array",
                                  "cases"};
    size_t pos = 0;
    while ((pos = s.find("\\begin", pos)) != std::string::npos) {
        size_t open = pos + std::strlen("\\begin");
        size_t close = 0;
        if (open >= s.size() || s[open] != '{' || !findGroup(s, open, &close)) {
            match->errorReason = "malformed: unbalanced \\begin";
            return false;
        }
        std::string env;
        for (size_t i = open + 1; i < close; ++i) {
            if (!std::isspace(static_cast<unsigned char>(s[i]))) env += s[i];
        }
        bool known = false;
        for (const char* name : kEnvs) {
            if (env == name) {
                known = true;
                break;
            }
        }
        if (!known) {
            pos = close + 1;
            continue;
        }
        size_t endPos = close + 1;
        while ((endPos = s.find("\\end", endPos)) != std::string::npos) {
            size_t eopen = endPos + std::strlen("\\end");
            size_t eclose = 0;
            if (eopen < s.size() && s[eopen] == '{' &&
                findGroup(s, eopen, &eclose)) {
                std::string endEnv;
                for (size_t i = eopen + 1; i < eclose; ++i) {
                    if (!std::isspace(static_cast<unsigned char>(s[i]))) {
                        endEnv += s[i];
                    }
                }
                if (endEnv == env) {
                    match->name = env;
                    match->begin = pos;
                    match->bodyStart = close + 1;
                    match->bodyEnd = endPos;
                    match->endClose = eclose;
                    return true;
                }
            }
            endPos += std::strlen("\\end");
        }
        match->errorReason = "malformed: \\begin{" + env + "} without \\end";
        return false;
    }
    return false;
}

// The text around a matrix must be only delimiters; anything else would be a
// silently dropped expression and the converter must refuse that instead.
bool onlyDelimiters(const std::string& text, const char* allowed) {
    for (char c : text) {
        if (std::isspace(static_cast<unsigned char>(c))) continue;
        if (std::strchr(allowed, c) == nullptr) return false;
    }
    return true;
}

std::vector<std::string> splitRows(const std::string& body) {
    std::vector<std::string> rows;
    size_t pos = 0;
    for (;;) {
        size_t sep = body.find("\\\\", pos);
        std::string row = trim(sep == std::string::npos
                                   ? body.substr(pos)
                                   : body.substr(pos, sep - pos));
        if (!row.empty()) rows.push_back(row);
        if (sep == std::string::npos) break;
        pos = sep + 2;
    }
    return rows;
}

void addPart(LatexDocument* doc, const char* name, const std::string& value) {
    if (!value.empty()) doc->parts.emplace_back(name, value);
}

bool parseMatrix(const std::string& s, const EnvMatch& env, LatexDocument* doc) {
    std::string before;
    std::string after;
    for (size_t i = 0; i < env.begin; ++i)
        if (!std::isspace(static_cast<unsigned char>(s[i]))) before += s[i];
    for (size_t i = env.endClose + 1; i < s.size(); ++i)
        if (!std::isspace(static_cast<unsigned char>(s[i]))) after += s[i];
    // `\det` in front of the environment is the one prefix that is not a
    // delimiter: it names an operation on the matrix, not a value around it.
    bool determinant = false;
    for (const char* marker : {"\\det", "\\operatorname{det}", "\\mathrm{det}", "det"}) {
        const std::string name = marker;
        if (before == name) {
            determinant = true;
            break;
        }
        if (before == name + "(" && (after.empty() || after == ")")) {
            determinant = true;
            after = after.empty() ? after : std::string();
            break;
        }
    }
    if (!determinant) {
        if (!onlyDelimiters(s.substr(0, env.begin), "([{")) {
            doc->error = "unsupported: expression around a matrix";
            return false;
        }
        if (!onlyDelimiters(s.substr(env.endClose + 1), ")]}")) {
            doc->error = "unsupported: expression around a matrix";
            return false;
        }
    } else if (!after.empty() && after != ")") {
        doc->error = "unsupported: expression after a determinant";
        return false;
    }
    std::string body = s.substr(env.bodyStart, env.bodyEnd - env.bodyStart);
    if (env.name == "array") {
        // \begin{array}{ll} carries a column specification the cells do not use.
        size_t i = 0;
        while (i < body.size() &&
               std::isspace(static_cast<unsigned char>(body[i]))) {
            ++i;
        }
        size_t close = 0;
        if (i < body.size() && body[i] == '{' && findGroup(body, i, &close)) {
            body = body.substr(close + 1);
        }
    }
    const std::vector<std::string> rows = splitRows(body);
    if (rows.empty()) {
        doc->error = "malformed: empty " + env.name;
        return false;
    }
    std::vector<std::vector<std::string>> cells;
    size_t columns = 0;
    for (const std::string& row : rows) {
        std::vector<std::string> current;
        for (const std::string& cell : splitTopLevel(row, '&')) {
            const std::string text = trim(cell);
            if (text.empty()) {
                current.push_back("0");
                continue;
            }
            std::string value;
            if (!convertExpr(text, &value, &doc->error)) return false;
            current.push_back(value);
        }
        columns = std::max(columns, current.size());
        cells.push_back(std::move(current));
    }
    for (auto& row : cells) row.resize(columns, "0");

    std::string expression = "[";
    std::string matrix;
    for (size_t r = 0; r < cells.size(); ++r) {
        if (r) {
            expression += ",";
            matrix += "; ";
        }
        expression += "[";
        for (size_t c = 0; c < columns; ++c) {
            if (c) {
                expression += ",";
                matrix += ", ";
            }
            expression += cells[r][c];
            matrix += cells[r][c];
        }
        expression += "]";
    }
    expression += "]";

    doc->kind = "matrix";
    doc->expression = determinant ? "det(" + expression + ")" : expression;
    doc->lines = {doc->expression};
    doc->parts.emplace_back("rows", std::to_string(cells.size()));
    doc->parts.emplace_back("columns", std::to_string(columns));
    doc->parts.emplace_back("matrix", matrix);
    if (determinant) doc->parts.emplace_back("operation", "det");
    return true;
}

bool parseSystemLines(const std::vector<std::string>& rawLines, LatexDocument* doc) {
    std::vector<std::string> equations;
    for (const std::string& line : rawLines) {
        std::string text = line;
        eraseAll(text, "&");
        text = trim(text);
        if (text.empty()) continue;
        if (countTopLevel(text, '=') != 1) {
            doc->error = "unsupported: a system line must be one equation";
            return false;
        }
        std::string value;
        if (!convertExpr(text, &value, &doc->error)) return false;
        equations.push_back(value);
    }
    if (equations.size() < 2) {
        doc->error = "malformed: a system needs at least two equations";
        return false;
    }
    doc->kind = "system";
    doc->lines = equations;
    for (size_t i = 0; i < equations.size(); ++i) {
        if (i) doc->expression += ",";
        doc->expression += equations[i];
        doc->parts.emplace_back("equation" + std::to_string(i + 1), equations[i]);
    }
    return true;
}

bool parseCases(const std::string& body, LatexDocument* doc) {
    return parseSystemLines(splitRows(body), doc);
}

// Top-level `a = b, c = d` written without a cases environment.
bool tryParseCommaSystem(const std::string& s, LatexDocument* doc) {
    if (countTopLevel(s, '=') < 2) return false;
    const std::vector<std::string> parts = splitTopLevel(s, ',');
    if (parts.size() < 2) return false;
    for (const std::string& part : parts) {
        if (countTopLevel(part, '=') < 1) return false;
    }
    // The input looked like a system; the conversion may still fail, and that
    // failure is the answer rather than a fall-through to one expression.
    doc->ok = parseSystemLines(parts, doc);
    return true;
}

// Reads `_...` / `^...` scripts.  The model writes both orders and spaces
// around every token.
struct Scripts {
    bool ok = true;
    std::string lower;
    std::string upper;
    size_t rest = 0;
};

Scripts readScripts(const std::string& s, size_t i) {
    Scripts out;
    out.rest = i;
    for (;;) {
        size_t k = out.rest;
        while (k < s.size() && std::isspace(static_cast<unsigned char>(s[k]))) ++k;
        if (k >= s.size() || (s[k] != '_' && s[k] != '^')) break;
        const char which = s[k++];
        while (k < s.size() && std::isspace(static_cast<unsigned char>(s[k]))) ++k;
        std::string group;
        if (k < s.size() && s[k] == '{') {
            size_t close = 0;
            if (!findGroup(s, k, &close)) {
                out.ok = false;
                return out;
            }
            group = s.substr(k + 1, close - k - 1);
            k = close + 1;
        } else if (k < s.size() && s[k] == '\\') {
            size_t e = k + 1;
            if (e < s.size() && std::isalpha(static_cast<unsigned char>(s[e]))) {
                while (e < s.size() &&
                       std::isalpha(static_cast<unsigned char>(s[e]))) {
                    ++e;
                }
            } else if (e < s.size()) {
                ++e;
            }
            group = s.substr(k, e - k);
            k = e;
        } else if (k < s.size()) {
            group = std::string(1, s[k]);
            ++k;
        }
        if (which == '_') out.lower = group; else out.upper = group;
        out.rest = k;
    }
    return out;
}

// A differential closes an integral: `... d x`, `... dx`, `... d\theta` is not
// supported because the core's variable is one ASCII letter.
bool splitIntegrand(const std::string& body, std::string* integrand,
                    std::string* variable, std::string* error) {
    std::string t = trim(body);
    if (t.empty()) {
        *error = "malformed: empty integrand";
        return false;
    }
    const char letter = t.back();
    if (!std::isalpha(static_cast<unsigned char>(letter))) {
        *error = "unsupported: integral without a trailing d<variable>";
        return false;
    }
    size_t j = t.size() - 1;  // index of the variable letter
    size_t k = j;
    while (k > 0 && std::isspace(static_cast<unsigned char>(t[k - 1]))) --k;
    if (k == 0 || t[k - 1] != 'd') {
        *error = "unsupported: integral without a trailing d<variable>";
        return false;
    }
    const size_t d = k - 1;
    if (d > 0 && (std::isalnum(static_cast<unsigned char>(t[d - 1])) ||
                  t[d - 1] == '_')) {
        *error = "unsupported: integral without a trailing d<variable>";
        return false;
    }
    *integrand = trim(t.substr(0, d));
    if (integrand->empty()) {
        *error = "malformed: empty integrand";
        return false;
    }
    *variable = std::string(1, letter);
    return true;
}

bool startsWithCommand(const std::string& s, const char* command) {
    const size_t n = std::strlen(command);
    if (s.compare(0, n, command) != 0) return false;
    return s.size() == n || !std::isalpha(static_cast<unsigned char>(s[n]));
}

bool parseIntegral(const std::string& s, LatexDocument* doc) {
    const Scripts scripts = readScripts(s, std::strlen("\\int"));
    if (!scripts.ok) {
        doc->error = "malformed: unbalanced integral bounds";
        return false;
    }
    std::string integrandText;
    std::string variable;
    std::string body = s.substr(scripts.rest);
    if (!splitIntegrand(body, &integrandText, &variable, &doc->error)) return false;
    std::string integrand;
    if (!convertExpr(integrandText, &integrand, &doc->error)) return false;
    std::string lower;
    std::string upper;
    if (!scripts.lower.empty() && !convertPoint(scripts.lower, &lower)) {
        doc->error = "unsupported: integral lower bound";
        return false;
    }
    if (!scripts.upper.empty() && !convertPoint(scripts.upper, &upper)) {
        doc->error = "unsupported: integral upper bound";
        return false;
    }
    doc->kind = "integral";
    doc->variable = variable;
    addPart(doc, "integrand", integrand);
    addPart(doc, "variable", variable);
    addPart(doc, "lower", lower);
    addPart(doc, "upper", upper);
    doc->expression = "integral(" + integrand + ", " + variable;
    if (!lower.empty()) doc->expression += ", " + lower;
    if (!upper.empty()) doc->expression += ", " + upper;
    doc->expression += ")";
    doc->lines = {doc->expression};
    return true;
}

bool parseSum(const std::string& s, LatexDocument* doc) {
    const Scripts scripts = readScripts(s, std::strlen("\\sum"));
    if (!scripts.ok) {
        doc->error = "malformed: unbalanced sum bounds";
        return false;
    }
    std::string term;
    if (!convertExpr(s.substr(scripts.rest), &term, &doc->error)) return false;
    if (term.empty()) {
        doc->error = "malformed: empty series term";
        return false;
    }
    std::string index;
    std::string start;
    if (!trim(scripts.lower).empty()) {
        const std::vector<std::string> split = splitTopLevel(scripts.lower, '=');
        if (split.size() > 2) {
            doc->error = "unsupported: series index with more than one '='";
            return false;
        }
        if (!convertExpr(split.front(), &index, &doc->error)) return false;
        if (split.size() == 2) {
            if (!convertPoint(split[1], &start)) {
                std::string detail;
                if (!convertExpr(split[1], &start, &detail)) {
                    doc->error = "unsupported: series start";
                    return false;
                }
            }
        }
    }
    std::string end;
    if (!trim(scripts.upper).empty() && !convertPoint(scripts.upper, &end)) {
        doc->error = "unsupported: series upper bound";
        return false;
    }
    doc->kind = "sum";
    addPart(doc, "term", term);
    addPart(doc, "index", index);
    addPart(doc, "start", start);
    addPart(doc, "end", end);
    doc->expression = "sum(" + term;
    if (!index.empty()) {
        doc->expression += ", " + index;
        if (!start.empty()) doc->expression += "=" + start;
    }
    if (!end.empty()) doc->expression += ", " + end;
    doc->expression += ")";
    doc->lines = {doc->expression};
    return true;
}

size_t findArrow(const std::string& s, size_t* length) {
    static const char* kArrows[] = {"\\longrightarrow", "\\rightarrow", "\\to",
                                    "->", "\xE2\x86\x92"};  // →
    size_t best = std::string::npos;
    *length = 0;
    for (const char* arrow : kArrows) {
        const size_t at = s.find(arrow);
        if (at != std::string::npos && at < best) {
            best = at;
            *length = std::strlen(arrow);
        }
    }
    return best;
}

bool parseLimit(const std::string& s, size_t nameEnd, LatexDocument* doc) {
    const Scripts scripts = readScripts(s, nameEnd);
    if (!scripts.ok) {
        doc->error = "malformed: unbalanced limit subscript";
        return false;
    }
    if (trim(scripts.lower).empty()) {
        doc->error = "unsupported: limit without a subscript";
        return false;
    }
    size_t arrowLength = 0;
    const size_t arrow = findArrow(scripts.lower, &arrowLength);
    if (arrow == std::string::npos) {
        doc->error = "unsupported: limit subscript without an arrow";
        return false;
    }
    std::string variable;
    std::string point;
    if (!convertExpr(scripts.lower.substr(0, arrow), &variable, &doc->error)) {
        return false;
    }
    if (!convertPoint(scripts.lower.substr(arrow + arrowLength), &point)) {
        doc->error = "unsupported: limit point";
        return false;
    }
    std::string body;
    const std::string bodyLatex = s.substr(scripts.rest);
    if (trim(bodyLatex).empty()) {
        doc->error = "malformed: empty limit body";
        return false;
    }
    if (!convertExpr(bodyLatex, &body, &doc->error)) return false;
    if (body.empty()) {
        doc->error = "malformed: empty limit body";
        return false;
    }
    doc->kind = "limit";
    doc->variable = variable;
    addPart(doc, "expression", body);
    addPart(doc, "variable", variable);
    addPart(doc, "point", point);
    doc->expression = "lim(" + body + ", " + variable + "->" + point + ")";
    doc->lines = {doc->expression};
    return true;
}

// `\operatorname{lim}` reaches here with its whitespace already squeezed.
bool operatornameIsLim(const std::string& s, size_t* nameEnd) {
    const std::string command = "\\operatorname";
    if (s.compare(0, command.size(), command) != 0) return false;
    size_t open = command.size();
    while (open < s.size() && std::isspace(static_cast<unsigned char>(s[open]))) {
        ++open;
    }
    size_t close = 0;
    if (open >= s.size() || s[open] != '{' || !findGroup(s, open, &close)) {
        return false;
    }
    std::string name;
    for (size_t i = open + 1; i < close; ++i) {
        if (!std::isspace(static_cast<unsigned char>(s[i]))) name += s[i];
    }
    if (name != "lim") return false;
    *nameEnd = close + 1;
    return true;
}

}  // namespace

LatexDocument latexToDocument(const std::string& latex) {
    LatexDocument doc;
    try {
        std::string cleaned = unwrapOuter(normalise(latex));
        doc.latex = cleaned;
        if (cleaned.empty()) {
            doc.error = "malformed: empty input";
            return doc;
        }

        EnvMatch env;
        const bool hasEnv = findEnvironment(cleaned, &env);
        if (!env.errorReason.empty()) {
            doc.error = env.errorReason;
            return doc;
        }
        if (hasEnv) {
            doc.ok = env.name == "cases" ? parseCases(
                         cleaned.substr(env.bodyStart, env.bodyEnd - env.bodyStart),
                         &doc)
                                       : parseMatrix(cleaned, env, &doc);
            if (!doc.ok && doc.error.empty()) doc.error = "malformed: empty matrix";
            return doc;
        }

        if (tryParseCommaSystem(cleaned, &doc)) {
            if (!doc.ok && doc.error.empty()) doc.error = "malformed: system";
            return doc;
        }

        if (startsWithCommand(cleaned, "\\int")) {
            doc.ok = parseIntegral(cleaned, &doc);
            return doc;
        }
        if (startsWithCommand(cleaned, "\\sum")) {
            doc.ok = parseSum(cleaned, &doc);
            return doc;
        }
        if (startsWithCommand(cleaned, "\\lim")) {
            doc.ok = parseLimit(cleaned, std::strlen("\\lim"), &doc);
            return doc;
        }
        size_t operatorEnd = 0;
        if (operatornameIsLim(cleaned, &operatorEnd)) {
            doc.ok = parseLimit(cleaned, operatorEnd, &doc);
            return doc;
        }
    } catch (const std::exception& e) {
        doc.ok = false;
        doc.error = std::string("malformed: ") + e.what();
        return doc;
    }

    // Everything else is one expression, converted by the strict bridge.
    try {
        LatexConv conv = latexToExpr(doc.latex);
        if (!conv.ok) {
            doc.error = conv.error;
            return doc;
        }
        doc.ok = true;
        doc.expression = conv.bare;
        doc.variable = conv.variable;
        doc.note = conv.note;
        doc.lines = {conv.bare};
        return doc;
    } catch (const std::exception& e) {
        doc.ok = false;
        doc.error = std::string("malformed: ") + e.what();
        return doc;
    }
}

}  // namespace ode
