// LaTeX (recognizer output) -> document kind and project expression syntax.
//
// The ONNX recognizer emits LaTeX, not project syntax, and some of what it
// emits is a whole document: a matrix environment, a system of equations, a
// definite integral, a series, a limit.  `latexToExpr` deliberately refuses
// those (its contract is one expression the solver can read), so this module
// splits the document, converts each sub-expression through that same strict
// converter, and reports the fields the app's workbenches take.
//
// It never invents a value.  A sub-expression that `latexToExpr` cannot
// express fails the whole conversion, so a wrong reading is an error the UI
// can show, never a silently different expression.
#ifndef INFINIT_LATEX_DOC_HPP
#define INFINIT_LATEX_DOC_HPP

#include <string>
#include <utility>
#include <vector>

namespace ode {

struct LatexDocument {
    bool ok = false;
    // Project syntax.  Plain expressions are solver input; structured kinds use
    // the same pseudo-form the classical reader prints (`integral(x^2, x, 0,
    // 1)`, `sum(1/(n^2), n=1, inf)`, `[[1,2],[3,4]]`) because the app routes
    // them through `parts`, not through the parser.
    std::string expression;
    // Cleaned LaTeX, for the preview.
    std::string latex;
    // "expression", "matrix", "integral", "sum", "limit" or "system".
    std::string kind = "expression";
    // Named fields in the order the matching workbench expects them:
    //   integral: integrand, variable, lower, upper
    //   sum:      term, index, start, end
    //   limit:    expression, variable, point
    //   matrix:   rows, columns, matrix   (cells "a, b; c, d")
    //   system:   equation1, equation2, ...
    std::vector<std::pair<std::string, std::string>> parts;
    // One entry per equation for a system, one for every other kind.
    std::vector<std::string> lines;
    std::string variable;
    std::string note;
    std::string error;
};

LatexDocument latexToDocument(const std::string& latex);

}  // namespace ode

#endif  // INFINIT_LATEX_DOC_HPP
