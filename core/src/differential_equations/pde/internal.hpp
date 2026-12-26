// infinit — advanced PDE workbenches: declarations shared inside the pde domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "differential_equations/pde/pde_advanced.hpp"
#include "foundation/expression/expr.hpp"

#include <functional>
#include <string>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace pde_detail {

double evalOne(const Ex& e, const char* var, double v, bool* okOut = nullptr);

double evalXY(const Ex& e, double x, double y, bool* okOut = nullptr);

double evalRT(const Ex& e, double r, double theta, bool* okOut = nullptr);

double simpson(const std::function<double(double)>& g, double a, double b,
               int intervals = 400);

bool containsDecimal(const Ex& e);

Ex simplifySafe(const Ex& e);

Ex fourierCoeffEx(double v);

Result parseSeriesProfile(Result& r, const std::string& textIn, const char* what,
                          Ex& out);

} // namespace pde_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
