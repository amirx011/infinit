// infinit — numerical ODE/DAE integration core.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/expression/expr.hpp"

#include <functional>
#include <string>
#include <vector>

namespace ode {
namespace numeric {

struct OdeNumOptions {
    double rtol = 1e-6;
    double atol = 1e-9;
    double hInit = 0.0;       // 0 => automatic estimate
    double hMax = 0.0;         // 0 => unlimited
    double hMin = 0.0;         // 0 => 10 * eps * max(|t|, |tEnd|)
    int maxSteps = 200000;
    // auto: DOPRI5 with stiffness detection and automatic switch to BDF2.
    // dopri5: explicit adaptive only. bdf2 / bdf: implicit BDF2 with BDF1 start.
    std::string method = "auto";
    bool denseOutput = true;
    bool events = true;
    int denseSamples = 0;      // optional extra evenly spaced dense samples
};

struct EventSpec {
    // g(t, y) crossing zero. direction: 0 any, +1 up, -1 down.
    std::function<double(double, const std::vector<double>&)> g;
    int direction = 0;
    bool terminal = false;
    std::string name;
};

struct OdeTrajectory {
    bool ok = false;
    std::string errorCode;
    std::string errorDetail;
    std::string method;
    bool stiff = false;
    int steps = 0;
    int rejected = 0;
    int rhsEvals = 0;
    int jacEvals = 0;
    double errorEstimate = 0.0;
    std::vector<double> t;
    std::vector<std::vector<double>> y;
    // Evenly sampled dense output when denseSamples > 0.
    std::vector<double> sampleT;
    std::vector<std::vector<double>> sampleY;
    std::vector<double> eventT;
    std::vector<std::vector<double>> eventY;
    std::vector<int> eventIndex;
    std::vector<std::string> eventName;
};

// y' = f(t, y).  The callback returns false when the RHS is undefined/non-finite.
using RhsFn = std::function<bool(double, const std::vector<double>&,
                                 std::vector<double>&)>;

OdeTrajectory integrateOde(const RhsFn& f, double t0, const std::vector<double>& y0,
                           double tEnd, const OdeNumOptions& opt = {},
                           const std::vector<EventSpec>& events = {});

// Index-1 DAE: M y' = f(t, y), where M may be singular.
OdeTrajectory integrateDae(const std::vector<std::vector<double>>& M,
                           const RhsFn& f, double t0, const std::vector<double>& y0,
                           double tEnd, const OdeNumOptions& opt = {},
                           const std::vector<EventSpec>& events = {});

// Reduce y^(n) = rhs(x, y, y', ..., y^(n-1)) to a first-order system and
// integrate it.  rhs must not contain derivatives above order n-1.
bool integrateSymbolicRhs(const Ex& rhs, const std::string& x, const std::string& y,
                          int order, double x0, const std::vector<double>& y0,
                          double xEnd, OdeTrajectory& out,
                          const OdeNumOptions& opt = {});

// Independent residual check at a state: |y^(n) - rhs(x, y, ...)|.
bool symbolicRhsResidual(const Ex& rhs, const std::string& var, const std::string& y,
                         int order, double xv, const std::vector<double>& state,
                         double& residual);

// Small dense linear solver shared by the implicit solvers and BVP/PDE code.
bool denseSolve(std::vector<std::vector<double>> A, std::vector<double> b,
                std::vector<double>& x);

} // namespace numeric
} // namespace ode
