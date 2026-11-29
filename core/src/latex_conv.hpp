// LaTeX (recognizer output) -> the project's expression syntax.
//
// The recognizer emits LaTeX; the solvers parse the project syntax documented
// in docs/expressions.md.  This converter is the single bridge between them and
// is deliberately strict: anything it cannot express faithfully becomes an
// error, never a silently different expression.
#ifndef INFINIT_LATEX_CONV_HPP
#define INFINIT_LATEX_CONV_HPP

#include <string>

namespace ode {

struct LatexConv {
    bool ok = false;
    std::string expr;      // project syntax, e.g. "(x+1)/(x-1)"
    std::string variable;  // independent variable when the input names one
    std::string note;      // what was dropped or reinterpreted
    std::string error;     // "unsupported: \oint" or "malformed: ..."
};

LatexConv latexToExpr(const std::string& latex);

}  // namespace ode

#endif  // INFINIT_LATEX_CONV_HPP
