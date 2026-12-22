// infinit — numerical PDE solvers: Crank–Nicolson, leapfrog, method of lines
// and the 2D five-point Poisson solver.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "workbenches/topics.hpp"

#include <functional>
#include <string>
#include <vector>

namespace ode {

// One-dimensional diffusion u_t = alpha^2 u_xx on (0,L) with Dirichlet data.
struct HeatGridSolution {
    bool ok = false;
    std::string errorCode;
    int nx = 0;
    int nt = 0;
    double dx = 0.0;
    double dt = 0.0;
    double l2 = 0.0;
    double maxAbs = 0.0;
    std::vector<double> x;
    std::vector<double> u;
};

HeatGridSolution crankNicolsonHeat(const std::function<double(double)>& initial,
                                   const std::function<double(double, double)>& source,
                                   double alpha, double L, double T, int nx, int nt,
                                   double gLeft = 0.0, double gRight = 0.0);

// One-dimensional wave u_tt = c^2 u_xx with zero Dirichlet ends and a
// second-order start for the first time level.  The CFL number is checked.
struct WaveGridSolution {
    bool ok = false;
    std::string errorCode;
    int nx = 0;
    int nt = 0;
    double dx = 0.0;
    double dt = 0.0;
    double cfl = 0.0;
    double maxAbs = 0.0;
    std::vector<double> x;
    std::vector<double> u;
};

WaveGridSolution leapfrogWave(const std::function<double(double)>& f,
                              const std::function<double(double)>& g,
                              double c, double L, double T, int nx, int nt);

// Discretise space and hand the ODE system to the Phase 1 adaptive/stiff
// integrator.  `kind` is "heat" or "wave".
struct MolSolution {
    bool ok = false;
    std::string errorCode;
    int nx = 0;
    int steps = 0;
    std::string method;
    bool stiff = false;
    double dx = 0.0;
    std::vector<double> x;
    std::vector<double> u;
};

MolSolution methodOfLines(const std::string& kind,
                          const std::function<double(double)>& f,
                          const std::function<double(double)>& g,
                          double alpha, double c, double L, double T, int nx);

// Two-dimensional Poisson problem Delta u = f on a rectangle with zero
// Dirichlet data, solved with the five-point stencil by CG or SOR.
struct Poisson2DSolution {
    bool ok = false;
    std::string errorCode;
    int nx = 0;
    int ny = 0;
    int iterations = 0;
    std::string method;
    double residual = 0.0;
    double maxAbs = 0.0;
    std::vector<double> x;
    std::vector<double> y;
    std::vector<double> u;  // (nx+1) x (ny+1), index i*(ny+1) + j
};

Poisson2DSolution poisson2DFD(const std::function<double(double, double)>& source,
                              double a, double b, int nx, int ny,
                              const std::string& method);

// Two-dimensional diffusion u_t = alpha^2 (u_xx + u_yy) on a rectangle with
// zero Dirichlet data, advanced with Peaceman-Rachford ADI.
struct Heat2DGridSolution {
    bool ok = false;
    std::string errorCode;
    int nx = 0, ny = 0, nt = 0;
    double dx = 0.0, dy = 0.0, dt = 0.0;
    double maxAbs = 0.0;
    std::vector<double> x, y;
    std::vector<double> u;  // (nx+1) x (ny+1), index i*(ny+1) + j
};

Heat2DGridSolution adiHeat2D(const std::function<double(double, double)>& initial,
                             double alpha, double Lx, double Ly, double T,
                             int nx, int ny, int nt);

// Two-dimensional wave u_tt = c^2 (u_xx + u_yy) on a rectangle with zero
// Dirichlet data, explicit central differences with a CFL check.
struct Wave2DGridSolution {
    bool ok = false;
    std::string errorCode;
    int nx = 0, ny = 0, nt = 0;
    double dx = 0.0, dy = 0.0, dt = 0.0;
    double cfl = 0.0;
    double maxAbs = 0.0;
    std::vector<double> x, y;
    std::vector<double> u;
};

Wave2DGridSolution leapfrogWave2D(const std::function<double(double, double)>& f,
                                  const std::function<double(double, double)>& g,
                                  double c, double Lx, double Ly, double T,
                                  int nx, int ny, int nt);

Result pdeHeatNumericTopic(const TopicRequest& req, bool en);
Result pdeWaveNumericTopic(const TopicRequest& req, bool en);
Result pdeMolTopic(const TopicRequest& req, bool en);
Result pdePoissonNumericTopic(const TopicRequest& req, bool en);
Result pdeHeat2DNumericTopic(const TopicRequest& req, bool en);
Result pdeWave2DNumericTopic(const TopicRequest& req, bool en);

} // namespace ode
