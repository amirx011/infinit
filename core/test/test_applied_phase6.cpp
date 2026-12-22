// Phase 6 regression tests: geometric ODE workbenches and applied models.
#include "foundation/expression/expr.hpp"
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
                    const std::map<std::string, double>& nums = {},
                    const std::map<std::string, std::string>& strs = {}) {
    TopicRequest req;
    req.topic = topic;
    req.lang = "en";
    req.nums = nums;
    req.strs = strs;
    // The JSON API forwards the envelope's mode to the topic request.
    if (!req.strs.count("mode")) req.strs["mode"] = "topic";
    return solveTopic(req);
}

static bool allChecksOk(const Result& r) {
    if (r.checks.empty()) return false;
    for (const auto& c : r.checks)
        if (!c.ok) return false;
    return true;
}

static std::string allFunctions(const Result& r) {
    std::string all;
    for (const auto& f : r.functions) all += f + "\n";
    return all;
}

static bool near(double a, double b, double tol = 1e-7) {
    return std::isfinite(a) && std::isfinite(b) &&
           std::fabs(a - b) <= tol * (1.0 + std::fabs(b));
}

static void testPolarOrthogonal() {
    {
        Result r = solve("polar_orthogonal_trajectories",
                         {}, {{"family", "r = c*cos(theta)"}});
        expect(r.ok && allChecksOk(r), "polar orthogonal family is solved");
        expect(r.orthogonalSlope != nullptr, "polar orthogonal slope is recorded");
        const std::string sol = toPlain(r.solution);
        expect(sol.find("sin") != std::string::npos &&
                   sol.find("C") != std::string::npos,
               "polar orthogonal trajectory is C*sin(theta)");
    }
    {
        Result r = solve("polar_orthogonal", {}, {{"family", "theta = c"}});
        expect(r.ok && allChecksOk(r), "ray family is analysed");
        expect(toPlain(r.solution).find("r = C") != std::string::npos,
               "orthogonal trajectories of rays are circles r = C");
    }
    {
        Result r = solve("polar_trajectories", {}, {{"family", "r = c"}});
        expect(r.ok && allChecksOk(r), "circle family is analysed");
        expect(toPlain(r.solution).find("theta = C") != std::string::npos,
               "orthogonal trajectories of circles are rays theta = C");
    }
    {
        Result r = solve("polar_orthogonal_trajectories", {}, {{"family", "((("}});
        expect(!r.ok && r.errorCode == "bad_expression" && !r.verified,
               "malformed polar family is rejected without throwing");
    }
}

static void testIsoclines() {
    {
        Result r = solve("isoclines", {}, {{"f", "x + y"}, {"m", "0,1"}});
        expect(r.ok && allChecksOk(r), "isoclines are computed and checked");
        const std::string all = allFunctions(r);
        expect(all.find("isocline(0)") != std::string::npos &&
                   all.find("isocline(1)") != std::string::npos,
               "both requested isoclines are reported");
        expect(all.find("y = -x") != std::string::npos &&
                   all.find("y = -(x - 1)") != std::string::npos,
               "explicit isocline branches are reported");
    }
    {
        Result r = solve("ode_isoclines", {}, {{"f", "dy/dx = x + y"}, {"m", "0,1"}});
        expect(r.ok && allChecksOk(r), "equation-form field input is accepted");
        expect(allFunctions(r).find("dy/dx = x + y") != std::string::npos,
               "equation input strips the derivative prefix");
    }
    {
        Result r = solve("isoclines", {}, {{"f", "((("}});
        expect(!r.ok && r.errorCode == "bad_expression",
               "malformed field is rejected");
    }
    {
        Result r = solve("isoclines", {}, {{"f", "x + y"}, {"m", "((("}});
        expect(!r.ok && r.errorCode == "bad_expression",
               "malformed slope list is rejected");
    }
}

static void testOdeFamily() {
    {
        Result r = solve("ode_family");
        expect(r.ok && allChecksOk(r), "two-parameter family yields an ODE");
        const std::string sol = toPlain(r.solution);
        expect(sol.find("y''") != std::string::npos &&
                   sol.find("y") != std::string::npos,
               "the default family yields a second-order ODE");
        expect(allFunctions(r).find("parameters: c1, c2") != std::string::npos,
               "both parameters are reported in sorted order");
    }
    {
        Result r = solve("ode_from_family", {}, {{"family", "y = c*x^2"}});
        expect(r.ok && allChecksOk(r), "one-parameter family yields an ODE");
        const std::string sol = toPlain(r.solution);
        expect(sol.find("y'") != std::string::npos &&
                   sol.find("y") != std::string::npos,
               "one-parameter ODE involves y and y'");
    }
    {
        Result r = solve("curve_family_ode", {}, {{"family", "x^2 + y^2 = c^2"}});
        expect(r.ok && allChecksOk(r), "implicit circle family yields an ODE");
        expect(toPlain(r.solution).find("y'") != std::string::npos,
               "implicit family ODE is first order");
    }
    {
        Result r = solve("ode_family", {},
                         {{"family", "x^2 + y^2 = c1*x + c2"}});
        expect(r.ok && allChecksOk(r), "two-parameter implicit family is eliminated");
        const std::string sol = toPlain(r.solution);
        expect(sol.find("y''") != std::string::npos &&
                   sol.find("y'") != std::string::npos,
               "two-parameter implicit family yields a second-order ODE");
    }
    {
        Result r = solve("ode_family", {}, {{"family", "((("}});
        expect(!r.ok && r.errorCode == "bad_expression",
               "malformed family is rejected");
    }
    {
        Result r = solve("ode_family", {}, {{"family", "y = x^2"}});
        expect(!r.ok && r.errorCode == "bad_arguments",
               "family without parameters is rejected");
    }
}

static void testClassicCurves() {
    {
        Result r = solve("tractrix", {{"a", 1.0}, {"y", 0.5}});
        expect(r.ok && allChecksOk(r), "tractrix is solved and checked");
        expect(near(r.numericValue, std::acosh(2.0) - std::sqrt(0.75), 1e-8),
               "tractrix x(0.5) matches acosh(2) - sqrt(3)/2");
    }
    {
        Result r = solve("catenary", {{"a", 1.0}, {"x", 0.8}});
        expect(r.ok && allChecksOk(r), "catenary is solved and checked");
        expect(near(r.numericValue, std::cosh(0.8), 1e-8),
               "catenary y(0.8) matches cosh(0.8)");
    }
    {
        Result r = solve("pursuit_curve", {{"a", 1.0}, {"k", 0.5}, {"x", 0.5}});
        expect(r.ok && allChecksOk(r), "pursuit curve is solved and checked");
        const double expected = (std::pow(0.5, 1.5) / 3.0 -
                                 std::pow(0.5, 0.5)) -
                                (1.0 / 3.0 - 1.0);
        expect(near(r.numericValue, expected, 1e-8),
               "pursuit curve y(0.5) matches the closed form");
    }
    {
        Result r = solve("brachistochrone",
                         {{"R", 1.0}, {"g", 9.81}, {"theta", 2.0}});
        expect(r.ok && allChecksOk(r), "brachistochrone is solved and checked");
        expect(near(r.numericValue, 2.0 * std::sqrt(1.0 / 9.81), 1e-8),
               "brachistochrone travel time matches theta*sqrt(R/g)");
        expect(r.paramX && r.paramY, "cycloid parametrisation is populated");
    }
    {
        Result r = solve("classic_curve", {}, {{"curve", "nope"}});
        expect(!r.ok && r.errorCode == "unknown_case",
               "unknown classic curve is rejected");
    }
}

static void testQuadraticDrag() {
    {
        Result r = solve("quadratic_drag",
                         {{"m", 1.0}, {"k", 0.2}, {"g", 9.81},
                          {"v0", 0.0}, {"t", 3.0}});
        expect(r.ok && allChecksOk(r), "quadratic drag is solved and checked");
        const double vt = std::sqrt(9.81 / 0.2);
        const double a = std::sqrt(0.2 * 9.81);
        expect(near(r.numericValue, vt * std::tanh(a * 3.0), 1e-8),
               "drag velocity matches v_t tanh(a t)");
        expect(allFunctions(r).find("terminal velocity") != std::string::npos,
               "terminal velocity is reported");
    }
    {
        Result r = solve("quadratic_air_drag",
                         {{"k", 0.0}, {"v0", 2.0}, {"g", 9.81}, {"t", 1.0}});
        expect(r.ok && allChecksOk(r), "zero drag falls back to linear motion");
        expect(near(r.numericValue, 2.0 + 9.81, 1e-10),
               "zero-drag velocity is v0 + g t");
    }
}

static void testNonlinearPendulum() {
    {
        Result r = solve("nonlinear_pendulum",
                         {{"g", 9.81}, {"L", 1.0}, {"theta0", 0.5},
                          {"omega0", 0.0}, {"t", 2.0}});
        expect(r.ok && allChecksOk(r), "nonlinear pendulum is solved and checked");
        const std::string all = allFunctions(r);
        expect(all.find("linearization:") != std::string::npos &&
                   all.find("linear period") != std::string::npos &&
                   all.find("DOPRI5 theta(2)") != std::string::npos,
               "pendulum reports linearization, period and numerical state");
        const double lin = 0.5 * std::cos(std::sqrt(9.81) * 2.0);
        expect(std::isfinite(r.numericValue) &&
                   r.numericValue > 0.0 && r.numericValue < lin,
               "nonlinear pendulum displacement is below the linear value");
    }
    {
        Result r = solve("pendulum", {{"theta0", 0.01}, {"t", 2.0}});
        expect(r.ok && allChecksOk(r), "small-angle pendulum is solved");
    }
    {
        Result r = solve("nonlinear_pendulum", {{"L", 0.0}});
        expect(!r.ok && r.errorCode == "bad_arguments",
               "zero pendulum length is rejected");
    }
}

static void testLogisticVariants() {
    {
        Result r = solve("logistic_harvesting",
                         {{"r", 1.0}, {"K", 100.0}, {"P0", 50.0},
                          {"H", 10.0}, {"t", 8.0}});
        expect(r.ok && allChecksOk(r), "harvested logistic is solved and checked");
        expect(near(r.numericValue, 88.572447, 1e-5),
               "harvested logistic P(8) matches DOPRI5");
        expect(allFunctions(r).find("P_-") != std::string::npos,
               "both equilibria are reported");
    }
    {
        Result r = solve("logistic_harvest",
                         {{"r", 1.0}, {"K", 100.0}, {"P0", 50.0},
                          {"H", 30.0}, {"t", 8.0}});
        expect(r.ok && allChecksOk(r), "over-harvested logistic collapses");
        expect(near(r.numericValue, 0.0, 1e-12),
               "extinction event drives the population to zero");
    }
    {
        Result r = solve("harvesting",
                         {{"r", 1.0}, {"K", 100.0}, {"P0", 0.0},
                          {"H", 30.0}, {"t", 8.0}});
        expect(r.ok && allChecksOk(r), "zero initial population is handled");
        expect(near(r.numericValue, 0.0, 1e-12),
               "extinct initial population stays at zero");
    }
    {
        Result r = solve("allee_effect",
                         {{"r", 1.0}, {"K", 100.0}, {"A", 20.0},
                          {"P0", 30.0}, {"t", 8.0}});
        expect(r.ok && allChecksOk(r), "Allee model above threshold is checked");
        expect(r.numericValue > 90.0 && r.numericValue <= 100.0 + 1e-6,
               "above the Allee threshold the population grows towards K");
    }
    {
        Result r = solve("allee_effect",
                         {{"r", 1.0}, {"K", 100.0}, {"A", 20.0},
                          {"P0", 10.0}, {"t", 8.0}});
        expect(r.ok && allChecksOk(r), "Allee model below threshold is checked");
        expect(r.numericValue < 20.0,
               "below the Allee threshold the population declines");
    }
    {
        Result r = solve("allee_effect", {{"A", 100.0}, {"K", 100.0}});
        expect(!r.ok && r.errorCode == "bad_arguments",
               "Allee threshold at K is rejected");
    }
}

static void testEpidemic() {
    {
        Result r = solve("sir",
                         {{"beta", 0.4}, {"gamma", 0.1}, {"N", 1000.0},
                          {"I0", 10.0}, {"t", 20.0}});
        expect(r.ok && allChecksOk(r), "SIR model is solved and checked");
        const std::string all = allFunctions(r);
        expect(all.find("R0 = beta/gamma = 4") != std::string::npos &&
                   all.find("peak infection I_max") != std::string::npos &&
                   all.find("S_inf") != std::string::npos,
               "SIR reports R0, peak and final size");
    }
    {
        Result r = solve("sir",
                         {{"beta", 0.05}, {"gamma", 0.1}, {"N", 1000.0},
                          {"I0", 10.0}, {"t", 20.0}});
        expect(r.ok && allChecksOk(r), "subcritical SIR is solved and checked");
        expect(allFunctions(r).find("R0 = beta/gamma = 0.5") != std::string::npos &&
                   allFunctions(r).find("no epidemic peak") == std::string::npos,
               "subcritical SIR reports R0 without a peak");
        bool hasDecayCheck = false;
        for (const auto& c : r.checks)
            if (c.name.find("no epidemic peak") != std::string::npos) hasDecayCheck = true;
        expect(hasDecayCheck, "subcritical SIR records the decay check");
    }
    {
        Result r = solve("seir",
                         {{"beta", 0.4}, {"gamma", 0.1}, {"sigma", 0.25},
                          {"N", 1000.0}, {"I0", 10.0}, {"t", 20.0}});
        expect(r.ok && allChecksOk(r), "SEIR model is solved and checked");
        const std::string all = allFunctions(r);
        expect(all.find("state at t = 20: S =") != std::string::npos &&
                   all.find(", E =") != std::string::npos &&
                   all.find("peak infection I_max") != std::string::npos,
               "SEIR reports E(t) and the peak event");
    }
    {
        Result r = solve("sir",
                         {{"beta", 0.4}, {"gamma", 0.1}, {"N", 1000.0},
                          {"S0", 0.0}, {"I0", 10.0}, {"t", 20.0}});
        expect(r.ok && allChecksOk(r), "zero susceptible initial state is handled");
    }
}

static void testCoupledOscillators() {
    {
        Result r = solve("coupled_oscillators");
        expect(r.ok && allChecksOk(r), "symmetric coupled oscillators are solved");
        const std::string all = allFunctions(r);
        expect(all.find("omega^2 = 1") != std::string::npos &&
                   all.find("omega^2 = 3") != std::string::npos,
               "normal-mode frequencies are 1 and sqrt(3)");
        expect(near(r.numericValue, -0.68229502, 1e-6),
               "x1(2) matches the modal solution");
    }
    {
        Result r = solve("normal_modes",
                         {{"k1", 4.0}, {"k2", 0.0}, {"k3", 1.0},
                          {"x10", 1.0}, {"x20", 1.0}, {"t", 1.0}});
        expect(r.ok && allChecksOk(r), "uncoupled diagonal oscillators are solved");
        expect(allFunctions(r).find("omega^2 = 4") != std::string::npos &&
                   allFunctions(r).find("omega^2 = 1") != std::string::npos,
               "diagonal frequencies are 2 and 1");
    }
    {
        Result r = solve("coupled_oscillators",
                         {{"k1", 1.0}, {"k2", 0.0}, {"k3", 1.0},
                          {"x10", 1.0}, {"x20", 1.0}, {"t", 1.0}});
        expect(r.ok && allChecksOk(r), "degenerate diagonal basis is handled");
    }
}

static void testMultiTankMixing() {
    {
        Result r = solve("multi_tank_mixing",
                         {{"n", 3.0}, {"V", 100.0}, {"r", 5.0},
                          {"cin", 0.2}, {"t", 20.0}},
                         {{"q0", "10,0,0"}});
        expect(r.ok && allChecksOk(r), "three-tank cascade is solved and checked");
        expect(near(r.numericValue, 3.4454251, 1e-6),
               "Q3(20) matches the cascade formula");
        expect(allFunctions(r).find("Q3(20) = ") != std::string::npos,
               "every tank amount is reported");
    }
    {
        Result r = solve("tank_cascade",
                         {{"n", 2.0}, {"V", 100.0}, {"r", 5.0},
                          {"cin", 0.2}, {"q1", 10.0}, {"q2", 0.0}, {"t", 20.0}});
        expect(r.ok && allChecksOk(r), "two-tank cascade with scalar inputs is solved");
        expect(allFunctions(r).find("number of tanks: 2") != std::string::npos,
               "tank count is reported");
    }
    {
        Result r = solve("mixing_tanks",
                         {{"n", 3.0}, {"V", 100.0}, {"r", 0.0},
                          {"cin", 0.2}, {"t", 20.0}},
                         {{"q0", "10,5,2"}});
        expect(r.ok && allChecksOk(r), "zero-flow cascade is solved");
        expect(near(r.numericValue, 2.0, 1e-12),
               "zero flow keeps each tank amount constant");
        expect(allFunctions(r).find("infinite (no flow)") != std::string::npos,
               "zero-flow time constant is formatted without inf");
    }
}

static void testTorricelli() {
    {
        Result r = solve("torricelli",
                         {{"A", 1.0}, {"a", 0.01}, {"g", 9.81},
                          {"h0", 1.0}, {"t", 10.0}, {"qin", 0.0}});
        expect(r.ok && allChecksOk(r), "Torricelli draining is solved and checked");
        expect(near(r.numericValue, 0.60610531, 1e-6),
               "drained height h(10) matches the closed form");
        expect(allFunctions(r).find("drain time") != std::string::npos,
               "drain time is reported");
    }
    {
        Result r = solve("draining_tank",
                         {{"A", 1.0}, {"a", 0.01}, {"g", 9.81},
                          {"h0", 1.0}, {"t", 50.0}, {"qin", 0.0}});
        expect(r.ok && allChecksOk(r), "post-drain time is handled");
        expect(near(r.numericValue, 0.0, 1e-12),
               "height stays zero after the tank empties");
    }
    {
        Result r = solve("torricelli",
                         {{"A", 1.0}, {"a", 0.01}, {"g", 9.81},
                          {"h0", 1.0}, {"t", 10.0}, {"qin", 0.001}});
        expect(r.ok && allChecksOk(r), "Torricelli with inflow is solved");
        expect(near(r.numericValue, 0.61490822, 1e-6),
               "inflow height h(10) matches DOPRI5");
        expect(allFunctions(r).find("equilibrium height") != std::string::npos,
               "equilibrium height is reported");
    }
    {
        Result r = solve("torricelli", {{"a", 0.0}});
        expect(!r.ok && r.errorCode == "bad_arguments",
               "zero orifice area is rejected");
    }
}

int main() {
    testPolarOrthogonal();
    testIsoclines();
    testOdeFamily();
    testClassicCurves();
    testQuadraticDrag();
    testNonlinearPendulum();
    testLogisticVariants();
    testEpidemic();
    testCoupledOscillators();
    testMultiTankMixing();
    testTorricelli();
    if (failures == 0) {
        std::cout << "all phase 6 tests passed\n";
        return 0;
    }
    std::cout << failures << " phase 6 test(s) failed\n";
    return 1;
}
