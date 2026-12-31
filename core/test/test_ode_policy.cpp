// Method-selection policy for linear non-homogeneous equations.
//
// The policy (docs/engine/ode_method_selection.md): solve the complementary equation
// first; use undetermined coefficients when the coefficients are constant and
// the forcing is eligible; use variation of parameters otherwise; keep
// non-elementary integrals exact; do not route constant-coefficient equations
// to reduction of order just because y is missing.
#include "odecore.h"
#include "foundation/model/solver.hpp"
#include "foundation/expression/expr.hpp"

#include <iostream>
#include <string>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static Result solve(const std::string& input) { return solveODE(input); }

static void check(const std::string& input, const std::string& type,
                  const std::string& method) {
    Result r = solve(input);
    expect(r.ok, input + " solved");
    expect(r.typeId == type,
           input + " type is " + type + " (got " + r.typeId + ")");
    expect(r.method == method,
           input + " method is " + method + " (got " + r.method + ")");
}

int main() {
    // Missing y, constant coefficients: direct method, not reduction.
    check("y'' + y' = e^x", "linear_cc", "undetermined_coefficients");
    check("y''' + y'' = x + 1", "linear_cc", "undetermined_coefficients");
    check("y'' + 2y' = x^2 + x", "linear_cc", "undetermined_coefficients");
    // Homogeneous, missing y: characteristic equation, not reduction.
    check("y'' - 3y' = 0", "linear_cc", "characteristic_equation");
    check("y'''' - y = 0", "linear_cc", "characteristic_equation");
    check("y''' - y'' = 0", "linear_cc", "characteristic_equation");

    // Variation of parameters, including non-elementary integrals kept exact.
    check("y'' + y = sec(x)", "linear_cc", "variation_of_parameters");
    check("y'' - y = tan(x)", "linear_cc", "variation_of_parameters");
    check("y'' - 5y' + 6y = sec(x)", "linear_cc", "variation_of_parameters");
    {
        Result r = solve("y'' - y = tan(x)");
        expect(r.ok, "y''-y=tan(x) solved");
        expect(!r.closedForm, "non-elementary integral stays open");
        const std::string plain = toPlain(r.solution);
        expect(plain.find("Integral(") != std::string::npos,
               "the open integral is kept as an exact node");
    }
    {
        Result r = solve("y'' + y = sec(x)");
        expect(r.ok, "y''+y=sec(x) solved");
        expect(r.closedForm, "sec(x) against a complex root pair is elementary");
    }
    // A complex root pair with a non-elementary quotient: the two Cramer rows
    // only cancel after sin^2 + cos^2 = 1, which simplify() need not see.
    for (const char* input : {"y'' + y = 1/x", "y'' + y = ln(x)",
                              "y'' + y = exp(x)/x"}) {
        Result r = solve(input);
        expect(r.ok, std::string(input) + " solved");
        expect(r.method == "variation_of_parameters",
               std::string(input) + " uses variation of parameters");
        expect(!r.closedForm, std::string(input) + " stays open");
        expect(toPlain(r.solution).find("Integral(") != std::string::npos,
               std::string(input) + " keeps an exact Integral node");
    }

    // Trig powers are products of sines and cosines: UC-eligible.
    check("y'' + y = cos(x)^2", "linear_cc", "undetermined_coefficients");
    check("y'' + y = sin(x)^2", "linear_cc", "undetermined_coefficients");
    check("y'' + y = sin(x)^3", "linear_cc", "undetermined_coefficients");
    check("y'' + y = sin(x) cos(x)", "linear_cc",
          "undetermined_coefficients");

    // Cauchy-Euler, including the missing-y form.
    check("x^2 y'' + 2x y' = x^3", "linear_higher", "cauchy_euler");
    check("x^2 y'' + x y' - y = x^2", "linear_higher", "cauchy_euler");
    check("x^2 y'' + x y' - y = 0", "linear_higher", "cauchy_euler");

    // First-order method names.
    check("y' + y = x", "linear", "integrating_factor");
    check("y' = y/x", "separable", "separable");
    check("y' + y = x y^2", "bernoulli", "bernoulli");

    // The particular solution is verified by substitution before it is shown.
    for (const char* input :
         {"y'' + y' = e^x", "y''' + y'' = x + 1", "y'' + y = cos(x)^2",
          "x^2 y'' + 2x y' = x^3"}) {
        Result r = solve(input);
        expect(r.ok && !r.checks.empty() && r.checks[0].ok,
               std::string(input) + " solution verified by substitution");
    }

    // Every result type the UI can receive needs an English fallback label: the
    // badge uses it when a translation is missing.  The core itself stays
    // language-free (L0), so the Persian label must come from the app
    // catalogue (`ui.type.*`) and `typeNameFa` stays empty.
    for (const char* id : {"derivative", "derivative_implicit", "integral",
                           "integral_definite", "integral_multiple",
                           "integral_multiple_definite", "limit", "continuity",
                           "equation", "expression", "factored", "matrix",
                           "pde_hyperbolic", "pde_elliptic", "pde_parabolic"}) {
        expect(!typeNameEn(id).empty(), std::string("a name exists for ") + id);
    }
    expect(typeNameEn("separable") == "Separable", "the type name is English");
    expect(typeNameFa("separable").empty(),
           "the core carries no Persian text (L0)");
    expect(typeNameEn("prob_binomial").empty() && typeNameFa("prob_binomial").empty(),
           "a topic id has no badge name");
    expect(typeNameEn("").empty() && typeNameFa("").empty(),
           "an empty id has no name");

    if (failures == 0) {
        std::cout << "All ODE policy tests passed.\n";
        return 0;
    }
    std::cout << failures << " policy failure(s).\n";
    return 1;
}
