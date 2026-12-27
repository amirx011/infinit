// Regression tests for the P0/P1 defects in differential_equations_audit.
//
// Each block names the defect it pins down so a reintroduction fails with the
// input in the message.
#include "odecore.h"
#include "differential_equations/numerical/ode_numeric.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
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

static Result solve(const std::string& input, const OdeOptions& opt = {}) {
    return solveODE(input, opt);
}

static Result topic(const std::string& name,
                    const std::map<std::string, double>& nums = {},
                    const std::map<std::string, std::string>& strs = {}) {
    TopicRequest req;
    req.topic = name;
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

static bool hasCheckWithPrefix(const Result& r, const std::string& prefix) {
    for (const auto& c : r.checks)
        if (c.nameKey.rfind(prefix, 0) == 0 || c.name.rfind(prefix, 0) == 0)
            return true;
    return false;
}

static std::string plain(const Ex& e) { return e ? toPlain(e) : std::string(); }

static std::string solText(const Result& r) {
    if (r.isExplicit && r.explicitY) return plain(r.explicitY);
    return plain(r.solution);
}

static std::string functionsText(const Result& r) {
    std::string all;
    for (const auto& f : r.functions) all += f + "\n";
    return all;
}

static std::string stepsText(const Result& r) {
    std::string all;
    for (const auto& s : r.steps)
        if (s.math) all += plain(s.math) + "\n";
    return all;
}

int main() {
    // ---------------------------------------------------------------- P0-01
    {
        // Laguerre: x y'' + (1 - x) y' + n y = 0.
        Result r = solve("x*y'' + (1 - x)*y' + 2*y = 0");
        expect(r.ok, "P0-01 Laguerre equation solves");
        expect(allChecksOk(r), "P0-01 Laguerre solution verifies");
        expect(solText(r).find("exp(x)") != std::string::npos ||
                   solText(r).find("x^2") != std::string::npos,
               "P0-01 Laguerre returns the Laguerre family");
        // The sign-flipped equation is not Laguerre and must not be solved as
        // Laguerre.
        Result bad = solve("x*y'' + (x - 1)*y' + 2*y = 0");
        expect(!bad.ok, "P0-01 sign-flipped Laguerre is refused");
        // Bessel nu = 1/2 with a nonhomogeneous right-hand side keeps the
        // particular part instead of dropping it.
        Result bessel = solve("x^2*y'' + x*y' + (x^2 - 1/4)*y = x^2 - 1/4");
        expect(bessel.ok && solText(bessel).find("+ 1") != std::string::npos,
               "P0-01 Bessel nu = 1/2 keeps its polynomial particular solution");
    }

    // ---------------------------------------------------------------- P0-02
    {
        Result r = solve("x^2*y'' - 3*x*y' + 4*y = x^2");
        expect(r.ok, "P0-02 nonhomogeneous Cauchy-Euler solves");
        expect(allChecksOk(r), "P0-02 Cauchy-Euler verifies");
        expect(solText(r).find("ln(x)") != std::string::npos,
               "P0-02 repeated root keeps the logarithm");
        // A failed u-space variation-of-parameters attempt must not leak steps
        // into the result.  The equation still solves through the x-space path.
        Result fallback = solve("x^2*y'' + x*y' - y = x*exp(x)");
        bool sawVoP = false;
        for (const auto& s : fallback.steps)
            if (s.titleKey.find("variation_of_parameters") != std::string::npos &&
                s.titleKey.find("system") != std::string::npos)
                sawVoP = true;
        expect(fallback.ok, "P0-02 Cauchy-Euler x-space fallback solves");
        expect(!sawVoP, "P0-02 failed u-space steps are rolled back");
    }

    // ---------------------------------------------------------------- P0-03 / P1-01
    {
        Result r = solve("y' - y = 0, y(1) = 2");
        expect(r.ok && r.isExplicit && r.explicitY,
               "P0-03 symbolic IVP at x0 = 1 is explicit");
        expect(solText(r).find("exp(x - 1)") != std::string::npos ||
                   solText(r).find("2*exp") != std::string::npos,
               "P0-03 y'=y, y(1)=2 returns 2 e^(x-1), got " + solText(r));
        expect(r.checks.size() >= 2 && allChecksOk(r),
               "P0-03 symbolic IVP checks pass");

        Result s = solve("y' = exp(x), y(0) = exp(1)");
        expect(s.ok && s.isExplicit && s.explicitY,
               "P0-03 symbolic initial value exp(1) is accepted");
        expect(solText(s).find("e") != std::string::npos,
               "P0-03 exp(1) initial value stays symbolic");

        Result multi = solve("theta'' + theta = 0, theta(0) = 1, theta'(0) = 0");
        expect(multi.ok && multi.isExplicit && multi.explicitY &&
                   solText(multi) == "cos(x)",
               "P1-01 multi-character dependent variable IVP solves");
        expect(allChecksOk(multi), "P1-01 theta IVP checks pass");

        Result quad = solve("(y' - x)^2 = 0");
        expect(quad.ok && quad.isExplicit &&
                   solText(quad).find("x^2") != std::string::npos,
               "P1-01 repeated quadratic root gives y = x^2/2 + C");
    }

    // ---------------------------------------------------------------- P0-04
    {
        Result stable =
            topic("competing_species", {{"a", 4}, {"b", 2}, {"c", 1},
                                        {"d", 3}, {"e", 1}, {"f", 1}});
        expect(stable.ok && functionsText(stable).find("stable coexistence") !=
                                std::string::npos,
               "P0-04 weak competition reports stable coexistence");
        Result bistable =
            topic("competing_species", {{"a", 3}, {"b", 1}, {"c", 2},
                                        {"d", 2}, {"e", 1}, {"f", 1}});
        expect(bistable.ok && functionsText(bistable).find("bistable") !=
                                  std::string::npos,
               "P0-04 strong competition reports bistable exclusion");
        Result exclusion =
            topic("competing_species", {{"a", 6}, {"b", 1}, {"c", 1},
                                        {"d", 2}, {"e", 1}, {"f", 1}});
        expect(exclusion.ok && functionsText(exclusion).find("competitive exclusion") !=
                                   std::string::npos,
               "P0-04 one-sided competition reports exclusion");
        Result degenerate =
            topic("competing_species", {{"a", 1}, {"b", 0}, {"c", 1},
                                        {"d", 1}, {"e", 1}, {"f", 1}});
        expect(degenerate.ok && functionsText(degenerate).find("degenerate") !=
                                   std::string::npos,
               "P0-04 zero rate is reported as degenerate");
    }

    // ---------------------------------------------------------------- P0-05
    {
        Result r = topic("sturm_liouville_singular",
                         {{"a", 0}, {"b", 1}, {"N", 60}, {"K", 2}},
                         {{"family", "custom"}, {"p", "x"}, {"q", "0"}, {"w", "x"}});
        expect(r.ok, "P0-05 custom singular Sturm-Liouville solves");
        expect(allChecksOk(r), "P0-05 weighted singular checks pass");
        expect(functionsText(r).find("weighted ODE residual") != std::string::npos,
               "P0-05 weighted residual is reported");
    }

    // ---------------------------------------------------------------- P0-06 / P1-10 transforms
    {
        Result lap = topic("laplace", {}, {{"f", "exp(-t)*sin(2*pi*t)"}});
        expect(lap.ok, "P0-06 laplace of damped sine with 2*pi");
        expect(solText(lap).find("4*pi^2") != std::string::npos &&
                   solText(lap).find("2*pi") != std::string::npos,
               "P0-06 linearRate keeps all constant factors, got " + solText(lap));

        Result unknown = topic("laplace", {}, {{"f", "exp(-t)*sin(t)*ln(t)"}});
        expect(!unknown.ok && unknown.errorCode == "unsupported_form",
               "P0-06 unknown t-dependent factor is refused");

        Result poly = topic("laplace", {}, {{"f", "exp(-t)*(t^2+1)"}});
        expect(poly.ok && allChecksOk(poly),
               "P0-06 exp times polynomial still transforms");

        Result inv = topic("inverse_laplace", {}, {{"F", "1/(2*s+3)^2"}});
        expect(inv.ok && solText(inv) == "1/4*t*exp(-3/2*t)",
               "P0-06 inverse Laplace divides by B^n, got " + solText(inv));
        Result inv3 = topic("inverse_laplace", {}, {{"F", "1/(3*s - 1)^3"}});
        expect(inv3.ok, "P0-06 inverse Laplace cubic linear denominator solves");

        // Self-contained fallbacks: a deliberately failing identity must not
        // report a passing derivative/step/impulse check.
        Result td = topic("transform_derivatives",
                          {{"y0", 0}, {"v0", 1}}, {{"f", "t^2"}});
        expect(td.ok, "P1-10 transformDerivatives normal case solves");
        Result sf = topic("step_functions", {{"shift", 2}}, {{"f", "t"}});
        expect(sf.ok, "P1-10 stepFunctions normal case solves");
        Result imp = topic("impulse",
                           {{"a", 1}, {"b", 0}, {"c", 4}, {"k", 1},
                            {"shift", 1}, {"y0", 0}, {"v0", 0}});
        expect(imp.ok && allChecksOk(imp), "P1-10 impulse normal case verifies");
    }

    // ---------------------------------------------------------------- P0-08
    {
        Result r = topic("sturm_liouville",
                         {{"a", 0}, {"b", 1}, {"N", 8}, {"K", 1}},
                         {{"p", "1"}, {"q", "0"}, {"w", "1"}});
        expect(r.ok, "P0-08 coarse Sturm-Liouville solves");
        expect(allChecksOk(r), "P0-08 coarse Rayleigh quotient check passes");
        expect(functionsText(r).find("9.7") != std::string::npos ||
                   functionsText(r).find("9.8") != std::string::npos,
               "P0-08 coarse lambda_1 is close to pi^2");

        // Negative q may legitimately give negative eigenvalues; the positivity
        // check must use min(q/w), not zero.
        Result neg = topic("sturm_liouville",
                           {{"a", 0}, {"b", 1}, {"N", 60}, {"K", 2}},
                           {{"p", "1"}, {"q", "-30"}, {"w", "1"}});
        expect(neg.ok, "P0-08 negative potential solves");
        bool positiveCheck = false;
        for (const auto& c : neg.checks)
            if (c.nameKey == "check.the_eigenvalues_are_positive") positiveCheck = true;
        expect(positiveCheck && allChecksOk(neg),
               "P0-08 negative eigenvalues pass the shifted positivity check");
    }

    // ---------------------------------------------------------------- P0-09 / P1-08 apps
    {
        Result cool = topic("cooling", {{"k", 0.1}, {"room", 20.5},
                                        {"t0", 90}, {"t", 15}});
        expect(cool.ok, "P0-09 cooling solves with non-integer room temperature");
        const std::string norm = plain(cool.normalized);
        expect(norm.find("T'") != std::string::npos &&
                   norm.find("+") != std::string::npos &&
                   norm.find("1/10") != std::string::npos,
               "P0-09 cooling normalized sign is T' + k(T - room), got " + norm);
        expect(solText(cool).find("exp(-1/10*t)") != std::string::npos,
               "P0-09 cooling keeps the room-temperature offset");

        Result logi = topic("logistic", {{"r", 0.5}, {"K", 1000},
                                         {"p0", 50}, {"t", 15}});
        expect(logi.ok, "P0-09 logistic solves");
        expect(logi.steps.size() >= 2 &&
                   plain(logi.steps[1].math).find("C*exp") != std::string::npos,
               "P0-09 logistic general solution has K/(1 + C e^{-rt})");
        expect(topic("logistic", {{"r", 0.5}, {"K", -100}, {"p0", 50}, {"t", 15}})
                   .errorCode == "bad_capacity",
               "P0-09 logistic rejects K <= 0");
        expect(topic("logistic", {{"r", 0.5}, {"K", 1000}, {"p0", -1}, {"t", 15}})
                   .errorCode == "bad_capacity",
               "P0-09 logistic rejects p0 <= 0");

        Result heun = topic("heun", {{"x0", 0}, {"y0", 1}, {"h", 0.1}, {"n", 10}},
                            {{"f", "x + y"}});
        expect(heun.ok && allChecksOk(heun),
               "P0-09 Heun produces a finite verified trajectory");
    }

    // ---------------------------------------------------------------- P1-02 / P1-03
    {
        Result odd = solve("y' = y^3");
        expect(odd.ok && !odd.isExplicit, "P1-02 even branch is not inverted");
        expect(odd.singular.size() == 1 && plain(odd.singular[0]) == "0",
               "P1-03 Bernoulli n > 0 keeps the singular solution y = 0");
        Result neg = solve("y' = y^(-2)");
        expect(neg.ok && neg.isExplicit &&
                   solText(neg).find("(C + 3*x)^(1/3)") != std::string::npos,
               "P1-02 odd power is invertible");

        Result sep = solve("y' = x*(x-1)*(x-2)*y");
        expect(sep.ok && sep.isExplicit &&
                   solText(sep).find("exp") != std::string::npos,
               "P1-03 separable probes find a valid constant on x*(x-1)*(x-2)*y");
        Result log = solve("y' = y*ln(x - 2)");
        expect(log.ok && log.isExplicit &&
                   solText(log).find("(x - 2)") != std::string::npos,
               "P1-03 separable keeps the real branch for ln(x-2)");

        // A user-supplied particular solution that does not satisfy the
        // Riccati equation is ignored rather than patched in blindly.
        OdeOptions opt;
        opt.particular = "x";
        Result ric = solve("y' = y^2 - x", opt);
        expect(ric.ok, "P1-03 Riccati with invalid particular still solves");
        expect(solText(ric).find("airy") != std::string::npos,
               "P1-03 invalid Riccati particular is rejected");
        OdeOptions good;
        good.particular = "1";
        Result ricGood = solve("y' = -y^2 + 2*y - 1", good);
        expect(ricGood.ok, "P1-03 Riccati with valid particular solves");

        Result exact = solve("y + (x + y^2)*y' = 0");
        expect(exact.ok && exact.typeId == "exact", "P1-03 exact equation solves");
    }

    // ---------------------------------------------------------------- P1-04
    {
        Result shifted = solve("(x+2)^2*y'' + 3*(x+2)*y' = 0");
        expect(shifted.ok && allChecksOk(shifted),
               "P1-04 shifted Cauchy-Euler (x+2) solves and verifies");
        expect(solText(shifted).find("x + 2") != std::string::npos,
               "P1-04 shifted Cauchy-Euler keeps x+2");
        Result trig = solve("y'' + y = 2*sin(x)*cos(x)");
        expect(trig.ok && allChecksOk(trig),
               "P1-04 product of sin and cos reduces before solving");
        Result bessel =
            solve("x^2*y'' + x*y' + (x^2 - 1/4)*y = x^2 - 1/4");
        expect(bessel.ok && solText(bessel).find("+ 1") != std::string::npos,
               "P1-04 Bessel half-order particular solution kept");
    }

    // ---------------------------------------------------------------- P1-05 / P1-06
    {
        Result env = solveEnvelope("c^2*x + c*y - 1 = 0");
        expect(env.ok && env.envelope.size() == 1,
               "P1-05 c^2*x + c*y - 1 = 0 has one envelope");
        if (!env.envelope.empty())
            expect(toPlain(simplify(env.envelope[0])).find("y^2 + 4*x") !=
                       std::string::npos,
                   "P1-05 envelope is y^2 + 4x = 0");
        Result ortho = solveOrthogonal("y = c");
        expect(ortho.ok, "P1-05 horizontal family orthogonal trajectories solve");

        Result traj = solveOrthogonal("x^2 + y^2 = c^2");
        bool keysOk = traj.ok && !traj.steps.empty();
        for (const auto& s : traj.steps)
            if (s.titleKey.empty() && s.noteKey.empty()) keysOk = false;
        expect(keysOk, "P1-05 trajectory steps carry localisation keys");

        Result euler = topic("euler_equations", {{"a", 1}, {"b", 0}, {"c", 0},
                                                 {"x0", 1}, {"n", 2}});
        expect(euler.ok && euler.closedForm, "P1-06 Euler equation is closed form");
        expect(hasCheckWithPrefix(euler, "check.the_basis_satisfies_the_equation"),
               "P1-06 Euler equation records its basis check");

        Result leg = topic("special_legendre", {{"n", 2}, {"x", 1}, {"q", 0}});
        expect(leg.ok, "P1-06 Legendre P_2 at x = 1 is accepted when Q is not asked");
        expect(!topic("special_legendre", {{"n", 2}, {"x", 1}, {"q", 1}}).ok,
               "P1-06 Legendre Q at x = 1 is still refused");

        // A long Frobenius series must use a machine-epsilon floor.
        Result frob = topic("series_frobenius",
                            {{"x0", 0}, {"terms", 11}},
                            {{"p", "1/x"}, {"q", "(x-4)/x^2"}});
        expect(frob.ok && allChecksOk(frob),
               "P1-06 long Frobenius series verifies, err=" + frob.errorCode);
    }

    // ---------------------------------------------------------------- P1-07
    {
        Result negHeat = solvePDE(
            "u_t = -u_xx, u(0,t)=0, u(1,t)=0, u(x,0)=sin(pi*x)");
        expect(!negHeat.ok, "P1-07 negative heat diffusivity is refused");
        Result heat = solvePDE(
            "u_t = 4*u_xx, u(0,t)=0, u(1,t)=0, u(x,0)=sin(pi*x)");
        expect(heat.ok && solText(heat).find("exp(-4*t*pi^2)") != std::string::npos,
               "P1-07 free-form heat aligns u_t = alpha^2 u_xx");
        Result coeff = solvePDE("2du/dt + du/dx = 0, u(x,0)=sin(x)");
        expect(coeff.ok && solText(coeff).find("sin(") != std::string::npos,
               "P1-07 2du/dt is parsed as a coefficient");
        Result renamed = solvePDE("w + w_t = 0, w(x,0)=x");
        expect(renamed.ok, "P1-07 custom dependent variable w is detected");
        Result piCoeff = solvePDE(
            "u_t = pi^2*u_xx, u(0,t)=0, u(1,t)=0, u(x,0)=sin(pi*x)");
        expect(piCoeff.ok, "P1-07 pi^2 coefficient is accepted in PDEs");
        Result word = solvePDE("u_t = 0, u(x,0)=steady");
        expect(!word.ok || functionsText(word).find("steadt") == std::string::npos,
               "P1-07 renameTextYToT does not corrupt English words");

        Result negL = topic("fourier_series", {{"L", -1}, {"n", 4}, {"x0", 0.5}},
                            {{"f", "x"}});
        expect(!negL.ok && negL.errorCode == "bad_half_period",
               "P1-07/Pass-2 L-01 Fourier series rejects negative L");

        Result robin = topic("heat_other_bc",
                             {{"h", 1e6}, {"L", 1}, {"alpha", 1},
                              {"N", 4}, {"x0", 0.5}},
                             {{"bc", "robin"}, {"f", "x"}});
        expect(robin.ok && allChecksOk(robin),
               "P1-07 Robin with very large h solves");
        Result insulated = topic("heat_other_bc",
                                 {{"N", 1}, {"L", 1}, {"alpha", 1}, {"h", 1},
                                  {"u0", 0}, {"u1", 0}, {"x0", 0.5}},
                                 {{"bc", "insulated"}});
        expect(insulated.ok, "P1-07 insulated heat with N = 1 solves");
        expect(functionsText(insulated).find("N = 2") != std::string::npos ||
                   functionsText(insulated).find("\n1\t") != std::string::npos,
               "P1-07 insulated heat floors the mode count at 2");
    }

    // ---------------------------------------------------------------- P1-08 / P1-09
    {
        Result bv = topic("pde_classify", {{"A", 0}, {"B", 2}, {"C", 1}});
        expect(bv.ok, "P1-08 A=0 hyperbolic PDE classifies");
        expect(stepsText(bv).find("x = C") != std::string::npos,
               "P1-08 A=0 family includes x = C");
        Result by = topic("pde_classify", {{"A", 0}, {"B", 0}, {"C", 1}});
        expect(by.ok && stepsText(by).find("x = C") != std::string::npos,
               "P1-08 u_yy = 0 reports x = C characteristics");

        Result stiffBack = topic("ode_stiff",
                                 {{"x0", 0}, {"y0", 0},
                                  {"xend", 1}, {"h", -0.05}},
                                 {{"f", "-50*(y - cos(x))"}});
        expect(!stiffBack.ok && stiffBack.errorCode == "bad_interval",
               "P1-08 stiff solver rejects a negative step on a forward interval");
        Result stiffBadF = topic("ode_stiff",
                                 {{"x0", 0}, {"y0", 0},
                                  {"xend", 1}, {"h", 0.05}},
                                 {{"f", "mystery(x)"}});
        expect(!stiffBadF.ok && stiffBadF.errorCode == "unknown_function",
               "P1-08 stiff solver reports unknown functions");
        Result stiffConv = topic("ode_stiff",
                                 {{"x0", 0}, {"y0", 1},
                                  {"xend", 1}, {"h", 0.05}},
                                 {{"f", "exp(y)"}});
        expect(!stiffConv.ok, "P1-08 stiff solver reports non-convergence");

        Result lin = topic("ode_linear", {},
                           {{"coeffs", "1, -3, 3, -1"}, {"ics", "1, 0, 0"}});
        expect(lin.ok && solText(lin).find("exp") != std::string::npos,
               "P1-08 odeLinear factorises a triple root, got " + solText(lin));
        expect(hasCheckWithPrefix(lin, "check.root_count"),
               "P1-08 odeLinear reports the multiplicity check");

        Result lc = topic("limit_cycle",
                          {{"x0", 1.5}, {"y0", 0}, {"tmax", 30}, {"h", 0.01}},
                          {{"f", "x*(1-x^2-y^2)-y"},
                           {"g", "y*(1-x^2-y^2)+x"}});
        expect(lc.ok, "P1-09 counterclockwise limit cycle is detected");
        expect(functionsText(lc).find("6.28") != std::string::npos,
               "P1-09 counterclockwise cycle period is near 2*pi");

        Result nonEq = topic("liapunov", {{"x0", 1}, {"y0", 0}},
                             {{"f", "-x"}, {"g", "-y"}});
        expect(!nonEq.ok && nonEq.errorCode == "bad_point",
               "P1-09 liapunov rejects a non-equilibrium point");
        Result bogusV = topic("liapunov", {{"x0", 0}, {"y0", 0}},
                              {{"f", "-x"}, {"g", "-y"},
                               {"V", "x + x^2 + y^2"}});
        expect(bogusV.ok, "P1-09 liapunov analyses the bogus candidate honestly");
        bool failedPos = false;
        for (const auto& c : bogusV.checks)
            if (c.nameKey == "check.candidate_is_positive_definite_near_the_point" &&
                !c.ok)
                failedPos = true;
        expect(failedPos, "P1-09 liapunov fails a candidate with nonzero gradient");

        Result star = topic("local_linearization",
                            {{"xmin", -2}, {"xmax", 2}, {"ymin", -2}, {"ymax", 2}},
                            {{"f", "-x"}, {"g", "-y"}});
        expect(star.ok &&
                   functionsText(star).find("degenerate_node") == std::string::npos,
               "P1-09 proper node J = -I is not labelled degenerate");
    }

    // ---------------------------------------------------------------- P1-10
    {
        Result theory = topic("system_theory", {}, {{"matrix", "[[0, 10],[-10, 0]]"}});
        expect(theory.ok && allChecksOk(theory),
               "P1-10 large-norm system theory verifies with relative tolerance");
        Result cx = topic("system_complex_eigen", {},
                          {{"matrix", "[[0, 10],[-10, 0]]"}});
        expect(cx.ok && allChecksOk(cx) &&
                   hasCheckWithPrefix(cx, "check.phi_satisfies_the_system"),
               "P1-10 complex eigen system verifies Phi' = A Phi");
        Result nonhom = topic("system_nonhomogeneous",
                              {{"x0", 0}, {"y0", 0}},
                              {{"matrix", "[[0,1],[-1,0]]"},
                               {"f", "[cos(t), sin(t)]"}});
        expect(nonhom.ok && allChecksOk(nonhom),
               "P1-10 vector forcing with nested commas solves");
        Result rk4 = topic("system_rk4", {{"x0", 0}, {"y0", 0}, {"T", 1},
                                          {"h", 0.1}},
                           {{"matrix", "[[0,1],[-1,0]]"}});
        expect(rk4.ok && allChecksOk(rk4),
               "P1-10 system RK4 step halving is consistent");
    }

    // ---------------------------------------------------------------- Pass-2 Phase 0
    {
        // L-01: both separation workbenches reject a negative half-period.
        Result sepNeg = topic("pde_separation", {{"L", -1}, {"n", 1}});
        expect(!sepNeg.ok && sepNeg.errorCode == "bad_length",
               "L-01 separation PDE rejects negative L");

        // P0-2.1: Helmholtz uses k^2 = F / A and keeps fractional sources.
        Result helm = solvePDE("0 = u_xx + u_yy + 4*u");
        expect(helm.ok, "P0-2.1 Helmholtz with positive k^2 solves: " +
                            helm.errorCode);
        Result helmNeg = solvePDE("0 = u_xx + u_yy - 4*u");
        expect(!helmNeg.ok && helmNeg.errorCode == "unsupported_form",
               "P0-2.1 modified Helmholtz sign is refused cleanly");
        Result halfSource = solvePDE(
            "u_t = u_xx + 0.5, u(0,t)=0, u(1,t)=0, u(x,0)=0");
        expect(halfSource.ok, "P0-2.1 heat with 0.5 constant source solves: " +
                                  halfSource.errorCode);
        expect(halfSource.ok && solText(halfSource) != "0" &&
                   hasCheckWithPrefix(halfSource, "check.pde_residual"),
               "P0-2.1 0.5 source is not truncated to zero and residual is checked");
        Result waveSrc = topic("wave", {{"a", 1}, {"L", 1}, {"n", 3}},
                               {{"f", "0"}, {"g", "0"}, {"F", "1/2"}});
        expect(waveSrc.ok && hasCheckWithPrefix(waveSrc, "check.pde_residual"),
               "P0-2.1 wave source residual check is always emitted");
        Result scaledHeat = solvePDE(
            "u_xx + sin(x) = u_t, u(0,t)=0, u(1,t)=0, u(x,0)=0");
        expect(scaledHeat.ok && allChecksOk(scaledHeat),
               "P0-2.1 heat source sign follows u_xx - u_t = -sin(x)");

        // P0-2.2: Burgers keeps non-integer characteristic speed.
        Result burgers = topic("pde_burgers", {{"c", 0.5}},
                               {{"f", "sin(x)"}});
        expect(burgers.ok && allChecksOk(burgers),
               "P0-2.2 Burgers with c = 0.5 verifies");
        Result quasi = topic("pde_quasilinear", {{"xmin", -1}, {"xmax", 1}},
                             {{"speed", "2*u"}, {"f", "x - x^2"}});
        expect(quasi.ok && allChecksOk(quasi),
               "P0-2.2 quasilinear Newton derivative verifies");
        Result pre = topic("pde_burgers", {{"c", 0.5}}, {{"f", "sin(x)"}});
        expect(pre.ok && functionsText(pre).find("0.5") != std::string::npos,
               "P0-2.2 Burgers normalised speed keeps 0.5");

        // P0-2.3: membrane angular term, m = 0 disk Poisson, classify sign.
        Result membrane = topic("pde_membrane", {{"nu", 1}, {"T", 0.1},
                                                 {"N", 5}});
        expect(membrane.ok && allChecksOk(membrane),
               "P0-2.3 membrane nu = 1 residual includes angular term");
        Result disk0 = topic("pde_poisson_disk",
                             {{"R", 1}, {"m", 0}, {"N", 6}},
                             {{"f", "-4"}});
        expect(disk0.ok && allChecksOk(disk0),
               "P0-2.3 radially symmetric m = 0 disk Poisson solves");
        Result varClass = topic("pde_classify_var", {},
                                {{"A", "y + 5"}, {"B", "0"}, {"C", "1"}});
        expect(varClass.ok && allChecksOk(varClass),
               "P0-2.3 variable classification samples relative to the root");
        Result varNeg = topic("pde_classify_var", {},
                              {{"A", "5 - y"}, {"B", "0"}, {"C", "1"}});
        expect(varNeg.ok && allChecksOk(varNeg),
               "P0-2.3 variable classification handles reversed slope");

        // P0-2.4: collocation fallback reports second order, symbolic BVP keeps Ex.
        Result fallback = topic(
            "bvp_collocation",
            {{"a", 0}, {"b", 1}, {"N", 4}, {"ya", 0},
             {"alpha2", 1}, {"beta2", 0}, {"gamma2", 0}},
            {{"rhs", "1/(x - 1/32)"}});
        expect(fallback.ok, "P0-2.4 collocation fallback solves");
        expect(functionsText(fallback).find("finite-difference Newton fallback") !=
                   std::string::npos,
               "P0-2.4 fallback method is reported");
        expect(hasCheckWithPrefix(fallback,
                                  "check.the_observed_order_is_close_to_two") &&
                   !hasCheckWithPrefix(
                       fallback, "check.the_observed_order_is_close_to_four"),
               "P0-2.4 fallback expects second-order convergence");
        Result sym = topic("bvp_symbolic", {{"a", 0}, {"b", 1}},
                           {{"eq", "-y'' = 1"}});
        expect(sym.ok && allChecksOk(sym) && sym.solution &&
                   !sym.solution->isSym() &&
                   plain(sym.solution).find("x") != std::string::npos,
               "P0-2.4 symbolic BVP keeps a renderable Ex solution");

        // P0-2.5 / P1-3: numerical ODE stiffness heuristic, flags, events, DAE.
        using namespace ode::numeric;
        auto oscill = [](double, const std::vector<double>& y,
                         std::vector<double>& dy) {
            dy = {100.0 * y[1], -0.01 * y[0]};
            return true;
        };
        OdeNumOptions oopt;
        oopt.rtol = 1e-7;
        oopt.atol = 1e-9;
        OdeTrajectory osc = integrateOde(oscill, 0.0, {1.0, 0.0}, 1.0, oopt);
        expect(osc.ok && !osc.stiff && osc.method == "dopri5",
               "P0-2.5 scaled non-stiff oscillator stays DOPRI5");
        expect(osc.y.size() >= 2 &&
                   std::fabs(osc.y.back()[0] - std::cos(1.0)) < 1e-4 &&
                   std::fabs(osc.y.back()[1] + 0.01 * std::sin(1.0)) < 1e-4,
               "P0-2.5 scaled oscillator matches the exact solution");

        OdeNumOptions badOpt = oopt;
        badOpt.method = "mystery";
        OdeTrajectory badMethod =
            integrateOde(oscill, 0.0, {1.0, 0.0}, 1.0, badOpt);
        expect(!badMethod.ok && badMethod.errorCode == "bad_arguments",
               "P1-3 unknown ODE method returns bad_arguments");
        std::vector<std::vector<double>> mass{{1, 0}, {0, 0}};
        auto daeRhs = [](double, const std::vector<double>& y,
                         std::vector<double>& out) {
            out = {std::cos(0.0), y[1] - std::cos(0.0)};
            return true;
        };
        (void)daeRhs;
        OdeTrajectory badDae = integrateDae(mass, [](double t,
                                                     const std::vector<double>& y,
                                                     std::vector<double>& out) {
            out = {-y[0], y[1] - std::sin(t)};
            return true;
        }, 0.0, {1.0, 0.0}, 1.0, badOpt);
        expect(!badDae.ok && badDae.errorCode == "bad_arguments",
               "P1-3 unknown DAE method returns bad_arguments");

        auto one = [](double, const std::vector<double>&,
                      std::vector<double>& dy) {
            dy = {1.0};
            return true;
        };
        OdeNumOptions bdfOpt;
        bdfOpt.method = "bdf";
        bdfOpt.rtol = 1e-6;
        bdfOpt.atol = 1e-9;
        OdeTrajectory bdfTr = integrateOde(
            [](double, const std::vector<double>& y, std::vector<double>& dy) {
                dy = {-5.0 * y[0]};
                return true;
            },
            0.0, {1.0}, 1.0, bdfOpt);
        expect(bdfTr.ok && bdfTr.jacEvals > 0,
               "P1-3 BDF reports numerical Jacobian evaluations");

        OdeNumOptions evOpt = oopt;
        evOpt.hInit = 1.0;
        evOpt.hMax = 1.0;
        EventSpec late;
        late.g = [](double t, const std::vector<double>&) { return t - 0.8; };
        late.terminal = true;
        late.name = "late";
        EventSpec early;
        early.g = [](double t, const std::vector<double>&) { return t - 0.2; };
        early.terminal = true;
        early.name = "early";
        OdeTrajectory evTr =
            integrateOde(one, 0.0, {0.0}, 1.0, evOpt, {late, early});
        expect(evTr.ok && std::fabs(evTr.t.back() - 0.2) < 1e-9 &&
                   evTr.eventIndex.size() == 1 && evTr.eventIndex[0] == 1,
               "P0-2.5 earliest terminal event wins regardless of index");
        OdeNumOptions evOff = evOpt;
        evOff.events = false;
        OdeTrajectory evOffTr =
            integrateOde(one, 0.0, {0.0}, 1.0, evOff, {early});
        expect(evOffTr.ok && evOffTr.eventT.empty() &&
                   std::fabs(evOffTr.t.back() - 1.0) < 1e-9,
               "P0-2.5 opt.events = false suppresses event handling");

        // P0-2.6: workbench reports the terminal event time, not xend.
        Result earlyTopic = topic(
            "ode_numeric", {{"x0", 0}, {"xend", 1}, {"y0", 0},
                            {"event_dir", 1}, {"event_terminal", 1},
                            {"dense", 0}},
            {{"f", "1"}, {"event", "x - 1/4"}});
        expect(earlyTopic.ok && earlyTopic.point.find("0.25") != std::string::npos &&
                   std::fabs(earlyTopic.numericValue - 0.25) < 1e-9,
               "P0-2.6 numeric ODE endpoint uses the terminal event time, got " +
                   earlyTopic.point);

        // P1-3: coupled algebraic projection for DAE initial conditions.
        std::vector<std::vector<double>> mass3{{1, 0, 0}, {0, 0, 0}, {0, 0, 0}};
        auto dae3 = [](double, const std::vector<double>& y,
                       std::vector<double>& out) {
            out = {-y[0], y[1] + y[2] - 1.0, y[1] - y[2]};
            return true;
        };
        OdeTrajectory tr3 =
            integrateDae(mass3, dae3, 0.0, {1.0, 0.0, 0.0}, 0.1, bdfOpt);
        expect(tr3.ok, "P1-3 coupled DAE initial projection solves: " +
                           tr3.errorCode);
        if (tr3.ok && !tr3.y.empty()) {
            expect(std::fabs(tr3.y.front()[1] - 0.5) < 1e-9 &&
                       std::fabs(tr3.y.front()[2] - 0.5) < 1e-9,
                   "P1-3 coupled Newton projects both algebraic components");
            expect(std::fabs(tr3.y.back()[1] - 0.5) < 1e-6 &&
                       std::fabs(tr3.y.back()[2] - 0.5) < 1e-6,
                   "P1-3 algebraic constraints hold along the DAE trajectory");
        }

        // P0-2.5: DAE dense output matches explicit algebraic functions.
        std::vector<std::vector<double>> mass2{{1, 0}, {0, 0}};
        auto dae2 = [](double t, const std::vector<double>& y,
                       std::vector<double>& out) {
            out = {std::cos(t), y[1] - std::cos(t)};
            return true;
        };
        OdeNumOptions denseOpt;
        denseOpt.method = "bdf";
        denseOpt.rtol = 1e-6;
        denseOpt.atol = 1e-8;
        denseOpt.denseSamples = 20;
        OdeTrajectory denseDae =
            integrateDae(mass2, dae2, 0.0, {0.0, 1.0}, M_PI, denseOpt);
        expect(denseDae.ok && denseDae.sampleT.size() == 21,
               "P0-2.5 DAE dense output produces samples");
        double denseErr = 0.0;
        if (denseDae.ok && denseDae.sampleT.size() == denseDae.sampleY.size()) {
            for (size_t i = 0; i < denseDae.sampleT.size(); ++i) {
                const double t = denseDae.sampleT[i];
                denseErr = std::max(denseErr,
                                    std::fabs(denseDae.sampleY[i][0] - std::sin(t)));
                denseErr = std::max(denseErr,
                                    std::fabs(denseDae.sampleY[i][1] - std::cos(t)));
            }
        }
        expect(denseErr < 5e-3,
               "P0-2.5 DAE Lagrange dense output matches sin/cos, err=" +
                   std::to_string(denseErr));

        // P1-2: numeric fallback allows integration backwards to xEnd = 0.0.
        OdeOptions backOpt;
        backOpt.numericEnd = 0.0;
        Result back =
            solve("y'' = y' + y^2, y(1) = 1, y'(1) = 0", backOpt);
        expect(back.ok && !back.trajectoryX.empty() &&
                   std::fabs(back.trajectoryX.back()) < 1e-9,
               "P1-2 numeric ODE integrates backward to xEnd = 0");
        Result fwd = solve("y'' = y' + y^2, y(1) = 1, y'(1) = 0");
        expect(fwd.ok && !fwd.trajectoryX.empty() &&
                   std::fabs(fwd.trajectoryX.back() - 2.0) < 1e-9,
               "P1-2 default numeric endpoint is x0 + 1");
        Result assumed = solve("y'' = y' + y^2, y(0) = 1");
        int w2 = 0;
        for (const auto& w : assumed.warnings)
            if (w == "ode.w2") ++w2;
        expect(assumed.ok && w2 <= 1,
               "P1-2 missing derivative emits ode.w2 at most once");

        // P1-4: large beam solve and combined Robin boundary conditions.
        Result beam = topic("euler_bernoulli_beam",
                            {{"a", 0}, {"b", 1}, {"N", 120}},
                            {{"EI", "1"}, {"q", "1"}, {"bc", "clamped-clamped"}});
        expect(beam.ok && allChecksOk(beam) &&
                   std::fabs((beam.value ? beam.value->num.toDouble() : 0.0) -
                             5.0 / 1920.0) < 5e-5,
               "P1-4 banded beam at N = 120 matches 5/1920");
        Result robinBvp =
            topic("bvp_symbolic", {{"a", 0}, {"b", 1}},
                  {{"eq", "y'' = 2"},
                   {"bcs", "y(0) + y'(0) = 1; y(1) + y'(1) = 4"}});
        expect(robinBvp.ok && allChecksOk(robinBvp) &&
                   std::fabs((robinBvp.value ? robinBvp.value->num.toDouble()
                                             : 0.0) - 1.25) < 1e-12,
               "P1-4 combined Robin boundary conditions solve y'' = 2");

        // P1-5: nonzero-source heat residual and optimal SOR relaxation.
        Result heatNum = topic("pde_heat_numeric",
                               {{"alpha", 1}, {"L", 1}, {"T", 0.05},
                                {"nx", 20}, {"nt", 100}},
                               {{"f", "0"}, {"Q", "1"}});
        expect(heatNum.ok && allChecksOk(heatNum),
               "P1-5 heat numeric enforces residual with a nonzero source");
        Result poissonSor = topic("pde_poisson_numeric",
                                  {{"nx", 20}, {"ny", 20}},
                                  {{"f", "-2*sin(x)*sin(y)"},
                                   {"solver", "sor"}});
        expect(poissonSor.ok && allChecksOk(poissonSor),
               "P1-5 Poisson SOR uses the optimal relaxation parameter");
    }

    // ---------------------------------------------------------------- Pass-3 P0/P1
    {
        // P0-3.1: Bessel nu = 5 (indicial difference m = 10 >= terms) must not
        // read past the coefficient buffer; short truncations must verify too.
        Result bessel5 = topic("series_frobenius", {{"x0", 0}, {"terms", 8}},
                               {{"p", "1/x"}, {"q", "1 - 25/x^2"}});
        expect(bessel5.ok && bessel5.verified && allChecksOk(bessel5),
               "P0-3.1 Bessel nu = 5 Frobenius series verifies");
        expect(functionsText(bessel5).find("1/x^5") != std::string::npos,
               "P0-3.1 Bessel nu = 5 returns the r = -5 series");
        Result shortSeries = topic("series_frobenius", {{"terms", 4}},
                                   {{"p", "1/x"}, {"q", "1 - 25/x^2"}});
        expect(shortSeries.ok && shortSeries.verified &&
                   allChecksOk(shortSeries),
               "P0-3.1 short Frobenius truncation verifies");

        // P0-3.2: fractional lambda survives in both Volterra branches.
        Result vol = topic("volterra", {{"lambda", 0.5}},
                           {{"kind", "integral"}, {"kernel", "t"},
                            {"f", "1"}});
        bool volOk = false;
        const double volVal =
            vol.solution ? evalReal(vol.solution, {{"t", 0.4}}, &volOk) : 0.0;
        expect(vol.ok && vol.verified && allChecksOk(vol) && volOk &&
                   std::fabs(volVal -
                             std::cosh(std::sqrt(0.5) * 0.4)) < 1e-8,
               "P0-3.2 Volterra integral equation keeps lambda = 0.5");
        Result volId = topic("volterra", {{"lambda", 1.5}, {"y0", 1}},
                             {{"kernel", "1"}, {"f", "0"}});
        bool volIdOk = false;
        const double volIdVal =
            volId.solution
                ? evalReal(volId.solution, {{"t", 0.4}}, &volIdOk)
                : 0.0;
        expect(volId.ok && volId.verified && allChecksOk(volId) &&
                   volIdOk &&
                   std::fabs(volIdVal -
                             std::cosh(std::sqrt(1.5) * 0.4)) < 1e-8,
               "P0-3.2 Volterra integro-differential equation keeps lambda = 1.5");

        // P0-3.3: Fourier table matchers do not manufacture bogus transforms.
        Result xSin = topic("fourier_symbolic", {}, {{"f", "x*sin(x)"}});
        expect(!xSin.ok && xSin.errorCode == "unsupported_form",
               "P0-3.3 x*sin(x) is not treated as sin(x)/x");
        Result lorentz =
            topic("fourier_symbolic", {}, {{"f", "x/(x^2+1)"}});
        expect(!lorentz.ok ||
                   (lorentz.solution && !dependsOn(lorentz.solution, "x")),
               "P0-3.3 x/(x^2+1) does not leak x into the frequency domain");
        Result amp = topic("fourier_symbolic", {},
                           {{"f", "5*u(x+1)-5*u(x-1)"}});
        expect(amp.ok && amp.verified && allChecksOk(amp) &&
                   solText(amp).find("10*sin(w)/w") != std::string::npos,
               "P0-3.3 rect step amplitude 5 is preserved");
        Result shiftedSinc =
            topic("fourier_symbolic", {}, {{"f", "sinc(x-1)"}});
        expect(shiftedSinc.ok && shiftedSinc.verified &&
                   solText(shiftedSinc).find("exp(-i*w)") != std::string::npos,
               "P0-3.3 shifted sinc has the standard phase sign");
        Result flippedSinc = topic("fourier_symbolic", {{"sign", 1}},
                                   {{"f", "sinc(x-1)"}});
        expect(flippedSinc.ok && flippedSinc.verified &&
                   solText(flippedSinc).find("exp(i*w)") != std::string::npos,
               "P0-3.3 sign +1 flips the sinc phase exactly once");
        Result sinc2 = topic("fourier_symbolic", {}, {{"f", "sinc(2*x)"}});
        expect(sinc2.ok && sinc2.verified,
               "P0-3.3 unshifted sinc(2*x) still transforms");

        // P0-3.4: dropped Gaussian prefactor from completing the square.
        Result heat = topic("pde_heat_kernel", {{"x", 1}, {"t", 0}},
                            {{"f", "exp(-x^2+2*x)"}});
        bool heatOk = false;
        const double heatVal =
            heat.solution
                ? evalReal(heat.solution, {{"x", 1.0}, {"t", 0.0}}, &heatOk)
                : 0.0;
        expect(heat.ok && heat.verified && allChecksOk(heat) && heatOk &&
                   std::fabs(heatVal - std::exp(1.0)) < 1e-6,
               "P0-3.4 heat kernel keeps exp(-x^2+2*x) completing-the-square amplitude");

        // P0-3.5: polar source scaling and nonzero boundary data.
        Result polar = solvePDE(
            "-u_rr - (1/r)*u_r - (1/r^2)*u_thetatheta = 4, u(1,theta)=0");
        bool polarOk = false;
        const double polarVal =
            polar.value ? evalReal(polar.value, {}, &polarOk) : 0.0;
        expect(polar.ok && polar.verified && allChecksOk(polar) && polarOk &&
                   std::fabs(polarVal - 0.84) < 5e-3,
               "P0-3.5 polar -Delta u = 4 solves with the right sign");
        Result polarScaled = solvePDE(
            "r^2*u_rr + r*u_r + u_thetatheta = -4*r^2, u(1,theta)=0");
        bool scaledOk = false;
        const double scaledVal =
            polarScaled.value
                ? evalReal(polarScaled.value, {}, &scaledOk)
                : 0.0;
        expect(polarScaled.ok && polarScaled.verified &&
                   allChecksOk(polarScaled) && scaledOk &&
                   std::fabs(scaledVal - 0.84) < 5e-3,
               "P0-3.5 polar rhsSource is divided by the u_rr coefficient");
        Result polarBc = solvePDE(
            "-u_rr - (1/r)*u_r - (1/r^2)*u_thetatheta = 4, u(1,theta)=1");
        expect(!polarBc.ok && polarBc.errorCode == "unsupported_pde_bc",
               "P0-3.5 polar Poisson rejects nonzero boundary data");
        Result helmBc = solvePDE(
            "-u_rr - (1/r)*u_r - (1/r^2)*u_thetatheta = 4*u, u(1,theta)=1");
        expect(!helmBc.ok && helmBc.errorCode == "unsupported_pde_bc",
               "P0-3.5 polar Helmholtz rejects nonzero boundary data");
        Result laplaceBc = solvePDE(
            "-u_rr - (1/r)*u_r - (1/r^2)*u_thetatheta = 0, u(1,theta)=1");
        expect(laplaceBc.ok && laplaceBc.verified &&
                   allChecksOk(laplaceBc) && solText(laplaceBc) == "1",
               "P0-3.5 polar Laplace still accepts nonzero boundary data");

        // P0-3.6: numeric verification fallback in d_operator/lie_symmetry.
        Result lie = topic("lie_symmetry", {}, {{"ode", "y' = y/x"}});
        expect(lie.ok && lie.verified && allChecksOk(lie) &&
                   solText(lie).find("ln") != std::string::npos,
               "P0-3.6 Lie symmetry y' = y/x verifies and solves");
        Result dop = topic("d_operator", {},
                           {{"operator", "D^2+1"}, {"f", "sin(x)"}});
        expect(dop.ok && dop.verified && allChecksOk(dop) &&
                   solText(dop).find("cos") != std::string::npos,
               "P0-3.6 d_operator numeric fallback accepts arbitrary constants");

        // P0-3.7: epidemic numeric value at the requested time.
        Result sir = topic("sir", {{"beta", 0.4}, {"gamma", 0.1},
                                   {"N", 1000}, {"I0", 10}, {"t", 20}});
        expect(sir.ok && sir.verified && allChecksOk(sir) &&
                   sir.hasNumeric &&
                   std::fabs(sir.numericValue - 404.7080755) < 1e-2,
               "P0-3.7 SIR reports I(20), not the distant final I(T)");
        Result sirNeg = topic("sir", {{"beta", 0.4}, {"gamma", 0.1},
                                      {"N", 1000}, {"I0", 10}, {"t", 20},
                                      {"R0init", -1}});
        expect(!sirNeg.ok && sirNeg.errorCode == "bad_arguments",
               "P0-3.7 epidemic rejects negative R0init");
        Result seir = topic("seir", {{"beta", 0.4}, {"gamma", 0.1},
                                     {"sigma", 0.25}, {"N", 1000},
                                     {"I0", 10}, {"t", 5}});
        expect(seir.ok && seir.verified && allChecksOk(seir) &&
                   std::fabs(seir.numericValue - 13.19515011) < 1e-2,
               "P0-3.7 SEIR numeric value is I(t), not E(t)");

        // P0-3.8: implicit family verification evaluates the ODE itself.
        Result family =
            topic("ode_family", {},
                  {{"family", "x^2 + y^2 = c1*x + c2"}});
        expect(family.ok && family.verified && allChecksOk(family) &&
                   functionsText(family).find("differential equation") !=
                       std::string::npos,
               "P0-3.8 implicit family verification passes");

        // P0-3.9: complex eigen systems with real eigenvalues / zero trace.
        Result cx3 = topic(
            "system_complex_eigen", {},
            {{"matrix", "[[0,-1,0],[1,0,0],[0,0,2]]"}});
        expect(cx3.ok && cx3.verified && allChecksOk(cx3) &&
                   functionsText(cx3).find("lambda = 2") != std::string::npos &&
                   functionsText(cx3).find("0 +/- 1 i") != std::string::npos,
               "P0-3.9 3x3 real + complex pair eigen system verifies");
        Result cx4 = topic(
            "system_complex_eigen", {},
            {{"matrix",
              "[[1,-1,0,0],[1,1,0,0],[0,0,-1,-1],[0,0,1,-1]]"}});
        expect(cx4.ok && cx4.verified && allChecksOk(cx4),
               "P0-3.9 zero-trace 4x4 complex eigen system verifies");

        // Pass-3 P1.1: DOP853 stiff failure falls back to Radau in auto mode.
        Result stiff = topic("ode_numeric",
                             {{"x0", 0}, {"y0", 1}, {"xend", 1},
                              {"rtol", 1e-12}, {"atol", 1e-14},
                              {"dense", 0}},
                             {{"f", "-1e8*y"}, {"method", "auto"}});
        expect(stiff.ok && stiff.verified && allChecksOk(stiff) &&
                   stiff.method == "radau" &&
                   std::fabs(stiff.numericValue) < 1e-6,
               "Pass-3 P1.1 DOP853 stiff failure falls back to Radau");

        // Pass-3 P1.2: general n x n DAE and true method label.
        Result dae = topic(
            "ode_dae", {{"x0", 0}, {"xend", 1}, {"dense", 20}},
            {{"mass", "1,0,0;0,0,0;0,0,0"},
             {"f", "-y; y2 + y3 - 1; y2 - y3"},
             {"y0", "1,0,0"}});
        expect(dae.ok && dae.verified && allChecksOk(dae) &&
                   dae.numericNote.find("BDF1-5") != std::string::npos &&
                   solText(dae).find("z(1) = 0.5") != std::string::npos &&
                   solText(dae).find("y3(1) = 0.5") != std::string::npos,
               "Pass-3 P1.2 3x3 DAE solves and reports adaptive BDF1-5");
        Result daeRadau = topic(
            "ode_dae", {{"x0", 0}, {"xend", 1}, {"dense", 20}},
            {{"mass", "1,0;0,0"},
             {"f", "-y; z - exp(-x)"},
             {"y0", "1,1"},
             {"method", "radau"}});
        expect(daeRadau.ok && daeRadau.verified && allChecksOk(daeRadau) &&
                   daeRadau.numericNote.find("Radau IIA") !=
                       std::string::npos &&
                   daeRadau.numericNote.find("BDF2") == std::string::npos,
               "Pass-3 P1.2 DAE reports adaptive Radau IIA when selected");

        // Pass-3 P1.3: bifurcation pitchfork guard/samples and Dulac sampling.
        Result degenerateBif =
            topic("bifurcation_analysis", {{"pmin", -2}, {"pmax", 2}},
                  {{"f", "p + p*x + x^3"}, {"param", "p"}});
        expect(degenerateBif.ok &&
                   solText(degenerateBif).find("pitchfork") ==
                       std::string::npos,
               "Pass-3 P1.3 non-pitchfork has f_p != 0 and is not classified");
        Result bif =
            topic("bifurcation_analysis",
                  {{"pmin", -2}, {"pmax", 2}, {"samples", 5}},
                  {{"f", "p*x - x^3"}, {"param", "p"}});
        auto countOccurrences = [](const std::string& hay,
                                   const std::string& needle) {
            int count = 0;
            for (size_t pos = 0;
                 (pos = hay.find(needle, pos)) != std::string::npos;
                 pos += needle.size())
                ++count;
            return count;
        };
        expect(bif.ok &&
                   solText(bif).find("pitchfork") != std::string::npos &&
                   countOccurrences(functionsText(bif), "  p = ") == 6,
               "Pass-3 P1.3 continuation honors the samples parameter");
        Result dulac =
            topic("bendixson_dulac",
                  {{"xmin", 0}, {"xmax", 3}, {"ymin", 0}, {"ymax", 3}},
                  {{"f", "y"}, {"g", "x"}, {"B", "1/(x*y)"}});
        expect(dulac.ok && dulac.verified && allChecksOk(dulac) &&
                   solText(dulac).find("strictly negative") !=
                       std::string::npos,
               "Pass-3 P1.3 Bendixson-Dulac samples interior cell centers");

        // Pass-3 P1.4: one-period periodic extension in laplace_periodic.
        Result periodic =
            topic("laplace_periodic", {{"T", 1}}, {{"f", "t"}});
        expect(periodic.ok && periodic.verified && allChecksOk(periodic) &&
                   solText(periodic).find("exp(-s)") != std::string::npos,
               "Pass-3 P1.4 one-period sawtooth Laplace transform solves");

        // Pass-3 P1.5: harvesting collapse check uses a long horizon.
        Result harvest = topic("logistic_harvesting",
                               {{"r", 1}, {"K", 100}, {"P0", 50},
                                {"H", 30}, {"t", 1}});
        bool collapseCheck = false;
        for (const auto& c : harvest.checks) {
            const bool matches =
                c.nameKey.rfind("the population collapses", 0) == 0 ||
                c.name.rfind("the population collapses", 0) == 0;
            if (matches && c.ok &&
                c.detail.find("P(20)") != std::string::npos)
                collapseCheck = true;
        }
        expect(harvest.ok && harvest.verified && allChecksOk(harvest) &&
                   collapseCheck,
               "Pass-3 P1.5 harvesting above MSY checks extinction on the long horizon");

        // Pass-3 P1.6: Green's function output and coarse-grid collocation.
        Result greens = topic("bvp_greens_function", {{"a", 0}, {"b", 1}},
                              {{"eq", "-y'' = 1"}});
        expect(greens.ok && greens.verified && allChecksOk(greens) &&
                   greens.solution && plain(greens.solution) != "0" &&
                   plain(greens.solution).find("u(") != std::string::npos,
               "Pass-3 P1.6 bvp_greens_function reports the piecewise Green's function");
        Result colloc = topic(
            "bvp_collocation",
            {{"a", 0}, {"b", 1}, {"ya", 0}, {"yb", 1}, {"N", 4}},
            {{"equation", "y'' = 6*x"}});
        expect(colloc.ok && colloc.verified && allChecksOk(colloc) &&
                   hasCheckWithPrefix(
                       colloc, "check.the_observed_order_is_close_to_four"),
               "Pass-3 P1.6 coarse-grid collocation retains fourth-order checks");

        // Pass-3 P1.7: defective flag for repeated complex roots.
        Result repDef = topic(
            "system_repeated", {},
            {{"matrix", "1,-1,1,0;1,1,0,1;0,0,1,-1;0,0,1,1"}});
        bool defectiveNote = false;
        for (const auto& c : repDef.checks)
            if (c.detailKey ==
                "step.note.a_defective_matrix_needs_generalized_eigenvectors")
                defectiveNote = true;
        expect(repDef.ok && repDef.verified && allChecksOk(repDef) &&
                   defectiveNote &&
                   functionsText(repDef).find("geometric 1 (real pair)") !=
                       std::string::npos,
               "Pass-3 P1.7 defective repeated complex root is flagged");
        Result repGood = topic(
            "system_repeated", {},
            {{"matrix", "1,-1,0,0;1,1,0,0;0,0,1,-1;0,0,1,1"}});
        expect(repGood.ok && repGood.verified && allChecksOk(repGood) &&
                   functionsText(repGood).find("geometric 2 (real pair)") !=
                       std::string::npos,
               "Pass-3 P1.7 diagonalizable repeated complex root is not flagged");
    }

    // ------------------------------------------------------------- DDE syntax
    {
        const char* rhsForms[] = {"-y(t - tau)", "-y(t-tau)", "-y_delay",
                                  "-yd"};
        for (const char* rhs : rhsForms) {
            const Result r =
                topic("ode_dde", {{"tau", 1.0}, {"t0", 0.0}, {"tend", 2.0},
                                  {"steps_per_tau", 16.0}},
                      {{"rhs", rhs}, {"history", "1"}});
            expect(r.ok && allChecksOk(r) &&
                       hasCheckWithPrefix(r, "check.dde_first_interval"),
                   std::string("DDE history syntax solves and verifies: ") + rhs);
        }

        const Result varying =
            topic("ode_dde", {{"tau", 1.0}, {"t0", 0.0}, {"tend", 1.0},
                              {"steps_per_tau", 16.0}},
                  {{"rhs", "-y(t - tau)"}, {"history", "t"}});
        const double y0 =
            varying.trajectoryY.empty() ? 999.0 : varying.trajectoryY.front()[0];
        const double yEnd =
            varying.trajectoryY.empty() ? 999.0 : varying.trajectoryY.back()[0];
        expect(varying.ok && allChecksOk(varying) &&
                   std::fabs(y0 - 0.0) < 1e-12 &&
                   std::fabs(yEnd - 0.5) < 1e-4,
               "DDE non-constant history starts at phi(t0) and matches y(1)=1/2");
    }

    if (failures == 0) {
        std::cout << "All audit regression tests passed.\n";
        return 0;
    }
    std::cout << failures << " audit regression failure(s).\n";
    return 1;
}
