// LaTeX -> project expression syntax.  See latex_conv.hpp.
#include "foundation/presentation/latex_conv.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace ode {
namespace {

struct Unsupported : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// ---------------------------------------------------------------- tokens ---
enum class Tk {
    End, Num, Ident, Cmd, LBrace, RBrace, LParen, RParen,
    LBracket, RBracket, Pipe, Plus, Minus, Eq, Comma, Prime, Caret, Under, Bang
};

struct Tok {
    Tk k;
    std::string s;
};

// ------------------------------------------------------------- normalize ---
void appendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// Common Unicode math characters -> LaTeX/ASCII.  Recognizers emit these when
// the label itself contains them.
std::string mapUnicode(const std::string& in) {
    static const struct { unsigned cp; const char* to; } table[] = {
        {0x2212, "-"},   {0x00D7, "*"},   {0x00F7, "/"},   {0x22C5, "*"},
        {0x00B7, "*"},   {0x03C0, "\\pi "}, {0x221A, "\\sqrt"},
        {0x221E, "\\infty "}, {0x2202, "\\partial "}, {0x2032, "'"},
        {0x2033, "''"},  {0x2019, "'"},   {0x201C, ""},    {0x201D, ""},
        {0x2013, "-"},   {0x2014, "-"},   {0x00A0, " "},
        {0x03B1, "\\alpha "}, {0x03B2, "\\beta "}, {0x03B3, "\\gamma "},
        {0x03B4, "\\delta "}, {0x03B5, "\\epsilon "}, {0x03B6, "\\zeta "},
        {0x03B7, "\\eta "}, {0x03B8, "\\theta "}, {0x03BA, "\\kappa "},
        {0x03BB, "\\lambda "}, {0x03BC, "\\mu "}, {0x03BD, "\\nu "},
        {0x03BE, "\\xi "}, {0x03C1, "\\rho "}, {0x03C3, "\\sigma "},
        {0x03C4, "\\tau "}, {0x03C6, "\\phi "}, {0x03C7, "\\chi "},
        {0x03C8, "\\psi "}, {0x03C9, "\\omega "}, {0x0394, "\\Delta "},
        {0x03A3, "\\Sigma "}, {0x03A9, "\\Omega "},
        {0x00B2, "^2"}, {0x00B3, "^3"}, {0x00B9, "^1"}, {0x2070, "^0"},
        {0x2074, "^4"}, {0x2075, "^5"}, {0x2076, "^6"}, {0x2077, "^7"},
        {0x2078, "^8"}, {0x2079, "^9"},
    };
    std::string out;
    size_t i = 0;
    while (i < in.size()) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (c < 0x80) {
            out += static_cast<char>(c);
            ++i;
            continue;
        }
        unsigned cp = 0;
        size_t len = 1;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
        if (i + len > in.size()) throw Unsupported("malformed: broken UTF-8");
        for (size_t k = 1; k < len; ++k) {
            cp = (cp << 6) | (static_cast<unsigned char>(in[i + k]) & 0x3F);
        }
        bool mapped = false;
        for (const auto& e : table) {
            if (e.cp == cp) {
                out += e.to;
                mapped = true;
                break;
            }
        }
        if (!mapped) {
            std::string detail = "unsupported character: ";
            appendUtf8(detail, cp);
            throw Unsupported(detail);
        }
        i += len;
    }
    return out;
}

void eraseAll(std::string& s, const std::string& needle) {
    size_t pos = 0;
    while ((pos = s.find(needle, pos)) != std::string::npos) s.erase(pos, needle.size());
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

// The recognizer writes `\mathrm { x }` and `\operatorname* { l i m }`; the
// tokenizer wants the group glued to its command.  Only control words are
// touched, so `\ ` (control space) and `\\` keep their meaning.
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
            i = after;
        } else {
            out.append(s, nameEnd, after - nameEnd);
            i = after;
        }
    }
    return out;
}

// `\operatorname*` is the subscripted form; the star is layout, not a factor,
// and the tokenizer would read it as a multiplication.
void eraseOperatorStar(std::string& s) {
    const std::string name = "\\operatorname";
    size_t pos = 0;
    while ((pos = s.find(name, pos)) != std::string::npos) {
        size_t star = pos + name.size();
        while (star < s.size() &&
               std::isspace(static_cast<unsigned char>(s[star]))) {
            ++star;
        }
        if (star < s.size() && s[star] == '*') {
            s.erase(star, 1);
            pos = star;
        } else {
            pos += name.size();
        }
    }
}

std::string normalize(const std::string& raw) {
    std::string s = mapUnicode(raw);
    s = squeezeControlSpaces(s);
    eraseOperatorStar(s);
    // Font/switch commands whose braces are only decoration.
    for (const char* cmd : {"\\mathrm{", "\\mathit{", "\\mathbf{", "\\mathsf{",
                            "\\mathtt{", "\\boldsymbol{"}) {
        replaceAll(s, cmd, "{");
    }
    // Differential spellings that must survive as a single `d`.
    for (const char* d : {"{\\rm d}", "{\\mathrm d}", "\\mathrm{d}", "\\mathrm d",
                          "{\\rm dx}", "\\mathrm{dx}"}) {
        std::string from(d);
        std::string to = from.find("dx") != std::string::npos ? "dx" : "d";
        replaceAll(s, from, to);
    }
    replaceAll(s, "^{\\prime\\prime}", "''");
    replaceAll(s, "^{\\prime}", "'");
    replaceAll(s, "\\prime", "'");
    for (const char* cmd : {"\\left", "\\right", "\\displaystyle", "\\textstyle",
                            "\\scriptstyle", "\\scriptscriptstyle", "\\limits",
                            "\\nolimits", "\\!", "\\,", "\\;", "\\:", "\\ ",
                            "\\quad", "\\qquad", "~"}) {
        eraseAll(s, cmd);
    }
    // \left\{ ... \right\} and \lvert ... \rvert are delimiters, not groups.
    for (const char* cmd : {"\\{", "\\}", "\\lbrace", "\\rbrace", "\\lvert",
                            "\\rvert", "\\vert", "\\lVert", "\\rVert"}) {
        std::string from(cmd);
        if (from == "\\{" || from == "\\lbrace") replaceAll(s, from, "(");
        else if (from == "\\}" || from == "\\rbrace") replaceAll(s, from, ")");
        else replaceAll(s, from, "|");
    }
    return s;
}

// -------------------------------------------------------------- tokenizer ---
std::vector<Tok> tokenize(const std::string& s) {
    std::vector<Tok> out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (std::isspace(c)) {
            ++i;
            continue;
        }
        if (c == '\\') {
            ++i;
            if (i >= s.size()) throw Unsupported("malformed: trailing backslash");
            if (std::isalpha(static_cast<unsigned char>(s[i]))) {
                std::string name;
                while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) {
                    name += s[i++];
                }
                out.push_back({Tk::Cmd, name});
            } else {
                char ch = s[i++];
                if (ch == '{') out.push_back({Tk::LParen, "{"});
                else if (ch == '}') out.push_back({Tk::RParen, "}"});
                else if (ch == '|') out.push_back({Tk::Pipe, "|"});
                else if (ch == ',') out.push_back({Tk::Comma, ","});
                else if (ch == '%') throw Unsupported("unsupported: \\%");
                else throw Unsupported(std::string("unsupported: \\") + ch);
            }
            continue;
        }
        if (std::isdigit(c) ||
            (c == '.' && i + 1 < s.size() &&
             std::isdigit(static_cast<unsigned char>(s[i + 1])))) {
            std::string n;
            while (i < s.size() &&
                   (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.')) {
                n += s[i++];
            }
            out.push_back({Tk::Num, n});
            continue;
        }
        if (std::isalpha(c)) {
            out.push_back({Tk::Ident, std::string(1, static_cast<char>(c))});
            ++i;
            continue;
        }
        switch (c) {
            case '{': out.push_back({Tk::LBrace, "{"}); break;
            case '}': out.push_back({Tk::RBrace, "}"}); break;
            case '(': out.push_back({Tk::LParen, "("}); break;
            case ')': out.push_back({Tk::RParen, ")"}); break;
            case '[': out.push_back({Tk::LBracket, "["}); break;
            case ']': out.push_back({Tk::RBracket, "]"}); break;
            case '|': out.push_back({Tk::Pipe, "|"}); break;
            case '+': out.push_back({Tk::Plus, "+"}); break;
            case '-': out.push_back({Tk::Minus, "-"}); break;
            case '=': out.push_back({Tk::Eq, "="}); break;
            case ',': out.push_back({Tk::Comma, ","}); break;
            case '\'': out.push_back({Tk::Prime, "'"}); break;
            case '^': out.push_back({Tk::Caret, "^"}); break;
            case '_': out.push_back({Tk::Under, "_"}); break;
            case '!': out.push_back({Tk::Bang, "!"}); break;
            case '*': out.push_back({Tk::Cmd, "cdot"}); break;
            case '/': out.push_back({Tk::Cmd, "div"}); break;
            case '.': break;  // a stray dot left over from \right.
            default:
                throw Unsupported(std::string("unsupported character: ") +
                                  static_cast<char>(c));
        }
        ++i;
    }
    out.push_back({Tk::End, ""});
    return out;
}

// --------------------------------------------------------------- printer ---
enum class Nk { Num, Sym, Add, Mul, Div, Pow, Neg, Call, Abs, Deriv, Sub, Eq, OpD };

struct Node {
    Nk k = Nk::Num;
    std::string text;
    std::vector<Node> kid;
    int order = 0;
    // Multiplication by juxtaposition (2x, (x+1)dx) rather than an explicit
    // operator; the printer keeps a differential pair (dx) glued together.
    bool implicit = false;
};

Node mk(Nk k, std::string text = {}) {
    Node n;
    n.k = k;
    n.text = std::move(text);
    return n;
}

Node mk2(Nk k, Node a, Node b) {
    Node n;
    n.k = k;
    n.kid.push_back(std::move(a));
    n.kid.push_back(std::move(b));
    return n;
}

int prec(const Node& n) {
    switch (n.k) {
        case Nk::Add:
        case Nk::Eq: return 1;
        case Nk::Mul:
        case Nk::Div: return 2;
        case Nk::Neg: return 3;
        case Nk::Pow: return 4;
        default: return 5;
    }
}

std::string print(const Node& n);
std::string printBare(const Node& n);
bool rawLetters(const Node& n, std::string& out);
bool startsWithD(const std::string& s);

bool bareAtom(const Node& n) { return n.k == Nk::Num || n.k == Nk::Sym; }

std::string printBareKid(const Node& n, int minPrec) {
    std::string s = printBare(n);
    if (prec(n) < minPrec) return "(" + s + ")";
    return s;
}

/// An operand in the compact form: atoms stand alone, a call keeps its
/// parentheses, and everything else is bracketed so precedence survives.
std::string printBareOperand(const Node& n) {
    if (bareAtom(n)) return n.text;
    if (n.k == Nk::Call) return printBare(n);
    return "(" + printBare(n) + ")";
}

bool isOperatorChar(char c) {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '=' || c == '(' ||
           c == '[' || c == '{' || c == ',' || c == '^' || c == '<' || c == '>';
}

std::string printBare(const Node& n) {
    switch (n.k) {
        case Nk::Num:
        case Nk::Sym: return n.text;
        case Nk::Add: {
            std::string s;
            for (size_t i = 0; i < n.kid.size(); ++i) {
                const Node& k = n.kid[i];
                if (i == 0) {
                    s += printBare(k);
                } else if (k.k == Nk::Neg) {
                    s += "-" + printBareKid(k.kid[0], 2);
                } else {
                    s += "+" + printBare(k);
                }
            }
            return s;
        }
        case Nk::Mul: {
            std::string s;
            for (size_t i = 0; i < n.kid.size(); ++i) {
                const Node& k = n.kid[i];
                if (i && !n.implicit) s += "*";
                if (n.implicit && k.k == Nk::Sym && k.text == "d" &&
                    i + 1 < n.kid.size() && n.kid[i + 1].k == Nk::Sym &&
                    n.kid[i + 1].text.size() == 1 &&
                    std::isalpha(static_cast<unsigned char>(n.kid[i + 1].text[0]))) {
                    s += "d" + n.kid[i + 1].text;
                    ++i;
                    continue;
                }
                // A nullary factor of lower precedence keeps its brackets; the
                // sum `x^2-5x` must not become `x^2-(5x)`.
                std::string piece = printBareKid(k, 2);
                // A quotient written next to a symbol would read as one
                // fraction of the whole product, so bracket it instead.
                if (n.implicit && (k.k == Nk::Div || k.k == Nk::Abs)) {
                    piece = "(" + piece + ")";
                }
                s += piece;
            }
            return s;
        }
        case Nk::Div: {
            std::string a, b;
            // The classical reader brackets a differential quotient:
            // (dy)/(dx), not dy/dx, so a product such as x*dy/dx cannot be
            // mistaken for (x*dy)/dx.
            if (rawLetters(n.kid[0], a) && rawLetters(n.kid[1], b) &&
                startsWithD(a) && startsWithD(b) && a != "d" && a != "\xE2\x88\x82") {
                return "(" + a + ")/(" + b + ")";
            }
            return printBareOperand(n.kid[0]) + "/" + printBareOperand(n.kid[1]);
        }
        case Nk::Pow: {
            const Node& e = n.kid[1];
            std::string base = bareAtom(n.kid[0]) ? n.kid[0].text
                                                  : printBareOperand(n.kid[0]);
            std::string exponent = bareAtom(e) ? e.text : "(" + printBare(e) + ")";
            return base + "^" + exponent;
        }
        case Nk::Neg:
            return "-" + printBareKid(n.kid[0], 3);
        case Nk::Call: {
            std::string s = n.text + "(";
            for (size_t i = 0; i < n.kid.size(); ++i) {
                if (i) s += ",";
                s += printBare(n.kid[i]);
            }
            return s + ")";
        }
        case Nk::Abs: return "abs(" + printBare(n.kid[0]) + ")";
        case Nk::Deriv:
            return printBareOperand(n.kid[0]) +
                   std::string(static_cast<size_t>(n.order), '\'');
        case Nk::Sub: return printBareOperand(n.kid[0]) + "_" + printBare(n.kid[1]);
        case Nk::Eq: return printBare(n.kid[0]) + "=" + printBare(n.kid[1]);
        case Nk::OpD: return "";
    }
    return {};
}

std::string printKid(const Node& n, int minPrec) {
    std::string s = print(n);
    if (prec(n) < minPrec) return "(" + s + ")";
    return s;
}

std::string print(const Node& n) {
    switch (n.k) {
        case Nk::Num:
        case Nk::Sym: return n.text;
        case Nk::Add: {
            std::string s;
            for (size_t i = 0; i < n.kid.size(); ++i) {
                const Node& k = n.kid[i];
                if (i == 0) {
                    s += printKid(k, 1);
                } else if (k.k == Nk::Neg) {
                    s += " - " + printKid(k.kid[0], 2);
                } else {
                    s += " + " + printKid(k, 1);
                }
            }
            return s;
        }
        case Nk::Mul: {
            std::string s;
            for (size_t i = 0; i < n.kid.size(); ++i) {
                if (i) s += "*";
                const Node& k = n.kid[i];
                // (x+y)dx, not (x+y)*d*x: the parser reads the glued pair as a
                // differential.  Only juxtaposed factors are glued.
                if (n.implicit && k.k == Nk::Sym && k.text == "d" &&
                    i + 1 < n.kid.size() && n.kid[i + 1].k == Nk::Sym &&
                    n.kid[i + 1].text.size() == 1 &&
                    std::isalpha(static_cast<unsigned char>(n.kid[i + 1].text[0]))) {
                    s += "d" + n.kid[i + 1].text;
                    ++i;
                    continue;
                }
                s += printKid(k, 2);
            }
            return s;
        }
        case Nk::Div: {
            // d^2y/dx^2 and dy/dx must reach the parser as a differential,
            // not as d*y/d*x.
            std::string a, b;
            if (rawLetters(n.kid[0], a) && rawLetters(n.kid[1], b) &&
                startsWithD(a) && startsWithD(b) && a != "d" && a != "\xE2\x88\x82") {
                return a + "/" + b;
            }
            return "(" + print(n.kid[0]) + ")/(" + print(n.kid[1]) + ")";
        }
        case Nk::Pow: {
            // y^(2) is the second derivative in the project syntax, so a plain
            // integer exponent is printed without parentheses (y^2).
            const Node& e = n.kid[1];
            bool digits = e.k == Nk::Num && !e.text.empty() &&
                          e.text.find_first_not_of("0123456789") == std::string::npos;
            if (digits) return printKid(n.kid[0], 5) + "^" + e.text;
            return printKid(n.kid[0], 5) + "^(" + print(e) + ")";
        }
        case Nk::Neg:
            return "-" + printKid(n.kid[0], 3);
        case Nk::Call: {
            std::string s = n.text + "(";
            for (size_t i = 0; i < n.kid.size(); ++i) {
                if (i) s += ",";
                s += print(n.kid[i]);
            }
            return s + ")";
        }
        case Nk::Abs: return "abs(" + print(n.kid[0]) + ")";
        case Nk::Deriv:
            return printKid(n.kid[0], 5) + std::string(static_cast<size_t>(n.order), '\'');
        case Nk::Sub: return printKid(n.kid[0], 5) + "_" + print(n.kid[1]);
        case Nk::Eq: return print(n.kid[0]) + " = " + print(n.kid[1]);
        case Nk::OpD: return "";
    }
    return {};
}

bool rawLetters(const Node& n, std::string& out) {
    switch (n.k) {
        case Nk::Sym:
        case Nk::Num: out = n.text; return true;
        case Nk::Pow: {
            std::string b, e;
            if (!rawLetters(n.kid[0], b) || !rawLetters(n.kid[1], e)) return false;
            out = b + "^" + e;
            return true;
        }
        case Nk::Mul: {
            std::string s;
            for (const Node& k : n.kid) {
                std::string t;
                if (!rawLetters(k, t)) return false;
                s += t;
            }
            out = s;
            return true;
        }
        default: return false;
    }
}

bool startsWithD(const std::string& s) {
    return !s.empty() && (s[0] == 'd' || s.compare(0, 3, "\xE2\x88\x82") == 0);
}

// Order of a pure derivative operator numerator: "d" -> 1, "d^2" -> 2,
// "∂" -> 1.  Returns 0 when the numerator is not a bare operator.
int opOrder(const std::string& s) {
    std::string rest;
    if (s.compare(0, 3, "\xE2\x88\x82") == 0) rest = s.substr(3);
    else if (!s.empty() && s[0] == 'd') rest = s.substr(1);
    else return 0;
    if (rest.empty()) return 1;
    if (rest.size() > 1 && rest[0] == '^') {
        int n = 0;
        for (size_t i = 1; i < rest.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(rest[i]))) return 0;
            n = n * 10 + (rest[i] - '0');
        }
        return n > 0 && n <= 4 ? n : 0;
    }
    return 0;
}

// ---------------------------------------------------------------- parser ---
struct Parser {
    const std::vector<Tok>& t;
    size_t i = 0;
    std::string note;

    explicit Parser(const std::vector<Tok>& toks) : t(toks) {}

    int pipes = 0;

    // A malformed input can nest groups without bound (a run of "\\frac{").
    // The descent is recursive, so without a limit the stack overflows and the
    // whole process dies; a bounded depth is refused like any other malformed
    // input.  Real formulas stay far below this.
    static constexpr int kMaxNesting = 300;
    int depth = 0;

    struct DepthGuard {
        Parser& p;
        explicit DepthGuard(Parser& parser) : p(parser) {
            if (++p.depth > kMaxNesting)
                throw Unsupported("malformed: nesting too deep");
        }
        ~DepthGuard() { --p.depth; }
        DepthGuard(const DepthGuard&) = delete;
        DepthGuard& operator=(const DepthGuard&) = delete;
    };

    const Tok& peek(size_t ahead = 0) const {
        size_t k = i + ahead;
        return k < t.size() ? t[k] : t.back();
    }

    void expect(Tk k, const char* what) {
        if (peek().k != k) throw Unsupported(std::string("malformed: expected ") + what);
        ++i;
    }

    bool startsFactor(const Tok& tk) const {
        switch (tk.k) {
            case Tk::Num: case Tk::Ident: case Tk::LBrace: case Tk::LParen:
            case Tk::LBracket: return true;
            // A '|' opens an absolute value only outside one; inside |...| it
            // closes the group and must stop the term.
            case Tk::Pipe: return pipes == 0;
            case Tk::Cmd:
                return tk.s != "cdot" && tk.s != "times" && tk.s != "div" &&
                       tk.s != "right";
            default: return false;
        }
    }

    Node parseExpr() {
        DepthGuard guard(*this);
        Node left = parseTerm();
        while (peek().k == Tk::Plus || peek().k == Tk::Minus) {
            bool neg = peek().k == Tk::Minus;
            ++i;
            Node right = parseTerm();
            if (neg) right = mk2(Nk::Neg, std::move(right), mk(Nk::Num));
            if (left.k == Nk::Add) {
                left.kid.push_back(std::move(right));
            } else {
                left = mk2(Nk::Add, std::move(left), std::move(right));
            }
        }
        return left;
    }

    Node parseTerm() {
        Node left = parseUnary();
        for (;;) {
            if (left.k == Nk::OpD) {
                if (!startsFactor(peek())) {
                    throw Unsupported("malformed: derivative operator without an operand");
                }
                Node operand = parseUnary();
                note = "stripped the d/dx operator; the derivative module applies it";
                return operand;
            }
            if (peek().k == Tk::Cmd && (peek().s == "cdot" || peek().s == "times")) {
                ++i;
                left = mk2(Nk::Mul, std::move(left), parseUnary());
                continue;
            }
            if (peek().k == Tk::Cmd && peek().s == "div") {
                ++i;
                left = mk2(Nk::Div, std::move(left), parseUnary());
                continue;
            }
            if (startsFactor(peek())) {
                Node right = parseUnary();
                if (left.k == Nk::Mul && left.implicit) {
                    left.kid.push_back(std::move(right));
                } else {
                    Node m = mk2(Nk::Mul, std::move(left), std::move(right));
                    m.implicit = true;
                    left = std::move(m);
                }
                continue;
            }
            break;
        }
        return left;
    }

    Node parseUnary() {
        DepthGuard guard(*this);
        if (peek().k == Tk::Minus) { ++i; return mk2(Nk::Neg, parseUnary(), mk(Nk::Num)); }
        if (peek().k == Tk::Plus) { ++i; return parseUnary(); }
        return parsePostfix();
    }

    Node parsePostfix() {
        Node n = parseAtom();
        for (;;) {
            if (peek().k == Tk::Caret) {
                ++i;
                Node e = parseArg();
                if (e.k == Nk::Sym && e.text == "'") {
                    n = derivOf(std::move(n), 1);
                } else {
                    n = mk2(Nk::Pow, std::move(n), std::move(e));
                }
                continue;
            }
            if (peek().k == Tk::Under) {
                ++i;
                Node s = parseArg();
                if (n.k != Nk::Sym && n.k != Nk::Sub) {
                    throw Unsupported("unsupported: subscript on a compound expression");
                }
                n = mk2(Nk::Sub, std::move(n), std::move(s));
                continue;
            }
            if (peek().k == Tk::Prime) {
                ++i;
                n = derivOf(std::move(n), 1);
                continue;
            }
            if (peek().k == Tk::Bang) throw Unsupported("unsupported: factorial");
            break;
        }
        return n;
    }

    Node derivOf(Node base, int order) {
        if (base.k == Nk::Deriv) {
            base.order += order;
            return base;
        }
        if (base.k != Nk::Sym) {
            throw Unsupported("unsupported: prime on a compound expression");
        }
        Node d = mk(Nk::Deriv);
        d.kid.push_back(std::move(base));
        d.order = order;
        return d;
    }

    Node parseArg() {
        if (peek().k == Tk::LBrace || peek().k == Tk::LParen || peek().k == Tk::LBracket) {
            return parseAtom();
        }
        return parsePostfix();
    }

    Node parseFuncArg() {
        if (peek().k == Tk::LBrace || peek().k == Tk::LParen || peek().k == Tk::LBracket) {
            return parseAtom();
        }
        Node n = parsePostfix();
        while (startsFactor(peek()) && peek().k != Tk::Cmd) {
            n = mk2(Nk::Mul, std::move(n), parsePostfix());
        }
        return n;
    }

    Node parseAtom() {
        const Tok tk = peek();
        switch (tk.k) {
            case Tk::Num: ++i; return mk(Nk::Num, tk.s);
            case Tk::Ident: ++i; return mk(Nk::Sym, tk.s);
            // A prime inside a group is still a derivative: f^{'} is how the
            // recognizer writes f'.
            case Tk::Prime: ++i; return mk(Nk::Sym, "'");
            case Tk::LParen: ++i; { Node e = parseExpr(); expect(Tk::RParen, "')'"); return e; }
            case Tk::LBrace: ++i; { Node e = parseExpr(); expect(Tk::RBrace, "'}'"); return e; }
            case Tk::LBracket: ++i; { Node e = parseExpr(); expect(Tk::RBracket, "']'"); return e; }
            case Tk::Pipe:
                ++i;
                ++pipes;
                {
                    Node e = parseExpr();
                    expect(Tk::Pipe, "'|'");
                    --pipes;
                    return mk2(Nk::Abs, std::move(e), mk(Nk::Num));
                }
            case Tk::Cmd: return parseCommand();
            default: throw Unsupported("malformed: unexpected token");
        }
    }

    static std::string mapFunc(const std::string& name) {
        if (name == "arcsin") return "asin";
        if (name == "arccos") return "acos";
        if (name == "arctan") return "atan";
        if (name == "log" || name == "lg") return "ln";
        return name;
    }

    static bool isFunc(const std::string& n) {
        static const char* kNames[] = {
            "sin", "cos", "tan", "cot", "sec", "csc", "asin", "acos", "atan",
            "arcsin", "arccos", "arctan", "sinh", "cosh", "tanh", "asinh",
            "acosh", "atanh", "exp", "ln", "log", "lg", "abs", "sech", "csch",
            "coth", "arsinh", "arcosh", "artanh"};
        for (const char* k : kNames) if (n == k) return true;
        return false;
    }

    // Removes a leading ∂ or ∂^n factor: ∂u -> u, ∂^2u -> u.
    static bool stripLeadingPartial(Node& n, Node& out) {
        if (n.k != Nk::Mul || n.kid.empty()) return false;
        const Node& first = n.kid[0];
        bool partial = (first.k == Nk::Sym && first.text == "\xE2\x88\x82") ||
                       (first.k == Nk::Pow && first.kid[0].k == Nk::Sym &&
                        first.kid[0].text == "\xE2\x88\x82");
        if (!partial) return false;
        if (n.kid.size() == 2) {
            out = n.kid[1];
        } else {
            out.k = Nk::Mul;
            out.kid.assign(n.kid.begin() + 1, n.kid.end());
        }
        return true;
    }

    Node makeDiv(Node a, Node b) {
        std::string na, nb;
        if (rawLetters(a, na) && rawLetters(b, nb) && startsWithD(na) && startsWithD(nb)) {
            if (na.compare(0, 3, "\xE2\x88\x82") == 0 &&
                nb.compare(0, 3, "\xE2\x88\x82") == 0) {
                Node stripped;
                if (stripLeadingPartial(a, stripped)) {
                    note = "stripped the \u2202/\u2202x operator; the PDE module applies it";
                    return stripped;
                }
            }
            int order = opOrder(na);
            if (order > 0) {
                Node op = mk(Nk::OpD);
                op.order = order;
                return op;
            }
        }
        return mk2(Nk::Div, std::move(a), std::move(b));
    }

    Node parseCommand() {
        std::string name = peek().s;
        ++i;
        if (name == "frac" || name == "dfrac" || name == "tfrac") {
            Node a = parseArg();
            Node b = parseArg();
            return makeDiv(std::move(a), std::move(b));
        }
        if (name == "sqrt") {
            bool indexed = false;
            Node idx;
            if (peek().k == Tk::LBracket) {
                ++i;
                idx = parseExpr();
                expect(Tk::RBracket, "']'");
                indexed = true;
            }
            Node a = parseArg();
            if (!indexed) {
                Node call = mk(Nk::Call, "sqrt");
                call.kid.push_back(std::move(a));
                return call;
            }
            return mk2(Nk::Pow, std::move(a), mk2(Nk::Div, mk(Nk::Num, "1"), std::move(idx)));
        }
        if (name == "pi") return mk(Nk::Sym, "pi");
        {
            static const char* kGreek[] = {
                "alpha", "beta", "gamma", "delta", "epsilon", "varepsilon",
                "zeta", "eta", "theta", "vartheta", "iota", "kappa", "lambda",
                "mu", "nu", "xi", "omicron", "rho", "varrho", "sigma",
                "varsigma", "tau", "upsilon", "phi", "varphi", "chi", "psi",
                "omega", "Gamma", "Delta", "Theta", "Lambda", "Xi", "Pi",
                "Sigma", "Upsilon", "Phi", "Psi", "Omega"};
            for (const char* g : kGreek) {
                if (name == g) {
                    std::string sym = name;
                    if (sym == "varepsilon") sym = "epsilon";
                    if (sym == "varphi") sym = "phi";
                    if (sym == "vartheta") sym = "theta";
                    if (sym == "varrho") sym = "rho";
                    if (sym == "varsigma") sym = "sigma";
                    return mk(Nk::Sym, sym);
                }
            }
        }
        if (name == "partial") return mk(Nk::Sym, "\xE2\x88\x82");
        if (name == "prime") return mk(Nk::Sym, "'");
        if (name == "int") throw Unsupported("malformed: \\int outside the integral form");
        if (name == "operatorname") {
            expect(Tk::LBrace, "'{' after \\operatorname");
            std::string fn;
            while (peek().k == Tk::Ident || peek().k == Tk::Num) {
                fn += peek().s;
                ++i;
            }
            expect(Tk::RBrace, "'}' after \\operatorname");
            if (fn.empty()) throw Unsupported("malformed: empty \\operatorname");
            Node call = mk(Nk::Call, mapFunc(fn));
            call.kid.push_back(parseFuncArg());
            return call;
        }
        if (isFunc(name)) {
            const std::string fn = mapFunc(name);
            if (peek().k == Tk::Caret) {
                ++i;
                Node power = parseArg();
                Node call = mk(Nk::Call, fn);
                call.kid.push_back(parseFuncArg());
                return mk2(Nk::Pow, std::move(call), std::move(power));
            }
            if (peek().k == Tk::Under) {
                ++i;
                Node base = parseArg();
                Node arg = parseFuncArg();
                if (fn != "ln") throw Unsupported("unsupported: subscript on \\" + name);
                Node top = mk(Nk::Call, "ln");
                top.kid.push_back(std::move(arg));
                Node bottom = mk(Nk::Call, "ln");
                bottom.kid.push_back(std::move(base));
                return mk2(Nk::Div, std::move(top), std::move(bottom));
            }
            Node call = mk(Nk::Call, fn);
            call.kid.push_back(parseFuncArg());
            return call;
        }
        static const char* kUnsupported[] = {
            "oint", "iint", "iiint", "sum", "prod", "lim", "limsup", "liminf",
            "nabla", "infty", "pm", "mp", "le", "leq", "ge", "geq", "ne", "neq",
            "approx", "equiv", "to", "rightarrow", "Rightarrow", "leftarrow",
            "mapsto", "in", "notin", "subset", "cup", "cap", "forall", "exists",
            "overline", "underline", "hat", "bar", "vec", "tilde", "dot",
            "ddot", "matrix", "begin", "end", "text", "textrm", "textbf",
            "mathbb", "mathcal", "mathfrak", "ldots", "cdots", "dots",
            "mid", "colon", "langle", "rangle", "lfloor", "rfloor", "lceil",
            "rceil", "bmod", "mod", "gcd", "max", "min", "sup", "inf", "det",
            "circ", "bullet", "star", "ast", "oplus", "otimes", "angle",
            "triangle", "degree", "deg",
        };
        for (const char* u : kUnsupported) {
            if (name == u) throw Unsupported("unsupported: \\" + name);
        }
        if (name == "cdot" || name == "times" || name == "div") {
            throw Unsupported("malformed: misplaced \\" + name);
        }
        throw Unsupported("unsupported: \\" + name);
    }
};

// ------------------------------------------------------------- top level ---
struct Converted {
    Node node;
    std::string note;
    std::string variable;
};

Converted convertSeq(std::vector<Tok> toks);

bool hasOpD(const Node& n) {
    if (n.k == Nk::OpD) return true;
    for (const Node& k : n.kid) {
        if (hasOpD(k)) return true;
    }
    return false;
}

Converted convertIntegral(const std::vector<Tok>& toks) {
    // toks[0] is \int and toks.back() is End.
    size_t n = toks.size() - 1;  // index of End
    size_t j = 1;
    if (j < n && (toks[j].k == Tk::Caret || toks[j].k == Tk::Under)) {
        throw Unsupported("unsupported: definite integral (bounds)");
    }
    if (n < 3 || toks[n - 2].k != Tk::Ident || toks[n - 2].s != "d" ||
        toks[n - 1].k != Tk::Ident) {
        throw Unsupported("unsupported: integral without a trailing dx");
    }
    std::string var = toks[n - 1].s;
    std::vector<Tok> inner(toks.begin() + 1, toks.begin() + static_cast<long>(n - 2));
    inner.push_back({Tk::End, ""});
    if (inner.size() < 2) throw Unsupported("malformed: empty integrand");
    Converted c = convertSeq(std::move(inner));
    c.variable = var;
    std::string note = "integral: integrand only, variable " + var;
    if (!c.note.empty()) note += "; " + c.note;
    c.note = note;
    return c;
}

Converted convertSeq(std::vector<Tok> toks) {
    // Every sequence must end with the End sentinel; slices built for '='
    // lose it, and without it the parser loops on the last token.
    if (toks.empty() || toks.back().k != Tk::End) toks.push_back({Tk::End, ""});
    Converted out;
    if (toks.size() >= 2 && toks[0].k == Tk::Cmd && toks[0].s == "int") {
        return convertIntegral(toks);
    }
    int depth = 0;
    size_t eq = static_cast<size_t>(-1);
    for (size_t k = 0; k + 1 < toks.size(); ++k) {
        const Tok& tk = toks[k];
        if (tk.k == Tk::LBrace || tk.k == Tk::LParen || tk.k == Tk::LBracket) ++depth;
        else if (tk.k == Tk::RBrace || tk.k == Tk::RParen || tk.k == Tk::RBracket) --depth;
        else if (tk.k == Tk::Eq && depth == 0) {
            if (eq != static_cast<size_t>(-1)) {
                throw Unsupported("unsupported: more than one '='");
            }
            eq = k;
        }
    }
    if (eq != static_cast<size_t>(-1)) {
        std::vector<Tok> lhs(toks.begin(), toks.begin() + static_cast<long>(eq));
        std::vector<Tok> rhs(toks.begin() + static_cast<long>(eq) + 1, toks.end());
        if (lhs.empty() || rhs.size() < 2) throw Unsupported("malformed: empty side of '='");
        Converted a = convertSeq(std::move(lhs));
        Converted b = convertSeq(std::move(rhs));
        out.node = mk2(Nk::Eq, std::move(a.node), std::move(b.node));
        out.note = a.note;
        if (!b.note.empty()) out.note += (out.note.empty() ? "" : "; ") + b.note;
        return out;
    }
    Parser p(toks);
    out.node = p.parseExpr();
    if (p.peek().k != Tk::End) throw Unsupported("malformed: trailing input");
    if (hasOpD(out.node)) {
        throw Unsupported("malformed: derivative operator without an operand");
    }
    out.note = p.note;
    return out;
}

}  // namespace

LatexConv latexToExpr(const std::string& latex) {
    LatexConv r;
    try {
        std::string text = normalize(latex);
        std::vector<Tok> toks = tokenize(text);
        Converted c = convertSeq(std::move(toks));
        r.expr = print(c.node);
        r.bare = printBare(c.node);
        r.note = c.note;
        r.variable = c.variable;
        if (r.variable.empty()) {
            // A prime or a differential names the independent variable.
            bool prime = r.expr.find('\'') != std::string::npos;
            if (prime) r.variable = "x";
        }
        r.ok = true;
    } catch (const Unsupported& e) {
        r.ok = false;
        r.error = e.what();
    } catch (const std::exception& e) {
        r.ok = false;
        r.error = std::string("malformed: ") + e.what();
    }
    return r;
}

}  // namespace ode
