// Regression tests for derivatives, definite integrals and improper integrals.
// SPDX-License-Identifier: Apache-2.0
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static bool closeTo(const Ex& e, double want, double tol = 1e-9) {
    if (!e) return false;
    bool ok = false;
    const double got = evalReal(e, {}, &ok);
    return ok && std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want));
}

static bool closeAt(const Ex& e, double x, double want, double tol = 1e-9) {
    if (!e) return false;
    bool ok = false;
    const double got = evalReal(e, {{"x", x}}, &ok);
    return ok && std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want));
}

static Result definite(const std::string& f, const std::string& lo, const std::string& hi) {
    return integrateMulti(f, {"x"}, true, {lo}, {hi}, "en");
}

int main() {
    {
        // Repeated integration by parts for a log power.
        Result r = integrateExpression("ln(x)^2", "x", "en");
        expect(r.ok && r.closedForm, "ln(x)^2 integrates in closed form");
        if (r.ok && r.solution) {
            Ex back = diff(r.solution, "x");
            expect(numericallyZero(
                       Add(back, Mul(Num(-1), parseExpr("ln(x)^2"))), {"x"}, 8, 1e-7),
                   "the ln(x)^2 antiderivative differentiates back to ln(x)^2");
        }
    }
    {
        // u = ln(x)^2, dv = x dx: the parts heuristic must not pick u = x.
        Result r = integrateExpression("x*ln(x)^2", "x", "en");
        expect(r.ok && r.closedForm, "x*ln(x)^2 integrates in closed form");
    }
    {
        // The exp·sin table entry must not swallow a third x-dependent factor.
        // It used to integrate only e^x·sin(x) and drop the polynomial.
        for (const char* f : {"x*e^x*sin(x)", "x^2*e^x*sin(x)",
                              "x*e^x*cos(x)", "x*e^(2*x)*cos(3*x)"}) {
            Result r = integrateExpression(f, "x", "en");
            expect(r.ok && r.closedForm, std::string(f) + " integrates in closed form");
            if (!r.ok || !r.solution) continue;
            Ex back = diff(r.solution, "x");
            const bool residual = numericallyZero(
                Add(back, Mul(Num(-1), parseExpr(f))), {"x"}, 8, 1e-7);
            expect(residual, std::string(f) + " antiderivative differentiates back");
        }
    }
    {
        // Parts leaves x^2/sqrt(1-x^2); the reduction formula must finish it.
        Result r = integrateExpression("x*asin(x)", "x", "en");
        expect(r.ok && r.closedForm && r.verified,
               "x*asin(x) integrates in a verified closed form");
    }
    {
        // The reduction formula scales the I_(n-2) term by C/k, so a circle of
        // radius 2 checks the normalisation, not only the n = 1, 2 cases.
        Result r = integrateExpression("x^4/sqrt(4-x^2)", "x", "en");
        expect(r.ok && r.closedForm && r.verified,
               "x^4/sqrt(4-x^2) integrates with the right normalisation");
    }
    // ---------------------------------------------------------- derivatives
    {
        Result r = derivativeExpression("x^6", "x", 5, "en");
        expect(r.ok, "5th derivative of x^6 succeeds");
        expect(r.order == 5, "order is not clamped to 3");
        expect(closeAt(r.solution, 2.0, 1440.0), "5th derivative of x^6 is 720x");
        expect(r.steps.size() == 6, "5th derivative emits rules + five derivative steps");
    }
    {
        Result r = derivativeExpression("x^10", "x", 10, "en");
        expect(r.ok, "10th derivative is accepted");
        expect(closeTo(r.solution, 3628800.0), "10th derivative of x^10 is 10!");
    }
    {
        Result r = derivativeExpression("x^3", "x", 0, "en");
        expect(!r.ok, "order 0 is rejected explicitly");
        expect(r.errorCode == "derivative_order", "order 0 reports the order code");
    }
    {
        Result r = derivativeExpression("x^3", "x", 11, "en");
        expect(!r.ok, "order 11 is rejected explicitly");
        expect(r.errorCode == "derivative_order", "order 11 reports the order code");
    }
    {
        Result r = derivativeExpression("x^2 + y^2 = 4", "x", 4, "en");
        expect(r.ok, "implicit derivative of order 4 succeeds");
        expect(r.order == 4, "implicit order is reported");
    }
    {
        Result r = derivativeExpression("x^2 + a^2 = y^2", "x", 1, "en");
        expect(r.ok, "implicit derivative with a parameter succeeds");
        expect(r.solution && toPlain(r.solution) == "x/y",
               "implicit derivative treats y as the dependent variable");
    }
    {
        // The total derivative substitutes -F_x/F_y for every y, so the tree
        // grows by an order of magnitude per step.  Before the bound this
        // order-10 request ran for minutes; it must refuse immediately.
        Result huge = derivativeExpression("y' = sin(x*y)", "x", 10, "en");
        expect(!huge.ok, "an oversized implicit derivative is refused");
        expect(huge.errorCode == "too_complex",
               "the oversized implicit derivative reports too_complex");
        Result normal = derivativeExpression("x^2 + y^2 = 4", "x", 2, "en");
        expect(normal.ok, "an ordinary implicit derivative is untouched");
    }

    // ------------------------------------------------- definite integrals
    {
        Result r = definite("sin(x)", "0", "pi");
        expect(r.ok, "proper definite integral succeeds");
        expect(closeTo(r.solution, 2.0), "integral of sin over [0,pi] is 2");
        expect(!r.improper && !r.divergent, "proper integral is not marked improper");
    }
    {
        Result r = definite("1/x^2", "-1", "1");
        expect(r.ok, "singular definite integral is analysed");
        expect(r.divergent, "integral of 1/x^2 over [-1,1] diverges");
        expect(r.solution == nullptr, "divergent integral has no finite answer");
    }
    {
        Result r = definite("1/x", "-1", "1");
        expect(r.ok, "1/x over [-1,1] is analysed");
        expect(r.divergent, "integral of 1/x over [-1,1] diverges");
    }
    {
        Result r = definite("1/(x-0.5)", "0", "1");
        expect(r.ok, "interior pole is analysed");
        expect(r.divergent, "integral across 1/(x-1/2) diverges");
    }
    {
        Result r = definite("tan(x)", "0", "pi");
        expect(r.ok, "tan singularity is analysed");
        expect(r.divergent, "integral of tan over [0,pi] diverges");
    }
    {
        Result r = definite("1/sqrt(x)", "0", "1");
        expect(r.ok, "convergent improper integral succeeds");
        expect(!r.divergent, "1/sqrt(x) converges at 0");
        expect(r.improper, "1/sqrt(x) is flagged as improper");
        expect(closeTo(r.solution, 2.0), "integral of 1/sqrt(x) over [0,1] is 2");
    }
    {
        Result r = definite("ln(x)", "0", "1");
        expect(r.ok, "logarithmic endpoint singularity is analysed");
        expect(r.improper, "ln(x) at 0 is improper");
        expect(closeTo(r.solution, -1.0), "integral of ln(x) over [0,1] is -1");
    }
    {
        Result r = definite("1/x^2", "1", "inf");
        expect(r.ok, "improper integral with an infinite bound succeeds");
        expect(r.improper, "infinite bound is flagged as improper");
        expect(closeTo(r.solution, 1.0), "integral of 1/x^2 over [1,inf) is 1");
    }
    {
        Result r = definite("1/x", "1", "inf");
        expect(r.ok, "divergent infinite integral is analysed");
        expect(r.divergent, "integral of 1/x over [1,inf) diverges");
    }
    {
        Result r = definite("1/(x^2+1)", "-inf", "inf");
        expect(r.ok, "Gaussian-type integral over the whole line succeeds");
        expect(closeTo(r.solution, 3.14159265358979323846, 1e-12),
               "integral of 1/(1+x^2) over the line is pi");
    }
    {
        Result r = definite("sin(x)/x", "0", "1");
        expect(r.ok, "removable singularity does not block quadrature");
        expect(!r.improper, "sin(x)/x is not marked improper");
        expect(r.hasNumeric && std::fabs(r.numericValue - 0.946083070367) < 1e-6,
               "sin(x)/x over [0,1] is about 0.946083");
    }

    {
        // sqrt(a*x + b) is x = (u^2 - b)/a and dx = 2u/a du.  The swapped
        // form rejected sqrt(2*x) and produced wrong antiderivatives.
        Result r = integrateExpression("sqrt(2*x)", "x", "en");
        expect(r.ok && r.closedForm, "sqrt(2*x) integrates in closed form");
        if (r.ok && r.solution) {
            Ex back = diff(r.solution, "x");
            expect(numericallyZero(Add(back, Mul(Num(-1), parseExpr("sqrt(2*x)"))),
                                   {"x"}, 8, 1e-7),
                   "the sqrt(2*x) antiderivative differentiates back");
        } else {
            expect(false, "sqrt(2*x) has a usable antiderivative");
        }
    }
    {
        // A fractional exponent must not be read as the integer power.
        Result a = integrateExpression("sin(x)^(2/3)", "x", "en");
        Result b = integrateExpression("sec(x)^(3/2)", "x", "en");
        expect(!a.closedForm, "sin(x)^(2/3) is not integrated as sin(x)^2");
        expect(!b.closedForm, "sec(x)^(3/2) is not integrated as sec(x)^3");
        // Two sine factors are handled by product-to-sum.
        Result c = integrateExpression("sin(x)*sin(3*x)", "x", "en");
        expect(c.ok && c.closedForm, "sin(x)*sin(3*x) integrates by product-to-sum");
        if (c.ok && c.solution) {
            Ex back = diff(c.solution, "x");
            expect(numericallyZero(Add(back, Mul(Num(-1), parseExpr("sin(x)*sin(3*x)"))),
                                   {"x"}, 8, 1e-7),
                   "the product-to-sum antiderivative differentiates back");
        } else {
            expect(false, "sin(x)*sin(3*x) has a usable antiderivative");
        }
    }
    {
        // A repeated quadratic factor: ∫ dx/(x+1)^2 = -1/(x+1).
        Result r = integrateExpression("1/(x^2+2*x+1)", "x", "en");
        expect(r.ok && r.closedForm, "a repeated quadratic denominator integrates");
        if (r.ok && r.solution) {
            Ex back = diff(r.solution, "x");
            expect(numericallyZero(
                       Add(back, Mul(Num(-1), parseExpr("1/(x^2+2*x+1)"))),
                       {"x"}, 8, 1e-7),
                   "the repeated-quadratic antiderivative differentiates back");
        }
        Result d = definite("1/(x^2+2*x+1)", "0", "1");
        expect(d.ok && closeTo(d.solution, 0.5),
               "the repeated-quadratic definite integral is 1/2");
    }
    {
        // Reversing the bounds must not hide a pole between them.
        Result divergent = definite("1/(x-1.5)^2", "2", "1");
        expect(divergent.ok && divergent.divergent,
               "a reversed interval still finds its interior pole");
        Result negated = definite("1/x", "2", "1");
        expect(negated.ok && closeTo(negated.solution, -std::log(2.0)),
               "reversing the bounds negates the integral");
    }

    if (failures) {
        std::cout << failures << " calculus test(s) failed\n";
        return 1;
    }
    std::cout << "All calculus tests passed\n";
    return 0;
}
