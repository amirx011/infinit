// Phase 1 regression tests: adaptive DOPRI5, dense output, BDF1-5 stiff
// integration with automatic switching, event detection and index-1 DAEs.
#include "odecore.h"
#include "differential_equations/numerical/ode_numeric.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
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

static bool near(double a, double b, double tol) {
    return std::isfinite(a) && std::isfinite(b) &&
           std::fabs(a - b) <= tol * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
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

static bool checksOk(const Result& r) {
    if (r.checks.empty()) return false;
    for (const auto& c : r.checks)
        if (!c.ok) return false;
    return true;
}

int main() {
    using namespace ode::numeric;

    // 1. DOPRI5 on a linear system with an exact solution.
    {
        auto f = [](double, const std::vector<double>& y,
                    std::vector<double>& dy) {
            dy = {y[1], -y[0]};
            return true;
        };
        OdeNumOptions opt;
        opt.rtol = 1e-8;
        opt.atol = 1e-10;
        opt.denseSamples = 40;
        OdeTrajectory tr = integrateOde(f, 0.0, {1.0, 0.0}, 2.0 * M_PI, opt);
        expect(tr.ok, "dopri5 harmonic oscillator succeeds");
        expect(tr.method == "dopri5", "dopri5 reports its method");
        expect(!tr.stiff, "dopri5 does not mark the harmonic oscillator stiff");
        expect(tr.t.size() >= 2 && tr.t.front() == 0.0 &&
                   std::fabs(tr.t.back() - 2.0 * M_PI) < 1e-12,
               "dopri5 reaches the final time");
        expect(tr.y.size() == tr.t.size(), "trajectory arrays stay aligned");
        expect(near(tr.y.back()[0], 1.0, 1e-6) &&
                   near(tr.y.back()[1], 0.0, 1e-6),
               "dopri5 harmonic oscillator returns to (1, 0)");
        expect(tr.sampleT.size() == 41 && tr.sampleY.size() == 41,
               "dense output produces denseSamples+1 points");
        for (size_t i = 0; i < tr.sampleT.size(); ++i) {
            const double t = tr.sampleT[i];
            expect(near(tr.sampleY[i][0], std::cos(t), 1e-6) &&
                       near(tr.sampleY[i][1], -std::sin(t), 1e-6),
                   "dense output matches cos/sin at t=" + std::to_string(t));
        }

        // A nonlinear RHS with a polynomial exact solution.
        auto g = [](double t, const std::vector<double>& y,
                    std::vector<double>& dy) {
            dy = {y[0] - t * t + 1.0};
            return true;
        };
        OdeNumOptions o2;
        o2.rtol = 1e-8;
        o2.atol = 1e-10;
        o2.denseSamples = 50;
        OdeTrajectory tr2 = integrateOde(g, 0.0, {1.0}, 1.0, o2);
        expect(tr2.ok && near(tr2.y.back()[0], 4.0, 1e-6),
               "dopri5 matches (x+1)^2 for y' = y - x^2 + 1");
        // Independent residual check at an interior dense point.
        bool residualOk = true;
        for (size_t i = 0; i < tr2.sampleT.size(); ++i) {
            const double t = tr2.sampleT[i];
            const double y = tr2.sampleY[i][0];
            const double expected = (t + 1.0) * (t + 1.0);
            residualOk = residualOk && std::fabs(y - expected) < 1e-5;
        }
        expect(residualOk, "all dense samples stay close to the exact solution");
    }

    // 2. Higher-order symbolic reduction to a first-order system.
    {
        Ex rhs = Mul(Num(-1), Sym("y")); // y'' = -y
        OdeNumOptions opt;
        opt.rtol = 1e-8;
        opt.atol = 1e-10;
        OdeTrajectory tr;
        const bool ok =
            integrateSymbolicRhs(rhs, "x", "y", 2, 0.0, {1.0, 0.0}, 2.0 * M_PI, tr, opt);
        expect(ok && tr.ok, "symbolic second-order integration succeeds");
        expect(near(tr.y.back()[0], 1.0, 1e-6) &&
                   near(tr.y.back()[1], 0.0, 1e-6),
               "symbolic y'' = -y matches exact solution");
        double res = 0.0;
        expect(symbolicRhsResidual(rhs, "x", "y", 2, 0.3, {0.7, -0.2}, res) &&
                   near(res, -0.7, 1e-12),
               "symbolic residual evaluates -y");
    }

    // 3. BDF1-5 stiff integration and automatic stiffness switching.
    {
        const double exact = (2500.0 / 2501.0) * std::cos(1.0) +
                             (50.0 / 2501.0) * std::sin(1.0) -
                             (2500.0 / 2501.0) * std::exp(-50.0);
        auto stiff = [](double t, const std::vector<double>& y,
                        std::vector<double>& dy) {
            dy = {-50.0 * (y[0] - std::cos(t))};
            return true;
        };
        OdeNumOptions opt;
        opt.rtol = 1e-6;
        opt.atol = 1e-9;
        opt.method = "bdf";
        OdeTrajectory tr = integrateOde(stiff, 0.0, {0.0}, 1.0, opt);
        expect(tr.ok, "bdf succeeds on a moderately stiff problem");
        expect(tr.method == "bdf" && tr.stiff, "bdf reports stiffness");
        expect(near(tr.y.back()[0], exact, 1e-5),
               "bdf matches the exact stiff solution");
        expect(tr.steps > 0 && tr.steps < 500, "bdf uses a reasonable step count");

        // Automatic detection must switch from DOPRI5 to BDF.
        auto fastStiff = [](double t, const std::vector<double>& y,
                            std::vector<double>& dy) {
            dy = {-1000.0 * (y[0] - std::cos(t))};
            return true;
        };
        OdeNumOptions autoOpt;
        autoOpt.rtol = 1e-6;
        autoOpt.atol = 1e-9;
        autoOpt.method = "auto";
        OdeTrajectory atr = integrateOde(fastStiff, 0.0, {0.0}, 1.0, autoOpt);
        const double exactFast = (1000000.0 / 1000001.0) * std::cos(1.0) +
                                 (1000.0 / 1000001.0) * std::sin(1.0) -
                                 (1000000.0 / 1000001.0) * std::exp(-1000.0);
        expect(atr.ok && atr.stiff && atr.method == "bdf",
               "auto mode detects stiffness and switches to BDF");
        expect(near(atr.y.back()[0], exactFast, 1e-5),
               "auto-switched trajectory matches the exact stiff solution");

        // Explicit-only must not silently switch.
        OdeNumOptions expOpt;
        expOpt.rtol = 1e-4;
        expOpt.atol = 1e-7;
        expOpt.method = "dopri5";
        OdeTrajectory etr = integrateOde(fastStiff, 0.0, {0.0}, 1.0, expOpt);
        expect(etr.ok && etr.method == "dopri5",
               "dopri5-only stays explicit on a stiff equation");
    }

    // 4. Event detection: non-terminal, terminal and projectile.
    {
        auto f = [](double, const std::vector<double>&,
                    std::vector<double>& dy) {
            dy = {1.0};
            return true;
        };
        EventSpec ev;
        ev.g = [](double, const std::vector<double>& y) { return y[0] - 0.5; };
        ev.direction = 1;
        ev.name = "half";
        OdeNumOptions opt;
        opt.rtol = 1e-9;
        opt.atol = 1e-12;
        OdeTrajectory tr = integrateOde(f, 0.0, {0.0}, 1.0, opt, {ev});
        expect(tr.ok && tr.eventT.size() == 1, "event crossing is recorded once");
        if (!tr.eventT.empty()) {
            expect(near(tr.eventT[0], 0.5, 1e-9) &&
                       near(tr.eventY[0][0], 0.5, 1e-9),
                   "event root is located accurately");
            expect(tr.eventName[0] == "half", "event name is preserved");
        }

        ev.terminal = true;
        OdeNumOptions topt = opt;
        topt.denseSamples = 10;
        OdeTrajectory ttr = integrateOde(f, 0.0, {0.0}, 1.0, topt, {ev});
        expect(ttr.ok && near(ttr.t.back(), 0.5, 1e-9) &&
                   near(ttr.y.back()[0], 0.5, 1e-9),
               "terminal event stops the integration at the root");

        auto proj = [](double, const std::vector<double>& y,
                       std::vector<double>& dy) {
            dy = {y[1], -9.81};
            return true;
        };
        EventSpec ground;
        ground.g = [](double, const std::vector<double>& y) { return y[0]; };
        ground.direction = -1;
        ground.terminal = true;
        ground.name = "ground";
        OdeTrajectory ptr = integrateOde(proj, 0.0, {0.0, 10.0}, 3.0, opt, {ground});
        const double tf = 20.0 / 9.81;
        expect(ptr.ok && !ptr.eventT.empty() &&
                   near(ptr.eventT[0], tf, 1e-6) &&
                   near(ptr.y.back()[0], 0.0, 1e-6),
               "projectile ground impact event has the exact time");
    }

    // 5. Index-1 DAE with a singular diagonal mass matrix.
    {
        std::vector<std::vector<double>> M = {{1.0, 0.0}, {0.0, 0.0}};
        auto f = [](double t, const std::vector<double>& y,
                    std::vector<double>& out) {
            out = {-y[0], y[1] - std::exp(-t)};
            return true;
        };
        OdeNumOptions opt;
        opt.rtol = 1e-6;
        opt.atol = 1e-9;
        // Deliberately inconsistent algebraic initial value z(0)=5; projection
        // must satisfy z = exp(-x) at x = 0 before stepping.
        OdeTrajectory tr = integrateDae(M, f, 0.0, {1.0, 5.0}, 1.0, opt);
        expect(tr.ok, "index-1 DAE succeeds");
        expect(tr.method == "bdf" && tr.stiff, "DAE uses the BDF solver");
        expect(!tr.y.empty() && near(tr.y.front()[1], 1.0, 1e-7),
               "DAE projects the algebraic initial condition");
        expect(near(tr.y.back()[0], std::exp(-1.0), 1e-5) &&
                   near(tr.y.back()[1], std::exp(-1.0), 1e-5),
               "DAE endpoint matches exp(-x)");
        std::vector<double> fv;
        const bool fok = f(1.0, tr.y.back(), fv);
        expect(fok && fv.size() == 2 && std::fabs(fv[1]) < 1e-6,
               "DAE algebraic constraint residual vanishes");
    }

    // 6. Workbench topics expose trajectories, events and DAE diagnostics.
    {
        Result r = topic("ode_numeric", {{"x0", 0.0}, {"y0", 0.0}, {"xend", 1.0}},
                         {{"f", "x^2 + y^2"}});
        expect(r.ok && r.verified && checksOk(r), "ode_numeric topic verifies");
        expect(r.numericMethod == "dopri5", "ode_numeric reports dopri5");
        expect(r.trajectoryX.size() == r.trajectoryY.size() &&
                   r.trajectoryX.size() > 2,
               "ode_numeric returns a trajectory");
        expect(r.hasNumeric && near(r.numericValue, 0.350232, 1e-4),
               "ode_numeric endpoint matches the known value");

        Result evr = topic("ode_event", {{"x0", 0.0}, {"y0", 0.0}, {"xend", 1.0},
                                         {"event_dir", 1.0},
                                         {"event_terminal", 1.0}},
                           {{"f", "1"}, {"event", "y - 0.5"}});
        expect(evr.ok && !evr.eventX.empty() && near(evr.eventX[0], 0.5, 1e-6),
               "ode_event topic locates a root");
        expect(near(evr.trajectoryX.back(), 0.5, 1e-6),
               "ode_event terminal topic stops at the root");

        Result daer = topic("ode_dae",
                            {{"x0", 0.0}, {"xend", 1.0}, {"y0", 1.0}, {"z0", 1.0}},
                            {{"f1", "-y"}, {"f2", "z - exp(-x)"},
                             {"mass", "1,0;0,0"}});
        expect(daer.ok && daer.verified && checksOk(daer), "ode_dae topic verifies");

        Result bad = topic("ode_numeric", {{"x0", 0.0}, {"y0", 1.0}, {"xend", 1.0}},
                           {{"f", "y"}, {"method", "bogus"}});
        expect(!bad.ok && bad.errorCode == "bad_arguments",
               "ode_numeric rejects unknown methods explicitly");
        Result badEvent = topic("ode_event", {{"x0", 0.0}, {"y0", 0.0}, {"xend", 1.0}},
                                {{"f", "1"}, {"event", "y -"}});
        expect(!badEvent.ok, "ode_event rejects a malformed event expression");
    }

    // 7. JSON API exposes the trajectory and event metadata additively.
    {
        const char* request =
            "{\"mode\":\"ode\",\"input\":\"y' = x^2 + y^2, y(0) = 0\",\"lang\":\"en\"}";
        char* raw = ode_solve(request);
        std::string json = raw ? raw : "";
        if (raw) ode_free(raw);
        expect(json.find("\"numeric_trajectory\"") != std::string::npos,
               "JSON API includes numeric_trajectory");
        expect(json.find("\"method\":\"dopri5\"") != std::string::npos,
               "JSON trajectory carries the method");
        expect(json.find("\"events\":[]") != std::string::npos,
               "JSON trajectory carries the events array");
        expect(json.find("\"numeric_only\":true") != std::string::npos &&
                   json.find("\"method\":\"runge_kutta\"") != std::string::npos,
               "legacy numeric fallback contract is preserved");
    }

    // 8. Phase 1: Radau IIA, DOP853 and the general n-D system workbench.
    {
        auto stiffScalar = [](double, const std::vector<double>& y,
                              std::vector<double>& dy) {
            dy = {-50.0 * y[0]};
            return true;
        };
        OdeNumOptions ropt;
        ropt.method = "radau";
        ropt.rtol = 1e-7;
        ropt.atol = 1e-9;
        ropt.denseSamples = 10;
        OdeTrajectory rtr =
            integrateOde(stiffScalar, 0.0, {1.0}, 1.0, ropt);
        expect(rtr.ok && rtr.method == "radau" && rtr.stiff,
               "Radau IIA integrates the stiff scalar and reports radau");
        expect(near(rtr.y.back()[0], std::exp(-50.0), 2e-4),
               "Radau IIA matches exp(-50) at t = 1");
        expect(rtr.sampleT.size() == 11,
               "Radau IIA collocation dense output produces samples");

        // Radau IIA on a coupled index-1 DAE.
        std::vector<std::vector<double>> M{{1, 0}, {0, 0}};
        auto dae = [](double t, const std::vector<double>& y,
                      std::vector<double>& out) {
            out = {-y[0], y[1] - std::cos(t)};
            return true;
        };
        OdeNumOptions dropt;
        dropt.method = "radau";
        dropt.rtol = 1e-7;
        dropt.atol = 1e-9;
        OdeTrajectory dtr =
            integrateDae(M, dae, 0.0, {1.0, 1.0}, 1.0, dropt);
        expect(dtr.ok && dtr.method == "radau",
               "Radau IIA integrates an index-1 DAE");
        expect(near(dtr.y.back()[0], std::exp(-1.0), 1e-5) &&
                   near(dtr.y.back()[1], std::cos(1.0), 1e-5),
               "Radau DAE matches exp(-t) and cos(t)");

        // DOP853 on the harmonic oscillator at a tight tolerance.
        auto osc = [](double, const std::vector<double>& y,
                      std::vector<double>& dy) {
            dy = {y[1], -y[0]};
            return true;
        };
        OdeNumOptions dopt;
        dopt.method = "dop853";
        dopt.rtol = 1e-12;
        dopt.atol = 1e-14;
        dopt.denseSamples = 20;
        OdeTrajectory htr =
            integrateOde(osc, 0.0, {1.0, 0.0}, 2.0 * M_PI, dopt);
        expect(htr.ok && htr.method == "dop853" && !htr.stiff,
               "DOP853 integrates the harmonic oscillator");
        expect(near(htr.y.back()[0], 1.0, 1e-9) &&
                   near(htr.y.back()[1], 0.0, 1e-9),
               "DOP853 reaches machine-level accuracy at rtol = 1e-12");

        OdeNumOptions tightAuto;
        tightAuto.rtol = 1e-11;
        tightAuto.atol = 1e-13;
        OdeTrajectory atr = integrateOde(osc, 0.0, {1.0, 0.0}, 1.0, tightAuto);
        expect(atr.ok && atr.method == "dop853",
               "auto selects DOP853 for rtol below 1e-10");

        // General 3-D system: (cos x, -sin x, 2 exp(-x/2)) at x = pi.
        Result sys = topic(
            "numeric_ode_system",
            {{"x0", 0.0}, {"xend", M_PI}, {"rtol", 1e-8}, {"atol", 1e-10}},
            {{"f", "y2; -y1; -0.5*y3"}, {"y0", "1; 0; 2"},
             {"method", "dop853"}});
        expect(sys.ok && checksOk(sys),
               "numeric_ode_system solves a 3-D linear system");
        expect(sys.trajectoryX.size() > 2 &&
                   sys.trajectoryY.size() == sys.trajectoryX.size() &&
                   sys.trajectoryY.back().size() == 3,
               "numeric_ode_system returns a 3-component trajectory");
        if (sys.ok && !sys.trajectoryY.empty() &&
            sys.trajectoryY.back().size() == 3) {
            const auto& end = sys.trajectoryY.back();
            expect(near(end[0], -1.0, 1e-6) && near(end[1], 0.0, 1e-6) &&
                       near(end[2], 2.0 * std::exp(-M_PI / 2.0), 1e-6),
                   "numeric_ode_system endpoint matches the exact flow");
        }
        Result sysIndexed = topic(
            "numeric_ode_system",
            {{"x0", 0.0}, {"xend", 1.0}, {"y0_1", 1.0}, {"y0_2", 0.0}},
            {{"f1", "y2"}, {"f2", "-y1"}});
        expect(sysIndexed.ok && checksOk(sysIndexed),
               "numeric_ode_system accepts indexed f1/f2 and y0_i fields");
        Result sysBad = topic("numeric_ode_system",
                              {{"x0", 0.0}, {"xend", 1.0}},
                              {{"f", "y2; -y1"}, {"y0", "1"}});
        expect(!sysBad.ok && sysBad.errorCode == "bad_arguments",
               "numeric_ode_system rejects a mismatched initial state");
        Result sysBadMethod =
            topic("numeric_ode_system",
                  {{"x0", 0.0}, {"xend", 1.0}},
                  {{"f", "y"}, {"y0", "1"}, {"method", "nope"}});
        expect(!sysBadMethod.ok && sysBadMethod.errorCode == "bad_arguments",
               "numeric_ode_system rejects unknown methods");
    }

    if (failures == 0) {
        std::cout << "All numerical ODE/DAE tests passed.\n";
        return 0;
    }
    std::cout << failures << " numerical ODE/DAE test(s) failed.\n";
    return 1;
}
