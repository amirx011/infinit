// LaTeX document -> kind + parts + project syntax.
//
// The inputs here are the recognizer's real spellings, taken from the spike
// results for the committed samples (`scanner/tools/mfr_spike/`), not tidied
// LaTeX: spaces inside every group, `\operatorname* { l i m }`, `array` with a
// column specification, a trailing `\\` row.  Each case checks the kind, the
// fields the workbench consumes, and that every field is something the core
// parser accepts.  A field the solver cannot read is a failure even when the
// text looks right.
#include "foundation/presentation/latex_doc.hpp"

#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "foundation/expression/expr.hpp"

using namespace ode;

static int failures = 0;

static const std::string* findPart(const LatexDocument& doc,
                                   const std::string& name) {
    for (const auto& part : doc.parts) {
        if (part.first == name) return &part.second;
    }
    return nullptr;
}

static bool parses(const std::string& text) {
    try {
        parseODEExpr(text, "x");
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

static void expect(const std::string& latex, const std::string& kind,
                   const std::string& expression) {
    const LatexDocument doc = latexToDocument(latex);
    bool ok = true;
    if (!doc.ok) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  unexpected error: " << doc.error
                  << "\n";
    } else if (doc.kind != kind || doc.expression != expression) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  got kind \"" << doc.kind
                  << "\" expression \"" << doc.expression << "\""
                  << "\n  want kind \"" << kind << "\" expression \""
                  << expression << "\"\n";
    }
    if (ok && kind == "expression" && !parses(doc.expression)) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  converted to " << doc.expression
                  << " which the parser rejects\n";
    }
    if (!ok) ++failures;
}

static void expectParts(
    const std::string& latex, const std::string& kind,
    std::initializer_list<std::pair<const char*, const char*>> wanted) {
    const LatexDocument doc = latexToDocument(latex);
    bool ok = true;
    if (!doc.ok) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  unexpected error: " << doc.error
                  << "\n";
    } else if (doc.kind != kind) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  kind " << doc.kind << ", want "
                  << kind << "\n";
    } else if (doc.parts.size() != wanted.size()) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  " << doc.parts.size()
                  << " parts, want " << wanted.size() << "\n";
    } else {
        for (const auto& item : wanted) {
            const std::string* value = findPart(doc, item.first);
            if (value == nullptr) {
                ok = false;
                std::cout << "FAIL: " << latex << "\n  missing part "
                          << item.first << "\n";
                break;
            }
            if (*value != item.second) {
                ok = false;
                std::cout << "FAIL: " << latex << "\n  part " << item.first
                          << " = \"" << *value << "\", want \"" << item.second
                          << "\"\n";
                break;
            }
            // `matrix` is a row/cell list, not one expression.
            if (std::string(item.first) != "matrix" && !parses(*value)) {
                ok = false;
                std::cout << "FAIL: " << latex << "\n  part " << item.first
                          << " = \"" << *value
                          << "\" which the parser rejects\n";
                break;
            }
        }
    }
    if (ok && doc.kind == "system" && doc.lines.size() != wanted.size()) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  " << doc.lines.size()
                  << " lines, want " << wanted.size() << "\n";
    }
    if (!ok) ++failures;
}

static void expectError(const std::string& latex, const std::string& needle) {
    const LatexDocument doc = latexToDocument(latex);
    if (doc.ok) {
        ++failures;
        std::cout << "FAIL: " << latex << "\n  expected an error containing '"
                  << needle << "', got " << doc.expression << "\n";
    } else if (doc.error.find(needle) == std::string::npos) {
        ++failures;
        std::cout << "FAIL: " << latex << "\n  error '" << doc.error
                  << "' does not contain '" << needle << "'\n";
    }
}

int main() {
    // Plain expressions, in the recognizer's spacing.
    expect("3 x + 5 = 2 x - 7", "expression", "3x+5=2x-7");
    expect("x ^ { 2 } - 5 x + 6 = 0", "expression", "x^2-5x+6=0");
    expect("2 ^ { x \\, + \\, 1 } = 8", "expression", "2^(x+1)=8");
    expect("\\mathrm { x } + 1 = 2 \\, ( \\mathrm { x } - 3 )", "expression",
           "x+1=2(x-3)");
    expect("\\operatorname { s i n } ( 2 x ) = \\operatorname { c o s } x",
           "expression", "sin(2x)=cos(x)");
    expect("y ^ { ' } = y", "expression", "y'=y");
    expect("y ^ { \\prime } = y", "expression", "y'=y");

    // Definite integral, exactly as the model printed it.
    expectParts(
        "\\int _ { 0 } ^ { 1 } \\! x ^ { 2 } \\, d x", "integral",
        {{"integrand", "x^2"}, {"variable", "x"}, {"lower", "0"}, {"upper", "1"}});
    expect("\\int _ { 0 } ^ { 1 } \\! x ^ { 2 } \\, d x", "integral",
           "integral(x^2, x, 0, 1)");
    // Indefinite: no bounds, so no bound parts.
    expectParts("\\int x ^ { 2 } d x", "integral",
                {{"integrand", "x^2"}, {"variable", "x"}});
    expect("\\int x ^ { 2 } d x", "integral", "integral(x^2, x)");

    // Series with an infinite upper bound.
    expectParts("\\sum _ { n = 1 } ^ { \\infty } \\frac { 1 } { n ^ { 2 } }",
                "sum",
                {{"term", "1/(n^2)"}, {"index", "n"}, {"start", "1"},
                 {"end", "inf"}});
    expect("\\sum _ { n = 1 } ^ { \\infty } \\frac { 1 } { n ^ { 2 } }",
           "sum", "sum(1/(n^2), n=1, inf)");
    // A series without bounds keeps only its term.
    expectParts("\\sum \\frac { 1 } { n ^ { 2 } }", "sum",
                {{"term", "1/(n^2)"}});

    // Limit, including the `\operatorname*` spelling.
    expectParts(
        "\\operatorname* { l i m } _ { x \\to 0 } \\frac { \\operatorname { s i n } x } { x }",
        "limit", {{"expression", "sin(x)/x"}, {"variable", "x"},
                  {"point", "0"}});
    expect("\\operatorname* { l i m } _ { x \\to 0 } \\frac { \\operatorname { s i n } x } { x }",
           "limit", "lim(sin(x)/x, x->0)");
    expect("\\lim _ { x \\to \\infty } \\frac { 1 } { x }", "limit",
           "lim(1/x, x->inf)");

    // Matrices: the braced `array` the model emits, the bracketed variant, and
    // a plain environment.  All three must agree.
    const std::initializer_list<std::pair<const char*, const char*>> cells = {
        {"rows", "2"}, {"columns", "2"}, {"matrix", "1, 2; 3, 4"}};
    const char* arrayWrapped =
        "{ \\left[ \\begin{array} { l l } { 1 } & { 2 } \\\\ { 3 } & { 4 } \\\\ "
        "\\end{array} \\right] }";
    const char* arrayBracketed =
        "[ \\begin{array} { c c } { 1 } & { 2 } \\\\ { 3 } & { 4 } \\\\ "
        "\\end{array} ]";
    expectParts(arrayWrapped, "matrix", cells);
    expect(arrayWrapped, "matrix", "[[1,2],[3,4]]");
    expectParts(arrayBracketed, "matrix", cells);
    expect("\\begin{bmatrix} 1 & 2 \\\\ 3 & 4 \\end{bmatrix}", "matrix",
           "[[1,2],[3,4]]");
    // The recognizer writes a determinant as an operation on the environment.
    // It must keep the operation, not silently drop it and hand back a matrix.
    expectParts("\\det \\begin{pmatrix} 1 & 2 \\\\ 3 & 4 \\end{pmatrix}",
                "matrix",
                {{"rows", "2"},
                 {"columns", "2"},
                 {"matrix", "1, 2; 3, 4"},
                 {"operation", "det"}});
    expect("\\det \\begin{pmatrix} 1 & 2 \\\\ 3 & 4 \\end{pmatrix}", "matrix",
           "det([[1,2],[3,4]])");
    expect("\\det \\left( \\begin{pmatrix} 1 & 2 \\\\ 3 & 4 \\end{pmatrix} \\right)",
           "matrix", "det([[1,2],[3,4]])");

    // Font and text wrappers the recognizer emits on bold or small-caps
    // pages carry no mathematics: the reading is the wrapped content.
    expect("\\operatorname{ln} ( { \\bf 1 } )", "expression", "ln(1)");
    expect("\\textsc{ c o s } 0", "expression", "cos0");
    expect("\\mathbf{2} ^ { 3 }", "expression", "2^3");
    expect("x \\sp 2", "expression", "x^2");

    // Systems: the comma-separated spelling the model uses, and `cases`.
    expectParts("2 x + y = 5 , ~ x - y = 1", "system",
                {{"equation1", "2x+y=5"}, {"equation2", "x-y=1"}});
    expect("2 x + y = 5 , ~ x - y = 1", "system", "2x+y=5,x-y=1");
    expectParts(
        "\\begin{cases} 2 x + y = 5 \\\\ x - y = 1 \\end{cases}", "system",
        {{"equation1", "2x+y=5"}, {"equation2", "x-y=1"}});

    // The converter is strict: a field it cannot express fails the document.
    expectError("\\int x", "integral without");
    expectError("\\int _ { 0 } ^ { 1 } x", "integral without");
    expectError("\\lim x", "limit without a subscript");
    expectError("\\operatorname* { l i m } _ { x \\to 0 }", "empty limit body");
    expectError("\\begin{bmatrix} 1 & 2 \\\\ 3 & 4", "without \\end");
    expectError("A = \\begin{bmatrix} 1 \\end{bmatrix}",
                "expression around a matrix");
    expectError("\\begin{bmatrix} \\nabla \\end{bmatrix}",
                "unsupported: \\nabla");
    expectError("\\oint x d x", "unsupported: \\oint");
    expectError("2 \\pm 3", "unsupported: \\pm");
    expectError("", "empty input");

    if (failures) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "latex document converter: all cases passed\n";
    return 0;
}
