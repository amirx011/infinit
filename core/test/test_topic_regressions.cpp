// Regression cases found by the phase-3 topic corpus.
//
// Each block names the defect it pins down, so a later change that reintroduces
// it fails with the topic and the input in the message.
#include "foundation/expression/expr.hpp"
#include "workbenches/topics.hpp"

#include <iostream>
#include <map>
#include <string>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static Result solve(const std::string& topic,
                    const std::map<std::string, double>& nums = {},
                    const std::map<std::string, std::string>& strs = {}) {
    TopicRequest req;
    req.topic = topic;
    req.lang = "en";
    req.nums = nums;
    req.strs = strs;
    return solveTopic(req);
}

static bool allChecksOk(const Result& r) {
    if (r.checks.empty()) return false;
    for (const auto& c : r.checks)
        if (!c.ok) return false;
    return true;
}

static std::string solutionText(const Result& r) {
    return r.solution ? toPlain(r.solution) : std::string();
}

int main() {
    {
        // A profile given on y = 0 may not depend on y: the old code carried it
        // along a characteristic and returned a solution whose own residual
        // check failed.
        Result r = solve("pde_characteristics", {{"a", 1}, {"b", 1}, {"p", 0}, {"q", 0}},
                         {{"f", "x*y"}});
        expect(!r.ok && r.errorCode == "bad_profile",
               "pde_characteristics refuses a y-dependent profile");

        r = solve("pde_characteristics", {{"a", 1}, {"b", 1}, {"p", 0}, {"q", 0}},
                  {{"f", "x^2"}});
        expect(r.ok && allChecksOk(r), "pde_characteristics verifies x^2");
        const Ex profile = substitute(r.solution, "y", Num(0));
        expect(toPlain(simplify(profile)) == "x^2",
               "pde_characteristics recovers x^2 on the initial line");
    }
    {
        Result r = solve("pde_first_order", {{"a", 1}, {"b", 1}, {"c", 0}},
                         {{"f", "x*y"}});
        expect(!r.ok && r.errorCode == "bad_profile",
               "pde_first_order refuses a y-dependent profile");
    }
    {
        // Irrational eigenvalues of a real 2x2 still have a closed-form e^{At};
        // the old code refused them as irrational_eigenvalues.
        Result r = solve("system_fundamental", {}, {{"matrix", "[[1,2],[1,1]]"}});
        expect(r.ok, "system_fundamental solves irrational 2x2 eigenvalues");
        expect(allChecksOk(r), "the irrational 2x2 fundamental matrix verifies");
        expect(solutionText(r).find("sqrt(2)") != std::string::npos,
               "the irrational 2x2 answer keeps sqrt(2) exact");
    }
    {
        // A line of equilibria is a legitimate answer: the non-hyperbolic
        // points must be flagged, not turned into a failing check.
        Result r = solve("local_linearization", {{"xmin", -3}, {"xmax", 3},
                                                 {"ymin", -3}, {"ymax", 3}},
                         {{"f", "x - x^2 - x*y"}, {"g", "y - y^2 - x*y"}});
        expect(r.ok, "local_linearization solves a continuum of equilibria");
        expect(allChecksOk(r),
               "non-hyperbolic equilibria do not fail a check");
    }
    {
        // The larger indicial root always has a series.  The old code built the
        // smaller root first and silently stopped at the integer resonance,
        // presenting a truncated expression that was not a solution.
        Result r = solve("series_frobenius", {{"x0", 0}, {"terms", 8}},
                         {{"p", "0"}, {"q", "(x-2)/x^2"}});
        expect(r.ok, "series_frobenius solves an integer-difference case");
        expect(allChecksOk(r), "the larger-root Frobenius series verifies");
        expect(!r.closedForm, "an integer difference needs a logarithm");
        expect(r.functions.size() >= 2 &&
                   r.functions[1].find("y2 = ") == 0 &&
                   r.functions[1].find("ln(abs(x))") != std::string::npos,
               "the smaller root is given by an explicit logarithmic series");

        r = solve("series_frobenius", {{"x0", 0}, {"terms", 10}},
                  {{"p", "1/x"}, {"q", "(x-4)/x^2"}});
        expect(r.ok, "series_frobenius does not overflow on a long series");
        expect(allChecksOk(r), "the long Frobenius series verifies");
    }
    {
        // Bessel with nu = 1/2: the indicial roots 1/2 and -1/2 differ by an
        // integer, but the recurrence's numerator vanishes at the resonance,
        // so the second series exists without a logarithm.
        Result r = solve("series_frobenius", {{"x0", 0}, {"terms", 9}},
                         {{"p", "1/x"}, {"q", "1 - 1/(4*x^2)"}});
        expect(r.ok && r.closedForm,
               "the half-order Bessel equation needs no logarithm");
        expect(allChecksOk(r), "both half-order Bessel series verify");
        expect(r.functions.size() >= 2, "two series are reported");
    }
    {
        // A partial sum converges like 1/N near a jump; the old tolerance
        // rejected every small-N request.
        Result r = solve("fourier_convergence", {{"L", 2}, {"N", 5}, {"x0", 0.6}},
                         {{"f", "x"}});
        expect(r.ok && allChecksOk(r),
               "fourier_convergence accepts a correct partial sum at small N");
    }
    {
        // x0 = 1e308 used to make the periodic wrap loop forever: adding 2L
        // to such a large double is lost to rounding, so the loop never ended.
        Result r = solve("fourier_convergence", {{"x0", 1e308}}, {{"f", "sin(x)"}});
        expect(r.ok, "fourier_convergence accepts an astronomically large x0");
        Result far = solve("fourier_series", {{"x0", -1e308}}, {{"f", "x"}});
        expect(far.ok, "fourier_series accepts an astronomically small x0");
    }
    {
        // RK4 is exact for a polynomial right-hand side, so both errors are at
        // round-off and the observed order is meaningless.
        Result r = solve("error_convergence",
                         {{"x0", 0}, {"y0", 1}, {"h", 0.1}, {"n", 10},
                          {"method", 3}},
                         {{"f", "2*x"}, {"exact", "x^2 + 1"}});
        expect(r.ok && allChecksOk(r),
               "error_convergence accepts round-off errors for RK4");
    }
    {
        // A constant numerator was pulled out of the table lookup and then the
        // generic partial-fraction path applied it a second time, so
        // 2/((s-2)^2+4) came back twice too large.
        Result r = solve("inverse_laplace", {}, {{"F", "2/((s-2)^2+4)"}});
        expect(r.ok && allChecksOk(r), "inverse_laplace verifies the shifted sine");
        expect(solutionText(r) == "exp(2*t)*sin(2*t)",
               "2/((s-2)^2+4) inverts to e^(2t) sin(2t)");
        r = solve("inverse_laplace", {}, {{"F", "3/((s-2)^2+9)"}});
        expect(solutionText(r) == "exp(2*t)*sin(3*t)",
               "3/((s-2)^2+9) inverts to e^(2t) sin(3t)");
    }
    {
        // An eigenvector's sign is arbitrary, but the printed coefficient table
        // is read as an expansion in sin(n pi (x-a)/L).  With the sign left to
        // the solver, c_2 came out with the opposite sign from f_2/lambda_2 and
        // the table could not be reconstructed.
        Result r = solve("bvp_nonhomogeneous", {{"a", 0}, {"b", 1}, {"alpha", 0},
                                                {"beta", 0}, {"N", 60}},
                         {{"p", "2"}, {"q", "0"}, {"f", "x"}});
        expect(r.ok && allChecksOk(r), "bvp_nonhomogeneous verifies p=2, f=x");
        const std::string table = r.functions.size() > 1 ? r.functions[1] : "";
        expect(table.find("c_2 = -") != std::string::npos,
               "the second mode keeps the sign of its projection");
    }
    {
        // sqrt(A/C) was rounded to a six-digit rational, so the printed
        // solution did not satisfy A u_xx + C u_yy = 0.
        Result r = solve("pde_separation", {{"A", 2}, {"C", 1}, {"L", 2}, {"n", 2}},
                         {});
        expect(r.ok && allChecksOk(r), "pde_separation verifies sqrt(2) modes");
        expect(solutionText(r).find("sqrt(2)") != std::string::npos,
               "the irrational frequency stays exact");
    }
    {
        // The answer of the transcendental workbench is the Taylor polynomial.
        // With no expansion about a (x^2 ln x about 0), the old code returned
        // the antiderivative in its place and left a failing check.
        Result r = solve("transcendental", {{"a", 0}, {"N", 4}},
                         {{"f", "x^2*ln(x)"}});
        expect(!r.ok && r.errorCode == "singular",
               "transcendental refuses a point outside the domain");
        expect(r.checks.empty(), "a refused topic reports no checks");

        r = solve("transcendental", {{"a", 1}, {"N", 4}},
                  {{"f", "x^2*ln(x)"}});
        expect(r.ok && allChecksOk(r),
               "transcendental expands x^2 ln x about a point in its domain");
    }
    {
        // The systems workbenches read the same matrix text as the linalg ones.
        for (const std::string& form : {std::string("[[0,1],[-2,-3]]"),
                                        std::string("0,1;-2,-3"),
                                        std::string("0 1; -2 -3"),
                                        std::string("[0 1; -2 -3]")}) {
            Result r = solve("system_fundamental", {}, {{"matrix", form}});
            expect(r.ok && allChecksOk(r),
                   "system_fundamental reads the matrix text " + form);
        }
    }
    if (failures == 0) std::cout << "topic regressions: all passed\n";
    return failures == 0 ? 0 : 1;
}
