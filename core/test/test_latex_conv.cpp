// LaTeX -> project-syntax converter.
//
// Each case checks the converted text exactly and, unless the case is marked
// unparseable, that the core parser accepts it.  A conversion that produces
// text the solver cannot read is a failure even when it looks right.
#include "foundation/presentation/latex_conv.hpp"

#include <iostream>
#include <string>
#include <vector>

#include "foundation/expression/expr.hpp"

using namespace ode;

static int failures = 0;

static void expect(const std::string& latex, const std::string& want,
                   const std::string& wantVar = "") {
    LatexConv r = latexToExpr(latex);
    bool ok = true;
    if (!r.ok) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  unexpected error: " << r.error << "\n";
    } else if (r.expr != want) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  got:  " << r.expr
                  << "\n  want: " << want << "\n";
    }
    if (ok && !wantVar.empty() && r.variable != wantVar) {
        ok = false;
        std::cout << "FAIL: " << latex << "\n  variable: " << r.variable
                  << " (want " << wantVar << ")\n";
    }
    if (ok) {
        try {
            parseODEExpr(r.expr, r.variable.empty() ? "x" : r.variable);
        } catch (const std::exception& e) {
            ok = false;
            std::cout << "FAIL: " << latex << "\n  converted to " << r.expr
                      << " which the parser rejects: " << e.what() << "\n";
        }
    }
    if (!ok) ++failures;
}

static void expectError(const std::string& latex, const std::string& needle) {
    LatexConv r = latexToExpr(latex);
    if (r.ok) {
        ++failures;
        std::cout << "FAIL: " << latex << "\n  expected an error containing '"
                  << needle << "', got " << r.expr << "\n";
    } else if (r.error.find(needle) == std::string::npos) {
        ++failures;
        std::cout << "FAIL: " << latex << "\n  error '" << r.error
                  << "' does not contain '" << needle << "'\n";
    }
}

static void expectNote(const std::string& latex, const std::string& want) {
    LatexConv r = latexToExpr(latex);
    if (!r.ok || r.expr != want) {
        ++failures;
        std::cout << "FAIL: " << latex << "\n  got: " << (r.ok ? r.expr : r.error)
                  << "\n  want: " << want << "\n";
        return;
    }
    if (r.note.empty()) {
        ++failures;
        std::cout << "FAIL: " << latex << "\n  expected a note, got none\n";
    }
}

int main() {
    // Display formatter: plain text to LaTeX, with no solving or
    // canonicalisation. The handwriting corpus labels an edited reading with
    // this, so "2+3" must stay "2 + 3" and not become "5".
    {
        struct Case { const char* text; const char* want; };
        const Case cases[] = {
            {"2+3", "2 + 3"},
            {"x^2+2", "x^{2} + 2"},
            {"sin(x)/x", "\\frac{\\sin\\left(x\\right)}{x}"},
        };
        for (const Case& c : cases) {
            const std::string got = toLatexText(c.text);
            if (got != c.want) {
                ++failures;
                std::cout << "FAIL: format " << c.text << "\n  got:  " << got
                          << "\n  want: " << c.want << "\n";
            }
        }
        if (!toLatexText("").empty()) {
            ++failures;
            std::cout << "FAIL: empty text must format to empty\n";
        }
    }
    // Fractions, roots, powers, grouping.
    expect("\\frac{x+1}{x-1}", "(x + 1)/(x - 1)");
    expect("\\dfrac{1}{2}", "(1)/(2)");
    expect("\\tfrac{3}{4}", "(3)/(4)");
    expect("\\frac{\\sin x}{x}", "(sin(x))/(x)");
    expect("\\sqrt{x}", "sqrt(x)");
    expect("\\sqrt{x^2+1}", "sqrt(x^2 + 1)");
    expect("\\sqrt[3]{x}", "x^((1)/(3))");
    expect("\\sqrt{\\frac{a}{b}}", "sqrt((a)/(b))");
    expect("x^{2}", "x^2");
    expect("x^{-1}", "x^(-1)");
    expect("(x+1)^2", "(x + 1)^2");
    expect("\\left( x+1 \\right)\\left( x-1 \\right)", "(x + 1)*(x - 1)");
    expect("\\left[ x+1 \\right]", "x + 1");

    // Multiplication.
    expect("2x + 3", "2*x + 3");
    expect("3.5 x", "3.5*x");
    expect("x \\cdot y", "x*y");
    expect("x \\times y", "x*y");
    expect("x \\div y", "(x)/(y)");
    expect("-x^2", "-x^2");
    expect("2\\pi r", "2*pi*r");

    // Functions.
    expect("\\sin x", "sin(x)");
    expect("\\sin x \\cos x", "sin(x)*cos(x)");
    expect("\\sin^2 x", "sin(x)^2");
    expect("\\sin(x+1)", "sin(x + 1)");
    expect("\\ln x", "ln(x)");
    expect("\\log x", "ln(x)");
    expect("\\log_{2} x", "(ln(x))/(ln(2))");
    expect("\\exp(-x)", "exp(-x)");
    expect("\\arctan x", "atan(x)");
    expect("\\operatorname{arsinh} x", "arsinh(x)");

    // Absolute value.
    expect("|x|", "abs(x)");
    expect("|x-1|+|x+1|", "abs(x - 1) + abs(x + 1)");
    expect("\\left| x \\right|", "abs(x)");

    // Constants and Greek variables.
    expect("\\pi", "pi");
    expect("e^{x}", "e^(x)");
    expect("\\alpha x", "alpha*x");
    expect("\\theta + 1", "theta + 1");
    expect("\\varepsilon", "epsilon");
    expect("\\varphi", "phi");

    // Derivatives and differentials.
    expect("y' = y", "y' = y");
    expect("y'' + y = 0", "y'' + y = 0");
    expect("y^{\\prime\\prime}", "y''");
    expect("\\frac{dy}{dx} = y", "dy/dx = y");
    expect("\\frac{d^2y}{dx^2} + y = 0", "d^2y/dx^2 + y = 0");
    expect("y = x y' + (y')^2", "y = x*y' + y'^2");
    expectNote("\\frac{d}{dx}(x^2+1)", "x^2 + 1");

    // Subscripts become part of the name, as the core allows.
    expect("x_{1}", "x_1");
    expect("x_{1} + x_{2}", "x_1 + x_2");

    // Integrals: integrand only, variable reported.
    expect("\\int x^2 \\, dx", "x^2", "x");
    expect("\\int \\sin x dx", "sin(x)", "x");
    expect("\\int f(t) dt", "f*t", "t");

    // Partial derivatives: the operator is stripped, the function kept.
    expectNote("\\frac{\\partial u}{\\partial x}", "u");
    expectNote("\\frac{\\partial^2 u}{\\partial x^2}", "u");

    // Unicode that recognizers emit.
    expect("π r²", "pi*r^2");
    expect("2 × 3", "2*3");
    expect("x − 1", "x - 1");

    // Unsupported constructs fail loudly with a named reason.
    expectError("\\oint", "unsupported: \\oint");
    expectError("\\sum_{i=1}^{n} i", "unsupported: \\sum");
    expectError("\\lim_{x \\to 0} x", "unsupported: \\lim");
    expectError("\\nabla f", "unsupported: \\nabla");
    expectError("\\text{cm}", "unsupported: \\text");
    expectError("\\int_{0}^{1} x dx", "unsupported: definite integral");
    expectError("\\int x", "unsupported: integral without");
    expectError("x = y = z", "more than one");
    expectError("\\frac{1}{", "malformed");
    expectError("2 \\pm 3", "unsupported: \\pm");
    expectError("x \\in R", "unsupported: \\in");

    {
        // A malformed run of nested groups used to overflow the parser stack
        // and take the whole process down.
        std::string deep;
        for (int i = 0; i < 4000; ++i) deep += "\\frac{";
        deep += "x";
        for (int i = 0; i < 4000; ++i) deep += "}{y}";
        LatexConv r = latexToExpr(deep);
        if (r.ok || r.error.find("nesting") == std::string::npos) {
            ++failures;
            std::cout << "FAIL: deeply nested \\frac was not refused with a "
                         "nesting message\n";
        }
        std::string shallow;
        for (int i = 0; i < 5; ++i) shallow += "\\frac{";
        shallow += "x";
        for (int i = 0; i < 5; ++i) shallow += "}{y}";
        LatexConv converted = latexToExpr(shallow);
        if (!converted.ok) {
            ++failures;
            std::cout << "FAIL: five nested \\frac no longer convert: "
                      << converted.error << "\n";
        }
    }
    if (failures) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "latex converter: all cases passed\n";
    return 0;
}
