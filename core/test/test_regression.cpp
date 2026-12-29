#include "odecore.h"
#include "foundation/expression/expr.hpp"
#include "analysis/calculus/calculus_apps.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static bool hasForm(const Result& r, const std::string& id) {
    return std::find(r.alsoForms.begin(), r.alsoForms.end(), id) !=
           r.alsoForms.end();
}

static Result solve(const std::string& input) { return solveODE(input); }

// True when every byte sequence in s is a well-formed UTF-8 character.
static bool validUtf8(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        int len = 0;
        if (c < 0x80) len = 1;
        else if ((c & 0xE0) == 0xC0) len = 2;
        else if ((c & 0xF0) == 0xE0) len = 3;
        else if ((c & 0xF8) == 0xF0) len = 4;
        else return false;
        if (i + static_cast<size_t>(len) > s.size()) return false;
        for (int k = 1; k < len; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        i += static_cast<size_t>(len);
    }
    return true;
}

int main() {
    {
        Result r = solve("y' = y");
        expect(r.ok, "y'=y solved");
        expect(r.typeId == "separable", "y'=y classified separable");
        expect(r.isExplicit, "y'=y explicit");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y'=y verified");
    }
    {
        Result r = solve("y' = y^2");
        expect(r.ok, "y'=y^2 solved");
        expect(r.typeId == "separable", "y'=y^2 classified as separable");
        expect(r.closedForm, "y'=y^2 closed form");
        const std::string ex = r.explicitY ? toPlain(r.explicitY) : std::string();
        expect(r.isExplicit &&
                   (ex.find("C - x") != std::string::npos ||
                    ex.find("-C - x") != std::string::npos),
               "y'=y^2 gives the explicit family 1/(C-x)");
    }
    {
        // Separable equations are classified as separable even when they are
        // also linear; the shorter method is the primary answer.
        Result r = solve("y' = 4*x*y/(x^2+1)");
        expect(r.ok, "separable linear equation solved");
        expect(r.typeId == "separable", "4xy/(x^2+1) classified separable");
        expect(r.isExplicit && r.explicitY &&
                   toPlain(r.explicitY).find("(x^2 + 1)^2") != std::string::npos,
               "4xy/(x^2+1) gives C(x^2+1)^2");
    }
    // Second-order non-homogeneous equations: undetermined coefficients.
    {
        Result r = solve("y'' - 3*y' + 2*y = exp(x)");
        expect(r.ok, "non-homogeneous exp forcing solved");
        expect(r.typeId == "linear_cc", "non-homogeneous exp forcing classified");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "non-homogeneous exp forcing verified");
        expect(r.solution && toPlain(r.solution).find("exp(x)") != std::string::npos,
               "non-homogeneous exp forcing keeps the exponential");
    }
    {
        Result r = solve("y'' - 3*y' + 2*y = x^2");
        expect(r.ok, "non-homogeneous polynomial forcing solved");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "non-homogeneous polynomial forcing verified");
    }
    {
        Result r = solve("y'' + y = cos(x)");
        expect(r.ok, "resonant cosine forcing solved");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "resonant cosine forcing verified");
        expect(r.solution && toPlain(r.solution).find("x") != std::string::npos,
               "resonant cosine forcing gains a factor x");
    }
    {
        Result r = solve("y'' - y = exp(2*x) + x");
        expect(r.ok, "sum of forcing terms solved");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "sum of forcing terms verified");
    }
    {
        Result r = solve("y'' + 2*y' + y = exp(-x)");
        expect(r.ok, "repeated-root exponential forcing solved");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "repeated-root exponential forcing verified");
    }
    {
        Result r = solve("y'' + y = x*cos(x)");
        expect(r.ok, "polynomial-times-cosine forcing solved");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "polynomial-times-cosine forcing verified");
    }
    {
        Result r = solve("y' = 1 + y^2");
        expect(r.ok, "y'=1+y^2 solved");
        expect(r.isExplicit, "y'=1+y^2 explicit");
        expect(r.explicitY && toPlain(r.explicitY).find("tan") != std::string::npos,
               "y'=1+y^2 gives tan");
    }
    {
        Result r = solve("y' = (x+y)^2");
        expect(r.ok, "y'=(x+y)^2 solved");
        expect(r.typeId == "linear_sub", "y'=(x+y)^2 linear substitution");
        expect(r.isExplicit, "y'=(x+y)^2 explicit");
    }
    {
        Result r = solve("2*y + x*y' = 0");
        expect(r.ok, "2y+xy'=0 solved");
        expect(r.typeId == "separable", "2y+xy'=0 separable");
    }
    {
        Result r = solve("(2x+y) + (x+2y)*y' = 0");
        expect(r.ok, "(2x+y)+(x+2y)y'=0 solved");
        expect(r.typeId == "exact", "(2x+y)+(x+2y)y'=0 exact");
        expect(r.checks.size() == 1 && r.checks[0].ok, "exact equation verified");
    }
    {
        Result r = solve("(2*x*y+3) + (x^2-1)*y' = 0");
        expect(r.ok, "exact with polynomial coefficients solved");
        expect(r.typeId == "exact", "exact equation prefers the potential function");
    }
    {
        Result r = solve("y' = 1/(x^2-x+1)");
        expect(r.ok, "quadratic reciprocal integrated");
        expect(r.closedForm, "quadratic reciprocal is closed form");
        expect(r.solution && toPlain(r.solution).find("sqrt(3)") != std::string::npos,
               "quadratic reciprocal uses sqrt(3)");
    }
    {
        Ex x = Sym("x");
        expect(toPretty(Mul(Num(2), Pow(x, Num(-1)))) == "2/x",
               "printer renders 2/x");
        expect(toPretty(Mul(Num(-1), Pow(x, Num(-1)))) == "\u22121/x",
               "printer renders -1/x");
        expect(toPlain(Mul(Num(Rational(1, 2)), Pow(x, Num(-1)))) == "1/(2*x)",
               "printer folds rational coefficient into denominator");
        Result r = solve("y' = y**2");
        expect(r.ok, "double-star power accepted");
    }
    {
        Result r = solve("(x+y)dx + (x+2y)dy = 0");
        expect(r.ok, "differential form solved");
        expect(r.typeId == "exact", "differential form exact");
    }
    {
        Result r = solve("y'' - 3y' + 2y = 0");
        expect(r.ok, "constant-coefficient order 2 solved");
        expect(r.order == 2, "constant-coefficient order is 2");
        expect(r.checks.size() == 1 && r.checks[0].ok, "order-2 solution verified");
    }
    {
        Result r = solve("y'' + y = 0");
        expect(r.ok, "y''+y=0 solved");
        expect(r.typeId == "linear_cc", "y''+y=0 constant coefficients");
    }
    {
        Result r = solve("y'' = 6x");
        expect(r.ok, "y''=6x solved");
        expect(r.typeId == "direct_integration", "y''=6x direct integration");
    }
    {
        // y occurs only inside the derivative and the right side is a
        // symbolic constant.  The dependent variable used to be detected as
        // c, so the missing-y reduction reduced nothing and recursed until the
        // stack overflowed.
        Result r = solve("y'' = c");
        expect(r.ok, "y''=c solved");
        expect(r.typeId == "direct_integration", "y''=c direct integration");
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(sol.find("c*x^2") != std::string::npos, "y''=c integrates the constant");
        expect(sol.find("C2") != std::string::npos, "y''=c has the second constant");
    }
    {
        // The dependent variable is z, not the default y.
        Result r = solve("z'' = 1");
        expect(r.ok, "z''=1 solved");
        expect(r.typeId == "direct_integration", "z''=1 direct integration");
    }
    {
        Result r = solve("y = x*y' + (y')^2");
        expect(r.ok, "Clairaut solved");
        expect(r.typeId == "clairaut", "Clairaut classified");
        expect(r.singular.size() == 1, "Clairaut singular solution present");
        expect(r.singular.size() == 1 &&
                   toPlain(r.singular[0]).find("1/4") != std::string::npos,
               "Clairaut envelope is y = -x^2/4");
    }
    {
        Result r = solve("y = 2*x*y' + (y')^2");
        expect(r.ok, "Lagrange solved");
        expect(r.typeId == "lagrange", "Lagrange classified");
        expect(r.paramX && r.paramY, "Lagrange parametric solution present");
    }
    {
        Result r = solve("y' = y^2 - 2/x^2");
        expect(r.ok, "Riccati with particular solution solved");
        expect(r.typeId == "riccati", "Riccati classified");
        expect(r.checks.size() == 1 && r.checks[0].ok, "Riccati solution verified");
    }
    {
        Result r = solve("y = x*y' + y'*ln(y')");
        expect(r.ok, "transcendental Clairaut solved");
        expect(r.typeId == "clairaut", "transcendental Clairaut classified");
        expect(r.paramX && r.paramY, "Clairaut envelope is parametric");
        expect(r.paramSingular, "Clairaut parametric envelope marked as singular");
    }
    {
        Result r = solve("y = x*y' + y'*sin(y')");
        expect(r.ok, "sine Clairaut solved");
        expect(r.typeId == "clairaut", "sine Clairaut classified");
        expect(r.paramSingular, "sine Clairaut parametric envelope flagged");
    }
    {
        Result r = solve("y = x*(y')^2 + (y')^3");
        expect(r.ok, "Lagrange with two singular branches solved");
        expect(r.typeId == "lagrange", "Lagrange classified");
        expect(r.paramX && r.paramY, "Lagrange general solution is parametric");
        expect(r.singular.size() == 2, "Lagrange p-g=0 branches found");
        expect(r.paramX && toPlain(r.paramX).find("C") != std::string::npos &&
               toPlain(r.paramX).find("Integral") == std::string::npos,
               "Lagrange parametric solution is simplified");
    }
    {
        Result r = solve("y = xy' + y'sin y'");
        expect(r.ok, "natural notation Clairaut solved");
        expect(r.typeId == "clairaut", "natural notation Clairaut classified");
    }
    {
        Result r = solve("y = xy' + y'ln y'");
        expect(r.ok, "natural logarithm Clairaut solved");
        expect(r.typeId == "clairaut", "natural logarithm Clairaut classified");
    }
    {
        Result r = solve("y = xy'^2 + y'^3");
        expect(r.ok, "natural notation Lagrange solved");
        expect(r.typeId == "lagrange", "natural notation Lagrange classified");
    }
    {
        Result r = solve("y' = 1+x^2-2xy+y^2");
        expect(r.ok, "natural notation Riccati solved");
        expect(r.typeId == "riccati", "natural notation Riccati classified");
        expect(r.isExplicit, "natural notation Riccati explicit");
    }
    {
        OdeOptions o;
        o.particular = "sin(x)";
        Result r = solveODE("2y'cosx = 2cos^2x - ysinx + y^2", o);
        expect(r.ok, "trigonometric Riccati solved");
        expect(r.typeId == "riccati", "trigonometric Riccati classified");
        expect(r.solution && toPlain(r.solution).find("sin(x)") != std::string::npos,
               "trigonometric Riccati uses y1 = sin(x)");
        expect(!r.closedForm, "trigonometric Riccati reports an exact quadrature");
    }
    {
        Result r = solveWronskian({"sin(x)", "cos(x)"});
        expect(r.ok, "Wronskian computed");
        expect(r.wronskian && toPlain(r.wronskian) == "-1", "W(sin,cos) = -1");
        expect(r.independent, "sin/cos independent");
    }
    {
        Result r = solveWronskian({"x", "2x"});
        expect(r.ok, "dependent Wronskian computed");
        expect(r.wronskian && r.wronskian->isZero(), "W(x,2x) = 0");
        expect(!r.independent, "x,2x dependent");
    }
    {
        Result r = solveEnvelope("y = c*x + c^2");
        expect(r.ok, "line family envelope");
        expect(r.envelope.size() == 1, "line family has one envelope");
    }
    {
        // y = c x + 1/c is not polynomial in c; clearing the denominator must
        // still eliminate the parameter and give the envelope y^2 = 4x.
        Result r = solveEnvelope("y = c*x + 1/c");
        expect(r.ok, "reciprocal-parameter family analysed");
        expect(r.envelope.size() == 1, "reciprocal-parameter family has one envelope");
        if (!r.envelope.empty()) {
            Ex at = simplify(substitute(substitute(r.envelope[0], "x", Num(1)),
                                        "y", Num(2)));
            expect(at->isZero(), "envelope of y = cx + 1/c passes through (1, 2)");
        }
    }
    {
        Result r = solveEnvelope("x^2 + y^2 = c^2");
        expect(r.ok, "concentric circles analysed");
        expect(r.envelope.empty(), "concentric circles have no envelope");
        expect(!r.warnings.empty(), "no-envelope case warns");
    }
    {
        Result r = solveEnvelope("x^2 + y^2 = c^2", "c", true);
        expect(r.ok, "orthogonal trajectories requested");
        expect(r.orthogonal != nullptr, "orthogonal trajectories computed");
        expect(r.orthogonal && toPlain(r.orthogonal).find("x") != std::string::npos,
               "orthogonal trajectories involve x");
    }
    {
        Result r = solveEnvelope("y = c*x", "c", true);
        expect(r.ok, "line family with orthogonal trajectories");
        expect(r.orthogonal != nullptr, "orthogonal circles computed for line family");
    }
    {
        Result r = solveOrthogonal("x^2 + y^2 = c^2");
        expect(r.ok, "dedicated orthogonal solver: circles");
        expect(r.typeId == "orthogonal", "dedicated orthogonal solver reports its own type");
        expect(r.orthogonal != nullptr, "circles produce orthogonal lines");
        expect(r.orthogonal && toPlain(r.orthogonal) == "C*x",
               "orthogonal trajectories of circles are y = Cx, got " +
                   (r.orthogonal ? toPlain(r.orthogonal) : std::string("<null>")));
        expect(r.closedForm, "orthogonal lines are a closed form");
        expect(!r.steps.empty(), "orthogonal solver emits derivation steps");
        expect(r.orthogonalSlope != nullptr,
               "orthogonal solver exposes the solved slope for plotting");
        expect(!r.familyBranches.empty(),
               "orthogonal solver exposes the original family for plotting");
        bool hasElimination = false, hasFamilyOde = false, hasOrthogonalOde = false;
        for (const auto& step : r.steps) {
            if (step.titleKey == "ode.t.eliminate_c") {
                hasElimination = true;
                hasFamilyOde = true;
            }
            if (step.titleKey == "ode.t.orthogonal_eq") hasOrthogonalOde = true;
        }
        expect(hasElimination, "orthogonal steps show the c-elimination");
        expect(hasFamilyOde, "orthogonal steps show the family ODE");
        expect(hasOrthogonalOde, "orthogonal steps show the orthogonal ODE");
        expect(!r.steps.empty() && r.steps.back().titleKey == "ode.t.orthogonal_family",
               "orthogonal derivation ends with exactly one family answer step");
        for (const auto& step : r.steps)
            expect(step.title.empty(),
                   "orthogonal steps carry keys, not raw titles");
    }
    {
        Result r = solveOrthogonal("y = c*x");
        expect(r.ok, "dedicated orthogonal solver: lines");
        expect(r.orthogonal != nullptr, "lines produce orthogonal circles");
        expect(r.orthogonal &&
                   toPlain(r.orthogonal) == "x^2 + y^2",
               "orthogonal trajectories of lines are circles, got " +
                   (r.orthogonal ? toPlain(r.orthogonal) : std::string("<null>")));
        expect(!r.orthogonalExplicit, "orthogonal circles are implicit");
    }
    {
        Result r = solveOrthogonal("y = c/x");
        expect(r.ok, "dedicated orthogonal solver: hyperbolas");
        expect(r.orthogonal != nullptr, "hyperbolas produce orthogonal hyperbolas");
        expect(r.orthogonal &&
                   toPlain(r.orthogonal) == "y^2 - x^2",
               "orthogonal trajectories of y = c/x, got " +
                   (r.orthogonal ? toPlain(r.orthogonal) : std::string("<null>")));
    }
    {
        Result r = solveOrthogonal("x = c");
        expect(r.ok, "dedicated orthogonal solver: vertical family");
        expect(r.orthogonal && toPlain(r.orthogonal) == "y",
               "vertical family produces horizontal trajectories");
        expect(r.orthogonalSlope && r.orthogonalSlope->isZero(),
               "horizontal trajectories expose slope 0 for the plot");
    }
    {
        Result r = solveOrthogonal("y = c");
        expect(r.ok, "dedicated orthogonal solver: horizontal family");
        expect(r.orthogonal && toPlain(r.orthogonal) == "x",
               "horizontal family produces vertical trajectories");
    }
    {
        // The family is quadratic in c, so the numeric root solver cannot be
        // used; the symbolic branch substitution has to eliminate c instead.
        Result r = solveOrthogonal("(y-c)^2 = x");
        expect(r.ok, "dedicated orthogonal solver: nonlinear parameter");
        expect(r.orthogonal != nullptr, "nonlinear-in-c family produces trajectories");
        expect(!r.warnings.empty(), "nonlinear-in-c family warns about the branch choice");
    }
    {
        Result r = solveOblique("y = c", "c", 45.0);
        expect(r.ok, "dedicated oblique solver: horizontal family");
        expect(r.typeId == "oblique", "oblique solver reports its own type");
        expect(r.trajectory != nullptr, "horizontal family produces oblique lines");
        expect(r.trajectory && toPlain(r.trajectory) == "C + x",
               "45-degree oblique trajectories of y = c are y = x + C, got " +
                   (r.trajectory ? toPlain(r.trajectory) : std::string("<null>")));
        expect(r.trajectoryExplicit, "oblique lines are explicit");
        expect(r.trajectorySlope && toPlain(r.trajectorySlope) == "1",
               "oblique slope is tan(45) = 1");
        expect(!r.steps.empty() && r.steps.back().titleKey == "ode.t.oblique_family",
               "oblique derivation ends with exactly one family answer step");
    }
    {
        Result r = solveOblique("x = c", "c", 45.0);
        expect(r.ok, "dedicated oblique solver: vertical family");
        expect(r.trajectory && toPlain(r.trajectory) == "C + x",
               "45-degree oblique trajectories of x = c are y = x + C");
        expect(r.trajectorySlope && toPlain(r.trajectorySlope) == "1",
               "vertical family exposes the cotangent slope");
    }
    {
        Result r = solveOblique("x^2 + y^2 = c^2", "c", 45.0);
        expect(r.ok, "dedicated oblique solver: circles at 45 degrees");
        expect(r.trajectory != nullptr, "circles produce oblique spirals");
        expect(r.closedForm, "oblique spirals have an implicit closed form");
        bool hasObliqueOde = false;
        for (const auto& step : r.steps)
            if (step.titleKey == "ode.t.oblique_eq") hasObliqueOde = true;
        expect(hasObliqueOde, "oblique steps show the oblique ODE");
        expect(!r.steps.empty() && r.steps.back().titleKey == "ode.t.oblique_family",
               "oblique circle derivation has one final answer");
        for (const auto& step : r.steps)
            expect(step.title.empty(), "oblique steps carry keys, not raw titles");
    }
    {
        Result r = solveOblique("x^2 + y^2 = c^2", "c", 90.0);
        expect(r.ok, "oblique solver at 90 degrees");
        expect(r.trajectory && toPlain(r.trajectory) == "C*x",
               "90-degree oblique trajectories reduce to the orthogonal family");
        expect(r.trajectoryAngle == 90.0, "right-angle request is normalised to 90");
        expect(r.orthogonal != nullptr,
               "right-angle oblique request also fills the orthogonal fields");
    }

    {
        Result r = solve("x*y*y' - y^2 + x^2*e^(y/x) = 0");
        expect(r.ok, "homogeneous equation with exp(y/x) solved");
        expect(r.typeId == "homogeneous", "homogeneous exp(y/x) classified");
        expect(r.closedForm, "homogeneous exp(y/x) has closed form");
    }
    {
        Result r = solve("(x*y^2 + 2*x*e^y - 1) + (x^2*y + x^2*e^y)*y' = 0");
        expect(r.ok, "exact equation with exponential coefficients solved");
        expect(r.typeId == "exact", "exponential-coefficient equation exact");
        expect(r.solution && toPlain(r.solution).find("Integral") == std::string::npos,
               "exact exponential potential has no leftover integral");
    }
    {
        Result r = solve("(x*y^2 + 2*x*e^y - 1)dx + (x^2*y + x^2*e^y)dy = 0");
        expect(r.ok, "differential form with exponentials solved");
        expect(r.typeId == "exact", "differential exponential form exact");
    }
    {
        Result r = solve("x*(2*x+y) + x*(x+2*y)*y' = 0");
        expect(r.ok, "scaled exact equation solved");
        // The homogeneous path also catches this scaled equation; its implicit
        // answer -1/2 ln|x^2 + xy + y^2| = C is the same potential.
        expect(r.typeId == "exact" || r.typeId == "integrating_factor" ||
                   r.typeId == "homogeneous",
               "scaled equation recognized after cancelling x");
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(sol.find("x^2 + y^2 + x*y") != std::string::npos ||
                   sol.find("y^2/x^2") != std::string::npos,
               "scaled equation has the potential x^2 + y^2 + x*y (or equivalent)");
    }
    {
        Result r = solve("y' = exp(x+y)");
        expect(r.ok, "separable exponential equation solved");
        expect(r.typeId == "separable", "exp(x+y) detected as separable");
        expect(r.closedForm, "exp(x+y) closed form");
    }
    {
        Result r = solve("(x^2+y^2)dx - 2*x*y dy = 0");
        expect(r.ok, "differential form falling back to the explicit path");
        expect(r.solution != nullptr, "differential form fallback produced a solution");
    }
    {
        Result r = solve("(2*x*y+y)dx + (x^2+x)dy = 0");
        expect(r.ok, "exactness test survives coefficient distribution");
        expect(r.typeId == "exact", "distributed exact equation classified exact");
    }
    {
        Result r = solve("x*y' = y + sqrt(x^2+y^2)");
        expect(r.ok, "homogeneous equation with a radical");
        expect(r.typeId == "homogeneous", "radical equation classified homogeneous");
    }
    {
        Result r = solve("y' + y = x*sqrt(y)");
        expect(r.ok, "Bernoulli equation with a fractional exponent");
        expect(r.typeId == "bernoulli", "fractional Bernoulli classified");
    }
    {
        Result r = solve("y' = exp(-x^2)");
        expect(r.ok, "Gaussian quadrature solved with erf");
        expect(r.closedForm, "erf solution is closed form");
        expect(r.checks.size() == 1 && r.checks[0].ok, "erf solution verified numerically");
    }
    {
        Result r = solve("dy/dx = x + y");
        expect(r.ok, "dy/dx notation accepted");
        expect(r.typeId == "linear", "dy/dx equation classified linear");
    }
    // Catalogue order: the first matching family owns the label and every
    // other family the equation belongs to is reported in also_forms.
    {
        Result r = solve("y' = y");
        expect(r.typeId == "separable", "catalogue: separable outranks linear");
        expect(hasForm(r, "linear"), "catalogue: y'=y also reported as linear");
    }
    {
        Result r = solve("(2*y-3*x)dx + x dy = 0");
        expect(r.typeId == "linear",
               "catalogue: differential form follows the same order as y' input");
        expect(hasForm(r, "homogeneous"),
               "catalogue: shifted linear form also reported as homogeneous");
    }
    {
        Result r = solve("(2*x+y) + (x+2*y)*y' = 0");
        expect(r.typeId == "exact", "catalogue: exact outranks homogeneous");
        expect(hasForm(r, "homogeneous"),
               "catalogue: exact equation also reported as homogeneous");
    }
    {
        Result r = solve("y' = y^2");
        expect(hasForm(r, "bernoulli") && hasForm(r, "riccati"),
               "catalogue: y'=y^2 reports Bernoulli and Riccati as alternatives");
    }
    {
        Result r = solve("y' = y/x + y^2");
        expect(r.typeId == "bernoulli", "catalogue: Bernoulli outranks Riccati");
        expect(hasForm(r, "riccati"),
               "catalogue: Bernoulli equation also reported as Riccati");
    }
    {
        Result r = solve("y' = 1 + x^2 - 2*x*y + y^2");
        expect(r.typeId == "riccati", "catalogue: Riccati outranks linear substitution");
        expect(hasForm(r, "linear_sub"),
               "catalogue: Riccati equation also reported as linear substitution");
    }
    {
        Result r = solve("y' = exp(-x^2)");
        expect(r.alsoForms.empty(),
               "catalogue: pure quadrature reports no alternative families");
    }
    {
        Result r = solve("d^2y/dx^2 = 6*x");
        expect(r.ok, "d^2y/dx^2 notation accepted");
        expect(r.typeId == "direct_integration", "second derivative notation classified");
    }
    {
        Result r = integrateExpression("2*x*cos(x^2)", "x");
        expect(r.ok, "substitution integral solved");
        expect(r.method == "substitution", "substitution detected");
        expect(r.checks.size() == 1 && r.checks[0].ok, "substitution result verified");
    }
    {
        Result r = integrateExpression("x*exp(x)", "x");
        expect(r.ok, "by-parts integral solved");
        expect(r.method == "parts", "by-parts detected");
        expect(r.checks.size() == 1 && r.checks[0].ok, "by-parts result verified");
    }
    {
        Result r = integrateExpression("exp(x)*sin(x)", "x");
        expect(r.ok, "cyclic by-parts integral solved");
        expect(r.closedForm, "cyclic by-parts integral is closed form");
        expect(r.checks.size() == 1 && r.checks[0].ok, "cyclic integral verified");
    }
    {
        Result r = derivativeExpression("x^3", "x", 2);
        expect(r.ok, "second derivative computed");
        expect(r.order == 2, "derivative order is 2");
        expect(r.solution && toPlain(r.solution) == "6*x", "second derivative of x^3 is 6x");
    }
    {
        // A nested quotient differentiates into a tree that grows by an order of
        // magnitude per step; the seventh derivative is a megabyte of text.  The
        // workbench must refuse instead of spending minutes on it.
        const std::string nested =
            "((sinh(((1/2))/((((1/3))^2 + 1))) + (asin(sin(-1))*(x + 0))))/"
            "(((cos(((x)/(((x)^2 + 3))*exp(3))))^2 + 3))";
        Result ok = derivativeExpression(nested, "x", 2);
        expect(ok.ok, "a nested quotient still differentiates twice");
        Result huge = derivativeExpression(nested, "x", 8);
        expect(!huge.ok, "a derivative past the size limit is refused");
        expect(huge.errorCode == "too_complex",
               "the oversized derivative reports too_complex");
        Result plain = derivativeExpression("x^5 + sin(x)*exp(x)", "x", 5);
        expect(plain.ok, "an ordinary fifth derivative is still computed");
    }
    {
        Result r;
        Ex F = Add(Deriv(Sym("y"), "x", 1), Mul(Num(-1), Sym("y")));
        verifyExplicit(r, F, parseExpr("exp(x)"), "x", "y", true);
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "verification accepts exp(x) for y' = y");
        Result bad;
        verifyExplicit(bad, F, parseExpr("x^2"), "x", "y", true);
        expect(bad.checks.size() == 1 && !bad.checks[0].ok,
               "verification rejects x^2 for y' = y");
    }
    {
        Result r = solveEnvelope("(x-c)^2+y^2=1");
        expect(r.ok, "horizontal envelope computed");
        expect(r.envelope.size() == 1, "one envelope curve for a horizontal envelope");
        expect(r.envelope.size() == 1 && r.envelope[0] &&
                   toPlain(r.envelope[0]).find("y^2 - 1") != std::string::npos,
               "horizontal envelope is y^2 = 1");
    }
    {
        Result r = solveWronskian({"1e-9*x", "1"});
        expect(r.ok && r.independent, "tiny Wronskian is not treated as a proof of dependence");
        expect(!r.warnings.empty(), "numerically tiny Wronskian produces a warning");
    }
    {
        Result r = solve("(y')^2 = 1");
        expect(r.ok, "quadratic-in-y' equation solved");
        expect(!r.warnings.empty(), "a single returned branch is disclosed");
    }

    // Step-by-step contract: one real mathematical action per step. These
    // counts guard against reintroducing padded or duplicated setup steps.
    {
        Result r = solve("y' + y = x");
        expect(r.ok && r.steps.size() == 3, "linear equation emits 3 steps");
        for (const auto& step : r.steps)
            expect(step.title.find("Solve for y") == std::string::npos,
                   "linear steps do not include a separate solve-for-y' step");
    }
    {
        Result r = solve("(2*x+y) + (x+2*y)*y' = 0");
        expect(r.ok && r.steps.size() == 3, "exact equation emits 3 steps");
        expect(r.steps.size() >= 1 && !r.steps[0].titleKey.empty() &&
                   r.steps[0].math && toPlain(r.steps[0].math) == "1",
               "exactness step carries a key and the shared partial derivative");
    }
    {
        Result r = solve("(2*y^2+3*x)dx + 2*x*y dy = 0");
        expect(r.ok && r.steps.size() == 5, "integrating-factor equation emits 5 steps");
    }
    {
        Result r = solve("y'' - 3*y' + 2*y = 0");
        expect(r.ok && r.steps.size() == 3, "homogeneous second-order equation emits 3 steps");
    }
    {
        Result r = solve("y'' + y = cos(x)");
        // The undetermined-coefficient path now shows the ansatz, the
        // coefficient system, its solution and the particular solution.
        expect(r.ok && r.steps.size() == 8,
               "non-homogeneous second-order equation emits 8 steps");
        bool sawSystem = false, sawValues = false;
        for (const auto& s : r.steps) {
            if (s.titleKey == "step.title.write_the_system" && s.math &&
                toPlain(s.math).find("A1") != std::string::npos)
                sawSystem = true;
            if (s.titleKey == "ode.t.solve_coefficients" && s.math) {
                const std::string values = toPlain(s.math);
                sawValues = values.find("A1 = 0") != std::string::npos &&
                            values.find("A2 = 1/2") != std::string::npos;
            }
        }
        expect(sawSystem, "the coefficient system is shown as equations");
        expect(sawValues, "the coefficient values are shown");
    }
    {
        Result r = solveWronskian({"x", "x^2", "x^3"}, "x", "en");
        expect(r.ok && r.steps.size() == 4, "Wronskian emits 4 steps");
    }
    {
        Result r = solveEnvelope("y = c*x + c^2", "c", false, "x", "y", "en");
        expect(r.ok && r.steps.size() == 3, "envelope emits 3 steps");
    }

    // ------------------------------------------------ higher-order reductions
    // Missing dependent variable: y' = p, then integrate p once more.
    {
        Result r = solve("y'' = 6*x");
        expect(r.ok, "y''=6x solved through the missing-y path");
        expect(r.typeId == "direct_integration", "y''=6x keeps direct integration");
        expect(r.order == 2, "y''=6x reports order 2");
        expect(r.isExplicit && r.explicitY &&
                   toPlain(r.explicitY) == "C2 + x^3 + C*x",
               "y''=6x answer is x^3 + Cx + C2");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=6x verified");
    }
    {
        // A missing y is not a reason to reduce the order: constant
        // coefficients with a forcing term take the direct method.
        Result r = solve("y'' + y' = x");
        expect(r.ok && r.typeId == "linear_cc",
               "y''+y'=x uses the constant-coefficient path");
        expect(r.method == "undetermined_coefficients",
               "y''+y'=x uses undetermined coefficients");
    }
    {
        Result r = solve("y'' + y' = sec(x)");
        expect(r.ok && r.typeId == "linear_cc",
               "y''+y'=sec(x) uses the constant-coefficient path");
        expect(r.method == "variation_of_parameters",
               "y''+y'=sec(x) uses variation of parameters");
    }
    {
        // Variable coefficients: neither direct constant-coefficient method
        // applies, so no hint may be emitted.
        Result r = solve("x*y'' + y' = x");
        expect(r.ok, "x*y''+y'=x solved by reduction");
        expect(std::find(r.warnings.begin(), r.warnings.end(),
                         "ode.w.alt_undetermined") == r.warnings.end() &&
                   std::find(r.warnings.begin(), r.warnings.end(),
                             "ode.w.alt_variation") == r.warnings.end(),
               "variable-coefficient reduction gets no constant-coefficient hint");
    }
    {
        Result r = solve("y'' = y'^2");
        expect(r.ok, "y''=y'^2 solved");
        expect(r.typeId == "reduction_missing_y", "y''=y'^2 classified as missing y");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=y'^2 verified");
    }
    {
        Result r = solve("y'' = y'^3");
        expect(r.ok, "y''=y'^3 solved (negative-power isolation)");
        expect(r.isExplicit, "y''=y'^3 explicit");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=y'^3 verified");
    }
    {
        Result r = solve("y'' = 1/y'");
        expect(r.ok, "y''=1/y' solved");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=1/y' verified");
    }
    {
        Result r = solve("y'' = exp(y')");
        expect(r.ok, "y''=exp(y') solved");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=exp(y') verified");
    }
    {
        Result r = solve("y'' = exp(-y')");
        expect(r.ok, "y''=exp(-y') solved");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=exp(-y') verified");
    }
    {
        Result r = solve("y''' = y''");
        expect(r.ok, "y'''=y'' solved");
        expect(r.order == 3, "y'''=y'' reports order 3");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y'''=y'' verified");
    }
    // Missing independent variable: y' = p(y), y'' = p·dp/dy.
    {
        Result r = solve("y'' = y*y'");
        expect(r.ok, "y''=y*y' solved");
        expect(r.typeId == "reduction_missing_x", "y''=y*y' classified as missing x");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=y*y' verified");
    }
    {
        Result r = solve("y'' + y*y' = 0");
        expect(r.ok, "y''+y*y'=0 solved");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "y''+y*y'=0 real branch verified");
    }
    {
        Result r = solve("y'' = y^2");
        expect(r.ok, "y''=y^2 reduced");
        expect(r.typeId == "reduction_missing_x", "y''=y^2 classified as missing x");
        expect(!r.isExplicit, "y''=y^2 stays implicit (no elementary y(x))");
        expect(r.checks.size() == 1 && r.checks[0].ok, "y''=y^2 implicit relation verified");
    }
    {
        Result r = solve("y'' = y'^2 + y");
        expect(r.ok, "y''=y'^2+y reduced");
        expect(r.typeId == "reduction_missing_x", "y''=y'^2+y classified as missing x");
    }
    // A negative numeric base with an even root used to recurse forever in Pow.
    {
        Result r = solve("y'' = -y^2");
        expect(r.ok, "negative-base square root does not crash");
        expect(r.typeId == "reduction_missing_x", "y''=-y^2 classified as missing x");
    }

    // No closed form: keep the answer honest and expose a clean RK4 RHS.
    {
        Result r = solve("y'' = y' + y^2");
        expect(r.ok, "y''=y'+y^2 returns the numeric fallback");
        expect(r.numericOnly, "numeric fallback is labelled numeric");
        expect(r.typeId == "numeric_second_order", "numeric fallback has its own type");
        expect(r.numericRhs == "y^2 + y'",
               "numeric RHS is normalised, got " + r.numericRhs);
        expect(!r.closedForm, "numeric fallback has no closed form");
    }

    // C ABI smoke test
    char* raw = ode_solve("{\"mode\":\"ode\",\"input\":\"y' = y\"}");
    expect(raw != nullptr, "C ABI returns a response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos, "C ABI result is ok");
        expect(response.find("\"steps\"") != std::string::npos, "C ABI includes steps");
        expect(response.find("\"variable\":\"x\"") != std::string::npos,
               "C ABI reports the independent variable");
        ode_free(raw);
    }
    // A notebook session reaches the ODE entry through the same optional
    // `env` object as the kernel: a variable and a parameterised function are
    // both expanded before classification.
    raw = ode_solve(
        "{\"mode\":\"ode\",\"input\":\"y' = a*y\",\"env\":"
        "{\"variables\":{\"a\":\"2\"}}}");
    expect(raw != nullptr, "C ABI ODE with env answers");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos,
               "C ABI ODE with env is ok");
        expect(response.find("2*x") != std::string::npos &&
                   response.find("a*x") == std::string::npos,
               "C ABI ODE substitutes a session variable");
        ode_free(raw);
    }
    raw = ode_solve(
        "{\"mode\":\"ode\",\"input\":\"y' = f(x)*y\",\"env\":"
        "{\"functions\":{\"f\":{\"params\":[\"x\"],\"body\":\"2*x + 1\"}}}}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos &&
                   response.find("f(x)") == std::string::npos,
               "C ABI ODE substitutes a session function");
        ode_free(raw);
    } else {
        expect(false, "C ABI ODE with function env answers");
    }
    raw = ode_solve(
        "{\"mode\":\"ode\",\"input\":\"y' = a*y\",\"env\":"
        "{\"variables\":{\"bad name\":\"2\"}}}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"bad_environment\"") != std::string::npos,
               "C ABI ODE rejects a malformed session env");
        ode_free(raw);
    } else {
        expect(false, "C ABI ODE malformed env answers");
    }
    // Typographic primes and `y^(n)` are the notation the app itself prints.
    raw = ode_solve(
        "{\"mode\":\"ode\",\"input\":\"y\xE2\x80\xB3 - 3*y\xE2\x80\xB2 + "
        "2*y = 0\"}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos &&
                   response.find("exp(2*x)") != std::string::npos,
               "C ABI ODE accepts typographic primes");
        ode_free(raw);
    } else {
        expect(false, "C ABI ODE typographic primes answer");
    }
    raw = ode_solve("{\"mode\":\"ode\",\"input\":\"y^(4) = exp(x)\"}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos,
               "C ABI ODE accepts y^(n) order notation");
        ode_free(raw);
    } else {
        expect(false, "C ABI ODE y^(n) answer");
    }
    // Free-form PDE entry: the same response contract with mode "pde".
    raw = ode_solve(
        "{\"mode\":\"pde\",\"input\":\"u_t = u_xx, u(x,0)=sin(x), "
        "u(0,t)=u(pi,t)=0\"}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos &&
                   response.find("\"mode\":\"pde\"") != std::string::npos &&
                   response.find("\"type_id\":\"heat\"") != std::string::npos,
               "C ABI PDE entry solves the heat equation");
        expect(response.find("exp(-t)*sin(x)") != std::string::npos,
               "C ABI PDE entry returns the exact mode");
        expect(response.find("\"title_key\":\"step.title.separate_the_variables\"") !=
                   std::string::npos,
               "C ABI PDE entry keeps localized step keys");
        ode_free(raw);
    } else {
        expect(false, "C ABI PDE entry answers");
    }
    raw = ode_solve(
        "{\"mode\":\"pde\",\"input\":\"u_tt = 4*u_xx, u(x,0)=sin(x), "
        "u_t(x,0)=0\"}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"type_id\":\"wave\"") != std::string::npos &&
                   response.find("cos(2*t)*sin(x)") != std::string::npos,
               "C ABI PDE entry solves the wave equation");
        ode_free(raw);
    } else {
        expect(false, "C ABI PDE wave answers");
    }
    raw = ode_solve(
        "{\"mode\":\"pde\",\"input\":\"u_x + u_y = u + 1, u(x,0)=x\"}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"type_id\":\"pde_characteristics\"") !=
                   std::string::npos,
               "C ABI PDE entry dispatches characteristics");
        ode_free(raw);
    } else {
        expect(false, "C ABI PDE characteristics answers");
    }
    raw = ode_solve(
        "{\"mode\":\"pde\",\"input\":\"u_x^2 + u_yy = 0\"}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":false") != std::string::npos &&
                   response.find("\"error_code\":\"unsupported_form\"") !=
                       std::string::npos,
               "C ABI PDE entry refuses nonlinear input honestly");
        ode_free(raw);
    } else {
        expect(false, "C ABI PDE refusal answers");
    }
    raw = ode_solve(
        "{\"mode\":\"pde\",\"input\":\"u_t = k*u_xx, u(x,0)=sin(x)\",\"env\":"
        "{\"variables\":{\"k\":\"2\"}}}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos &&
                   response.find("exp(-2*t)*sin(x)") != std::string::npos,
               "C ABI PDE entry expands the session environment");
        ode_free(raw);
    } else {
        expect(false, "C ABI PDE env answers");
    }
    raw = ode_solve(
        "{\"mode\":\"pde\",\"input\":\"u_t = k*u_xx\",\"env\":"
        "{\"variables\":{\"bad name\":\"2\"}}}");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"bad_environment\"") != std::string::npos,
               "C ABI PDE entry rejects a malformed session env");
        ode_free(raw);
    } else {
        expect(false, "C ABI PDE malformed env answers");
    }
    raw = ode_solve("{\"mode\":\"wronskian\",\"functions\":[\"x\",\"2x\"]}");
    expect(raw != nullptr, "C ABI Wronskian response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"independent\":false") != std::string::npos,
               "C ABI Wronskian dependence flag");
        ode_free(raw);
    }
    raw = ode_solve("{\"mode\":\"wronskian\",\"functions\":\"sin(x)\"}");
    expect(raw != nullptr, "C ABI Wronskian accepts a single string");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos,
               "C ABI single-function Wronskian is ok");
        expect(response.find("\"independent\":true") != std::string::npos,
               "C ABI single-function Wronskian is independent");
        ode_free(raw);
    }

    // Universal solver: the same C ABI answers equations, bare expressions
    // and the honest no-real-root case without changing older fields.
    raw = ode_solve(
        "{\"mode\":\"general\",\"lang\":\"en\",\"input\":\"x^2 - 4 = 0\"}");
    expect(raw != nullptr, "C ABI solve response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"mode\":\"solve\"") != std::string::npos,
               "C ABI solve reports its mode");
        expect(response.find("\"type_id\":\"equation\"") != std::string::npos,
               "C ABI solve labels an equation");
        expect(response.find("\"roots\":[") != std::string::npos,
               "C ABI solve returns a roots array");
        expect(response.find("\"plain\":\"2\"") != std::string::npos,
               "C ABI solve returns the positive root");
        expect(response.find("\"plain\":\"-2\"") != std::string::npos,
               "C ABI solve returns the negative root");
        ode_free(raw);
    }
    raw = ode_solve(
        "{\"mode\":\"general\",\"lang\":\"en\",\"input\":\"2*x + 3*x\"}");
    expect(raw != nullptr, "C ABI solve expression response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"type_id\":\"expression\"") != std::string::npos,
               "C ABI solve labels a bare expression");
        expect(response.find("\"plain\":\"5*x\"") != std::string::npos,
               "C ABI solve simplifies a bare expression");
        ode_free(raw);
    }
    raw = ode_solve(
        "{\"mode\":\"general\",\"lang\":\"en\",\"input\":\"x^2 + 1 = 0\"}");
    expect(raw != nullptr, "C ABI solve no-real-root response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"error_code\":\"no_real_roots\"") !=
                   std::string::npos,
               "C ABI solve reports no real roots");
        ode_free(raw);
    }

    // Universal solver: document-style calls keep their own structure.
    auto solveText = [](const std::string& input) {
        const std::string request =
            "{\"mode\":\"general\",\"lang\":\"en\",\"x\":\"x\",\"input\":\"" +
            input + "\"}";
        char* out = ode_solve(request.c_str());
        std::string response = out ? out : std::string();
        if (out) ode_free(out);
        return response;
    };
    {
        const std::string r = solveText("log(8,2)");
        expect(r.find("\"plain\":\"3\"") != std::string::npos,
               "log(8,2) is 3, got " + r);
    }
    {
        const std::string r = solveText("ln(100)/ln(10)");
        expect(r.find("\"plain\":\"2\"") != std::string::npos,
               "ln(100)/ln(10) is 2, got " + r);
    }
    {
        const std::string r = solveText("integral(x^2,x,0,1)");
        expect(r.find("\"plain\":\"1/3\"") != std::string::npos,
               "definite integral from the scanner computes, got " + r);
    }
    {
        const std::string r = solveText("lim(sin(x)/x,x->0)");
        expect(r.find("\"plain\":\"1\"") != std::string::npos,
               "document limit computes, got " + r);
    }
    {
        const std::string r = solveText("sum(1/n^2,n=1,inf)");
        expect(r.find("\"plain\":\"1/6*pi^2\"") != std::string::npos,
               "document sum computes exactly, got " + r);
    }
    {
        const std::string r = solveText("det([[1,2],[3,4]])");
        expect(r.find("\"ok\":true") != std::string::npos,
               "document determinant is ok, got " + r);
        expect(r.find("-2") != std::string::npos,
               "determinant of [[1,2],[3,4]] is -2, got " + r);
    }
    {
        const std::string r = solveText("pde(u_t = u_xx, u(x,0)=sin(x))");
        expect(r.find("\"ok\":true") != std::string::npos &&
                   r.find("exp(-t)*sin(x)") != std::string::npos,
               "kernel pde(...) call returns the exact solution, got " + r);
    }
    {
        const std::string r = solveText("dsolve(y'=y, y(0)=2)");
        expect(r.find("\"ok\":true") != std::string::npos,
               "kernel dsolve(...) with initial condition parses, got " + r);
    }
    {
        const std::string r = solveText("transpose([[1,2],[3,4]])");
        expect(r.find("[[1,3],[2,4]]") != std::string::npos,
               "transpose is exact, got " + r);
    }
    {
        const std::string r = solveText("multiply([[1,2],[3,4]],[[5,6],[7,8]])");
        expect(r.find("[[19,22],[43,50]]") != std::string::npos,
               "matrix product is exact, got " + r);
    }
    {
        const std::string r = solveText("factor(x^2-4)");
        expect(r.find("(x - 2)*(x + 2)") != std::string::npos,
               "factor keeps the factored shape, got " + r);
    }
    {
        const std::string r = solveText("expand((x+1)^2)");
        expect(r.find("x^2 + 2*x + 1") != std::string::npos,
               "expand distributes, got " + r);
    }
    {
        const std::string r = solveText("2^x=8");
        expect(r.find("\"plain\":\"3\"") != std::string::npos,
               "constant base to a variable exponent solves exactly, got " + r);
    }
    {
        const std::string r = solveText("2^(x+1)=8");
        expect(r.find("\"plain\":\"2\"") != std::string::npos,
               "a shifted exponent is not just logged, it is solved, got " + r);
    }
    {
        const std::string r = solveText("2^(3*x)=64");
        expect(r.find("\"plain\":\"2\"") != std::string::npos,
               "scaled exponent still divides out, got " + r);
    }
    {
        const std::string r = solveText("log(8,2)-1");
        expect(r.find("\"plain\":\"2\"") != std::string::npos,
               "log ratio inside a sum simplifies, got " + r);
    }

    // Laplace transform of t*e^(2t).  The generic constant-multiple branch
    // used to recurse on itself forever when a bare factor t was present.
    raw = ode_solve(
        "{\"mode\":\"topic\",\"topic\":\"laplace\",\"lang\":\"en\",\"f\":\"t*exp(2*t)\"}");
    expect(raw != nullptr, "C ABI Laplace response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"ok\":true") != std::string::npos,
               "Laplace t*exp(2t) is solved");
        expect(response.find("1/(s - 2)^2") != std::string::npos,
               "Laplace t*exp(2t) = 1/(s-2)^2");
        ode_free(raw);
    }

    // M2: validations serialise keys, plain params and separate math.
    raw = ode_solve(
        "{\"mode\":\"topic\",\"topic\":\"fourier_series\",\"lang\":\"en\","
        "\"f\":\"x^2 + 3*exp(3*x)\",\"L\":3.141592653589793,\"n\":5}");
    expect(raw != nullptr, "C ABI Fourier response");
    if (raw) {
        std::string response(raw);
        expect(response.find("\"name_key\":\"check.constant_term\"") !=
                   std::string::npos,
               "C ABI check carries name_key");
        expect(response.find("\"detail_math\":\"a0/2 = ") != std::string::npos,
               "C ABI check carries separate detail math");
        expect(response.find("\"params\":{\"x\":") != std::string::npos,
               "C ABI check carries numeric params");
        expect(response.find("\"name\":\"\"") != std::string::npos,
               "C ABI migrated check has no name sentence");
        ode_free(raw);
    }

    // Parser fixtures (P1, P3, P4): superscripts, implicit multiplication and
    // glued functions must all canonicalise to the documented forms.
    {
        const std::pair<const char*, const char*> cases[] = {
            {"e^2t", "exp(2*t)"},
            {"e^5x", "exp(5*x)"},
            {"3e^3x", "3*exp(3*x)"},
            {"csc²x", "csc(x)^2"},
            {"csc²(x)", "csc(x)^2"},
            {"sec²x", "sec(x)^2"},
            {"sinx", "sin(x)"},
            {"csinx", "c*sin(x)"},
            {"x⁶y", "y*x^6"},
            {"4e^x y", "4*y*exp(x)"},
            {"2x", "2*x"},
            {"x × y", "x*y"},
            {"x + secx²x", "x + x*sec(x)^2"},
            // ASCII double quotes are accepted as two or three primes.
            {"y\"", "y''"},
            {"y\"'", "y'''"},
            {"y\" + y", "y + y''"},
        };
        for (const auto& item : cases) {
            const std::string got = toPlain(parseExpr(item.first));
            expect(got == item.second,
                   std::string("parse ") + item.first + " -> " + item.second +
                       " (got " + got + ")");
        }
    }

    // P3: an invalid multi-byte character must raise a coded error instead of
    // truncating UTF-8 mid-character.
    {
        bool coded = false;
        try {
            parseExpr(u8"\u062a\u0627\u0628\u0639");
        } catch (const EngineError& e) {
            coded = e.code == "bad_characters";
        } catch (...) {
        }
        expect(coded, "Persian letters raise bad_characters");
    }

    // E1: a singular start point is reported with its location; moving the
    // start away from the pole still solves.
    {
        TopicRequest req;
        req.topic = "heun";
        req.strs["f"] = "x + csc(x)^2";
        req.nums["x0"] = 0;
        req.nums["y0"] = 1;
        req.nums["h"] = 0.1;
        req.nums["n"] = 10;
        Result r = solveTopic(req);
        expect(!r.ok, "Heun at a pole does not claim success");
        expect(r.errorCode == "singular", "Heun at a pole reports singular");
        expect(r.hasErrorPoint && std::fabs(r.errorPoint) < 1e-9,
               "Heun reports the singular point x=0");

        req.nums["x0"] = 1;
        Result shifted = solveTopic(req);
        expect(shifted.ok, "Heun away from the pole solves");
        expect(shifted.hasNumeric && std::fabs(shifted.numericValue - 3.60218) < 5e-4,
               "Heun x + csc^2(x) at x0=1 matches the known value");
    }

    // M3: topic derivation steps carry catalogue keys and keep formulas out
    // of the sentence fields.
    {
        TopicRequest req;
        req.topic = "linear_system";
        req.nums["a"] = 0;
        req.nums["b"] = 1;
        req.nums["c"] = -1;
        req.nums["d"] = 0;
        Result r = solveTopic(req);
        expect(r.ok, "linear system solves");
        bool keyedTitle = false, keyedNote = false, separateMath = false;
        for (const auto& s : r.steps) {
            expect(s.title.empty(), "topic steps carry no title sentence");
            if (!s.titleKey.empty()) keyedTitle = true;
            if (!s.noteKey.empty()) keyedNote = true;
            if (!s.titleKey.empty() && !s.noteMath.empty() && s.note.empty())
                separateMath = true;
        }
        expect(keyedTitle, "topic step titles are keys");
        expect(keyedNote, "topic step notes are keys");
        expect(separateMath, "formula notes travel as noteMath");
    }

    // E2: a non-integrable Fourier input is refused; a genuine jump keeps the
    // Gibbs note and interior-point validation.
    {
        TopicRequest req;
        req.topic = "fourier_series";
        req.strs["f"] = "1/cos(x)^2";
        req.nums["L"] = 3.141592653589793;
        req.nums["n"] = 5;
        Result r = solveTopic(req);
        expect(!r.ok, "Fourier refuses sec^2 on [-pi, pi]");
        expect(r.errorCode == "singular", "Fourier reports the singular point");
    }
    {
        TopicRequest req;
        req.topic = "fourier_series";
        req.strs["f"] = "6000000000";
        req.nums["L"] = 3.141592653589793;
        req.nums["n"] = 5;
        Result r = solveTopic(req);
        expect(!r.ok, "Fourier rejects an overflowing coefficient");
        expect(r.errorCode == "not_integrable",
               "overflowing coefficient reports not_integrable");
    }
    {
        TopicRequest req;
        req.topic = "fourier_series";
        req.strs["f"] = "x^2 + 3*exp(3*x)";
        req.nums["L"] = 3.141592653589793;
        req.nums["n"] = 5;
        Result r = solveTopic(req);
        expect(r.ok, "Fourier still solves a continuous interior function");
        bool gibbs = false;
        for (const auto& w : r.warnings) {
            if (w == "step.note.endpoint_jump") gibbs = true;
        }
        expect(gibbs, "Fourier warns about the endpoint jump and Gibbs");
        bool interior = false;
        bool constantTerm = false;
        for (const auto& c : r.checks) {
            expect(!c.nameKey.empty(), "every Fourier check has a name key");
            expect(c.name.empty(), "Fourier check carries no name sentence");
            expect(!c.detailKey.empty() || !c.detailMath.empty(),
                   "every Fourier check has a detail key or math");
            expect(c.detail.empty(), "Fourier check carries no detail sentence");
            if (c.nameKey == "check.partial_sum_at_x" &&
                c.params.find("\"x\":0") != std::string::npos) {
                interior = true;
            }
            if (c.nameKey == "check.constant_term") {
                constantTerm = true;
                expect(c.detailMath.rfind("a0/2 = ", 0) == 0,
                       "constant term carries a0/2 as separate math");
            }
        }
        expect(interior, "Fourier validates the partial sum at an interior point");
        expect(constantTerm, "Fourier reports the constant term by key");
    }

    // E3: a singular endpoint removes only the affected extremum, and the
    // interior minimum survives.
    {
        Result r = optimiseFunction("1/sin(x)^2 + 6*exp(5)*x^3", "x", 0, 2, "en");
        expect(r.ok, "optimisation with a singular endpoint completes");
        expect(!r.maximum, "no maximum is reported when f is unbounded above");
        expect(r.minimum != nullptr, "the interior minimum is still reported");
        bool ok = false;
        const double minimum = evalReal(r.minimum, {}, &ok);
        expect(ok && minimum > 27.0 && minimum < 33.0,
               "the interior minimum is near 30");
    }

    // E3/E4: an extra free symbol is named in a warning, never silently zero.
    {
        Result r = optimiseFunction("xy + 6*x^2*exp(5*x) + csc(x)^2", "x", 0, 2, "en");
        expect(r.ok, "optimisation with an extra symbol completes");
        bool named = false;
        for (const auto& w : r.warnings) {
            if (w.find("y") != std::string::npos) named = true;
        }
        expect(named, "optimisation warns that y was treated as a parameter");
        expect(!r.maximum, "extra-symbol case has no maximum");
    }
    {
        Result r = taylorSeries("x + 2*y", "x", 0, 2, "en");
        expect(r.ok, "Taylor series with an extra symbol completes");
        bool named = false;
        for (const auto& w : r.warnings) {
            if (w.find("y") != std::string::npos) named = true;
        }
        expect(named, "Taylor validation names the extra symbol y");
        expect(r.checks.size() >= 2, "Taylor validation uses non-zero samples");
    }

    // E10: unknown functions and malformed input carry stable error codes.
    {
        Result unknown = taylorSeries("foo(x)", "x", 0, 2, "en");
        expect(!unknown.ok, "unknown function is rejected");
        expect(unknown.errorCode == "unknown_function",
               "unknown function carries its code");
    }

    // The particular solution of a resonant oscillator is b t sin(wt); its
    // derivative vanishes at t = 0, so the initial velocity must survive.
    {
        TopicRequest req;
        req.topic = "spring_mass";
        req.nums["m"] = 1;
        req.nums["c"] = 0;
        req.nums["k"] = 4;
        req.nums["f0"] = 1;
        req.nums["w"] = 2;
        req.nums["y0"] = 1;
        req.nums["v0"] = 0;
        Result r = solveTopic(req);
        expect(r.ok, "resonant oscillator solves");
        bool initial = false;
        for (const auto& c : r.checks) {
            if (c.nameKey == "check.initial_displacement" && c.ok) initial = true;
        }
        expect(initial, "resonant oscillator honours y(0) and y'(0)");
    }
    // Zero forcing at the natural frequency is not resonance: no growing term
    // and no resonance step.
    {
        TopicRequest req;
        req.topic = "spring_mass";
        req.nums["m"] = 1;
        req.nums["c"] = 0;
        req.nums["k"] = 4;
        req.nums["f0"] = 0;
        req.nums["w"] = 2;
        req.nums["y0"] = 1;
        req.nums["v0"] = 0;
        Result r = solveTopic(req);
        expect(r.ok && toPlain(r.solution) == "cos(2*t)",
               "unforced oscillator at the natural frequency stays bounded");
        bool resonant = false;
        for (const auto& s : r.steps) {
            if (s.titleKey == "step.title.resonance") resonant = true;
        }
        expect(!resonant, "unforced oscillator does not claim resonance");
    }
    // Constant forcing at zero frequency needs a t or t^2 particular, not
    // b t sin(wt) with w = 0.
    {
        TopicRequest req;
        req.topic = "spring_mass";
        req.nums["m"] = 2;
        req.nums["c"] = 0;
        req.nums["k"] = 0;
        req.nums["f0"] = 1;
        req.nums["w"] = 0;
        req.nums["y0"] = 1;
        req.nums["v0"] = 2;
        Result r = solveTopic(req);
        expect(r.ok, "constant forcing with no spring solves");
        expect(toPlain(r.solution) == "1/4*t^2 + 2*t + 1",
               "constant forcing gives the quadratic particular");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "quadratic particular matches the initial conditions");
    }
    {
        TopicRequest req;
        req.topic = "spring_mass";
        req.nums["m"] = 1;
        req.nums["c"] = 1;
        req.nums["k"] = 0;
        req.nums["f0"] = 1;
        req.nums["w"] = 0;
        req.nums["y0"] = 0;
        req.nums["v0"] = 0;
        Result r = solveTopic(req);
        expect(r.ok, "damped constant forcing solves");
        expect(toPlain(r.solution) == "t + exp(-t) - 1",
               "damped constant forcing gives the linear particular");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "linear particular matches the initial conditions");
    }
    // Damped solutions carry decimal coefficients; the numeric verifier must
    // evaluate them instead of failing on the display-only decimal wrapper.
    {
        TopicRequest req;
        req.topic = "spring_mass";
        req.nums["m"] = 2;
        req.nums["c"] = 1;
        req.nums["k"] = 9;
        req.nums["f0"] = 0;
        req.nums["w"] = 2;
        req.nums["y0"] = -2;
        req.nums["v0"] = 2;
        Result r = solveTopic(req);
        expect(r.ok, "underdamped oscillator solves");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "underdamped solution verifies the initial conditions");
    }
    {
        TopicRequest req;
        req.topic = "falling_body";
        req.nums["m"] = 2;
        req.nums["k"] = 1;
        req.nums["g"] = 9.8;
        req.nums["v0"] = 3;
        req.nums["t"] = 5;
        Result r = solveTopic(req);
        expect(r.ok, "falling body solves");
        bool terminal = false;
        for (const auto& c : r.checks) {
            if (c.nameKey == "check.terminal_velocity" && c.ok) terminal = true;
        }
        expect(terminal, "falling body approaches mg/k");
    }
    // Degenerate rates must not turn correct solutions into red checks.
    {
        TopicRequest req;
        req.topic = "cooling";
        req.nums["k"] = 0;
        req.nums["room"] = 20;
        req.nums["t0"] = 90;
        req.nums["t"] = 10;
        Result r = solveTopic(req);
        expect(r.ok && toPlain(r.solution) == "90", "zero cooling rate keeps the temperature");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "zero cooling rate still verifies the initial value");
    }
    {
        TopicRequest req;
        req.topic = "logistic";
        req.nums["r"] = 0;
        req.nums["K"] = 1000;
        req.nums["p0"] = 50;
        req.nums["t"] = 10;
        Result r = solveTopic(req);
        expect(r.ok && toPlain(r.solution) == "50", "zero growth rate keeps the population");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "zero growth rate still verifies the initial value");
    }
    // The tank empties at t = V0/(rout-rin); asking beyond that is an error,
    // not a NaN in the JSON response.
    {
        TopicRequest req;
        req.topic = "mixing";
        req.nums["V0"] = 100;
        req.nums["q0"] = 10;
        req.nums["rin"] = 2;
        req.nums["rout"] = 5;
        req.nums["cin"] = 0.2;
        req.nums["t"] = 100;
        Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "tank_empties",
               "mixing refuses a time after the tank empties");
    }
    {
        TopicRequest req;
        req.topic = "mixing";
        req.nums["V0"] = 100;
        req.nums["q0"] = 10;
        req.nums["rin"] = 2;
        req.nums["rout"] = 5;
        req.nums["cin"] = 0.2;
        req.nums["t"] = 20;
        Result r = solveTopic(req);
        expect(r.ok && std::isfinite(r.numericValue),
               "mixing still solves before the tank empties");
    }

    // Laplace checks are numerical: the transformed answer is compared with a
    // direct Simpson evaluation of the defining integral.
    {
        TopicRequest req;
        req.topic = "laplace";
        req.strs["f"] = "t*exp(2*t)";
        Result r = solveTopic(req);
        expect(r.ok && toPlain(r.solution) == "1/(s - 2)^2",
               "Laplace t*e^(2t) = 1/(s-2)^2");
        expect(r.checks.size() == 1 && r.checks[0].ok &&
                   r.checks[0].detailMath.find("integral") != std::string::npos,
               "Laplace check compares the answer with the integral");
    }
    // Powers and products of sines and cosines are rewritten to first
    // harmonics.  A zero-frequency sine is exactly zero, not a constant, so
    // sin·cos must not pick up a spurious 1/s term.
    {
        struct Case {
            const char* f;
            const char* want;
        } cases[] = {
            {"sin(t)*cos(t)", "1/(s^2 + 4)"},
            {"sin(t)^2", "2/(s*(s^2 + 4))"},
            {"cos(t)^2", "s/(2*(s^2 + 4)) + 1/(2*s)"},
            {"sin(t)^3", "6/(s^4 + 10*s^2 + 9)"},
            {"sin(t)^2*cos(t)", "2*s/(s^4 + 10*s^2 + 9)"},
            // A non-trigonometric factor is carried through the rewrite, so
            // the shifted table entries finish the transform.
            {"exp(-t)*sin(t)^2", "2/((s + 1)*((s + 1)^2 + 4))"},
            {"exp(-t)*sin(t)^3", "6/(((s + 1)^2 + 1)*((s + 1)^2 + 9))"},
        };
        for (const auto& c : cases) {
            TopicRequest req;
            req.topic = "laplace";
            req.strs["f"] = c.f;
            Result r = solveTopic(req);
            expect(r.ok && r.verified && toPlain(r.solution) == c.want,
                   std::string("Laplace of ") + c.f + " = " + c.want);
        }
    }
    // Inverse Laplace: a constant numerator scales the table entry instead of
    // falling through to unsupported_form.
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "5/(s^2+4)";
        Result r = solveTopic(req);
        expect(r.ok && toPlain(r.solution) == "5/2*sin(2*t)",
               "constant numerator scales the inverse Laplace entry");
    }
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "3/(s-1)";
        Result r = solveTopic(req);
        expect(r.ok && toPlain(r.solution) == "3*exp(t)",
               "constant numerator scales the shifted exponential entry");
    }
    {
        // A constant factor next to the parameter must multiply the entry, not
        // replace it: L{sin(2πt)} = 2π/(s² + 4π²).
        TopicRequest req;
        req.topic = "laplace";
        req.strs["f"] = "sin(2*pi*t)";
        Result r = solveTopic(req);
        expect(r.ok && r.solution &&
                   toPlain(r.solution) == "2*pi/(4*pi^2 + s^2)",
               "a constant factor next to the frequency is kept");
    }
    {
        // 1/s^67 needs 66!, which does not fit in int64. The answer is reported
        // as an overflow instead of a denominator of zero.
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "1/s^67";
        Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "integer_overflow",
               "an overflowing inverse-Laplace factorial is refused");
    }

    // Convolution is defined natively as (f * g)(t) = ∫_0^t f(τ) g(t−τ) dτ.
    {
        TopicRequest req;
        req.topic = "convolution";
        req.strs["f"] = "t";
        req.strs["g"] = "1";
        req.nums["t"] = 2.0;
        Result r = solveTopic(req);
        expect(r.ok, "convolution t*1 solves");
        expect(r.solution && toPlain(r.solution) == "1/2*t^2",
               "convolution t*1 = t^2/2");
        expect(r.checks.size() == 1 && r.checks[0].ok &&
                   r.checks[0].nameKey == "check.convolution_value",
               "convolution value is checked against swapped quadrature");
    }
    {
        TopicRequest req;
        req.topic = "convolution";
        req.strs["f"] = "t";
        req.strs["g"] = "exp(t)";
        req.nums["t"] = 2.0;
        Result r = solveTopic(req);
        expect(r.ok, "convolution t*e^t solves");
        expect(r.solution && toPlain(r.solution) == "exp(t) - t - 1",
               "convolution t*e^t = e^t - t - 1");
    }
    // Transform of derivatives: L{y'} = sY - y(0), L{y''} = s^2Y - s y(0) - y'(0).
    {
        TopicRequest req;
        req.topic = "transform_derivatives";
        req.strs["f"] = "t";
        req.nums["y0"] = 1.0;
        Result r = solveTopic(req);
        expect(r.ok, "transform of derivatives solves");
        expect(r.solution && toPlain(r.solution) == "-s + 1",
               "transform of f'' for f=t with f(0)=1 is 1 - s");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "transform of derivatives is checked numerically");
    }
    // Laplace IVP: y'' + 3y' + 2y = e^t, y(0)=1, y'(0)=0.
    {
        TopicRequest req;
        req.topic = "laplace_ivp";
        req.nums["a"] = 1;
        req.nums["b"] = 3;
        req.nums["c"] = 2;
        req.strs["g"] = "exp(t)";
        req.nums["y0"] = 1.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "Laplace IVP solves");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "-2/3*exp(-2*t) + 1/6*exp(t) + 3/2*exp(-t)",
               "Laplace IVP y = e^t/6 - 2e^(-2t)/3 + 3e^(-t)/2");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "Laplace IVP passes the initial-condition and substitution checks");
    }
    // Resonance: y'' + y = sin(t) gives the repeated quadratic 1/(s^2+1)^2.
    {
        TopicRequest req;
        req.topic = "laplace_ivp";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 1;
        req.strs["g"] = "sin(t)";
        req.nums["y0"] = 0.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "Laplace IVP resonance solves");
        expect(r.solution && toPlain(r.solution) == "1/2*(sin(t) - t*cos(t))",
               "resonance y = (sin t - t cos t)/2");
    }
    // Step functions and the time-shift theorem.
    {
        TopicRequest req;
        req.topic = "step_functions";
        req.strs["f"] = "t";
        req.nums["shift"] = 1.0;
        Result r = solveTopic(req);
        expect(r.ok, "step-function transform solves");
        expect(r.solution && toPlain(r.solution) == "exp(-s)/s^2",
               "L{u(t-1)(t-1)} = e^(-s)/s^2");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "time-shift transform is checked numerically");
    }
    // Discontinuous forcing: the forcing is switched off at t = a.
    {
        TopicRequest req;
        req.topic = "discontinuous_forcing";
        req.nums["a"] = 1;
        req.nums["b"] = 2;
        req.nums["c"] = 1;
        req.strs["f"] = "1";
        req.nums["shift"] = 1.0;
        req.nums["y0"] = 0.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "discontinuous forcing solves");
        expect(r.solution &&
                   toPlain(r.solution) ==
                       "-t*exp(-t) - exp(-t) - u(t - 1) + "
                       "t*exp(-(t - 1))*u(t - 1) + 1",
               "switched-off constant forcing gives the delayed response");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "discontinuous forcing is checked against its transform and by substitution");
    }
    // Impulse response: y'' + 4y = delta(t-1).
    {
        TopicRequest req;
        req.topic = "impulse";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 4;
        req.nums["k"] = 1.0;
        req.nums["shift"] = 1.0;
        Result r = solveTopic(req);
        expect(r.ok, "impulse response solves");
        expect(r.solution &&
                   toPlain(r.solution) == "1/2*sin(2*(t - 1))*u(t - 1)",
               "impulse response is sin(2(t-1))/2 after t = 1");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "impulse response is checked against its transform and by substitution");
    }
    // Fractional initial data must survive the trip through rational numbers.
    {
        TopicRequest req;
        req.topic = "transform_derivatives";
        req.strs["f"] = "t";
        req.nums["y0"] = 0.5;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "transform of derivatives with fractional initial data solves");
        expect(r.solution && toPlain(r.solution) == "-1/2*s + 1",
               "y(0) = 1/2 is not truncated to zero");
    }
    {
        TopicRequest req;
        req.topic = "laplace_ivp";
        req.nums["a"] = 1;
        req.nums["b"] = 1;
        req.nums["c"] = 2;
        req.strs["g"] = "exp(t)";
        req.nums["y0"] = 0.5;
        req.nums["v0"] = 2.0;
        Result r = solveTopic(req);
        expect(r.ok, "Laplace IVP with fractional initial data solves");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "fractional initial data satisfies y(0), y'(0) and the equation");
    }
    {
        TopicRequest req;
        req.topic = "laplace_ivp";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 1;
        req.strs["g"] = "exp(t + 1)";
        req.nums["y0"] = 0.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "Laplace IVP with a phase-shifted exponential solves");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "e^(t+1) is transformed as e/(s-1) and inverted");
    }
    // Fractional shifts must not be truncated either.
    {
        TopicRequest req;
        req.topic = "step_functions";
        req.strs["f"] = "t";
        req.nums["shift"] = 0.5;
        Result r = solveTopic(req);
        expect(r.ok, "step-function transform with a half-unit shift solves");
        expect(r.solution && toPlain(r.solution) == "exp(-1/2*s)/s^2",
               "a = 1/2 gives e^(-s/2)/s^2");
    }
    {
        TopicRequest req;
        req.topic = "step_functions";
        req.strs["f"] = "exp(t)";
        req.nums["shift"] = 0.5;
        Result r = solveTopic(req);
        expect(r.ok, "shifted exponential transform solves");
        expect(r.solution && toPlain(r.solution) == "exp(-1/2*s)/(s - 1)",
               "a phase-shifted exponential keeps its constant factor");
    }
    {
        TopicRequest req;
        req.topic = "step_functions";
        req.strs["f"] = "pi";
        req.nums["shift"] = 1.0;
        Result r = solveTopic(req);
        expect(r.ok, "symbolic constant transform solves");
        expect(r.solution && toPlain(r.solution) == "pi*exp(-s)/s",
               "L{pi} = pi/s, so the delayed transform is pi e^(-s)/s");
    }
    {
        TopicRequest req;
        req.topic = "impulse";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 4;
        req.nums["k"] = 0.5;
        req.nums["shift"] = 0.5;
        Result r = solveTopic(req);
        expect(r.ok, "impulse with fractional strength and shift solves");
        expect(r.solution &&
                   toPlain(r.solution) == "1/4*sin(2*t - 1)*u(t - 1/2)",
               "k = 1/2 and a = 1/2 scale and delay the response");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "fractional impulse keeps both checks green");
    }
    // A shifted exponential and a shifted square need the expansion step.
    {
        TopicRequest req;
        req.topic = "discontinuous_forcing";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 1;
        req.strs["f"] = "exp(t)";
        req.nums["shift"] = 1.0;
        req.nums["y0"] = 0.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "discontinuous exponential forcing solves");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "the e^(t+a) shift is split into e^a e^t and checked");
    }
    {
        TopicRequest req;
        req.topic = "discontinuous_forcing";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 1;
        req.strs["f"] = "exp(t + 1)";
        req.nums["shift"] = 1.0;
        req.nums["y0"] = 0.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "discontinuous shifted exponential forcing solves");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "a symbolic constant e^a stays in the inverse transform");
    }
    {
        TopicRequest req;
        req.topic = "discontinuous_forcing";
        req.nums["a"] = 1;
        req.nums["b"] = 0;
        req.nums["c"] = 1;
        req.strs["f"] = "t^2";
        req.nums["shift"] = 1.5;
        req.nums["y0"] = 0.0;
        req.nums["v0"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "discontinuous polynomial forcing solves");
        expect(r.checks.size() == 2 && r.checks[0].ok && r.checks[1].ok,
               "the shifted square (t+a)^2 is expanded and checked");
    }
    // Inverse Laplace by partial fractions: real, complex and repeated roots.
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "1/((s^2+1)^2)";
        Result r = solveTopic(req);
        expect(r.ok, "inverse Laplace with a repeated quadratic solves");
        expect(r.solution && toPlain(r.solution) == "1/2*(sin(t) - t*cos(t))",
               "1/(s^2+1)^2 -> (sin t - t cos t)/2");
    }
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "(3*s+2)/((s-1)*(s^2+4))";
        Result r = solveTopic(req);
        expect(r.ok, "inverse Laplace with mixed real and complex roots solves");
        expect(r.solution && toPlain(r.solution) == "exp(t) + sin(2*t) - cos(2*t)",
               "partial fractions give e^t + sin 2t - cos 2t");
    }
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "1/((s-1)^2*(s+2))";
        Result r = solveTopic(req);
        expect(r.ok, "inverse Laplace with a repeated real root solves");
        expect(r.solution &&
                   toPlain(r.solution) == "1/9*(exp(-2*t) - exp(t) + 3*t*exp(t))",
               "repeated real root gives (e^(-2t) - e^t + 3t e^t)/9");
    }
    // Fourier transform: F(w) = ∫ f(x) e^{-iwx} dx with adaptive windowing.
    {
        TopicRequest req;
        req.topic = "fourier_transform";
        req.strs["f"] = "exp(-abs(x))";
        req.nums["w"] = 1.0;
        Result r = solveTopic(req);
        expect(r.ok, "Fourier transform of e^-|x| solves");
        expect(r.hasNumeric && std::fabs(r.numericValue - 1.0) < 5e-3,
               "Fourier e^-|x| at w=1 has magnitude 2/(1+w^2) = 1");
    }
    {
        TopicRequest req;
        req.topic = "fourier_transform";
        req.strs["f"] = "exp(x)";
        req.nums["w"] = 1.0;
        Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "fourier_not_convergent",
               "Fourier refuses a non-convergent exponential");
    }
    // A linear numerator over a quadratic must keep both the cosine and the
    // sine entries; it used to be truncated to the value at s = 0.
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "(3*s-2)/(s^2-4*s+13)";
        Result r = solveTopic(req);
        expect(r.ok, "inverse Laplace linear numerator over quadratic solves");
        expect(r.solution &&
                   toPlain(r.solution) == "1/3*exp(2*t)*(4*sin(3*t) + 9*cos(3*t))",
               "inverse Laplace keeps 3 e^(2t) cos(3t) + 4/3 e^(2t) sin(3t)");
    }
    {
        TopicRequest req;
        req.topic = "inverse_laplace";
        req.strs["F"] = "(2*s+3)/(s^2+4*s+13)";
        Result r = solveTopic(req);
        expect(r.ok, "inverse Laplace with shifted damped numerator solves");
        expect(r.solution &&
                   toPlain(r.solution) == "-1/3*exp(-2*t)*(sin(3*t) - 6*cos(3*t))",
               "inverse Laplace e^(-2t)(2 cos(3t) - sin(3t)/3)");
    }
    // Trigonometric integrals whose product collapses to a single term.
    {
        const std::pair<const char*, const char*> cases[] = {
            {"sec(x)*tan(x)", "sec(x)"},
            {"csc(x)*cot(x)", "-csc(x)"},
            {"sin(x)*sec(x)", "-ln(abs(cos(x)))"},
            {"cos(x)*sec(x)", "x"},
            {"sin(x)*tan(x)", "ln(abs(sec(x) + tan(x))) - sin(x)"},
            {"cos(x)*tan(x)", "-cos(x)"},
            {"sin(x)*csc(x)", "x"},
            {"cos(x)*csc(x)", "ln(abs(sin(x)))"},
            {"sin(x)*cot(x)", "sin(x)"},
            {"cos(x)*cot(x)", "cos(x) - ln(abs(cot(x) + csc(x)))"},
            {"sec(2*x)^2", "1/2*tan(2*x)"},
            {"cot(2*x)*csc(2*x)", "-1/2*csc(2*x)"},
        };
        for (const auto& item : cases) {
            Result r = integrateExpression(item.first, "x", "en");
            expect(r.ok, std::string("integral ") + item.first + " solved");
            expect(r.solution && toPlain(r.solution) == item.second,
                   std::string("integral ") + item.first + " -> " + item.second +
                       " (got " + (r.solution ? toPlain(r.solution) : "none") + ")");
        }
    }
    // Variation of parameters handles forcing outside the undetermined-
    // coefficient family, and the closed form must survive verification.
    {
        const std::pair<const char*, const char*> cases[] = {
            {"y'' + y = sec(x)", "ln(abs(cos(x)))"},
            {"y'' + y = tan(x)", "ln(abs(sec(x) + tan(x)))"},
            {"y'' + y = csc(x)", "ln(abs(sin(x)))"},
            {"y'' + y = cot(x)", "ln(abs(cot(x) + csc(x)))"},
            {"y'' + 4*y = sec(2*x)", "ln(abs(cos(2*x)))"},
        };
        for (const auto& item : cases) {
            Result r = solve(item.first);
            expect(r.ok, std::string("variation of parameters: ") + item.first);
            expect(r.checks.size() == 1 && r.checks[0].ok,
                   std::string("variation of parameters verified: ") + item.first);
            expect(r.solution && toPlain(r.solution).find(item.second) != std::string::npos,
                   std::string("variation of parameters closed form: ") + item.first);
        }
    }

    // Adams–Bashforth multistep methods bootstrap with RK4 and then reuse the
    // last few derivative values.  The fourth-order rule must agree with the
    // exact solution of y' = y.
    {
        TopicRequest req;
        req.topic = "multistep";
        req.strs["f"] = "y";
        req.nums["x0"] = 0;
        req.nums["y0"] = 1;
        req.nums["h"] = 0.1;
        req.nums["n"] = 10;
        req.nums["order"] = 4;
        Result r = solveTopic(req);
        expect(r.ok, "multistep order 4 solves y'=y");
        expect(r.hasNumeric && std::fabs(r.numericValue - std::exp(1.0)) < 2e-3,
               "multistep order 4 approximates e");
        bool agreement = false;
        for (const auto& c : r.checks) {
            if (c.nameKey == "check.multistep_matches_rk4" && c.ok) agreement = true;
        }
        expect(agreement, "multistep order 4 agrees with RK4");
        // The bootstrap step names the three values it computed, not a range.
        std::string boot;
        for (const auto& st : r.steps)
            if (st.titleKey == "step.title.bootstrap_with_rk4" && st.math)
                boot = toPlain(st.math);
        expect(boot.find("y_1 = ") == 0 && boot.find("y_2 = ") != std::string::npos &&
                   boot.find("y_3 = ") != std::string::npos &&
                   boot.find("...") == std::string::npos,
               "the bootstrap step lists the starting values");
    }
    {
        TopicRequest req;
        req.topic = "multistep";
        req.strs["f"] = "y";
        req.nums["x0"] = 0;
        req.nums["y0"] = 1;
        req.nums["h"] = 0.1;
        req.nums["n"] = 10;
        req.nums["order"] = 2;
        Result r = solveTopic(req);
        expect(r.ok, "multistep order 2 solves y'=y");
        expect(r.hasNumeric && std::fabs(r.numericValue - std::exp(1.0)) < 3e-2,
               "multistep order 2 is within its second-order accuracy");
    }
    {
        TopicRequest req;
        req.topic = "multistep";
        req.strs["f"] = "x + y";
        req.nums["x0"] = 0;
        req.nums["y0"] = 1;
        req.nums["h"] = 0.1;
        req.nums["n"] = 4;
        req.nums["order"] = 4;
        Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "too_few_steps",
               "multistep refuses fewer steps than the order");
    }
    // Error and convergence: halving the step must reduce the error by 2^p.
    {
        const int orders[] = {1, 2, 4};
        for (int method : orders) {
            TopicRequest req;
            req.topic = "error_convergence";
            req.strs["f"] = "y";
            req.strs["exact"] = "e^x";
            req.nums["x0"] = 0;
            req.nums["y0"] = 1;
            req.nums["h"] = 0.1;
            req.nums["n"] = 10;
            req.nums["method"] = method;
            Result r = solveTopic(req);
            expect(r.ok, std::string("error/convergence method ") +
                              std::to_string(method) + " solves");
            bool shrinks = false;
            bool orderOk = false;
            for (const auto& c : r.checks) {
                if (c.nameKey == "check.error_shrinks" && c.ok) shrinks = true;
                if (c.nameKey == "check.convergence_order" && c.ok) orderOk = true;
            }
            expect(shrinks, std::string("error shrinks for method ") +
                                std::to_string(method));
            expect(orderOk, std::string("observed order matches for method ") +
                                std::to_string(method));
        }
    }
    {
        // Without an exact solution the reference is a much finer RK4 run.
        TopicRequest req;
        req.topic = "error_convergence";
        req.strs["f"] = "x + y";
        req.nums["x0"] = 0;
        req.nums["y0"] = 1;
        req.nums["h"] = 0.1;
        req.nums["n"] = 10;
        req.nums["method"] = 3;
        Result r = solveTopic(req);
        expect(r.ok, "error/convergence works with a numeric reference");
        bool orderOk = false;
        for (const auto& c : r.checks) {
            if (c.nameKey == "check.convergence_order" && c.ok) orderOk = true;
        }
        expect(orderOk, "numeric reference still measures fourth order");
    }

    // The drawer's "damped oscillation" page reuses the spring–mass solver, so
    // its page id must work directly through the topic API too.
    {
        TopicRequest req;
        req.topic = "damped_oscillation";
        req.nums["m"] = 1;
        req.nums["c"] = 0.5;
        req.nums["k"] = 4;
        req.nums["f0"] = 0;
        req.nums["w"] = 1;
        req.nums["y0"] = 1;
        req.nums["v0"] = 0;
        Result r = solveTopic(req);
        expect(r.ok, "damped_oscillation page id solves through the topic API");
        TopicRequest alias;
        alias.topic = "spring_mass";
        alias.nums = req.nums;
        Result r2 = solveTopic(alias);
        expect(r2.ok && toPlain(r.solution) == toPlain(r2.solution),
               "damped_oscillation matches the spring-mass answer");
    }

    // Matrix and eigenvalue workbench: determinant, characteristic polynomial,
    // eigenvalues, eigenvectors, inverse and diagonalizability.
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "4, 1; 2, 3";
        Result r = solveTopic(req);
        expect(r.ok, "matrix workbench solves a 2x2 matrix");
        const std::string answer = r.solution ? toPretty(r.solution) : "";
        expect(answer.find("λ1 = 2") != std::string::npos &&
                   answer.find("λ2 = 5") != std::string::npos,
               "2x2 eigenvalues are exact");
        expect(r.checks.size() >= 3, "matrix workbench reports its checks");
        for (const auto& c : r.checks) expect(c.ok, "matrix check passes: " + c.nameKey);
        bool inverse = false;
        for (const auto& s : r.steps)
            if (s.titleKey == "step.title.invert_the_matrix") inverse = true;
        expect(inverse, "matrix workbench inverts an invertible matrix");
    }
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "2, 0, 0; 1, 3, 0; 4, 5, 6";
        Result r = solveTopic(req);
        expect(r.ok, "matrix workbench solves a 3x3 matrix");
        const std::string answer = r.solution ? toPretty(r.solution) : "";
        expect(answer.find("λ3 = 6") != std::string::npos, "3x3 eigenvalues are exact");
        for (const auto& c : r.checks) expect(c.ok, "3x3 matrix check passes");
    }
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "2, 1; 0, 2";
        Result r = solveTopic(req);
        expect(r.ok, "repeated eigenvalue matrix solves");
        const std::string answer = r.solution ? toPretty(r.solution) : "";
        expect(answer.find("λ2 = 2") != std::string::npos,
               "repeated eigenvalue is listed with its multiplicity");
        bool notDiagonal = false;
        for (const auto& s : r.steps)
            if (s.noteKey ==
                "step.note.the_matrix_is_not_diagonalizable_because_an_eigenvalue_lacks_enough_eigenvectors")
                notDiagonal = true;
        expect(notDiagonal, "deficient repeated eigenvalue is reported as not diagonalizable");
    }
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "0, -1; 1, 0";
        Result r = solveTopic(req);
        expect(r.ok, "rotation matrix solves");
        const std::string answer = r.solution ? toPretty(r.solution) : "";
        expect(answer.find("i") != std::string::npos, "rotation matrix has complex eigenvalues");
        bool complexNote = false, complexDiagonal = false;
        for (const auto& s : r.steps) {
            if (s.noteKey == "step.note.non_real_eigenvalues_come_in_conjugate_pairs")
                complexNote = true;
            if (s.noteKey ==
                "step.note.the_matrix_is_diagonalizable_over_the_complex_numbers_but_not_the_reals")
                complexDiagonal = true;
        }
        expect(complexNote && complexDiagonal,
               "rotation matrix is diagonalizable over C only");
    }
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "1, 2, 3; 4, 5, 6; 7, 8, 9";
        Result r = solveTopic(req);
        expect(r.ok, "singular matrix still has eigenvalues");
        bool singular = false, zeroDet = false;
        for (const auto& s : r.steps)
            if (s.noteKey == "step.note.a_singular_matrix_has_no_inverse") singular = true;
        for (const auto& c : r.checks)
            if (c.nameKey == "check.the_determinant_is_zero" && c.ok) zeroDet = true;
        expect(singular && zeroDet, "singular matrix reports no inverse");
    }
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "0, 0, 2; 1, 0, 0; 0, 1, 0";
        Result r = solveTopic(req);
        expect(r.ok, "irreducible cubic falls back to numeric roots");
        bool numeric = false;
        for (const auto& s : r.steps)
            if (s.noteKey == "step.note.some_eigenvalues_are_reported_numerically")
                numeric = true;
        expect(numeric, "numeric roots are labelled as approximate");
        for (const auto& c : r.checks) expect(c.ok, "numeric matrix checks pass");
    }
    {
        TopicRequest req;
        req.topic = "matrix_eigen";
        req.strs["matrix"] = "1, 2; 3";
        Result r = solveTopic(req);
        expect(!r.ok && r.errorCode == "bad_matrix", "non-square matrix is refused");
        req.strs["matrix"] = "1, x; 2, 3";
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "matrix_entry_invalid",
               "non-rational entry is refused");
        req.strs["matrix"] = "1, 2, 3, 4; 5, 6, 7, 8; 9, 10, 11, 12; 13, 14, 15, 16";
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "matrix_too_large", "4x4 matrix is refused");
    }

    // Systems and stability: phase portraits, critical points and
    // predator-prey equilibria.
    {
        TopicRequest req;
        req.topic = "phase_portrait";
        req.nums["a"] = 0.0;
        req.nums["b"] = 1.0;
        req.nums["c"] = -1.0;
        req.nums["d"] = 0.0;
        Result r = solveTopic(req);
        expect(r.ok, "phase portrait solves a linear centre");
        expect(r.typeId == "center", "centre is classified as a centre");
        expect(r.solution && toPretty(r.solution) == "centre", "centre is named");
        expect(r.steps.size() >= 5, "phase portrait lists its working");
        for (const auto& c : r.checks) expect(c.ok, "centre check passes: " + c.nameKey);
    }
    {
        TopicRequest req;
        req.topic = "phase_portrait";
        req.nums["a"] = 1.0;
        req.nums["b"] = 0.0;
        req.nums["c"] = 0.0;
        req.nums["d"] = -1.0;
        Result r = solveTopic(req);
        expect(r.ok && r.typeId == "saddle", "opposite real eigenvalues give a saddle");
        req.nums["a"] = -1.0;
        req.nums["b"] = 1.0;
        req.nums["c"] = -1.0;
        req.nums["d"] = -1.0;
        r = solveTopic(req);
        expect(r.ok && r.typeId == "stable_spiral", "damped rotation gives a stable spiral");
        req.nums["a"] = 0.0;
        req.nums["b"] = 0.0;
        req.nums["c"] = 0.0;
        req.nums["d"] = 0.0;
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "degenerate_system",
               "the zero matrix has no phase portrait");
        req.nums["a"] = 1e300;
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "coefficient_not_evaluable",
               "unrepresentable coefficients are refused");
    }
    {
        TopicRequest req;
        req.topic = "critical_points";
        Result r = solveTopic(req);
        expect(r.ok, "critical points solve the default system");
        int located = 0;
        for (const auto& s : r.steps)
            if (s.titleKey == "step.title.critical_point_at") ++located;
        expect(located == 3, "the default system has three critical points");
        for (const auto& c : r.checks) expect(c.ok, "critical point check passes: " + c.nameKey);
        req.strs["f"] = "1";
        req.strs["g"] = "1";
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "no_critical_points",
               "a constant field has no critical point");
        req.strs["f"] = "x";
        req.strs["g"] = "y";
        req.nums["xmin"] = 2.0;
        req.nums["xmax"] = -2.0;
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "bad_bounds", "reversed bounds are refused");
    }
    {
        TopicRequest req;
        req.topic = "predator_prey";
        Result r = solveTopic(req);
        expect(r.ok, "predator-prey integrates the default model");
        expect(r.typeId == "predator_prey", "predator-prey reports its own type");
        expect(r.solution != nullptr, "predator-prey reports the final populations");
        bool conserved = false;
        for (const auto& s : r.steps)
            if (s.titleKey == "step.title.check_the_conserved_quantity") conserved = true;
        expect(conserved, "predator-prey checks the conserved quantity");
        for (const auto& c : r.checks) expect(c.ok, "predator-prey check passes: " + c.nameKey);
        req.nums["a"] = -1.0;
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "bad_predator_prey_rates",
               "negative prey growth is refused");
        req.nums.clear();
        req.nums["x0"] = 0.0;
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "bad_initial_population",
               "zero initial prey is refused");
        req.nums.clear();
        req.nums["t"] = 0.0;
        r = solveTopic(req);
        expect(!r.ok && r.errorCode == "bad_time_interval",
               "a zero end time is refused");
    }

    {
        // A decimal coefficient owns its sign and leads the product; without
        // that a subtraction prints as "+ -1.5*...".
        Ex dec = Fn("decimal", {Num(Rational::fromDouble(-1.5))});
        Ex sum = Add({Mul(dec, Sym("x")), Mul(Num(2), Sym("y"))});
        const std::string printed = toPlain(sum);
        expect(printed.find("+ -") == std::string::npos &&
                   printed.find("- 1.5*x") != std::string::npos,
               "a decimal coefficient prints with its sign");
    }
    {
        // x^2 on [-pi, pi] has a0/2 = pi^2/3.  Simpson returns the decimal, so
        // the coefficient has to be recognised and shown exactly.
        TopicRequest req;
        req.topic = "fourier_series";
        req.strs["f"] = "x^2";
        req.nums["n"] = 3;
        Result r = solveTopic(req);
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(r.ok && sol.find("pi^2") != std::string::npos,
               "a Fourier coefficient keeps pi^2 exact");
    }
    {
        // r^2 - r + 1 has complex roots, and sqrt(3)/2 must not collapse into a
        // seven-digit rational recovered from a double.
        TopicRequest req;
        req.topic = "euler_equations";
        Result r = solveTopic(req);
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(r.ok && sol.find("1/2*sqrt(3)") != std::string::npos,
               "an Euler equation keeps sqrt(3)/2 exact");
    }
    {
        // A Frobenius series reads from its lowest power upward.
        TopicRequest req;
        req.topic = "series_frobenius";
        Result r = solveTopic(req);
        const std::string sol = r.solution ? toPlain(r.solution) : "";
        expect(r.ok && sol.rfind("sqrt(x)", 0) == 0,
               "a Frobenius series starts at its lowest power");
    }

    {
        // A computed value keeps enough digits to compare at 1e-9.
        Ex d = Fn("decimal", {Num(Rational::fromDouble(5.783185962946785)),
                              Num(12)});
        expect(toPlain(d).find("5.78318596295") != std::string::npos,
               "a computed value prints with enough precision");
    }
    {
        // Simpson should not print 1/4 as 0.2499999999 in the table.
        TopicRequest req;
        req.topic = "fourier_series";
        req.strs["f"] = "x^2";
        req.nums["n"] = 4;
        Result r = solveTopic(req);
        bool clean = false;
        for (const auto& s : r.steps)
            if (s.note.find("0.25\t") != std::string::npos) clean = true;
        expect(r.ok && clean, "the Fourier table snaps noise to the exact coefficient");
    }
    {
        // L{t cos t} needs the derivative rule, not a table lookup.
        TopicRequest req;
        req.topic = "laplace";
        req.strs["f"] = "t*cos(t)";
        Result r = solveTopic(req);
        expect(r.ok && r.solution &&
                   toPlain(r.solution) == "(s^2 - 1)/(s^2 + 1)^2",
               "L{t cos t} uses the derivative rule");
    }
    {
        // A polynomial times an exponential is a sum of shifted entries.
        TopicRequest req;
        req.topic = "laplace";
        req.strs["f"] = "exp(-t)*(t^2+1)";
        Result r = solveTopic(req);
        expect(r.ok && r.solution &&
                   toPlain(r.solution) == "((s + 1)^2 + 2)/(s + 1)^3",
               "L{e^(-t)(t^2+1)} sums the shifted entries");
    }
    {
        // Both Airy signs are solved, and the check is a real finite-difference
        // residual rather than the defining relation of the series.
        Result r = solve("y'' + x*y = 0");
        expect(r.ok && r.solution && toPlain(r.solution).find("airyai(-x)") != std::string::npos,
               "y'' + x y = 0 is solved with Airy functions");
        expect(r.ok && r.checks.size() == 1 && r.checks[0].ok,
               "the Airy solution passes the residual check");
    }
    {
        Result r = solve("y' = x + y^2");
        expect(r.ok && r.typeId == "riccati", "y' = x + y^2 is recognised as Riccati");
    }
    {
        // A parenthesised group after a variable multiplies; `x (dy/dx)` is
        // x·dy/dx, not a call to a function named x.
        Ex product = parseExpr("x (y+1)");
        expect(toPlain(product) == "x*(y + 1)",
               "a variable before a group multiplies");
        bool threw = false;
        try {
            parseExpr("foo(x)");
        } catch (...) {
            threw = true;
        }
        expect(threw, "a multi-letter call is still an unknown function");
    }
    {
        // The exact spelling a student types, with no explicit `*` and a
        // space before both parentheses.
        Result r = solve("x (dy/dx) - y^2 ln(x) + 2y ln(x) = ln (x)");
        expect(r.ok, "x (dy/dx) equation is solved");
        expect(r.typeId == "separable" || r.typeId == "riccati",
               "x (dy/dx) equation is classified");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "x (dy/dx) answer is verified");
    }
    {
        // Dividing by x leaves y' = (y²+1)ln(x)/x, which is separable even
        // though it also has Riccati shape.
        Result r = solve("x*y' - y^2*ln(x) = ln(x)");
        expect(r.ok, "x y' - y^2 ln x = ln x is solved");
        expect(r.typeId == "separable", "x y' - y^2 ln x = ln x is separable");
        const std::string s = r.solution ? toPlain(r.solution) : std::string();
        expect(s.find("atan(y)") != std::string::npos,
               "the answer separates as atan(y)");
        expect(s.find("ln(2)") == std::string::npos,
               "the scale from the evaluation point is gone");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "the separable answer is verified");
    }
    {
        // y' = y² with y(0) = 1 lives on the branch 1/(-x - C), which is
        // singular at x = 0.  Fitting C must not throw and must pick the
        // branch that passes through the point.
        Result r = solve("y' = y^2, y(0) = 1");
        expect(r.ok, "y' = y^2, y(0) = 1 is solved");
        expect(r.verified, "y' = y^2, y(0) = 1 is verified");
        const std::string branch = r.explicitY ? toPlain(r.explicitY) : std::string();
        expect(branch == "-1/(x - 1)" || branch == "1/(-x + 1)",
               "the branch is -1/(x - 1)");
    }
    {
        Result r = solve("y' = y^2, y(2) = 0");
        expect(r.ok, "y' = y^2, y(2) = 0 is solved");
        expect(r.explicitY && toPlain(r.explicitY) == "0",
               "the constant solution y = 0 covers the singular point");
    }
    {
        // t = 2√(q x) turns x y'' + ½ y' + (q/x) y = 0 into y_tt + y = 0.
        Result r = solve("2*x*y'' + y' + y = 0");
        expect(r.ok, "2 x y'' + y' + y = 0 is solved");
        const std::string s = r.solution ? toPlain(r.solution) : std::string();
        expect(s.find("cos(sqrt((2*x)))") != std::string::npos,
               "the scaled oscillator uses cos(sqrt(2x))");
        expect(r.checks.size() == 1 && r.checks[0].ok,
               "the scaled oscillator is verified");
    }
    {
        // A potential whose derivative is not the equation must be rejected
        // so the linear substitution can answer.
        Result r = solve("y' = sqrt(x+y)");
        expect(r.ok, "y' = sqrt(x + y) is solved");
        expect(r.typeId == "linear_sub", "y' = sqrt(x + y) is a linear substitution");
        expect(r.verified, "the linear-substitution answer is verified");
    }

    // Malformed expressions must be rejected, never read out of bounds. The
    // scanner's repair stage feeds exactly this kind of string to the parser,
    // and `sqrt()` used to index an empty argument list and crash the process.
    {
        const std::vector<std::string> junk = {
            "sqrt()", "sqrt()2+9)=)-1", "sin()", "log()", "deriv()",
            "x^)", "(", "2+", "((x)", "x**", "x^", "|x", "",
        };
        int rejected = 0;
        for (const std::string& text : junk) {
            try {
                (void)parseODEExpr(text, "x");
            } catch (...) {
                ++rejected;
            }
        }
        expect(rejected == static_cast<int>(junk.size()),
               "malformed expressions are rejected, not read out of bounds (" +
                   std::to_string(rejected) + "/" +
                   std::to_string(junk.size()) + ")");
    }

    // The system workbenches must read the same matrix text the linalg
    // workbenches do: "[[1,2],[3,4]]", "1,2;3,4" and "1 2; 3 4" are the same
    // 2x2 matrix, and a ragged row is rejected rather than padded.
    {
        const std::vector<std::string> forms = {
            "[[0,1],[-2,-3]]", "0,1;-2,-3", "0 1; -2 -3", "[0 1; -2 -3]"};
        for (const auto& form : forms) {
            TopicRequest req;
            req.topic = "system_fundamental";
            req.strs["matrix"] = form;
            Result r = solveTopic(req);
            expect(r.ok, "system_fundamental accepts matrix form " + form);
            expect(r.checks.size() >= 2 && r.checks[0].ok,
                   "Phi(0) is the identity for matrix form " + form);
        }
        TopicRequest ragged;
        ragged.topic = "system_fundamental";
        ragged.strs["matrix"] = "1 2; 3";
        Result bad = solveTopic(ragged);
        expect(!bad.ok && bad.errorCode == "bad_matrix",
               "a ragged matrix row is rejected");
    }

    {
        // A numeric parameter beyond the int64 range used to reach
        // Rational::fromDouble, whose cast was undefined behaviour (and could
        // wrap to INT64_MIN); it must refuse, not crash.
        TopicRequest req;
        req.topic = "falling_body";
        req.nums["k"] = 9.223372036854776e18;
        req.nums["x0"] = 0.5;
        Result r = solveTopic(req);
        expect(!r.ok, "falling_body with k = 2^63 refuses");
        expect(r.errorCode == "integer_overflow",
               "falling_body reports integer_overflow");
    }
    {
        TopicRequest req;
        req.topic = "transcendental";
        req.nums["a"] = 9.223372036854776e18;
        Result r = solveTopic(req);
        expect(!r.ok, "transcendental at a = 2^63 refuses");
        expect(r.errorCode == "integer_overflow",
               "transcendental reports integer_overflow");
        expect(!r.errorDetail.empty(),
               "the overflow refusal carries an explanation");
        expect(r.errorDetail.find("Taylor") == std::string::npos,
               "the overflow detail is not replaced by the point message");
        // A point where no expansion exists keeps the point message; the
        // refusal must never be silent.
        TopicRequest atZero;
        atZero.topic = "transcendental";
        atZero.strs["f"] = "x^2*ln(x)";
        atZero.nums["a"] = 0.0;
        Result zero = solveTopic(atZero);
        expect(!zero.ok, "transcendental at a singular point refuses");
        expect(!zero.errorDetail.empty(),
               "the singular-point refusal carries an explanation");
    }
    {
        // The C ABI must return a decodable document even when the request
        // carries a malformed UTF-8 byte that is echoed back in the variable
        // name.
        const char payload[] =
            "{\"mode\":\"limit\",\"matrix\":null,\"x\":\"in\xF4\",\"f\":\"inf\"}";
        char* text = ode_solve(payload);
        expect(text != nullptr, "ode_solve answers a malformed request");
        if (text) {
            const std::string response(text);
            ode_free(text);
            expect(validUtf8(response), "the response is valid UTF-8");
            expect(response.find("\xEF\xBF\xBD") != std::string::npos,
                   "the invalid byte became U+FFFD");
        }
    }
    {
        // Legendre Q_1 carries ln((1+x)/(1-x)); the denominator used to
        // collapse to x, giving ln((1+x)/x).
        Result r = solve("(1 - x^2)*y'' - 2*x*y' + 2*y = 0");
        expect(r.ok && r.verified, "Legendre Q_1 solves and verifies");
        if (r.solution) {
            const std::string p = toPlain(r.solution);
            expect(p.find("(x + 1)") != std::string::npos &&
                       p.find("(-x + 1)") != std::string::npos,
                   "Legendre Q_1 uses the (1+x)/(1-x) logarithm");
        }
    }
    {
        // A non-integer coefficient must not enter the Hermite/Chebyshev
        // polynomials just because its numerator is even or a square.
        const char* equations[] = {
            "y'' - 2*x*y' + (2/3)*y = 0",
            "(1 - x^2)*y'' - x*y' + (9/4)*y = 0",
        };
        for (const char* equation : equations) {
            Result r = solve(equation);
            const bool accepted = r.ok &&
                                  !r.checks.empty() && r.checks.back().ok;
            expect(!accepted,
                   std::string("non-integer special coefficient is not accepted: ") +
                       equation);
        }
    }
    {
        // A repeated root of the parameter derivative has no square root to
        // divide by, but the envelope y = 0 is still well defined.
        Result r = solveEnvelope("y = (c - x)^3");
        expect(r.ok && r.envelope.size() == 1,
               "a zero-discriminant family has one envelope");
        if (!r.envelope.empty())
            expect(toPlain(r.envelope[0]) == "y",
                   "the zero-discriminant envelope is y = 0");
    }
    {
        // 1/sech(x) is cosh(x); the old textual rewrite produced 1/1/cosh(x).
        expect(toPlain(parseExpr("1/sech(x)")) == "cosh(x)",
               "1/sech(x) is cosh(x)");
        bool rejected = false;
        try {
            parseExpr("1.2.3");
        } catch (const std::exception&) {
            rejected = true;
        }
        expect(rejected, "a number with two decimal points is rejected");
        const std::string tenth = toPlain(parseODEExpr("y^(10)", "x"));
        expect(std::count(tenth.begin(), tenth.end(), '\'') == 10,
               "y^(10) is ten primes in derivative-aware parsing");
        expect(toPlain(parseExpr("y^(10)")) == "y^10",
               "plain expression parsing keeps y^(10) as a power");
        expect(toPlain(parseODEExpr("y^(11)", "x")) == "y^11",
               "a derivative order above the cap stays a power");
        expect(toPlain(parseExpr("y^(999999999)")) == "y^999999999",
               "a huge derivative order is not expanded");
        Result ic = solve("y' = y, y^(20)(0) = 1");
        expect(!ic.ok, "an initial condition above the order cap is refused");
    }
    {
        // The display converter is recursive; a long run of parentheses must
        // be refused, not overflow the stack.
        std::string deep(400, '(');
        deep += "x";
        deep += std::string(400, ')');
        expect(toLatexText(deep).empty(),
               "deeply nested display text is refused without crashing");
    }
    // Core regression fixes: initial-value problems that integrate to
    // logarithmic or implicit families now resolve the explicit branch.
    {
        struct IvpCase {
            const char* input;
            const char* what;
            double at;
            double want;
        };
        const IvpCase cases[] = {
            {"y' = (1.22482328119898)*y*(1 - y/(3.16258719718805)), "
             "y(0) = 0.632517439437611",
             "logistic IVP with long decimals", 2.0, 2.3508479463},
            {"y' = -(0.622822929667714)*sqrt(y), y(0) = 2.02774804373356",
             "sqrt(y) separable IVP", 1.0, 1.23783140603},
            {"y' = -(0.804982131740849)*y^2, y(0) = 1.22078964851492",
             "y^2 separable IVP", 1.5, 0.49343359864},
            {"y' = (1.313)*y - (0.3)*y^2, y(0) = 3.2922",
             "logistic IVP with short coefficients", 0.8, 3.9244693183234607},
            {"y' = (0.4693)*y - (0.1146)*y^3, y(0) = 1.0169",
             "cubic Bernoulli IVP", 0.8, 1.3070603720240126},
            {"y' = 1 + y^2, y(0) = 0.704702470722123",
             "Riccati IVP with long-decimal initial value", 0.5, 2.03409062084},
        };
        for (const auto& c : cases) {
            Result r = solve(c.input);
            expect(r.ok, std::string(c.what) + " solves");
            expect(r.isExplicit && r.explicitY,
                   std::string(c.what) + " resolves an explicit branch");
            bool checksOk = !r.checks.empty();
            for (const auto& chk : r.checks) checksOk = checksOk && chk.ok;
            expect(checksOk, std::string(c.what) + " passes its checks");
            std::map<std::string, double> vars{{"x", c.at}};
            bool ok = false;
            const double got =
                r.explicitY ? evalReal(r.explicitY, vars, &ok) : 0.0;
            expect(ok && std::fabs(got - c.want) <=
                             1e-6 * (1.0 + std::fabs(c.want)),
                   std::string(c.what) + " matches the reference value");
        }
    }
    {
        const char* highOrders[] = {
            "y''''' - 3.2*y''' + 1.92*y'' + 0.4864*y' - 0.3072*y = 0, "
            "y'(0) = 0.64, y''(0) = 2.048, y'''(0) = -0.2816, "
            "y''''(0) = 4.68992, y(0) = 1.4",
            "y'''''' + 0.2*y''''' - 6.31*y'''' - 0.652*y''' + 9.656*y'' - "
            "0.592*y' - 1.664*y = 0, y'(0) = -1.99, y''(0) = 3.855, "
            "y'''(0) = -7.8721, y''''(0) = 13.40679, "
            "y'''''(0) = -29.435809, y(0) = 2.1",
        };
        for (const char* input : highOrders) {
            Result r = solve(input);
            expect(r.ok && r.isExplicit && r.verified,
                   "order 5/6 constant-coefficient ODE with decimals solves");
            if (r.explicitY) {
                std::map<std::string, double> vars{{"x", 0.0}};
                bool ok = false;
                const double y0 = evalReal(r.explicitY, vars, &ok);
                expect(ok, "order 5/6 solution evaluates at zero");
                (void)y0;
            }
        }
    }
    {
        TopicRequest req;
        req.topic = "predator_prey";
        req.lang = "en";
        req.nums = {{"a", 1.1}, {"b", 0.4}, {"c", 0.2}, {"d", 0.3},
                    {"x0", 2.0}, {"y0", 1.5}, {"t", 1.0}};
        Result r = solveTopic(req);
        expect(r.ok && r.verified, "predator-prey solves with explicit rates");
        expect(r.normalized &&
                   toPlain(r.normalized) ==
                       "x' = 1.1 x - 0.4 x y,  y' = 0.2 x y - 0.3 y",
               "predator-prey uses x' = a x - b x y, y' = c x y - d y");
        bool invariantOk = false;
        bool coexistenceOk = false;
        for (const auto& s : r.steps) {
            const std::string math = s.math ? toPlain(s.math) : std::string();
            if (s.titleKey == "step.title.find_the_equilibria" &&
                math.find("E* = (1.5, 2.75)") != std::string::npos)
                coexistenceOk = true;
            if (s.titleKey == "step.title.check_the_conserved_quantity" &&
                math.find("H = 0.2 x - 0.3 ln x + 0.4 y - 1.1 ln y") !=
                    std::string::npos)
                invariantOk = true;
        }
        expect(coexistenceOk,
               "predator-prey coexistence is (d/c, a/b) = (1.5, 2.75)");
        expect(invariantOk,
               "predator-prey invariant uses c x - d ln x + b y - a ln y");
        for (const auto& c : r.checks)
            expect(c.ok, "predator-prey check passes: " + c.nameKey);
    }
    {
        Ex compact = parseODEExprCompact("0.12345678901234567*x", "x");
        std::map<std::string, double> vars{{"x", 1.0}};
        bool ok = false;
        const double value = evalReal(compact, vars, &ok);
        expect(ok && std::fabs(value - 0.123456789) < 1e-8,
               "compact ODE parsing keeps long decimal values accurate");
    }
    if (failures == 0) {
        std::cout << "All ODE regression tests passed.\n";
        return 0;
    }
    std::cout << failures << " regression failure(s).\n";
    return 1;
}
