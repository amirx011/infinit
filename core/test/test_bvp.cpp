// Boundary value problems and Sturm–Liouville problems (85, 90, 91).
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <cmath>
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
                    const std::map<std::string, double>& nums,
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
    for (const auto& c : r.checks) {
        if (!c.ok) return false;
    }
    return true;
}

static std::string allFunctions(const Result& r) {
    std::string all;
    for (const auto& f : r.functions) all += f + "\n";
    return all;
}

static double lambdaOf(const Result& r, int k) {
    const std::string all = allFunctions(r);
    const std::string key = "lambda_" + std::to_string(k) + " = ";
    const size_t p = all.find(key);
    if (p == std::string::npos) return std::numeric_limits<double>::quiet_NaN();
    try {
        return std::stod(all.substr(p + key.size()));
    } catch (...) {
        return std::numeric_limits<double>::quiet_NaN();
    }
}

static double valueOf(const Ex& e) {
    bool ok = false;
    const double v = evalReal(e, {}, &ok);
    return ok ? v : std::numeric_limits<double>::quiet_NaN();
}

static void testBvpTwoPoint() {
    {
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0}, {"alpha", 0.0},
                          {"beta", 0.0}, {"N", 40.0}},
                         {{"p", "0"}, {"q", "0"}, {"f", "1"}});
        expect(r.ok, "-y'' = 1 solves");
        expect(allChecksOk(r), "the BVP checks pass");
        expect(!r.closedForm && r.numericOnly, "the grid answer is labelled numerical");
        expect(std::fabs(valueOf(r.value) - 0.125) < 2e-3,
               "the midpoint value is close to 1/8");
    }
    {
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0}, {"alpha", 0.0},
                          {"beta", 1.0}, {"N", 40.0}},
                         {{"p", "1"}, {"q", "0"}, {"f", "0"}});
        expect(r.ok, "-y'' + y' = 0 solves");
        expect(allChecksOk(r), "the first-order term checks pass");
        const double expected = (std::exp(0.5) - 1.0) / (std::exp(1.0) - 1.0);
        expect(std::fabs(valueOf(r.value) - expected) < 2e-3,
               "the midpoint matches (e^x - 1)/(e - 1)");
    }
    {
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0}, {"alpha", 0.0},
                          {"beta", 0.0}, {"N", 20.0}},
                         {{"p", "0"}, {"q", "1"}, {"f", "0"}});
        expect(r.ok, "-y'' + y = 0 solves");
        expect(allChecksOk(r), "the q term checks pass");
    }
}

static void testOccurrence() {
    {
        Result r = solve("bvp_occurrence", {}, {{"case", "heat_rod"}});
        expect(r.ok, "the heat rod is classified");
        expect(allFunctions(r).find("boundary value") != std::string::npos,
               "the rod is a BVP");
        expect(allFunctions(r).find("bvp_two_point") != std::string::npos,
               "the recommended solver is reported");
        expect(!r.closedForm, "no numeric answer is invented");
    }
    {
        Result r = solve("bvp_occurrence", {}, {{"case", "ivp"}});
        expect(r.ok, "the IVP is classified");
        expect(allFunctions(r).find("initial value") != std::string::npos,
               "the IVP is recognised");
    }
    {
        Result r = solve("bvp_occurrence", {}, {{"case", "eigen"}});
        expect(r.ok, "the eigenvalue problem is classified");
        expect(allFunctions(r).find("Sturm") != std::string::npos,
               "the Sturm–Liouville case is recognised");
    }
    {
        Result r = solve("bvp_occurrence", {}, {{"case", "beam"}});
        expect(r.ok, "the beam is classified");
        expect(allFunctions(r).find("fourth") != std::string::npos ||
                   allFunctions(r).find("higher-order") != std::string::npos,
               "the fourth-order equation is recognised");
    }
}

static void testSturmLiouville() {
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 80.0}, {"K", 3.0}},
                         {{"p", "1"}, {"q", "0"}, {"w", "1"}});
        expect(r.ok, "-y'' = lambda y is analysed");
        expect(allChecksOk(r), "the Sturm–Liouville checks pass");
        expect(!r.closedForm && r.numericOnly, "the eigenvalues are numerical");
        const std::string all = allFunctions(r);
        expect(all.find("9.86") != std::string::npos, "lambda_1 is about pi^2");
        expect(all.find("39.4") != std::string::npos, "lambda_2 is about 4 pi^2");
    }
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 60.0}, {"K", 2.0}},
                         {{"p", "1"}, {"q", "1"}, {"w", "1"}});
        expect(r.ok, "-y'' + y = lambda y is analysed");
        expect(allChecksOk(r), "the shifted problem checks pass");
        // lambda_n = n^2 pi^2 + 1.
        expect(allFunctions(r).find("10.86") != std::string::npos,
               "lambda_1 is about pi^2 + 1");
    }
    {
        // p = (x - 1/2)^2 - 1/100 is positive at both endpoints but negative
        // near the middle.  The regular solver requires p > 0 everywhere, so
        // an interior sign change must be refused instead of integrated.
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 40.0}, {"K", 2.0}},
                         {{"p", "(x - 1/2)^2 - 1/100"}, {"q", "0"}, {"w", "1"}});
        expect(!r.ok && r.errorCode == "coefficient_not_admissible",
               "a p that changes sign inside the interval is refused");
    }
}

static void testNonhomogeneousExpansion() {
    {
        Result r = solve("bvp_nonhomogeneous",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 80.0}},
                         {{"p", "1"}, {"q", "0"}, {"f", "1"}});
        expect(r.ok, "-y'' = 1 with zero data is expanded");
        expect(allChecksOk(r), "the modal expansion checks pass");
        expect(!r.closedForm && r.numericOnly,
               "the modal expansion is labelled numerical");
        expect(std::fabs(valueOf(r.value) - 0.125) < 2e-3,
               "the midpoint value is close to 1/8");
        expect(allFunctions(r).find("lambda") != std::string::npos,
               "the eigenvalues of the basis are reported");
    }
    {
        Result r = solve("bvp_nonhomogeneous",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 60.0}},
                         {{"p", "1"}, {"q", "1"}, {"f", "1"}});
        expect(r.ok, "-y'' + y = 1 is expanded");
        expect(allChecksOk(r), "the shifted forcing checks pass");
        // y = 1 - cosh(x) + (cosh(1) - 1) sinh(x) / sinh(1), value 0.1132 at 0.5.
        expect(std::fabs(valueOf(r.value) - 0.1132) < 5e-3,
               "the midpoint agrees with the exact solution");
    }
    {
        Result r = solve("bvp_nonhomogeneous",
                         {{"a", 0.0}, {"b", 1.0}, {"alpha", 0.0},
                          {"beta", 1.0}, {"N", 50.0}},
                         {{"p", "1"}, {"q", "0"}, {"f", "x"}});
        expect(r.ok, "inhomogeneous boundary data are handled");
        expect(allChecksOk(r), "the lifted problem checks pass");
        // y = (7x - x^3)/6, midpoint 0.5625.
        expect(std::fabs(valueOf(r.value) - 0.5625) < 2e-3,
               "the midpoint matches the lifted solution");
    }
    {
        Result r = solve("bvp_nonhomogeneous",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 40.0}},
                         {{"p", "0"}, {"q", "1"}, {"f", "1"}});
        expect(!r.ok && r.errorCode == "degenerate_operator",
               "a vanishing p is refused honestly");
    }
}


static void testBvpTwoPointRobinNeumann() {
    {
        // y = x^2 + 1 satisfies -y'' = -2 with y(0)-y'(0)=1 and y(1)+y'(1)=4.
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 40.0},
                          {"alpha1", 1.0}, {"beta1", -1.0}, {"gamma1", 1.0},
                          {"alpha2", 1.0}, {"beta2", 1.0}, {"gamma2", 4.0}},
                         {{"p", "0"}, {"q", "0"}, {"f", "-2"}});
        expect(r.ok, "the Robin BVP solves");
        expect(allChecksOk(r), "the Robin checks pass");
        expect(std::fabs(valueOf(r.value) - 1.25) < 5e-3,
               "the Robin midpoint matches y = x^2 + 1");
        expect(allFunctions(r).find("boundary-condition residual") != std::string::npos,
               "the Robin boundary residual is reported");
    }
    {
        // y = cosh(x): -y'' + y = 0, y'(0)=0, y(1)+y'(1)=cosh(1)+sinh(1)=e.
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 50.0},
                          {"alpha1", 0.0}, {"beta1", 1.0}, {"gamma1", 0.0},
                          {"alpha2", 1.0}, {"beta2", 1.0}, {"gamma2", std::exp(1.0)}},
                         {{"p", "0"}, {"q", "1"}, {"f", "0"}});
        expect(r.ok, "the mixed Neumann-Robin BVP solves");
        expect(allChecksOk(r), "the Neumann-Robin checks pass");
        expect(std::fabs(valueOf(r.value) - std::cosh(0.5)) < 5e-3,
               "the Neumann-Robin midpoint matches cosh(x)");
    }
    {
        // Pure Neumann with q > 0 is well posed: -y'' + y = 1, y'(0)=y'(1)=0.
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 40.0},
                          {"alpha1", 0.0}, {"beta1", 1.0}, {"gamma1", 0.0},
                          {"alpha2", 0.0}, {"beta2", 1.0}, {"gamma2", 0.0}},
                         {{"p", "0"}, {"q", "1"}, {"f", "1"}});
        expect(r.ok, "the Neumann BVP solves");
        expect(allChecksOk(r), "the Neumann checks pass");
        expect(std::fabs(valueOf(r.value) - 1.0) < 5e-3,
               "the Neumann midpoint is 1");
    }
    {
        Result r = solve("bvp_two_point",
                         {{"a", 0.0}, {"b", 1.0},
                          {"alpha1", 0.0}, {"beta1", 0.0}, {"gamma1", 0.0}},
                         {{"p", "0"}, {"q", "0"}, {"f", "1"}});
        expect(!r.ok && r.errorCode == "bad_boundary_conditions",
               "a degenerate Robin condition is rejected");
    }
}

static void testSturmLiouvilleRobinNeumann() {
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 80.0}, {"K", 3.0},
                          {"alpha1", 0.0}, {"beta1", 1.0},
                          {"alpha2", 0.0}, {"beta2", 1.0}},
                         {{"p", "1"}, {"q", "0"}, {"w", "1"}});
        expect(r.ok, "the Neumann Sturm-Liouville problem is analysed");
        expect(allChecksOk(r), "the Neumann Sturm-Liouville checks pass");
        expect(std::fabs(lambdaOf(r, 1)) < 1e-6,
               "the Neumann first eigenvalue is zero");
        expect(std::fabs(lambdaOf(r, 2) - 9.8696) < 0.02,
               "the Neumann second eigenvalue is about pi^2");
    }
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 80.0}, {"K", 2.0},
                          {"alpha1", 0.0}, {"beta1", 1.0},
                          {"alpha2", 1.0}, {"beta2", 0.0}},
                         {{"p", "1"}, {"q", "0"}, {"w", "1"}});
        expect(r.ok, "the mixed Neumann-Dirichlet problem is analysed");
        expect(allChecksOk(r), "the mixed Sturm-Liouville checks pass");
        expect(std::fabs(lambdaOf(r, 1) - 2.4674) < 0.01,
               "the mixed first eigenvalue is about pi^2/4");
    }
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 80.0}, {"K", 2.0},
                          {"alpha1", 1.0}, {"beta1", 1.0},
                          {"alpha2", -1.0}, {"beta2", 1.0}},
                         {{"p", "1"}, {"q", "0"}, {"w", "1"}});
        expect(r.ok, "the Robin Sturm-Liouville problem is analysed");
        expect(allChecksOk(r), "the Robin checks pass honestly");
        bool honestDetail = false;
        for (const auto& c : r.checks)
            if (c.detailMath.find("boundary energy is negative") != std::string::npos)
                honestDetail = true;
        expect(honestDetail, "the negative boundary energy is reported");
    }
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 80.0}, {"K", 2.0},
                          {"alpha1", 0.0}, {"beta1", 1.0},
                          {"alpha2", 0.0}, {"beta2", 1.0}},
                         {{"p", "1"}, {"q", "2"}, {"w", "1"}});
        expect(r.ok, "the shifted Neumann problem is analysed");
        expect(std::fabs(lambdaOf(r, 1) - 2.0) < 1e-6,
               "the shifted first eigenvalue is 2");
    }
    {
        Result r = solve("sturm_liouville",
                         {{"a", 0.0}, {"b", 1.0},
                          {"alpha1", 0.0}, {"beta1", 0.0}},
                         {{"p", "1"}, {"q", "0"}, {"w", "1"}});
        expect(!r.ok && r.errorCode == "bad_boundary_conditions",
               "a degenerate Sturm-Liouville condition is rejected");
    }
}

static void testBvpShooting() {
    {
        // y'' = 6x with y(0)=0, y(1)=1 -> y = x^3.
        Result r = solve("bvp_shooting",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0}, {"yb", 1.0}},
                         {{"equation", "y'' = 6*x"}});
        expect(r.ok, "the linear shooting problem solves");
        expect(allChecksOk(r), "the linear shooting checks pass");
        expect(!r.closedForm && r.numericOnly,
               "the shooting answer is labelled numerical");
        expect(std::fabs(valueOf(r.value) - 0.125) < 2e-4,
               "the shooting midpoint matches x^3");
        expect(allFunctions(r).find("method: Newton shooting") != std::string::npos ||
                   allFunctions(r).find("method: Brent") != std::string::npos,
               "the shooting method is reported");
    }
    {
        // Nonlinear manufactured BVP: y'' = y^2 on [1,2], y = 6/(x+1)^2.
        Result r = solve("bvp_nonlinear_shooting",
                         {{"a", 1.0}, {"b", 2.0}, {"ya", 1.5}, {"yb", 2.0 / 3.0}},
                         {{"eq", "y'' = y^2"}});
        expect(r.ok, "the nonlinear shooting problem solves");
        expect(allChecksOk(r), "the nonlinear shooting checks pass");
        expect(std::fabs(valueOf(r.value) - 0.96) < 1e-3,
               "the nonlinear shooting midpoint matches 6/(x+1)^2");
    }
    {
        // y'' = -y' with y(0)=0, y(1)=1; the RHS contains y'.
        Result r = solve("bvp_shooting",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0}, {"yb", 1.0}},
                         {{"f", "-y'"}});
        expect(r.ok, "a right-hand side containing y' is accepted");
        expect(allChecksOk(r), "the y'-dependent shooting checks pass");
        const double expected = (1.0 - std::exp(-0.5)) / (1.0 - std::exp(-1.0));
        expect(std::fabs(valueOf(r.value) - expected) < 2e-4,
               "the shooting midpoint matches (1-e^-x)/(1-e^-1)");
    }
    {
        // Right Neumann condition: y'' = 0, y(0)=0, y'(1)=2 -> y = 2x.
        Result r = solve("bvp_shooting",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0},
                          {"alpha2", 0.0}, {"beta2", 1.0}, {"gamma2", 2.0}},
                         {{"f", "0"}});
        expect(r.ok, "the shooting problem with a Neumann right condition solves");
        expect(allChecksOk(r), "the shooting Neumann checks pass");
        expect(std::fabs(valueOf(r.value) - 1.0) < 2e-4,
               "the shooting Neumann midpoint matches 2x");
    }
    {
        Result r = solve("bvp_shooting",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0}, {"yb", 1.0}},
                         {{"eq", "y'' = y'''"}});
        expect(!r.ok && r.errorCode == "unsupported_derivative",
               "a third derivative in the shooting RHS is rejected");
    }
    {
        // Strongly growing RHS: direct shooting overshoots and needs the
        // homotopy continuation fallback from y'' = 0 to y'' = 10 e^y.
        Result r = solve("bvp_nonlinear_shooting",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0}, {"yb", 1.0}},
                         {{"eq", "y'' = 10*exp(y)"}});
        expect(r.ok, "the strongly nonlinear shooting problem solves");
        expect(allChecksOk(r), "the continuation shooting checks pass");
        expect(allFunctions(r).find("Continuation") != std::string::npos,
               "the homotopy continuation fallback is reported");
    }
}

static void testBvpCollocation() {
    {
        // y'' = 6x, y(0)=0, y(1)=1 -> y = x^3; fourth-order collocation is exact.
        Result r = solve("bvp_collocation",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0}, {"yb", 1.0},
                          {"N", 20.0}},
                         {{"equation", "y'' = 6*x"}});
        expect(r.ok, "the collocation problem solves");
        expect(allChecksOk(r), "the collocation checks pass");
        expect(std::fabs(valueOf(r.value) - 0.125) < 2e-4,
               "the collocation midpoint matches x^3");
        expect(allFunctions(r).find("Lobatto IIIa") != std::string::npos,
               "the Lobatto IIIa method is reported");
    }
    {
        // Nonlinear manufactured BVP y'' = y^2 on [1,2], y = 6/(x+1)^2.
        Result r = solve("bvp4c",
                         {{"a", 1.0}, {"b", 2.0}, {"ya", 1.5}, {"yb", 2.0 / 3.0},
                          {"N", 20.0}},
                         {{"eq", "y'' = y^2"}});
        expect(r.ok, "the nonlinear collocation problem solves");
        expect(allChecksOk(r), "the nonlinear collocation checks pass");
        expect(std::fabs(valueOf(r.value) - 0.96) < 1e-3,
               "the nonlinear collocation midpoint matches 6/(x+1)^2");
    }
    {
        // Right Neumann condition: y'' = 0, y(0)=0, y'(1)=2 -> y = 2x.
        Result r = solve("bvp_lobatto",
                         {{"a", 0.0}, {"b", 1.0}, {"ya", 0.0},
                          {"alpha2", 0.0}, {"beta2", 1.0}, {"gamma2", 2.0},
                          {"N", 20.0}},
                         {{"f", "0"}});
        expect(r.ok, "the collocation problem with a Neumann right condition solves");
        expect(allChecksOk(r), "the collocation Neumann checks pass");
        expect(std::fabs(valueOf(r.value) - 1.0) < 2e-4,
               "the collocation Neumann midpoint matches 2x");
    }
}

static void testEulerBernoulliBeam() {
    {
        Result r = solve("euler_bernoulli_beam",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"EI", "1"}, {"q", "1"}, {"bc", "clamped-clamped"}});
        expect(r.ok, "the clamped-clamped beam solves");
        expect(allChecksOk(r), "the clamped-clamped beam checks pass");
        expect(std::fabs(valueOf(r.value) - 5.0 / 1920.0) < 5e-5,
               "the clamped-clamped midpoint matches x^2(1-x)^2/24");
        expect(!r.closedForm && r.numericOnly,
               "the beam answer is labelled numerical");
    }
    {
        Result r = solve("beam_bvp",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"EI", "1"}, {"q", "1"}, {"bc", "simply-supported"}});
        expect(r.ok, "the simply-supported beam solves");
        expect(allChecksOk(r), "the simply-supported beam checks pass");
        expect(std::fabs(valueOf(r.value) - 5.0 / 384.0) < 1e-4,
               "the simply-supported midpoint matches 5/384");
    }
    {
        Result r = solve("euler_bernoulli_beam",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"ei", "1"}, {"q", "1"}, {"bc", "cantilever"}});
        expect(r.ok, "the cantilever beam solves");
        expect(allChecksOk(r), "the cantilever beam checks pass");
        expect(std::fabs(valueOf(r.value) - 17.0 / 384.0) < 1e-4,
               "the cantilever midpoint matches 17/384");
    }
    {
        Result r = solve("euler_bernoulli_beam",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"EI", "1 + x"}, {"q", "1"}, {"bc", "clamped"}});
        expect(r.ok, "the variable-EI beam solves");
        expect(allChecksOk(r), "the variable-EI beam checks pass");
    }
    {
        Result r = solve("euler_bernoulli_beam",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"EI", "1"}, {"q", "1"}, {"bc", "free-free"}});
        expect(!r.ok && r.errorCode == "singular_matrix",
               "the loaded free-free beam is refused as singular");
    }
    {
        Result r = solve("euler_bernoulli_beam",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"EI", "x - 2"}, {"q", "1"}, {"bc", "clamped"}});
        expect(!r.ok && r.errorCode == "coefficient_not_admissible",
               "a non-positive EI is refused");
    }
    {
        Result r = solve("euler_bernoulli_beam",
                         {{"a", 0.0}, {"b", 1.0}, {"N", 30.0}},
                         {{"EI", "1"}, {"q", "1"}, {"bc", "glued"}});
        expect(!r.ok && r.errorCode == "bad_boundary_conditions",
               "an unknown beam boundary condition is refused");
    }
}

static void testBvpSymbolic() {
    {
        Result r = solve("bvp_symbolic",
                         {{"a", 0.0}, {"b", 1.0}, {"alpha", 0.0}, {"beta", 1.0}},
                         {{"eq", "y'' = 0"}});
        expect(r.ok, "the symbolic Dirichlet BVP solves");
        expect(allChecksOk(r), "the symbolic Dirichlet checks pass");
        expect(r.closedForm && r.isExplicit, "the symbolic answer is explicit");
        expect(toPlain(r.solution) == "x", "the symbolic solution is y = x");
    }
    {
        Result r = solve("bvp_symbolic",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "-y'' = 1"}});
        expect(r.ok, "the inhomogeneous symbolic BVP solves");
        expect(allChecksOk(r), "the inhomogeneous symbolic checks pass");
        expect(std::fabs(valueOf(r.value) - 0.125) < 1e-12,
               "the symbolic midpoint matches 1/8");
        expect(allFunctions(r).find("symbolic residual: 0") != std::string::npos,
               "the symbolic residual vanishes");
    }
    {
        // Robin/Neumann endpoints: y'' = 2, y(0)=1, y'(1)=2 -> y = x^2 + 1.
        Result r = solve("bvp_symbolic",
                         {{"a", 0.0}, {"b", 1.0},
                          {"alpha1", 1.0}, {"beta1", 0.0}, {"gamma1", 1.0},
                          {"alpha2", 0.0}, {"beta2", 1.0}, {"gamma2", 2.0}},
                         {{"eq", "y'' = 2"}});
        expect(r.ok, "the symbolic Robin BVP solves");
        expect(allChecksOk(r), "the symbolic Robin checks pass");
        expect(std::fabs(valueOf(r.value) - 1.25) < 1e-12,
               "the symbolic Robin midpoint matches 5/4");
    }
    {
        // Third order with three explicit conditions.
        Result r = solve("bvp_symbolic",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "y''' = 6"},
                          {"bcs", "y(0)=0; y'(0)=0; y(1)=1"}});
        expect(r.ok, "the third-order symbolic BVP solves");
        expect(allChecksOk(r), "the third-order symbolic checks pass");
        expect(std::fabs(valueOf(r.value) - 0.125) < 1e-12,
               "the third-order symbolic midpoint matches 1/8");
    }
    {
        Result r = solve("bvp_greens_function",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "-y'' = 1"}});
        expect(r.ok, "the Green's function workbench solves");
        expect(allChecksOk(r), "the Green's function checks pass");
        expect(std::fabs(valueOf(r.value) - 0.125) < 1e-12,
               "the Green's function solution midpoint matches 1/8");
        const std::string all = allFunctions(r);
        expect(all.find("Green's function (x <= s)") != std::string::npos,
               "the left Green's function is reported");
        expect(all.find("Green's function (x >= s)") != std::string::npos,
               "the right Green's function is reported");
    }
    {
        // Mixed Dirichlet/Neumann: -y'' = 1, y(0)=0, y'(1)=0 ->
        // y = x - x^2/2, midpoint 3/8.
        Result r = solve("bvp_greens_function",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "-y'' = 1"}, {"bcs", "y(0)=0; y'(1)=0"}});
        expect(r.ok, "the Neumann Green's function solves");
        expect(allChecksOk(r), "the Neumann Green's function checks pass");
        expect(std::fabs(valueOf(r.value) - 0.375) < 1e-12,
               "the Neumann Green's function midpoint matches 3/8");
    }
    {
        // Robin condition parsed from a combined expression:
        // -y'' = 1, y(0)=0, y'(1)+y(1)=0 -> y = -x^2/2 + 3x/4, midpoint 1/4.
        Result r = solve("bvp_greens_function",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "-y'' = 1"}, {"bcs", "y(0)=0; y'(1)+y(1)=0"}});
        expect(r.ok, "the Robin Green's function solves");
        expect(allChecksOk(r), "the Robin Green's function checks pass");
        expect(std::fabs(valueOf(r.value) - 0.25) < 1e-12,
               "the Robin Green's function midpoint matches 1/4");
    }
    {
        Result r = solve("ode_greens_function",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "y'' - y = 0"}});
        expect(r.ok, "the exponential Green's function solves");
        expect(allChecksOk(r), "the exponential Green's function checks pass");
    }
    {
        Result r = solve("bvp_greens_function",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "y'' = 0"}, {"bcs", "y(0)=0"}});
        expect(!r.ok && r.errorCode == "incompatible_boundary_data",
               "too few boundary conditions are refused");
    }
    {
        Result r = solve("bvp_symbolic",
                         {{"a", 0.0}, {"b", 1.0}},
                         {{"eq", "y'' = 0"}, {"bcs", "y'(0)=0; y'(1)=0"}});
        expect(!r.ok && r.errorCode == "singular_matrix",
               "non-unique boundary data is refused");
    }
}

int main() {
    testBvpTwoPoint();
    testOccurrence();
    testSturmLiouville();
    testNonhomogeneousExpansion();
    testBvpTwoPointRobinNeumann();
    testSturmLiouvilleRobinNeumann();
    testBvpShooting();
    testBvpCollocation();
    testEulerBernoulliBeam();
    testBvpSymbolic();
    if (failures == 0) {
        std::cout << "all bvp tests passed\n";
        return 0;
    }
    std::cout << failures << " bvp test(s) failed\n";
    return 1;
}
